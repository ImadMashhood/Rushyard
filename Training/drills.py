"""Physically roll out the teacher, then test commands without any motion input."""

from athlete import BONES

from athlete import Coach, Policy, DEVICE, tensor, observe
import numpy as np
import time
import torch
from torch import nn
import torch.nn.functional as F


def running_codes(actor, slow, obs, goal):
    x = torch.cat((obs.clamp(-5, 5), goal * 6), 1)
    current = actor(x)
    if slow is None:
        return 4 * current
    # A smooth transition from the passed alpha to trainable fast running.
    speed = (goal[:, 2:3] + 1) * 1.375
    t = ((speed - 3.50) / 0.75).clamp(0, 1)
    return 4 * torch.lerp(slow(x), current, t * t * (3 - 2 * t))


class Fast(Policy):
    """Small alternative to autoregression. Learn the 40-dimensional decoder input."""

    def init_adapter(self, obs, goal):
        self.adapter = nn.Sequential(
            nn.Linear(obs.shape[1] + 3, 384),
            nn.SiLU(),
            nn.Linear(384, 256),
            nn.SiLU(),
            nn.Linear(256, 40),
            nn.Tanh(),
        ).cuda()
        self.params = dict(self.adapter.named_parameters())

    def predict(self, obs, goal):
        return running_codes(self.adapter, getattr(self, "slow", None), obs, goal)

    @torch.no_grad()
    def act(self, obs, goal):
        return self.decode(obs, self.predict(obs, goal))


def command(n, seed, stage, test=False):
    rng = np.random.default_rng(seed)
    if test:
        # Pairs start identically and receive opposite steering instructions on tick 38.
        angle = np.array([0, 0, 0.52, -0.52, 0.52, -0.52, 0.0, 0.0])
        speed = np.array([2.75, 0, 2.75, 2.75, 2.75, 2.75, 2.25, 3.05])
        push = np.array([0, 0, 0, 0, -170, 170, 0, 0])
        when = np.full(n, 38)
    else:
        angle = rng.uniform(-0.74, 0.74, n) if stage >= 1 else np.zeros(n)
        speed = rng.uniform(2.3, 3.0, n)
        speed[::5] = 0
        speed[1] = 2.75
        angle[speed == 0] = 0
        angle[1] = 0
        push = rng.uniform(-240, 240, n) if stage >= 2 else np.zeros(n)
        push[:2] = 0
        when = rng.integers(28, 49, n)
        if stage > 2:
            angle[2:5] = rng.uniform(-0.92, 0.92, 3)
            angle[6:] = rng.uniform(-0.92, 0.92, n - 6)
            when = rng.integers(22, 61, n)
            push[2:] = rng.uniform(-290, 290, n - 2)
            push[5] = 0
    impact = rng.integers(45, 87, n) if stage > 2 else 55

    def at(i):
        return np.stack([angle * (i >= when), speed], 1), push * (
            (impact <= i) & (i < impact + 3)
        )

    return at


@torch.no_grad()
def collect(p, b, seed, stage, callback, blend=0.0, steps=106):
    b.reset()
    coach = Coach()
    n = b.n
    c = command(n, seed, stage)
    heading = np.zeros(n)
    data = []
    rng = np.random.default_rng(seed + 427)
    for i in range(steps):
        cmd, f = c(i)
        r = b.raw()
        obs, g = observe(r, cmd)
        heading += np.clip(cmd[:, 0] - heading, -0.047, 0.047)
        phase = np.where(cmd[:, 1] == 0, 0, i)
        ref = coach.reference(phase, r[0][:, 0, :2], heading, cmd[:, 1])
        tok, z, u = p.teacher(obs, r, ref)
        valid = tensor(r[0][:, 0, 2]) > 0.68
        data.append([x[valid] for x in (obs, g, tok, z, u)])
        if blend and i > 8:
            mask = tensor(rng.random((n, 1)) < blend).bool()
            u = torch.where(mask, p.act(obs, g), u)
        b.step(u.cpu().numpy(), f)
        if i % 16 == 0:
            callback()
    return tuple(torch.cat(x) for x in zip(*data))


def optimize(p, data, opt, updates, batch, callback):
    losses = []
    for i in range(updates):
        idx = torch.randint(len(data[0]), (batch,), device=DEVICE)
        o, g, t, z, a = (x[idx] for x in data)
        opt.zero_grad(set_to_none=True)
        if isinstance(p, Fast):
            pred = p.predict(o, g)
            loss = F.mse_loss(pred, z) + 4 * F.mse_loss(p.decode(o, pred), a)
        else:
            logits = p.logits(o, g, t)
            loss = F.cross_entropy(logits.flatten(0, 1), t.flatten())
        loss.backward()
        nn.utils.clip_grad_norm_(list(p.params.values()), 1.0, error_if_nonfinite=True)
        opt.step()
        losses.append(float(loss.detach()))
        if i % 20 == 0:
            callback()
    return np.mean(losses[:10]), np.mean(losses[-10:])


@torch.no_grad()
def evaluate(p, b, callback, stress=False):
    assert b.n == 8
    b.reset()
    scenario = command(b.n, 0, 2, True)
    if stress:
        turns = np.array([0.36, -0.36, 0.8, -0.8, 0.62, -0.62, 0.47, -0.47])
        start_ticks = np.array([33, 33, 42, 42, 56, 56, 47, 47])
        force = np.array([220, -220, 0, 0, -195, 195, 240, -240])
        trigger = np.array([49, 49, 70, 70, 76, 76, 65, 65])

        def scenario(i):
            return np.stack(
                [turns * (i >= start_ticks), np.repeat([2.52, 2.89, 2.68, 2.94], 2)], 1
            ), force * ((i >= trigger) & (i < trigger + 3))

    frames = []
    latency = []
    # Only the current physical observation and desired local motion enter act().
    for i in range(138 if stress else 106):
        raw = b.raw()
        frames.append(raw[0][:, BONES])
        cmd, f = scenario(i)
        o, g = observe(raw, cmd)
        start = time.perf_counter()
        u = p.act(o, g).cpu().numpy()
        latency.append(time.perf_counter() - start)
        b.step(u, f)
        if i % 12 == 0:
            callback()
    frames = np.asarray(frames, dtype=np.float32)
    if not np.isfinite(frames).all():
        raise RuntimeError("Invalid simulation state")
    roots = frames[:, :, 0]
    end = roots[-1]
    vel = (roots[-1, :, :2] - roots[-36, :, :2]) * 30 / 35
    cmd = scenario(100)[0]
    target = cmd[:, 1:] * np.stack([np.cos(cmd[:, 0]), np.sin(cmd[:, 0])], 1)
    err = np.linalg.norm(vel - target, axis=-1)
    up = roots[:, :, 2].min(0) > 0.60
    # A fall permanently fails that trial even if the athlete later recovers.
    grades = up * np.exp(-err / 1.45)
    scores = [float(100 * grades[ids].mean()) for ids in [[0, 1, 6, 7], [2, 3], [4, 5]]]
    measures = dict(
        scores=scores,
        score=float(100 * grades.mean()),
        speed=float(vel[0, 0]),
        drift=float(np.linalg.norm(end[1, :2])),
        upright=int(up.sum()),
        forward=float(end[0, 0]),
        left=float(end[2, 1]),
        right=float(end[3, 1]),
        error=float(err.mean()),
        per_trial_error=err.tolist(),
        survived=up.tolist(),
        ms=float(np.median(latency[5:]) * 1000),
    )
    return measures, frames
