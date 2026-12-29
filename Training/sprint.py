"""Gen 5 running and automatic progression through the football curriculum."""

import argparse
import copy
import datetime
import fcntl
import json
import signal
import time
from pathlib import Path

import numpy as np
import torch
from torch import nn

import pace
from athlete import BONES, SHA, Bank, observe, tensor
from drills import evaluate
from export import load
from pace_plan import forecast, seconds
from pathway import FIRST_SKILL, PEAK_LEVEL, PLAN, ROADMAP, STAGES
from run import ROOT, RUNS, passed, put
from sprint_reference import OFFSETS, retarget
from turf import CLEAT, set_grip

PARENT = ROOT / "releases/steering-01"
SIGMA = 0.32
HZ = 30
N = 256
STEPS = 150
FEET = [43, 44, 51, 52]
POSE = [9, 16, 23, 26, 33, 36, 40, 43, 44, 48, 51, 52]


def review_block(state, limit):
    """Count only this stage. Carry partial blocks across stops and old checkpoints."""
    level = state["level"]
    total = sum(row["level"] == level for row in state["history"])
    block = state.get("block")
    if not block or block["level"] != level:
        block = state["block"] = {
            "level": level,
            "number": 1,
            "start": 0,
            "focused": False,
        }
    block.update(total=total, used=total - block["start"], limit=limit)
    if block["used"] < limit:
        return None
    improving = state["stale"] < max(1, limit // 5)
    # Allow a focused retry. A retry with no recent gains stops at its checkpoint.
    action = "extend" if improving else "pause" if block["focused"] else "refocus"
    state.setdefault("reviews", []).append(
        {
            "round": state["round"],
            "level": level,
            "action": action,
            "used": block["used"],
            "bestRound": state["bestRound"],
        }
    )
    block.update(start=total, used=0, number=block["number"] + 1, focused=not improving)
    return action


def drills(level, n, rng=None, hard=None, focused=False):
    name, top = STAGES[level]
    if rng is None:
        speeds = np.linspace(max(3.15, top - 0.65), top, n)
        speeds[-1] = top
        timing = np.arange(n) * 4 + 58
    else:
        speeds = rng.uniform(max(3.1, top - 1), top + 0.12, n)
        speeds[::4] = top
        # Revisit successful earlier speeds and the weakest last trial.
        speeds[1::6] = rng.uniform(3.1, top, len(speeds[1::6]))
        if hard is not None:
            speeds[2::6] = hard
            if focused:
                # Practice the approach to the weakest speed, keeping other lanes broad.
                speeds[3::6] = rng.uniform(
                    max(3.1, hard - 0.3), hard + 0.03, len(speeds[3::6])
                )
        timing = rng.integers(52, 92, n)
    cmd = np.zeros((STEPS, n, 2), "f")
    cmd[:, :, 1] = speeds
    force = np.zeros((STEPS, n), "f")
    ticks = np.arange(STEPS)[:, None]
    if name == "Brake":
        cmd[:, :, 1] = np.where(
            ticks >= timing, np.where(np.arange(n) % 2, 0.0, 2.75), speeds
        )
    if name == "Accelerate":
        cmd[:, :, 1] = np.where(
            ticks < timing, np.where(np.arange(n) % 2, 1.6, 2.75), speeds
        )
    if name == "Restart":
        cmd[:, :, 1] = np.where(
            (ticks >= timing - 15) & (ticks < timing + 9), 2.75, speeds
        )
    if name == "Shove":
        force[:] = (
            ((ticks >= timing) & (ticks < timing + 3))
            * np.where(np.arange(n) % 2, 1, -1)
            * np.linspace(110, 230, n)
        )
    return cmd, force


class Graph:
    """Reuse a fixed shape GPU graph for policy and joint decoder."""

    def __init__(self, p, b):
        raw = tuple(map(tensor, b.raw()))
        self.o, self.g = observe(raw, tensor(np.tile([0.0, 3.5], (b.n, 1))))
        self.noise = torch.zeros((b.n, 40), device="cuda")

        def forward():
            o, g = self.o, self.g
            mu = p.predict(o, g)
            u = p.decode(o, mu + self.noise)
            return o, g, mu, u

        stream = torch.cuda.Stream()
        stream.wait_stream(torch.cuda.current_stream())
        with torch.no_grad(), torch.cuda.stream(stream):
            for _ in range(4):
                forward()
        torch.cuda.current_stream().wait_stream(stream)
        self.graph = torch.cuda.CUDAGraph()
        with torch.no_grad(), torch.cuda.graph(self.graph):
            self.out = forward()

    def __call__(self, raw, cmd, noise):
        o, g = observe(raw, cmd)
        self.o.copy_(o)
        self.g.copy_(g)
        self.noise.copy_(noise)
        self.graph.replay()
        return self.out


@torch.no_grad()
def rollout(
    p,
    b,
    graph,
    cmd,
    force,
    grip,
    explore=False,
    moving=None,
    trace=None,
    states_out=None,
):
    gpu = not isinstance(b, Bank)
    if gpu:
        if moving is not None:
            b.reset(grip, moving)
        else:
            b.reset(grip)
    else:
        set_grip(b.m, grip)
    if not gpu:
        b.reset()
    if trace is not None and not gpu:
        b.support = {}
    forces = tensor(force) if gpu else force
    commands = tensor(cmd)
    noise = torch.zeros((len(cmd), b.n, 40), device="cuda")
    if explore:
        noise.normal_(std=SIGMA)
    states = []
    outputs = []
    for i in range(len(cmd)):
        raw = b.raw()
        states.append(raw)
        o, g, mu, u = graph(tuple(map(tensor, raw)), commands[i], noise[i])
        outputs.append(tuple(v.clone() for v in (o, g, mu, u)))
        b.step(u if gpu else u.cpu().numpy(), forces[i])
        if trace is not None:
            if gpu:
                trace.append(b.views[3][:, 1].clone())
            else:
                trace.sample(b)
        if states_out is not None and i >= 80:
            if gpu:
                states_out.append(b.stride_state())
            else:
                states_out.append(
                    np.stack([np.r_[d.qpos[:59], d.qvel[:58]] for d in b.ds])
                )
    if not gpu:
        b.support = None
    states.append(b.raw())
    raw = tuple(torch.stack(x) if gpu else tensor(np.stack(x)) for x in zip(*states))
    o, g, mu, u = map(torch.stack, zip(*outputs))
    if not torch.isfinite(raw[0]).all():
        raise ValueError("Non-finite rollout")
    return raw, o, g, mu, u, noise


def progress(raw, cmd):
    pos = raw[0][:, :, 0].cpu().numpy()
    up = pos[:, :, 2].min(0) > 0.60
    delta = pos[-1, :, :2] - pos[-31, :, :2]
    error = np.linalg.norm(delta - cmd[-1, :, 1, None] * np.array([1.0, 0.0]), axis=1)
    drift = np.abs(pos[-1, :, 1] - pos[0, :, 1])
    # Require the requested speed changes. A runner cannot pass the restart
    # by simply ignoring the intermediate command to slow down.
    for i in range(len(error)):
        changes = np.flatnonzero(np.diff(cmd[:, i, 1])) + 1
        for tick in changes:
            mean_v = (pos[tick, i, :2] - pos[tick - 12, i, :2]) * HZ / 12
            error[i] = max(error[i], np.linalg.norm(mean_v - [cmd[tick - 1, i, 1], 0]))
    # Require forward travel even in braking trials.
    travel = pos[-1, :, 0] - pos[0, :, 0]
    grades = (
        up
        * np.exp(-error / 1.3 - 0.18 * drift)
        * np.minimum(1, travel.clip(0) / (cmd[:, :, 1].max(0) * 1.35))
    )
    return {
        "score": float(100 * grades.mean()),
        "seconds_up": float((pos[1:, :, 2] > 0.6).cumprod(0).sum(0).mean() / HZ),
        "up": int(up.sum()),
        "speed": delta[:, 0].tolist(),
        # Fastest half-second of forward travel in the top lane. Filter out
        # individual velocity spikes without changing the final-second test.
        "peak_speed": float(((pos[15:, -1, 0] - pos[:-15, -1, 0]) * 2).max()),
        "errors": error.tolist(),
        "drift": drift.tolist(),
        "distance": travel.tolist(),
        "hard": float(cmd[:, grades.argmin(), 1].max()),
        "target": cmd[:, :, 1].max(0).tolist(),
    }


def bridge_speeds(cmd, level, up, rng):
    # Start at the previous passed speed and progress toward the current target.
    # These lanes change training only. All eight evaluation speeds remain fixed.
    name, top = STAGES[level]
    if name not in ("Run", "Sprint") or level == 0 or up >= 4:
        return
    last = STAGES[level - 1][1]
    n = cmd.shape[1] // 2
    cmd[:, :n, 1] = rng.uniform(last, last + (top - last) * (0.5 + 0.125 * up), n)


def rank(m):
    # Give partial survival credit only to break ties between zero-score candidates.
    return gate(m), m["score"], m.get("seconds_up", 0.0) if m["score"] == 0 else 0.0


def compatible(saved, current, level=0):
    if saved == current:
        return True
    # A v2 worker at Brake or later has already crossed the insertion point.
    # Refuse to relabel finished drills as a pass at the new speed.
    if level >= PEAK_LEVEL:
        return False
    old = STAGES[:PEAK_LEVEL] + STAGES[PEAK_LEVEL + 1 :]
    plans = {1: old[: FIRST_SKILL - 1], 2: old}
    sequence = plans.get(saved.get("version"))
    return sequence is not None and saved == {
        **current,
        "stages": sequence,
        "version": saved["version"],
    }


def verify_progress(state):
    """Reject a broken progression before touching checkpoints on disk."""
    passes = [r["level"] for r in state["history"] if r["advanced"]]
    completed = state["level"] + int(state.get("graduated", False))
    if passes != list(range(completed)):
        raise ValueError("Missing or out-of-order stage pass")
    if state["round"] != len(state["history"]):
        raise ValueError("Incomplete round history")


def gate(m):
    if "success" in m:
        return m["success"] >= 6 and m["score"] >= 66
    return pace.qualified(m, 0.6)


def recheck_failure(level, adaptive, practice_speed, trial):
    """Check the same controller at both grips and at previously learned speeds."""
    final = level == FIRST_SKILL - 1
    grips = [(0.95, "Low grip"), (1.05, "High grip")]

    def check(i, grip, label, score, error):
        name, speed = STAGES[i]
        reason = pace.failure(trial(i, grip)[0], error, score)
        if reason:
            return f"{label} · {name} {speed:.2f} m/s · {reason}"

    if practice_speed is None:
        for grip, label in grips:
            if level >= FIRST_SKILL:
                if not gate(trial(level, grip)[0]):
                    return label
                continue
            reason = check(
                level,
                grip,
                label,
                pace.PASS_SCORE if final else pace.GRIP_SCORE,
                0.3 if adaptive and 4 <= level <= PEAK_LEVEL else 0.6,
            )
            if reason:
                return reason
    if level >= FIRST_SKILL:
        return None
    for i in range(level):
        if practice_speed is not None and STAGES[i][1] >= practice_speed:
            continue
        required = pace.PASS_SCORE if final or i > PEAK_LEVEL else pace.RETENTION_SCORE
        error = 0.3 if final and adaptive and 4 <= i <= PEAK_LEVEL else 0.6
        reason = check(i, 1.0, "Recheck", required, error)
        if reason:
            return reason
        if final:
            for grip, label in grips:
                reason = check(i, grip, label, pace.PASS_SCORE, error)
                if reason:
                    return reason
    return None


def legacy_ok(m, stress, base, stress_base):
    return (
        passed(m, 2)
        and stress["upright"] == 8
        and stress["score"] >= stress_base["score"] - 9
        and min(np.subtract(m["scores"], base["scores"])) >= -9
    )


def advantages(rew, val, alive, gamma=0.98, lam=0.95):
    # Episodes terminate at a fall or at the drill horizon.
    gae = torch.zeros_like(val[0])
    out = torch.zeros_like(val)
    for i in reversed(range(len(rew))):
        nxt = val[i + 1] if i + 1 < len(rew) else 0
        gae = rew[i] - val[i] + gamma * alive[i + 1] * (nxt + lam * gae)
        out[i] = gae
    return out


def likelihood(action, mu):
    return -0.5 * ((action - mu) / SIGMA).square().sum(-1)


@torch.no_grad()
def examples(p, critic, episode, cmd, com=None):
    raw, o, g, mu, u, noise = episode
    pos, _, vel, _ = raw
    length, n = mu.shape[:2]
    alive = (pos[:, :, 0, 2] > 0.60).int().cumprod(0).bool()
    if not alive[0].all():
        raise RuntimeError("Invalid starting state")
    valid = alive[:-1].flatten()
    # Precompute once per speed instead of retargeting poses at each decision.
    ref_length = max(length, STEPS)
    speeds, index = np.unique(cmd[:, :, 1].max(0), return_inverse=True)
    ref = [
        tensor(x)[torch.tensor(index, device="cuda")]
        for x in retarget(speeds, ref_length)
    ]
    lane = torch.arange(n, device="cuda")[None, :]
    clock = torch.arange(length, device="cuda")[:, None]
    standing, rolling, flying = pace.start_counts(n)
    moving = (
        (lane >= standing)
        if com is not None
        else torch.zeros_like(lane, dtype=torch.bool)
    )
    # Moving starts align to a cyclic portion, never to the launch pose.
    reference_clock = torch.where(moving, 72 + clock % 56, clock)
    # Align the measured cycle to the athlete's legs, bounded to half a cycle.
    cand = (reference_clock[:, :, None] + torch.arange(-8, 9, device="cuda")).clamp(
        0, ref_length - 1
    )
    legs = [40, 43, 48, 51]
    target = ref[0][:, :, legs] - ref[0][:, :, 0:1]
    err = (
        target[lane[:, :, None], cand]
        - (pos[:-1, :, legs] - pos[:-1, :, 0:1])[:, :, None]
    )
    best = (
        err.square().sum((-1, -2))
        + 0.0007 * (cand - reference_clock[:, :, None]).square()
    ).argmin(2)
    phase = torch.where(
        reference_clock >= 45, reference_clock + best - 8, reference_clock
    ).clamp(0, ref_length - 1)
    idx = phase[:, :, None] + torch.tensor(OFFSETS, device="cuda")
    teacher = [x[lane[:, :, None], idx] for x in ref]
    teacher[0][..., :2] += (pos[:-1, :, 0, :2] - ref[0][lane, phase, 0, :2])[
        :, :, None, None, :
    ]

    def flat(x):
        return x.flatten(0, 1)[valid]

    obs, goal, old, act = [flat(x) for x in (o, g, mu, mu + noise)]
    zs = []
    r = [flat(x[:-1]) for x in raw]
    future = [flat(x) for x in teacher]
    for i in range(0, len(obs), 256):
        sl = slice(i, i + 256)
        zs.append(p.teacher(obs[sl], [x[sl] for x in r], [x[sl] for x in future])[1])
    label = torch.cat(zs)
    speed = tensor(cmd[:, :, 1])
    # A braking instruction has no matching sprint teacher. Learn it from reward.
    imitate = (speed > 3.05).float()
    pose = pos[1:, :, POSE] - pos[1:, :, 0:1]
    goal_pose = teacher[0][:, :, 0, POSE] - teacher[0][:, :, 0, 0:1]
    style = torch.exp(-15 * (pose - goal_pose).square().sum(-1).mean(-1))
    root = vel[1:, :, 0]
    desired = speed * ((clock - 9) / 47).clamp(0, 1)
    if com is not None:
        desired = torch.where(moving, speed, desired)
        capture = pace.pose_match(pos[1:], speed)
        style = torch.where(
            moving | (clock >= 40), 0.35 * style + 0.65 * capture, style
        )
    follow = torch.exp(-0.7 * (root[..., 0] - desired).square())
    lateral = torch.exp(-2 * (root[..., 1].square() + 0.25 * pos[1:, :, 0, 1].square()))
    # Foot and toe speeds near the ground are proxies for slip, not force sensors.
    low = pos[1:, :, FEET, 2] < tensor([0.075, 0.035, 0.075, 0.035])
    slip = (vel[1:, :, FEET, :2].norm(dim=-1) * low).sum(-1) / low.sum(-1).clamp_min(1)
    smooth = torch.diff(u, dim=0, prepend=u[:1]).square().mean(-1)
    effort = raw[3][1:, :, POSE].square().mean((-1, -2))
    reward = (
        0.30 * (style * imitate + follow * (1 - imitate))
        + 0.25 * follow
        + 0.15 * lateral
        + 0.10 * torch.exp(-slip)
        + 0.05 * torch.exp(-smooth)
        + 0.05 * torch.exp(-0.01 * effort)
        + 0.10
    )
    if com is not None:
        balance = pace.stability(pos[1:], vel[1:], raw[3][1:], torch.stack(com))
        reward = reward - 0.05 * lateral - 0.05 + 0.10 * balance
        # Use average velocity after acceleration. Instantaneous velocity
        # oscillates naturally with each plant. Penalize both over- and undershoot.
        settled = torch.where(lane >= standing + rolling, clock >= 14, clock >= 74)
        regulation = pace.regulation(pos, speed)
        reward = torch.where(
            settled, reward + 0.20 * regulation - 0.12 * follow - 0.08 * style, reward
        )
    reward = pace.completion_reward(reward, alive)
    value = critic(torch.cat([o, g], -1)).squeeze(-1)
    adv = flat(advantages(reward, value, alive))
    returns = adv + flat(value)
    adv = (adv - adv.mean()) / adv.std().clamp_min(1e-6)
    return (
        obs,
        goal,
        act,
        likelihood(act, old),
        adv,
        returns,
        label,
        flat(imitate),
    ), {
        "samples": len(obs),
        "reward": float(flat(reward).mean()),
        "return_per_runner": float(reward.sum() / n),
        "slip_proxy": float(flat(slip).mean()),
        "survived": int(alive[-1].sum()),
        **(
            {
                "training_seconds": length // HZ,
                "start_counts": [standing, rolling, flying],
                "standing": int(alive[-1, :standing].sum()),
                "rolling": int(alive[-1, standing : standing + rolling].sum()),
                "flying": int(alive[-1, standing + rolling :].sum()),
            }
            if com is not None
            else {}
        ),
    }


def loss(p, critic, data, anchor, memory_weight=8):
    obs, goal, act, old_logp, adv, returns, label, mask = data
    mu = p.predict(obs, goal)
    change = likelihood(act, mu) - old_logp
    ratio = change.clamp(-15, 15).exp()
    policy = -torch.minimum(ratio * adv, ratio.clamp(0.8, 1.2) * adv).mean()
    imitation = ((mu - label).square().mean(-1) * mask).mean()
    a, b, c = anchor
    memory = (p.predict(a, b) - c).square().mean()
    value = critic(torch.cat([obs, goal], -1)).squeeze(-1)
    value_loss = (value - returns).square().mean()
    return policy + 2 * imitation + memory_weight * memory + 0.5 * value_loss, (
        ratio - 1 - change
    ).mean().detach()


def improve(p, critic, opt, data, anchor, memory_weight=8):
    size = len(data[0])
    kls = []
    for _ in range(4):
        for idx in torch.randperm(size, device="cuda").split(256):
            prev = torch.randint(len(anchor[0]), (128,), device="cuda")
            obj, kl = loss(
                p,
                critic,
                [x[idx] for x in data],
                [x[prev] for x in anchor],
                memory_weight,
            )
            kls.append(float(kl))
            if kls[-1] > 0.08:
                return kls
            opt.zero_grad(set_to_none=True)
            obj.backward()
            for group in opt.param_groups:
                nn.utils.clip_grad_norm_(group["params"], 1, error_if_nonfinite=True)
            opt.step()
    return kls


def save(path, item):
    tmp = path.with_suffix(".tmp")
    torch.save(item, tmp)
    tmp.replace(path)


def view(folder, state):
    data = {
        **state,
        "roadmap": ROADMAP,
        "passScore": pace.PASS_SCORE if state["level"] < FIRST_SKILL else 66,
        "retentionScore": pace.RETENTION_SCORE
        if state["level"] < FIRST_SKILL - 1
        else pace.PASS_SCORE,
        "gripScore": pace.GRIP_SCORE
        if state["level"] < FIRST_SKILL - 1
        else pace.PASS_SCORE,
        "errorLimit": 0.3 if state.get("pace") and state["level"] >= 4 else 0.6,
        "nextDuration": seconds(state.get("durationIndex", 0))
        if state.get("pace")
        else None,
        "forecast": forecast(state),
        "updated": datetime.datetime.now().strftime("%H:%M:%S"),
        "live": state["status"] in ("Training", "Checking"),
    }
    template = (ROOT / "sprint_view.html").read_text()
    put(
        folder / "progress.html",
        template.replace("=DATA,", "=" + json.dumps(data, allow_nan=False) + ","),
    )
    put(
        folder / "progress.json",
        {
            k: v
            for k, v in data.items()
            if k
            not in ("before", "after", "latestFrames", "trainingClip", "enduranceClip")
        },
    )


def test_stage(p, b, graph, level, grip=1.0):
    cmd, force = drills(level, b.n)
    raw = rollout(p, b, graph, cmd, force, grip)[0]
    frames = raw[0][:, -1, BONES][:, :, [0, 2]].cpu().numpy()
    return progress(raw, cmd), np.round(frames.astype(float), 4).tolist()


def training_clip(pos, lanes=None):
    """Record fixed standing and flying lanes at target speed, before the update."""
    if lanes is None:
        lanes = [0, pos.shape[1] - pace.start_counts(pos.shape[1])[2]]
    x = pos[:, lanes][:, :, BONES][:, :, :, [0, 2]].cpu().numpy()
    falls = []
    for lane in range(2):
        low = np.flatnonzero(x[:, lane, 0, 1] <= 0.60)
        falls.append(int(low[0]) if len(low) else None)
    return {"tracks": np.round(x.transpose(1, 0, 2, 3), 4).tolist(), "falls": falls}


def endurance_commands(level, speed, n):
    if speed != STAGES[level][1]:
        return pace.commands(speed, n, seconds=10)
    # Preserve braking, restart and impulse timing. Hold the last command
    # for the second half without applying a second shove.
    cmd, force = drills(level, n)
    return np.concatenate([cmd, np.repeat(cmd[-1:], STEPS, axis=0)]), np.concatenate(
        [force, np.zeros_like(force)]
    )


def endurance_result(raw, cmd, speed):
    if len(cmd) != 10 * HZ or raw[0].shape[:2] != (10 * HZ + 1, 8):
        raise ValueError("Endurance requires 8 complete ten-second trials")
    result = progress(raw, cmd)
    pos = raw[0][:, :, 0, 2].cpu().numpy()
    falls = []
    for heights in pos.T:
        low = np.flatnonzero(heights <= 0.60)
        falls.append(int(low[0]) if len(low) else None)
    return {
        "speed": speed,
        "up": result["up"],
        "score": result["score"],
        "error": max(result["errors"]),
        "drift": max(result["drift"]),
        "falls": falls,
        "required": True,
        "passed": result["up"] == 8,
    }


def endurance_failure(e):
    if e["up"] == 8 and e["passed"]:
        return None
    when = min((f for f in e["falls"] if f is not None), default=None)
    detail = f" · first fall at {when / HZ:.2f} s" if when is not None else ""
    return f"10 s endurance · {e['up']}/8 upright{detail}"


def enable_endurance(state):
    """Reopen the first active practice win missing a clean endurance run once."""
    if "enduranceFrom" in state:
        return False
    state["enduranceFrom"] = state["round"] + 1
    a = state.get("pace")
    if not a:
        return False
    for i, win in enumerate(a["wins"]):
        row = state["history"][win["round"] - 1]
        if row.get("endurance", {}).get("up") == 8:
            continue
        state["reopened"] = [w["round"] for w in a["wins"][i:]]
        a["wins"] = a["wins"][:i]
        a.update(
            speed=win["speed"],
            passed=a["wins"][-1]["speed"] if i else None,
            start=state["round"],
            stall=[0, 0],
            trials=[0, 0],
            resets=[0, 0],
        )
        return True
    return False


def endurance_clip(pos, result):
    # Pair the earliest fall with the longest survivor. Ties show lanes 1 and 8.
    order = sorted(
        range(8),
        key=lambda j: result["falls"][j] if result["falls"][j] is not None else 301,
    )
    lanes = [order[0], order[-1]]
    return {
        **training_clip(pos, lanes),
        "lanes": [i + 1 for i in lanes],
        "up": result["up"],
    }


def record_attempt(
    folder, state, rnd, metrics, frames, training=None, endurance_video=None
):
    """Record before any rollback, including unsuccessful candidates."""
    archive = folder / "attempts"
    archive.mkdir(exist_ok=True)
    clip = {k: state[k] for k in ("level", "name", "top", "before")}
    if "pace" in state:
        clip["practiceSpeed"] = state["pace"]["speed"]
    state.pop("trainingClip", None)
    state.pop("enduranceClip", None)
    if endurance_video is not None:
        state["enduranceClip"] = clip["enduranceClip"] = endurance_video
    if training is not None:
        state["trainingClip"] = clip["trainingClip"] = training
    put(archive / f"{rnd}.json", dict(**clip, after=frames, frameRound=rnd))
    state.update(round=rnd, latest=metrics, latestFrames=frames)


def main(args):
    from drills import command
    from warp_bank import WarpBank

    lock = (RUNS / ".worker").open("a")
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    folder = RUNS / args.run
    folder.mkdir(exist_ok=args.resume)
    stop = folder / "STOP"
    stop.unlink(missing_ok=True)
    signal.signal(signal.SIGTERM, lambda *_: stop.touch())
    torch.manual_seed(495)
    torch.set_float32_matmul_precision("high")
    print("Loading Gen 4 and checking simulator", flush=True)
    with torch.no_grad():
        p, parent_round = load(PARENT)
    if parent_round != 7:
        raise ValueError("Unexpected Gen 4 checkpoint")
    p.net.requires_grad_(False)
    original = copy.deepcopy(p.adapter.state_dict())
    train = WarpBank(N)
    test = Bank(8)
    set_grip(test.m)
    test.reset()
    graph = Graph(p, train)
    check_graph = Graph(p, test)
    original_graph = check_graph
    critic = nn.Sequential(nn.Linear(796, 192), nn.SiLU(), nn.Linear(192, 1)).cuda()
    opt = torch.optim.AdamW(
        [
            {"params": p.adapter.parameters(), "lr": 1.5e-5},
            {"params": critic.parameters(), "lr": 8e-4},
        ],
        fused=True,
    )
    base = evaluate(p, test, lambda: None)[0]
    stress_base = evaluate(p, test, lambda: None, True)[0]
    if not legacy_ok(base, stress_base, base, stress_base):
        raise RuntimeError("Parent failed validation")

    # Keep a frozen Gen 4 replay for the hold, jog, turn and shove objectives.
    def gen4_memory(scenario, steps):
        commands, forces = map(np.stack, zip(*(scenario(i) for i in range(steps))))
        return rollout(p, test, check_graph, commands, forces, 1.0)[1:4]

    episode = gen4_memory(command(8, 0, 2, True), 106)
    with torch.no_grad():
        torch.testing.assert_close(
            torch.stack([p.predict(o, g) for o, g in zip(*episode[:2])]),
            episode[2],
            atol=1e-5,
            rtol=1e-5,
        )
    # Include other turns and pushes, separate from the fixed stress evaluation.
    extra = gen4_memory(command(8, 1495, 3), 138)
    anchor = tuple(torch.cat([x, y]).flatten(0, 1) for x, y in zip(episode, extra))
    del episode, extra
    config = {
        "prior": SHA,
        "stages": STAGES,
        "grip": CLEAT.tolist(),
        "n": N,
        "version": 3,
    }
    state = {
        "round": 0,
        "level": 0,
        "samples": 0,
        "status": "Checking",
        "message": "Validating Gen 4 on turf",
        "bestRound": 0,
        "stale": 0,
        "base": base,
        "stress_base": stress_base,
        "history": [],
        "cleats": CLEAT.tolist(),
    }

    skill = None
    skills = {}
    branches = {}
    warm = None

    def pack():
        return {
            "weights": p.adapter.state_dict(),
            **({"slow": p.slow.state_dict()} if hasattr(p, "slow") else {}),
            "skills": skills,
            "mode": "fast",
            "round": state["round"],
            "prior": SHA,
            "critic": critic.state_dict(),
            "optimizer": opt.state_dict(),
        }

    def restore(ck):
        skills.clear()
        skills.update(ck.get("skills", {}))
        p.adapter.load_state_dict(ck["weights"])
        if "slow" in ck and hasattr(p, "slow"):
            p.slow.load_state_dict(ck["slow"])
        critic.load_state_dict(ck["critic"])
        opt.load_state_dict(ck["optimizer"])

    def restore_best():
        best = torch.load(folder / "best.pt", map_location="cpu", weights_only=True)
        if best["round"] != state["bestRound"]:
            raise RuntimeError("Retained weights do not match the saved round")
        restore(best)

    def review():
        action = review_block(state, args.rounds_per_stage)
        if action in ("refocus", "pause"):
            restore_best()
            opt.param_groups[0]["lr"] = max(1e-6, opt.param_groups[0]["lr"] * 0.75)
            state["stale"] = 0
        if action:
            print("Stage review", state["reviews"][-1], flush=True)
        return action

    def snapshot():
        save(
            folder / "resume.pt",
            dict(
                **pack(),
                state=state,
                rng=torch.cuda.get_rng_state(),
                config=config,
                branches=branches,
                warm=None if warm is None else torch.from_numpy(warm),
            ),
        )

    def trial(level, grip=1.0, before=False):
        if level < FIRST_SKILL:
            return test_stage(
                p, test, original_graph if before else check_graph, level, grip
            )
        weights = skills[skill.name]
        metrics, poses, _ = skill.run(
            torch.zeros_like(weights) if before else weights, grip
        )
        return metrics, np.round(poses[:, BONES][:, :, [0, 2]], 4).tolist()

    def timing_trial(speed, grip=1.0, baseline=False):
        cmd, force = pace.commands(speed, test.n)
        if speed == STAGES[state["level"]][1]:
            cmd, force = drills(state["level"], test.n)
        trace = pace.Measurements()
        raw = rollout(
            p,
            test,
            original_graph if baseline else check_graph,
            cmd,
            force,
            grip,
            trace=trace,
        )[0]
        frames = raw[0][:, -1, BONES][:, :, [0, 2]].cpu().numpy()
        m = progress(raw, cmd)
        m.update(pace.diagnostics(raw, cmd, trace.data))
        return m, np.round(frames.astype(float), 4).tolist()

    def retain_specialists(metrics, round_no):
        leaders = state["pace"]["leaders"]
        for role, ranked in pace.specialist_ranks(metrics).items():
            if role in leaders and leaders[role]["rank"] >= ranked:
                continue
            name = f"pace-{state['level']}-{state['pace']['speed']:.2f}-{role}.pt"
            # Only write the authoritative round number of the weights.
            save(folder / name, {**pack(), "round": round_no})
            leaders[role] = {
                "rank": ranked,
                "round": round_no,
                "file": name,
                "error": max(metrics["errors"]),
                "drift": max(metrics["drift"]),
                "up": metrics["up"],
                "score": metrics["score"],
            }

    def endurance(speed):
        cmd, forces = endurance_commands(state["level"], speed, test.n)
        raw = rollout(p, test, check_graph, cmd, forces, 1.0)[0]
        result = endurance_result(raw, cmd, speed)
        return result, endurance_clip(raw[0], result)

    def prepare_pace():
        nonlocal warm
        a = state["pace"]
        # Restore the winning candidate before generating any starting positions.
        restore_best()
        speed = a["speed"]
        cmd, force = pace.commands(speed, test.n)
        start = pace.rolling_speed(speed)
        cmd[:, :, 1] = start
        pool = []
        rollout(p, test, check_graph, cmd, force, 1.0, states_out=pool)
        pool = np.asarray(pool)
        good = (
            (pool[:, :, 2] > 0.76)
            & (np.abs(pool[:, :, 60]) < 0.85)
            & (np.abs(pool[:, :, 59] - start) < 1.1)
        )
        rolling = pool[good]
        if len(rolling) < 4:
            raise RuntimeError("No stable rolling starts")
        count = min(256, len(rolling))
        rolling = rolling[np.linspace(0, len(rolling) - 1, count).astype(int)]
        initial = rolling[np.arange(N) % count].copy()
        initial[:, :2] = 0
        # Build the flying states in the training simulator, with real
        # acceleration and a continuous stride. Never inject pelvis speed.
        launch = (
            speed
            if state["level"] < 4
            else a["passed"] or min(speed, STAGES[state["level"] - 1][1])
        )
        for target in (launch, (launch + start) / 2, start):
            ramp, forces = pace.commands(target, N)
            ramp[:, :, 1] = start + np.minimum(1, np.arange(len(ramp)) / 59)[
                :, None
            ] * (target - start)
            states = []
            rollout(
                p, train, graph, ramp, forces, 1.0, moving=initial, states_out=states
            )
            flying = pace.flying_pool(torch.stack(states).cpu().numpy(), target, count)
            if flying is not None:
                break
        if flying is None:
            raise RuntimeError("Unable to generate stable moving states")
        warm = np.stack([rolling, flying])
        a["launch"] = float(target)
        a["poolVersion"] = 2
        a["leaders"] = {}
        state["best"], state["after"] = timing_trial(speed)
        retain_specialists(state["best"], state["bestRound"])
        saved = copy.deepcopy(p.adapter.state_dict())
        p.adapter.load_state_dict(original)
        state["baseline"], state["before"] = timing_trial(speed, baseline=True)
        p.adapter.load_state_dict(saved)
        state["practiceSpeed"] = speed
        state["stale"] = 0
        branches.clear()
        state.pop("latest", None)
        state.pop("latestFrames", None)
        state.pop("trainingClip", None)
        state.pop("enduranceClip", None)
        print(
            "Practice",
            speed,
            "toward",
            a["goal"],
            "from",
            state["bestRound"],
            "warm poses",
            count,
            flush=True,
        )

    def stage_start(level):
        nonlocal skill, warm
        warm = None
        branches.clear()
        state.pop("practiceSpeed", None)
        state.pop("pace", None)
        if level >= FIRST_SKILL:
            if skill is not None:
                skill.close()
            from football import Skill, parent_skill

            skill = Skill(p, level)
            skills[skill.name] = parent_skill(skill.name, skills)
            baseline, before = trial(level, before=True)
        else:
            prev = copy.deepcopy(p.adapter.state_dict())
            p.adapter.load_state_dict(original)
            baseline, before = trial(level, before=True)
            p.adapter.load_state_dict(prev)
        m, after = trial(level)
        state.pop("latest", None)
        state.pop("latestFrames", None)
        state.pop("trainingClip", None)
        state.pop("enduranceClip", None)
        state.update(
            level=level,
            name=STAGES[level][0],
            top=STAGES[level][1],
            baseline=baseline,
            before=before,
            after=after,
            best=m,
            bestRound=state["round"],
            stale=0,
        )
        save(folder / "best.pt", pack())
        if state.get("adaptive") and (
            4 <= level <= PEAK_LEVEL or ("retestFrom" in state and level < 4)
        ):
            state["pace"] = pace.practice(
                STAGES[level][1], STAGES[max(0, level - 1)][1], state["round"]
            )
            # If the inherited controller is already ready for the full stage,
            # test that goal directly instead of starting a slower build-up.
            if level < 4 or (
                pace.qualified(m) and recheck_failure(level, True, None, trial) is None
            ):
                state["pace"]["speed"] = STAGES[level][1]
            prepare_pace()
        review()
        view(folder, state)

    def enable_retest(controller):
        nonlocal graph, check_graph, original_graph
        # Both heads must survive restarts. The original slow head was frozen
        # through 3.5 m/s, so that stage otherwise has no learning signal.
        p.slow = copy.deepcopy(p.adapter).eval()
        p.slow.load_state_dict(controller["slow"])
        opt.add_param_group({"params": p.slow.parameters(), "lr": 5e-6})
        original_graph = check_graph
        graph = Graph(p, train)
        check_graph = Graph(p, test)

    if args.restart_tests_from:
        source = torch.load(
            RUNS / args.restart_tests_from / "resume.pt",
            map_location="cpu",
            weights_only=True,
        )
        if source["prior"] != SHA or source["mode"] != "fast" or "slow" not in source:
            raise ValueError("Expected an adaptive running model")
        p.adapter.load_state_dict(source["weights"])
        enable_retest(source)
        critic.load_state_dict(source["critic"])
        state.update(
            adaptive=True,
            retestFrom=source["round"],
            runID=folder.name + "-" + str(time.time_ns()),
            forkRound=0,
            alphaRound=source["round"],
        )
        save(folder / "initial.pt", pack())
        stage_start(0)
        snapshot()
    elif args.resume:
        ck = torch.load(folder / "resume.pt", map_location="cpu", weights_only=True)
        if not compatible(ck["config"], config, ck["state"]["level"]):
            raise ValueError("Different training configuration")
        state = ck["state"]
        branches.update(ck.get("branches", {}))
        if ck.get("warm") is not None:
            warm = ck["warm"].numpy()
        verify_progress(state)
        old_complete = state.get("graduated", False)
        if old_complete:
            if ck["config"] == config:
                raise ValueError("All generations passed")
            state.pop("graduated")
        if "retestFrom" in state:
            enable_retest(ck)
        restore(ck)
        torch.cuda.set_rng_state(ck["rng"])
        if args.alpha or (state.get("adaptive") and "retestFrom" not in state):
            alpha = torch.load(
                folder / "stage-3.pt", map_location="cpu", weights_only=True
            )
            p.slow = copy.deepcopy(p.adapter).requires_grad_(False).eval()
            p.slow.load_state_dict(ck.get("slow", alpha["weights"]))
            # The original graphs are needed for an honest Gen 4 baseline.
            original_graph = check_graph
            graph = Graph(p, train)
            check_graph = Graph(p, test)
            if "slow" not in ck:
                branches.clear()
                state["slowFrom"] = alpha["round"]
        if state["level"] >= FIRST_SKILL:
            from football import Skill

            skill = Skill(p, state["level"])
        if args.alpha:
            if state.get("adaptive") or state["level"] != 4:
                raise ValueError("Expected the original 6 m/s plateau")
            winner = torch.load(
                folder / "stage-3.pt", map_location="cpu", weights_only=True
            )
            if winner["round"] != next(
                h["round"]
                for h in state["history"]
                if h["level"] == 3 and h["advanced"]
            ):
                raise ValueError("Missing alpha pass")
            restore(winner)
            total = sum(h["level"] == 4 for h in state["history"])
            state.update(
                adaptive=True,
                alphaRound=winner["round"],
                forkRound=state["round"],
                bestRound=winner["round"],
                pace=pace.practice(6.0, 5.0, state["round"]),
                block={
                    "level": 4,
                    "start": total,
                    "number": state["block"]["number"] + 1,
                    "focused": False,
                },
            )
            save(folder / "best.pt", winner)
            prepare_pace()
            review()
            snapshot()
        elif old_complete:
            stage_start(state["level"] + 1)
        else:
            if state["best"]["score"] == 0 and "seconds_up" not in state["best"]:
                # Measure the inherited champion before comparing partial attempts.
                restore_best()
                state["best"], state["after"] = trial(state["level"])
                restore(ck)
                # Old zero-score ties never measured survival. Count missed
                # improvements from this baseline, keeping all block rounds.
                state["stale"] = 0
            review()
    else:
        stage_start(0)
        snapshot()
    # Upgrade old adaptive checkpoints exactly once without losing the
    # retained controller, round history, previous passes or review budget.
    current = state.get("pace")
    if current and current.get("poolVersion") != 2:
        pace.step_speed(current, state["round"], False)
        prepare_pace()
        snapshot()
    if enable_endurance(state):
        print(
            "Rechecking endurance at",
            current["speed"],
            "from",
            state["bestRound"],
            flush=True,
        )
        prepare_pace()
        snapshot()
    if args.check:
        cmd, force = drills(0, N, np.random.default_rng(11))
        data, stats = examples(
            p, critic, rollout(p, train, graph, cmd, force, 1.0, True), cmd
        )
        obj, kl = loss(p, critic, [x[:512] for x in data], anchor)
        assert torch.isfinite(obj) and abs(float(kl)) < 0.005
        grads = torch.autograd.grad(
            obj, tuple(p.adapter.parameters()) + tuple(critic.parameters())
        )
        assert all(torch.isfinite(g).all() for g in grads)
        ck = torch.load(folder / "resume.pt", map_location="cpu", weights_only=True)
        restore(ck)
        assert ck["config"] == config
        state.update(
            status="Preflight", message="Simulation and checkpoint checks complete"
        )
        view(folder, state)
        print("PREFLIGHT OK", stats, state["best"], flush=True)
        return

    start = time.monotonic()
    state.update(
        status="Training",
        message=f"Collecting experience in {skill.arena.n if skill else N} simulated worlds",
    )
    view(folder, state)
    print(
        "TRAINING STARTED",
        folder,
        "after round",
        state["round"],
        state["block"],
        flush=True,
    )
    # Check the retained weights on resume and each new target. A successful
    # evaluation gets a replay and a history row, but no optimizer updates.
    precheck_due = True
    plateau = False
    try:
        session_start = state["round"]
        while args.rounds is None or state["round"] - session_start < args.rounds:
            if stop.exists() or (
                args.minutes is not None
                and time.monotonic() - start >= args.minutes * 60
            ):
                break
            t = time.monotonic()
            level = state["level"]
            rnd = state["round"] + 1
            rng = np.random.default_rng(495 + rnd)
            a = state.get("pace")
            if a and state["practiceSpeed"] != a["speed"]:
                prepare_pace()
                precheck_due = True
            best = state["best"]
            focus = state["block"]["focused"]
            training = endurance_video = None
            if "retestFrom" in state:
                p.slow.requires_grad_(level < 2)
                opt.param_groups[2]["lr"] = 5e-6 if level < 2 else 0.0
            precheck = precheck_due and skill is None
            precheck_due = False
            if precheck:
                previous = copy.deepcopy(pack()) if not a else None
                restore_best()
                grip = 1.0
                stats = {
                    "precheckFrom": state["bestRound"],
                    "samples": 0,
                    "reward": None,
                    "survived": None,
                }
                if a:
                    stats["practice"] = a["speed"]
                kl = [0.0]
            elif a:
                branch = sum(a["trials"]) % 2
                if branch in branches and a["stall"][branch] < 4:
                    restore(branches[branch])
                else:
                    if a["stall"][branch] >= 4:
                        pace.rollback_due(a, branch, False)
                    restore_best()
                lr = pace.schedule(a, branch)
                opt.param_groups[0]["lr"] = lr
                index = state.get("durationIndex", 0)
                cmd, force = pace.commands(a["speed"], N, rng, seconds=seconds(index))
                state["durationIndex"] = index + 1
                moving = pace.moving_starts(warm, cmd, rng)
                grip = float(rng.uniform(0.95, 1.05))
                com = []
                episode = rollout(p, train, graph, cmd, force, grip, True, moving, com)
                training = training_clip(episode[0][0])
                data, stats = examples(p, critic, episode, cmd, com)
                del episode
                kl = improve(
                    p, critic, opt, data, anchor, memory_weight=(4.0, 2.0)[branch]
                )
                del data
                stats.update(candidate="AB"[branch], lr=lr, practice=a["speed"])
                a["trials"][branch] += 1
            elif skill is None:
                cmd, force = drills(level, N, rng, best["hard"], focus)
                bridge_speeds(cmd, level, best["up"], rng)
                grip = float(rng.uniform(0.95, 1.05))
                episode = rollout(p, train, graph, cmd, force, grip, True)
                data, stats = examples(p, critic, episode, cmd)
                del episode
                kl = improve(p, critic, opt, data, anchor)
                del data
            else:
                grip = float(rng.uniform(0.95, 1.05))
                stats = skill.update(skills[skill.name], rnd, grip, focus)
                kl = [0.0]
            m, frames = timing_trial(a["speed"]) if a else trial(level)
            keep = advance = practice_pass = False
            stress_score = None
            better = pace.quality(m) > pace.quality(best) if a else rank(m) > rank(best)
            if skill is None:
                reason = pace.failure(m, 0.3 if a and level >= 4 else 0.6)
                eligible = reason is None
                if reason:
                    stats["blocked"] = "Standing test · " + reason
            else:
                eligible = gate(m)
            specialist = a and any(
                rank > a["leaders"][role]["rank"]
                for role, rank in pace.specialist_ranks(m).items()
            )
            safe = False
            if better or eligible or specialist:
                # Post-Gen 5 corrections are per-drill. They never update the base
                # or previously accepted controllers, so earlier tasks stay fixed.
                safe = True
                if skill is None:
                    legacy = evaluate(p, test, lambda: None)[0]
                    stress = evaluate(p, test, lambda: None, True)[0]
                    stress_score = stress["score"]
                    safe = legacy_ok(legacy, stress, base, stress_base)
                if eligible and not safe:
                    stats["blocked"] = "Gen 4 retention"
                keep = safe and better
                if safe and eligible:
                    intermediate = bool(a and a["speed"] < a["goal"])
                    failure = None
                    if skill is None:
                        result, endurance_video = endurance(
                            a["speed"] if a else state["top"]
                        )
                        result["round"] = state["bestRound"] if precheck else rnd
                        result["precheck"] = precheck
                        state["endurance"] = result
                        stats["endurance"] = result
                        failure = endurance_failure(result)
                    if not failure:
                        failure = recheck_failure(
                            level,
                            state.get("adaptive"),
                            a["speed"] if intermediate else None,
                            trial,
                        )
                    if failure:
                        stats["blocked"] = failure
                    else:
                        practice_pass = intermediate
                        advance = not intermediate
                        keep = True
            if precheck and not (advance or practice_pass):
                if previous is not None:
                    restore(previous)
                state["lastPrecheck"] = {
                    "level": level,
                    "round": state["round"],
                    "source": stats["precheckFrom"],
                    "speed": stats.get("practice", state["top"]),
                    "blocked": stats["blocked"],
                }
                print("Saved model check", state["lastPrecheck"], flush=True)
                view(folder, state)
                continue
            if (
                (advance or practice_pass)
                and skill is None
                and stats.get("endurance", {}).get("up") != 8
            ):
                raise RuntimeError("Missing clean endurance test")
            record_attempt(folder, state, rnd, m, frames, training, endurance_video)
            if specialist and safe:
                retain_specialists(m, rnd)
            state["samples"] += stats["samples"]
            if keep:
                state.update(best=m, bestRound=rnd, after=frames, stale=0)
                save(folder / "best.pt", pack())
            else:
                state["stale"] += 1
                if not a and state["stale"] % 6 == 0:
                    lr = opt.param_groups[0]["lr"]
                    restore_best()
                    opt.param_groups[0]["lr"] = max(1e-6, lr * 0.8)
            if a:
                if not precheck:
                    if pace.rollback_due(a, branch, keep):
                        branches.pop(branch, None)
                        stats["rollbackTo"] = state["bestRound"]
                    else:
                        branches[branch] = copy.deepcopy(pack())
                stats.update(
                    quality=pace.quality(m),
                    pose_match=m["pose_match"],
                    practice_pass=practice_pass,
                )
                if practice_pass:
                    save(folder / f"pace-{level}-{a['speed']:.2f}.pt", pack())
            row = dict(
                round=rnd,
                replay=True,
                level=level,
                block=state["block"]["number"],
                block_round=state["block"]["used"] + 1,
                stress=stress_score,
                max_error=max(m["errors"]) if "errors" in m else None,
                peak_speed=m.get("peak_speed"),
                seconds_up=m.get("seconds_up"),
                success=m.get("success"),
                reference_match=m.get("pose_match") if skill else None,
                grip=grip,
                score=m["score"],
                up=m["up"],
                retained=keep,
                saved_score=state["best"]["score"],
                saved_round=state["bestRound"],
                advanced=advance,
                updates=0 if precheck else len(kl) - int(kl[-1] > 0.08),
                kl=kl[-1],
                seconds=time.monotonic() - t,
                **stats,
            )
            state["history"].append(row)
            print(json.dumps(row, allow_nan=False), flush=True)
            state["message"] = (
                f"Round {rnd} · {stats['samples']:,} samples · {row['seconds']:.1f} s · "
                + ("retained" if keep else "previous best kept")
            )
            if precheck:
                state["message"] = (
                    f"R{rnd} · Saved R{stats['precheckFrom']} passed {STAGES[level][0]} at {stats.get('practice', state['top']):.2f} m/s without training"
                )
            elif a:
                state["message"] += (
                    f" · {a['speed']:.2f} m/s practice · {stats.get('blocked', 'Pace passed' if practice_pass else 'Candidate ' + stats['candidate'])}"
                )
            if advance:
                state["block"]["total"] += 1
                state["block"]["used"] += 1
                save(folder / f"stage-{level}.pt", pack())
                view(folder, state)
                frozen = (
                    (folder / "progress.html")
                    .read_text()
                    .replace('"live": true', '"live": false')
                )
                put(folder / f"stage-{level}.html", frozen)
                if level + 1 == len(STAGES) or PLAN[level + 1][0] != PLAN[level][0]:
                    save(folder / f"gen-{PLAN[level][0]}.pt", pack())
                    print(
                        "Generation passed", PLAN[level][0], "at round", rnd, flush=True
                    )
                if level + 1 == len(STAGES):
                    state["graduated"] = True
                else:
                    stage_start(level + 1)
                    precheck_due = True
                verify_progress(state)
            else:
                if a and pace.step_speed(a, rnd, practice_pass):
                    state["message"] += f" · Next practice {a['speed']:.2f} m/s"
                plateau = review() == "pause"
                if plateau and a:
                    branches.clear()
            snapshot()
            view(folder, state)
            if state.get("graduated") or plateau:
                break
        state.update(
            status="Complete" if state.get("graduated") else "Paused",
            message="All generation checks passed"
            if state.get("graduated")
            else "Focused block plateaued. Best checkpoint restored."
            if plateau
            else "Stopped at a checkpoint. Resume to continue.",
        )
    except BaseException as exc:
        state.update(
            status="Interrupted", message="Check the worker log. " + type(exc).__name__
        )
        raise
    finally:
        if skill is not None:
            skill.close()
        test.close()
        view(folder, state)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--run", required=True)
    ap.add_argument("--minutes", type=int, help="Optional session time limit")
    ap.add_argument("--rounds", type=int, help="Optional session round limit")
    ap.add_argument("--rounds-per-stage", type=int, default=100)
    ap.add_argument("--resume", action="store_true")
    ap.add_argument(
        "--restart-tests-from",
        help="Start fresh with both policy heads from another run",
    )
    ap.add_argument(
        "--alpha",
        action="store_true",
        help="Initialize a copied run from its last passed 5 m/s controller",
    )
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    if (
        not args.run.startswith("gen5-")
        or Path(args.run).name != args.run
        or (RUNS / args.run).is_symlink()
        or (args.minutes is not None and not 0 < args.minutes <= 720)
        or (args.rounds is not None and not 0 < args.rounds <= 10000)
        or not 0 < args.rounds_per_stage <= 10000
        or (
            args.restart_tests_from
            and (
                args.resume
                or args.alpha
                or args.check
                or not args.restart_tests_from.startswith("gen5-")
                or Path(args.restart_tests_from).name != args.restart_tests_from
            )
        )
        or (args.resume and args.check)
        or (args.alpha and (not args.resume or args.run == "gen5-01"))
    ):
        ap.error("Expected a Gen 5 folder and a bounded budget")
    RUNS.mkdir(exist_ok=True)
    main(args)
