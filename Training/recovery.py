"""Gen 5.6. Track one animation and learn a contact-only physical response."""

import argparse, fcntl, json, signal, time, math
from pathlib import Path
import numpy as np
import torch
from torch import nn
from scipy.spatial.transform import Rotation
from athlete import Bank, BONES, tensor, observe
from stick import RUN as PARENT, Driver, load_runner
from turf import set_grip
from run import put
from contact_stages import STAGES, earlier, read, folder

ROOT = Path(__file__).resolve().parent
RUN = ROOT / "runs/gen5-6"
HZ = 30
STEPS = 300
LOOK = [1, 2, 5, 7, 12, 18, 25]
SPEED = 5.0
STD = 0.18


def sprint_cues(pos, q):
    """Project only hip/knee and arm swing directions from Drill 01 onto SOMA.
    Match stride by leg configuration. Keep limb lengths and existing ground path.
    """
    path = ROOT.parent / "AnimationLibrary/tracks/01.js"
    clip = json.loads(
        path.read_text().removeprefix("window.accept(").removesuffix(");\n")
    )
    keys = clip["bones"]
    ref = np.array(clip["actors"][0]["xyz"], float)[36:]

    def angle(x, i, j):
        d = x[:, j] - x[:, i]
        return np.arctan2(d[:, 0], -d[:, 2])

    def wrap(v):
        return np.arctan2(np.sin(v), np.cos(v))

    pairs = []
    for side, s, l in [("A", 22, 39), ("B", 32, 47)]:
        for a, b, i, j, end in [
            ("Thigh", "Shin", l, l + 1, l + 5),
            ("Shin", "Shoe", l + 1, l + 4, l + 5),
            ("Bicep", "Fore", s, s + 1, s + 4),
            ("Fore", "Hand", s + 1, s + 4, s + 4),
        ]:
            pairs.append(
                (i, j, end, angle(ref, keys.index(a + side), keys.index(b + side)))
            )
    diffs = np.stack([wrap(angle(pos, i, j)[:, None] - a) for i, j, end, a in pairs])
    match = (
        (np.minimum(diffs**2, 1.0) * np.array([3, 2, 0.25, 0.25] * 2)[:, None, None])
        .sum(0)
        .argmin(1)
    )
    fade = np.clip((np.arange(len(pos)) - 25) / 45, 0, 1)
    for i, j, end, angles in pairs:
        delta = wrap(angle(pos, i, j) - angles[match])
        offset = (
            np.convolve(np.clip(delta, -0.5, 0.5), [0.2, 0.6, 0.2], "same")
            * fade
            * (0.08 if i >= 39 else 0.16)
        )
        rot = Rotation.from_euler("y", offset[:, None])
        for k in range(i, end + 1):
            pos[:, k] = pos[:, i] + rot.apply(pos[:, k] - pos[:, i])
            q[:, k] = (rot * Rotation.from_quat(q[:, k])).as_quat()
    return pos, q


@torch.no_grad()
def build_reference(net, params):
    # Capture a clean physical sprint once. Playback never writes body poses.
    b = Bank(1)
    set_grip(b.m)
    b.reset()
    driver = Driver(tensor([params]))
    command = tensor([[0.0, SPEED]])
    try:
        frames = []
        for _ in range(STEPS + max(LOOK) + 1):
            raw = tuple(map(tensor, b.raw()))
            frames.append(raw)
            o, g = observe(raw, driver.step(command, raw[2][:, 0]))
            b.step(net.decode(o, net.predict(o, g) + driver.motor).cpu().numpy())
        p, q, v, w = [torch.cat(z).cpu().numpy() for z in zip(*frames)]
        print("Clean source", p[:, 0, 2].min(), p[-1, 0])
        if p[:, 0, 2].min() <= 0.6:
            raise ValueError("Source fell")
        p0, q0 = p.copy(), q.copy()
        p, q = sprint_cues(p, q)
        v += np.gradient(p - p0, 1 / HZ, axis=0)

        def rotation_rate(q):
            r = Rotation.from_quat(q.reshape(-1, 4))
            return (r[53:] * r[:-53].inv()).as_rotvec().reshape(-1, 53, 3) * HZ

        w[:-1] += rotation_rate(q) - rotation_rate(q0)
        return p, q, v, w
    finally:
        b.close()


def protocol(n=8, seed=None, level=1.0):
    if seed is None:
        start = np.array([120, 120, 91, 116, 140, 162, 186, 213])
        force = np.array([0, -225, -180, 180, 275, -275, -370, 370])
        width = np.array([3, 4, 3, 3, 4, 4, 4, 4])
    else:
        rng = np.random.default_rng(seed)
        start = rng.integers(84, 220, n)
        width = rng.integers(2, 6, n)
        force = rng.uniform(90, level * 400, n) * rng.choice([-1, 1], n)
        force[::12] = 0.0
    ticks = np.arange(STEPS)[:, None]
    return ((ticks >= start) & (ticks < start + width)) * force, start, width, force


SITES = {
    10: "Chest",
    20: "Right shoulder",
    30: "Left shoulder",
    1: "Hips",
    40: "Right thigh",
    48: "Left thigh",
    41: "Right shin",
    49: "Left shin",
}


def contact_plan(stage, n=8, seed=None, level=1.0):
    schedule, start, width, force = protocol(n, seed, level)
    if stage == "5-6":
        return schedule, start, width, force
    low = stage == "5-8"
    if seed is None:
        angles = np.array([0, 0, 180, 45, 135, -45, -135, 90])
        force = np.array([0, 220, 240, 260, 280, 280, 320, 300])
        bodies = np.full(8, 10)
        if low:
            bodies = np.array([10, 20, 30, 1, 40, 48, 41, 49])
            angles = np.array([0, 90, -90, 145, 65, -65, 155, -155])
            force = np.array([0, 200, 200, 300, 225, 225, 170, 170])
    else:
        rng = np.random.default_rng(seed + 1000000)
        angles = rng.uniform(-180, 180, n)
        bodies = rng.choice(list(SITES), size=n) if low else np.full(n, 10)
        # Rehearse earlier side hits throughout the sequence.
        bodies[1::5] = 10
        angles[1::5] = 90 * np.sign(force[1::5])
        force = abs(force)
        force[bodies >= 40] *= 0.65
    r = np.radians(angles)
    directions = np.round(np.column_stack((np.cos(r), np.sin(r))), 7)
    return abs(schedule).astype(bool) * force, start, width, force, bodies, directions


def contact_label(plan, i):
    if len(plan) == 4 or not plan[3][i]:
        return {}
    xy = plan[5][i]
    angle = math.degrees(math.atan2(xy[1], xy[0]))
    names = [
        "forward",
        "forward left",
        "left",
        "back left",
        "backward",
        "back right",
        "right",
        "forward right",
    ]
    return dict(
        site=SITES[int(plan[4][i])],
        direction=names[round(angle / 45) % 8],
        angle=round(angle, 1),
    )


def preserves(new, old):
    # A gain in a later drill cannot trade away an earlier successful lane.
    if old["passed"] and not new["passed"]:
        return False
    if new["score"] + 0.5 < old["score"]:
        return False
    for before, after in zip(old["rows"], new["rows"], strict=True):
        if before["up"] and not after["up"]:
            return False
        if before["recovery"] is not None and after["recovery"] is None:
            return False
    return new["pace"] >= old["pace"]


class Residual(nn.Module):
    def __init__(self):
        super().__init__()
        self.body = nn.Sequential(
            nn.Linear(793 + 6, 160), nn.SiLU(), nn.Linear(160, 128), nn.SiLU()
        )
        self.actor = nn.Linear(128, 52)
        self.value = nn.Linear(128, 1)
        nn.init.zeros_(self.actor.weight)
        nn.init.zeros_(self.actor.bias)

    def forward(self, x):
        y = self.body(x)
        return self.actor(y), self.value(y).squeeze(-1)


class Track:
    """Fixed-shape inputs for NVIDIA target encoder, decoder and learned joint offsets."""

    def __init__(self, net, policy, b, ref):
        self.net, self.policy = net, policy
        self.path = tuple(tensor(r) for r in ref)
        self.idx = torch.arange(STEPS, device="cuda")[:, None] + torch.tensor(
            LOOK, device="cuda"
        )
        self.raw = tuple(tensor(x).clone() for x in b.raw())
        self.id = self.idx[0].clone()
        self.gate = tensor(np.zeros((b.n, 1)))
        self.noise = tensor(np.zeros((b.n, 52)))
        self.cmd = tensor(np.tile([0.0, SPEED], (b.n, 1)))

    def forward(self):
        x, _, v, w = self.raw
        obs, g = observe(self.raw, self.cmd)
        refs = [
            r.index_select(0, self.id)
            .unsqueeze(0)
            .expand(len(x), -1, -1, -1)
            .contiguous()
            for r in self.path
        ]
        # Locally anchor the clip so a shove never snaps the root back into place.
        delta = x[:, 0, :2] - self.path[0].index_select(0, self.id[:1] - 1)[:, 0, :2]
        refs[0][..., :2] += delta[:, None, None, :]
        u = self.net.teacher(obs, self.raw, refs)[2]
        state = torch.cat([obs.clamp(-6, 6), v[:, 0, :] / 3, w[:, 9, :] / 5], 1)
        mu, val = self.policy(state)
        action = mu + self.noise
        change = 0.22 * action.tanh() * self.gate
        return u + change, state, action, mu, val, change

    def step(self, raw, i, gate, noise):
        for buf, a in zip(self.raw, raw):
            buf.copy_(a)
        self.id.copy_(self.idx[i])
        self.gate.copy_(gate)
        self.noise.copy_(noise)
        return self.forward()


@torch.no_grad()
def rollout(net, policy, b, graph, plan, base=None, grip=1.0, explore=False):
    cpu = isinstance(b, Bank)
    if cpu:
        set_grip(b.m, grip)
        b.reset()
    else:
        b.reset(grip)
    n = b.n
    force = tensor(plan[0])
    contact = None
    if len(plan) > 4:
        contact = (
            (plan[4], plan[5])
            if cpu
            else (
                torch.arange(n, device="cuda"),
                torch.as_tensor(plan[4], device="cuda"),
                tensor(plan[5]),
            )
        )
    driver = Driver(tensor([base] * n)) if base is not None else None
    cmd = tensor(np.tile([0.0, SPEED], (n, 1)))
    eps = torch.zeros((STEPS, n, 52), device="cuda")
    if explore:
        eps.normal_(0, STD)
    gate = tensor(np.zeros((n, 1)))
    ids = torch.tensor(BONES, device="cuda")
    frames = []
    controls = []
    dataset = []
    for i in range(STEPS):
        raw = tuple(map(tensor, b.raw()))
        frames.append(raw[0].index_select(1, ids))
        if driver is not None:
            o, g = observe(raw, driver.step(cmd, raw[2][:, 0]))
            u = net.decode(o, net.predict(o, g) + driver.motor)
        else:
            # Only a previously delivered hit enables residual actions.
            if i:
                gate = torch.maximum(
                    (gate - 1 / 75).relu(), (force[i - 1, :, None] != 0).float()
                )
            u, state, action, mu, val, change = graph.step(raw, i, gate, eps[i])
            if explore:
                dataset.append(
                    (state.clone(), action.clone(), mu.clone(), val.clone(), gate)
                )
        controls.append(u.clone())
        if cpu:
            b.step(u.cpu().numpy(), plan[0][i], contact)
        else:
            b.step(u, force[i], contact)
    frames.append(tensor(b.raw()[0]).index_select(1, ids))
    xyz = torch.stack(frames)
    if not torch.isfinite(xyz).all():
        raise ValueError("Non-finite trajectory")
    return xyz, torch.stack(controls), dataset


def measure(xyz, u, path, speed=None):
    if speed is None:
        speed = SPEED
    # Speeds over the previous 300 ms reduce the per-stride oscillation.
    t = torch.arange(1, len(xyz), device=xyz.device)
    prev = (t - 9).clamp_min(0)
    p = xyz[:, :, 0]
    v = (p[1:, :, :2] - p[prev, :, :2]) * (HZ / (t - prev)[:, None, None])
    x = xyz[1:]
    ref = path[1 : len(xyz), None]
    local = x - x[:, :, :1]
    goal = ref - ref[:, :, :1]
    error = (local - goal).norm(dim=-1).mean(-1)
    legs = xyz[:, :, [17, 18, 21, 22]]
    low = (legs[1:, :, :, 2] < 0.105) & (legs[:-1, :, :, 2] < 0.105)
    slip = ((legs[1:, :, :, :2] - legs[:-1, :, :, :2]).norm(dim=-1) * HZ * low).sum(
        -1
    ) / low.sum(-1).clamp_min(1)
    jerk = (u[1:] - u[:-1]).abs().mean(-1)
    effort = torch.cat((torch.zeros_like(u[:1, :, 0]), jerk))
    high = (p[:, :, 2] > 0.60) & (xyz[:, :, 6, 2] > p[:, :, 2] + 0.26)
    alive = high.int().cumprod(0).bool()
    quality = {
        "pace": torch.exp(-abs(v[:, :, 0] - speed) / 1.8),
        "form": torch.exp(-error / 0.28),
        "balance": ((local[:, :, 6, 2] - 0.26) / 0.36).clamp(0, 1),
        "footing": torch.exp(-slip / 3),
        "line": torch.exp(-v[:, :, 1].abs() / 1.2),
        "smooth": torch.exp(-effort / 0.55),
    }
    weights = [0.30, 0.20, 0.20, 0.10, 0.15, 0.05]
    score = sum(w * q for w, q in zip(weights, quality.values()))
    stable = (abs(v[:, :, 0] - speed) < 1) & (abs(v[:, :, 1]) < 0.55) & alive[1:]
    reward = (score - 0.65 + 0.12 * stable) * alive[1:] - 4 * (
        alive[:-1] & ~alive[1:]
    ).float()
    return alive, stable, reward, score, v, error, slip, quality


def update(policy, opt, data, alive, reward):
    state, action, old, value, gate = map(torch.stack, zip(*data))
    active = (gate.squeeze(-1) > 1e-4) & alive[:-1]
    adv = torch.zeros_like(value)
    # Stop returns at a fall. Include delayed falls following the correction window.
    future = torch.zeros_like(value[0])
    for i in reversed(range(STEPS)):
        nxt = value[i + 1] * active[i + 1] if i < STEPS - 1 else 0.0
        future = (
            reward[i] + 0.99 * nxt - value[i] * active[i] + 0.96 * future
        ) * alive[i]
        adv[i] = future
    x, a, m, returns, adv = [z[active] for z in (state, action, old, value + adv, adv)]
    if len(x) < 100:
        raise RuntimeError("Too few post-impact samples. Check training stability.")
    adv = (adv - adv.mean()) / adv.std().clamp_min(1e-5)
    losses = []
    for _ in range(3):
        for j in torch.randperm(len(x), device=x.device).split(1024):
            mu, val = policy(x[j])
            logratio = ((a[j] - m[j]) ** 2 - (a[j] - mu) ** 2).sum(-1) / (2 * STD**2)
            ratio = logratio.clamp(-10, 10).exp()
            pg = -torch.minimum(ratio * adv[j], ratio.clamp(0.8, 1.2) * adv[j]).mean()
            vf = nn.functional.smooth_l1_loss(val, returns[j])
            loss = pg + 0.3 * vf + 0.02 * mu.square().mean()
            opt.zero_grad(set_to_none=True)
            loss.backward()
            nn.utils.clip_grad_norm_(policy.parameters(), 0.5, error_if_nonfinite=True)
            opt.step()
            losses.append(
                torch.stack(
                    [
                        pg.detach(),
                        vf.detach(),
                        (ratio.detach() - 1).abs().gt(0.2).float().mean(),
                    ]
                )
            )
    pg, vf, clip = torch.stack(losses).mean(0).tolist()
    return dict(
        samples=len(x),
        actor=pg,
        critic=vf,
        clip=clip,
        trainUp=alive[-1].sum().item(),
        batch=alive.shape[1],
    )


def recovered(ok, end):
    checks = ok[end : end + 75]
    if len(checks) < 12:
        return None
    idx = np.flatnonzero(np.convolve(checks.astype(int), np.ones(12), "valid") == 12)
    return float((idx[0] + 12) / HZ) if len(idx) else None


def rounded(x):
    return np.round(x.astype(float), 3).tolist()


@torch.no_grad()
def report(key, xyz, u, path, plan, speed=None):
    if speed is None:
        speed = SPEED
    alive, stable, _, score, v, error, slip, quality = measure(xyz, u, path, speed)
    alive, stable, score, v, error, slip, xyz = [
        z.cpu().numpy() for z in (alive, stable, score, v, error, slip, xyz)
    ]
    parts = {name: val[60:].mean(0).cpu().tolist() for name, val in quality.items()}
    rows = []
    for i, f in enumerate(plan[3]):
        start = int(plan[1][i])
        width = int(plan[2][i])
        end = start + width
        up = bool(alive[-1, i])
        rt = recovered(stable[:, i], end) if f and up else None
        fall = None if up else float(np.flatnonzero(~alive[:, i])[0] / HZ)
        drift = xyz[start:, i, 0, 1] - xyz[start, i, 0, 1]
        row = dict(
            force=int(f),
            **contact_label(plan, i),
            start=start / HZ,
            duration=width / HZ,
            up=up,
            fall=fall,
            recovery=rt,
            height=float(xyz[:, i, 0, 2].min()),
            distance=float(xyz[-1, i, 0, 0]),
            speed=float(v[60:, i, 0].mean()),
            finish=float(v[-15:, i, 0].mean()),
            pose=float(error[60:, i].mean() * 100),
            slip=float(slip[60:, i].mean()),
            drift=float(abs(drift).max()),
            score=100 * float(score[60:, i].mean()) if up else 0.0,
            parts={name: 100 * vals[i] for name, vals in parts.items()},
        )
        rows.append(row)
        if key is not None:
            put(
                RUN / "clips" / f"{key}-{i}.json",
                dict(
                    xyz=rounded(xyz[:, i]),
                    speed=[0] + rounded(v[:, i, 0]),
                    side=[0] + rounded(v[:, i, 1]),
                    pose=[0] + rounded(error[:, i] * 100),
                ),
            )
    up = sum(r["up"] for r in rows)
    hits = sum(r["force"] != 0 for r in rows)
    back = sum(r["recovery"] is not None for r in rows)
    avg = sum(r["score"] for r in rows) / len(rows)
    pace = sum(abs(r["finish"] - speed) < 1 for r in rows)
    return dict(
        key=key,
        rows=rows,
        up=up,
        hits=hits,
        back=back,
        pace=pace,
        score=avg,
        passed=up == pace == len(rows) and back == hits and avg >= 80,
    )


def rank(check):
    return check["passed"], check["up"], check["back"], check["score"]


def save(path, obj):
    tmp = path.with_suffix(".tmp")
    torch.save(obj, tmp)
    tmp.replace(path)


def main():
    from warp_bank import WarpBank

    parser = argparse.ArgumentParser()
    parser.add_argument("--rounds", type=int, default=100)
    parser.add_argument("--resume", action="store_true")
    global RUN, SPEED
    parser.add_argument("--stage", choices=STAGES, default="5-6")
    args = parser.parse_args()
    stage = args.stage
    RUN = folder(stage)
    SPEED = STAGES[stage][2]
    previous = earlier(stage)
    seed = 5600 + 1000 * len(previous)
    lock = (PARENT.parent / ".worker").open("a")
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    RUN.mkdir(exist_ok=args.resume)
    (RUN / "clips").mkdir(exist_ok=True)
    stop = RUN / "STOP"
    stop.unlink(missing_ok=True)
    signal.signal(signal.SIGTERM, lambda *_: stop.touch())
    torch.manual_seed(seed)
    p = RUN / "progress.json"
    latest = RUN / "latest.pt"
    state = dict(
        status="Starting", history=[], limit=args.rounds, round=0, started=time.time()
    )

    def publish(status):
        state.update(status=status, updated=time.time())
        put(p, state)

    b = None
    try:
        net, _ = load_runner(PARENT / "foundation.pt", "cuda")
        net.net.requires_grad_(False)
        if previous:
            parent = read(previous[-1])
            if parent["status"] != "Finished" or parent["round"] < parent["limit"]:
                raise RuntimeError("Parent incomplete")
            state.update(inherited=previous[-1], inheritedRound=parent["best"])
            if not (RUN / "driver.json").exists():
                put(RUN / "driver.json", (folder("5-6") / "driver.json").read_text())
        if not (RUN / "driver.json").exists():
            old = json.loads((PARENT / "progress.json").read_text())
            put(RUN / "driver.json", dict(params=old["best"], parent=old["bestRound"]))
        driver = json.loads((RUN / "driver.json").read_text())
        params = driver["params"]
        state["parent"] = driver["parent"]
        source = RUN / "motion.npz"
        if previous and SPEED == 5.0 and not source.exists():
            import shutil

            shutil.copyfile(folder("5-6") / "motion.npz", RUN / "motion.tmp")
            (RUN / "motion.tmp").replace(source)
        if not source.exists():
            ref = build_reference(net, params)
            with (RUN / "motion.tmp").open("wb") as handle:
                np.savez(handle, *ref)
            (RUN / "motion.tmp").replace(source)
        with np.load(source) as a:
            ref = tuple(a[k] for k in a.files)
        path = tensor(ref[0][: STEPS + 1, BONES])
        put(RUN / "clips/ref.json", dict(xyz=rounded(path.cpu().numpy())))
        policy = Residual().cuda()
        opt = torch.optim.Adam(policy.parameters(), lr=0.00015)
        b = Bank(8)
        check = Track(net, policy, b, ref)
        fixed = contact_plan(stage)
        checks = {}
        for oldstage in previous:
            old = read(oldstage)
            with np.load(folder(oldstage) / "motion.npz") as oldref:
                earlier_track = Track(
                    net, policy, b, tuple(oldref[k] for k in oldref.files)
                )
            checks[oldstage] = (
                earlier_track,
                contact_plan(oldstage),
                old["history"][old["best"]],
            )

        def retention():
            results = {}
            for k, (track, plan, baseline) in checks.items():
                pos, controls, _ = rollout(net, policy, b, track, plan)
                ret = report(
                    None,
                    pos,
                    controls,
                    track.path[0][: STEPS + 1, BONES],
                    plan,
                    STAGES[k][2],
                )
                results[k] = dict(
                    up=ret["up"],
                    back=ret["back"],
                    score=ret["score"],
                    ok=preserves(ret, baseline),
                )
                if not results[k]["ok"]:
                    break
            return results

        def evaluate(key, base=None):
            xyz, u, _ = rollout(net, policy, b, check, fixed, base)
            return report(key, xyz, u, path, fixed)

        def checkpoint():
            save(
                latest,
                dict(model=policy.state_dict(), opt=opt.state_dict(), state=state),
            )

        if latest.exists():
            loaded = torch.load(latest, map_location="cuda", weights_only=True)
            policy.load_state_dict(loaded["model"])
            opt.load_state_dict(loaded["opt"])
            state = loaded["state"]
            state["limit"] = args.rounds
        else:
            state["a"] = evaluate("a", params)
            state["b"] = evaluate("b")
            state["best"] = 0
            initial = state["b"]
            if previous:
                parent_file = folder(previous[-1]) / f"policy-{parent['best']}.pt"
                policy.load_state_dict(
                    torch.load(parent_file, map_location="cuda", weights_only=True)
                )
                initial = evaluate("c0")
                initial["retention"] = retention()
                if not all(x["ok"] for x in initial["retention"].values()):
                    raise RuntimeError("Inherited policy failed retention check")
            state["history"].append(dict(initial, round=0, kept=True))
            save(RUN / "policy-0.pt", policy.state_dict())
            checkpoint()
        publish("Preparing GPU")
        print("Original / tracker upright", state["a"]["up"], state["b"]["up"])
        train = WarpBank(192)
        motor = Track(net, policy, train, ref)
        publish("Training")
        while state["round"] < args.rounds and not stop.exists():
            r = state["round"] + 1
            t = time.time()
            torch.manual_seed(seed + r)
            grip = float(np.random.default_rng(r).uniform(0.96, 1.04))
            plan = contact_plan(stage, train.n, seed + r, min(1.0, 0.65 + r * 0.008))
            xyz, u, data = rollout(
                net, policy, train, motor, plan, grip=grip, explore=True
            )
            alive, _, reward, *_ = measure(xyz, u, path)
            stats = update(policy, opt, data, alive, reward)
            row = evaluate(f"c{r}")
            keep = rank(row) > rank(state["history"][state["best"]])
            if keep and previous:
                row["retention"] = retention()
                keep = all(x["ok"] for x in row["retention"].values())
            if keep:
                save(RUN / f"policy-{r}.pt", policy.state_dict())
                state["best"] = r
            row.update(round=r, kept=keep, seconds=time.time() - t, grip=grip, **stats)
            state["history"].append(row)
            state["round"] = r
            checkpoint()
            publish("Training")
            print(
                "Round",
                r,
                "up",
                row["up"],
                "recovered",
                row["back"],
                "score",
                round(row["score"], 2),
                "best",
                state["best"],
                "time",
                round(row["seconds"], 2),
            )
        publish("Finished" if state["round"] >= args.rounds else "Paused")
    except BaseException:
        if state["history"]:
            publish("Failed")
        raise
    finally:
        if b:
            b.close()


if __name__ == "__main__":
    main()
