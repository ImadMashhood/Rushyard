"""Gen 5.5. Search a small feedback policy against full 10-second physical rollouts."""

import argparse
import fcntl
import json
import shutil
import signal
import time

import numpy as np
import torch
from athlete import BONES, Bank, tensor
from sprint import Graph, put
from stick import CAP, HZ, PHASES, RUN, SIGMA, Driver, T, load_runner, targets
from turf import set_grip

POP = 16
GATE = 80
HOLD = 77


def suite(phase):
    curves = [targets(phase)]
    for cap in [4.5, CAP]:
        cmd = np.zeros((T, 8, 2), "f")
        cmd[:, :, 1] = np.linspace(cap - 0.65, cap, 8)
        curves.append(cmd)
    return np.concatenate(curves + [targets(i) for i in range(phase)], axis=1)


def measure(pos, cmd):
    # Half-second vector speed, including the last step. Allow a short period
    # to accelerate after the snap and partial credit during big command changes.
    angle, speed = cmd.transpose(2, 0, 1)
    want = np.stack((np.cos(angle), np.sin(angle)), 2) * speed[:, :, None]
    vel = (pos[15:, :, :2] - pos[:-15, :, :2]) * 2
    err = np.linalg.norm(vel - want[14:], axis=-1)
    changes = np.linalg.norm(np.diff(want, axis=0, prepend=want[:1]), axis=-1) > 0.55
    changed = np.maximum.accumulate(
        np.where(changes, np.arange(T)[:, None], -100), axis=0
    )
    weight = np.where((np.arange(T)[:, None] - changed) < 36, 0.25, 1.0)[14:]
    weight[:46] = 0.1
    avg = (err * weight).sum(0) / weight.sum(0)
    end = err[-15:].mean(0)
    alive = np.logical_and.accumulate(pos[:, :, 2] > 0.6, axis=0)
    up = alive[-1]
    seconds = alive[1:].sum(0) / HZ
    quality = 100 * np.exp(-(0.8 * avg + 0.2 * end) / 1.55)
    # Evaluate the last half second before a sustained stop ends. A runner
    # coasting through the command must not pass by making up time later.
    speed_now = np.linalg.norm(vel, axis=2)
    stopped = speed == 0
    since_move = np.maximum.accumulate(
        np.where(~stopped, np.arange(T)[:, None], -1), axis=0
    )
    stop_end = stopped & ~np.vstack([stopped[1:], np.zeros_like(stopped[:1])])
    settled = stop_end & (np.arange(T)[:, None] - since_move >= 75)
    coast = np.where(settled[14:], speed_now, 0.0).max(0)
    return {
        "coast": coast,
        "score": quality * up,
        "fitness": 0.68 * quality + 0.22 * seconds * 10 + 10 * up,
        "up": up,
        "seconds": seconds,
        "error": avg,
        "end": end,
    }


def report(m, phase):
    names = [PHASES[phase], "Retain 4.50 m/s", "Retain 5.33 m/s"] + PHASES[:phase]
    rows = []
    for i, name in enumerate(names):
        sl = slice(i * 8, i * 8 + 8)
        row = {key: float(v[sl].mean()) for key, v in m.items()}
        row.update(
            name=name,
            up=int(m["up"][sl].sum()),
            threshold=HOLD if i in (1, 2) else GATE,
        )
        row["coast"] = float(m["coast"][sl].max())
        row["passed"] = (
            row["up"] == 8 and row["score"] >= row["threshold"] and row["coast"] <= 0.75
        )
        rows.append(row)
    return rows


def rank(rows):
    # Balance the worst missed requirement against broad progress.
    gaps = [
        min(0, r["score"] - r["threshold"])
        - 5 * (8 - r["up"])
        - 4 * max(0, r.get("coast", 0) - 0.75)
        for r in rows
    ]
    return (
        all(r["passed"] for r in rows),
        float(min(gaps) + np.mean(gaps) + 0.15 * rows[0]["fitness"]),
    )


@torch.no_grad()
def rollout(b, g, params, cmd, grip):
    cpu = isinstance(b, Bank)
    if cpu:
        set_grip(b.m, grip)
        b.reset()
    else:
        b.reset(grip)
    driver = Driver(tensor(np.repeat(params, b.n // len(params), axis=0)))
    joints = torch.as_tensor(BONES if cpu else [0], device="cuda")
    poses = []
    for target in tensor(np.ascontiguousarray(cmd)):
        raw = tuple(map(tensor, b.raw()))
        poses.append(raw[0].index_select(1, joints))
        intent = driver.step(target, raw[2][:, 0])
        out = g(raw, intent, driver.motor)[-1]
        b.step(out.cpu().numpy() if cpu else out, 0.0)
    poses.append(tensor(b.raw()[0]).index_select(1, joints))
    xyz = torch.stack(poses).cpu().numpy()
    if not np.isfinite(xyz).all():
        raise ValueError("Non-finite rollout")
    return xyz


def candidate(b, g, state, rng, validation):
    phase = state["phase"]
    center = np.array(state["best"], "f")
    scale = [1.0, 0.5, 0.25, 1.5][(state["inPhase"] // 10) % 4]
    noise = rng.normal(size=(POP // 2, len(SIGMA))).astype("f") * SIGMA * scale
    if phase == 2:
        # Isolate braking and restart training so a candidate cannot trade
        # away the earlier straight-line gates for a better stop.
        noise[:, :14] = 0
        noise[:, 94:] = 0
    elif phase >= 4:
        noise[:, :10] = 0
        noise[:, 14:94] = 0
    pop = np.clip(center + np.concatenate((noise, -noise)), -0.65, 0.65)
    # All candidates see identical variations and rehearsal lanes.
    older = validation[:, 8:]
    cmd = np.concatenate(
        [targets(phase, rng), older[:, rng.choice(older.shape[1], 8, replace=False)]], 1
    )
    cmd = np.tile(cmd, (1, POP, 1))
    xyz = rollout(b, g, pop, cmd, rng.uniform(0.95, 1.05))
    metrics = measure(xyz[:, :, 0], cmd)
    scores = (metrics["fitness"] - 5 * np.maximum(0, metrics["coast"] - 0.75)).reshape(
        POP, 16
    )
    perf = (
        0.55 * scores[:, :8].mean(1)
        + 0.25 * scores[:, 8:].mean(1)
        + 0.20 * scores.min(1)
    )
    return pop[np.argmax(perf)]


def main(resume):
    from warp_bank import WarpBank

    lock = (RUN.parent / ".worker").open("a")
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    RUN.mkdir(exist_ok=resume)
    (RUN / "attempts").mkdir(exist_ok=True)
    save = RUN / "progress.json"
    stop = RUN / "STOP"
    stop.unlink(missing_ok=True)
    signal.signal(signal.SIGTERM, lambda *_: stop.touch())
    base = RUN / "foundation.pt"
    if not base.exists():
        if save.exists():
            raise FileNotFoundError(base)
        shutil.copyfile(RUN.parent / "gen5-02/best.pt", base.with_suffix(".tmp"))
        base.with_suffix(".tmp").replace(base)
    torch.manual_seed(495)
    with torch.no_grad():
        p, parent = load_runner(base, "cuda")
    state = (
        json.loads(save.read_text())
        if save.exists()
        else {
            "phases": PHASES,
            "parentRound": parent,
            "history": [],
            "phase": 0,
            "inPhase": 0,
            "round": 0,
            "best": [0.0] * len(SIGMA),
            "bestRound": 0,
            "checks": [],
            "passed": [],
            "cap": CAP,
        }
    )
    if state["phase"] == len(PHASES):
        return
    if len(state["best"]) == 14:
        state["best"] += [0.0] * 120
        # Reconstruct stop measurements from a fresh validation of the same runner.
        state["checks"] = []
        state["revision"] = 2

    def publish(status):
        state.update(status=status, updated=time.time())
        put(save, state)

    publish("Starting")
    print("Loading physics and round", parent)
    train = WarpBank(POP * 16)
    graph = Graph(p, train)
    while not stop.exists() and state["phase"] < len(PHASES):
        phase = state["phase"]
        validation = suite(phase)
        test = Bank(validation.shape[1])
        try:
            check = Graph(p, test)
            while not stop.exists() and phase == state["phase"]:
                start = time.time()
                initial = not state["checks"]
                refresh = (
                    initial
                    and state["history"]
                    and state["history"][-1]["phase"] == phase
                )
                number = state["round"] + int(not initial or bool(refresh))
                rng = np.random.default_rng(65500 + number)
                weights = (
                    np.array(state["best"], "f")
                    if initial
                    else candidate(train, graph, state, rng, validation)
                )
                xyz = rollout(test, check, weights[None], validation, 1.0)
                m = measure(xyz[:, :, 0], validation)
                rows = report(m, phase)
                keep = initial or (
                    all(r["passed"] for r in rows[1:])
                    and rank(rows) > rank(state["checks"])
                )
                lane = int(m["fitness"][:8].argmin())
                key = f"{phase}-{number}"
                put(
                    RUN / "attempts" / f"{key}.json",
                    {
                        "lane": lane + 1,
                        "phase": phase,
                        "round": number,
                        "xyz": np.round(xyz[:, lane].astype(float), 3).tolist(),
                        "target": validation[:, lane].tolist(),
                    },
                )
                if keep:
                    state.update(
                        best=weights.tolist(),
                        bestRound=state["bestRound"] if refresh else number,
                        checks=rows,
                        bestKey=key,
                    )
                state["round"] = number
                state["inPhase"] += int(not initial)
                state["history"].append(
                    {
                        "phase": phase,
                        "round": number,
                        "baseline": initial,
                        "kept": keep,
                        "key": key,
                        "checks": rows,
                        "elapsed": time.time() - start,
                    }
                )
                print(
                    key,
                    "kept" if keep else "trial",
                    [(r["up"], round(r["score"], 2)) for r in rows],
                    round(time.time() - start, 1),
                    "seconds",
                )
                if all(r["passed"] for r in rows):
                    state["passed"].append(
                        {
                            "phase": phase,
                            "key": key,
                            "weights": weights.tolist(),
                            "checks": rows,
                        }
                    )
                    state.update(phase=phase + 1, inPhase=0, checks=[])
                publish("Training")
        finally:
            test.close()
    publish("Complete" if state["phase"] == len(PHASES) else "Paused")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--resume", action="store_true")
    main(parser.parse_args().resume)
