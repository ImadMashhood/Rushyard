"""Local budgeted trainer. Each accepted checkpoint includes optimizer and replay state."""

import argparse, os, time, json, signal, datetime, traceback, fcntl, uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parent
RUNS = ROOT / "runs"
CFG = json.loads((ROOT / "curriculum.json").read_text())
STAGES = CFG["stages"]


def put(path, content):
    tmp = path.with_suffix(".new")
    tmp.write_text(
        content if isinstance(content, str) else json.dumps(content, allow_nan=False)
    )
    tmp.replace(path)


def passed(m, stage):
    for index, s in enumerate(STAGES[: stage + 1]):
        if m["scores"][index] < s["minimum"] or not all(
            m["survived"][i] for i in s["trials"]
        ):
            return False
    if (
        m["drift"] > CFG["max_drift"]
        or m["per_trial_error"][0] > CFG["max_forward_error"]
    ):
        return False
    if stage >= 1 and min(m["left"], -m["right"]) < CFG["minimum_turn"]:
        return False
    return True


def rank(m, stage):
    return (
        int(passed(m, stage)),
        m["upright"] >= 6,
        sum(m["scores"][: stage + 1]) / (stage + 1)
        + 0.1 * m["score"]
        - 12 * min(m["drift"], 2),
    )


def accept(m, previous, stage):
    if stage and not passed(m, stage - 1):
        return False
    if any(
        m["scores"][i] + CFG["backslide"] < previous["scores"][i] for i in range(stage)
    ):
        return False
    return rank(m, stage) > rank(previous, stage)


def report(run, state):
    put(run / "status.json", state)
    best = state.get("best")
    if not best:
        return
    put(
        run / "REPORT.md",
        f"""# Athlete Lab · {run.name}

**{state["status"]}** · {state["mode"]} · {STAGES[state["stage"]]["name"]} · {state["round"]} completed rounds

Best retained round **{state["best_round"]}**. The drill score of {best["score"]:.1f}/100 measures target velocity and upright trials. It does not measure visual or frame accuracy.

| Check | Measurement |
|---|---|
| Straight, final forward speed | {best["speed"]:.2f} m/s |
| Travel from rest | {best["forward"]:.2f} m |
| Drift on hold command | {best["drift"]:.2f} m |
| Left and right end positions | {best["left"]:+.2f} m, {best["right"]:+.2f} m |
| Stayed up | {best["upright"]} of 8 |
| Average velocity error | {best["error"]:.2f} m/s |
| Peak allocated GPU memory | {state.get("peak_mb", 0)} MiB |

{state["message"]}

See history.jsonl for rejected trials. Each evaluation uses current state and velocity commands only. The reference tracker supplies supervised labels during training. Eight fixed scenarios measure progress on the same benchmark each round. Independent held-out testing is still required for game release.
""",
    )


class Stop(Exception):
    pass


def main(args):
    RUNS.mkdir(exist_ok=True)
    lock = (RUNS / ".worker").open("w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        raise SystemExit("A local trainer is already running")
    if args.parent:
        src = RUNS / args.parent
        if src.parent.resolve() != RUNS.resolve() or src.is_symlink() or args.resume:
            raise ValueError("Invalid parent run")
        parent = json.loads((src / "status.json").read_text())
        if not passed(parent["best"], 2):
            raise ValueError("Parent must pass all three drills first")
        args.mode = parent["mode"]
    run = RUNS / (
        args.resume
        or (
            datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
            + "-"
            + args.mode
            + "-"
            + uuid.uuid4().hex[:4]
        )
    )
    if (
        run.parent.resolve() != RUNS.resolve()
        or run.name.startswith(".")
        or run.is_symlink()
    ):
        raise ValueError("Bad run id")
    run.mkdir(exist_ok=bool(args.resume))
    stop = run / "STOP"
    stop.unlink(missing_ok=True)
    state = (
        json.loads((run / "status.json").read_text())
        if args.resume
        else dict(
            id=run.name, mode=args.mode, round=0, stage=0, best_round=0, seed=args.seed
        )
    )
    if args.resume and state["status"] == "graduated":
        raise SystemExit("Curriculum already passed")
    if args.parent:
        state.update(parent=args.parent, stage=2, seed=parent["seed"] + 100)
    refine = bool(state.get("parent"))
    start = time.monotonic()
    old_time = state.get("elapsed", 0)
    state.update(
        status="running",
        message="Loading NVIDIA anatomical SOMA",
        pid=os.getpid(),
        budget=args.minutes * 60,
    )
    put(RUNS / "latest.txt", run.name)

    def update(msg):
        state.update(
            message=msg,
            elapsed=round(old_time + time.monotonic() - start, 2),
            updated=time.time(),
        )
        report(run, state)
        print(msg, flush=True)

    def check():
        if stop.exists():
            raise Stop("Stopped by request. Resume from the last complete round.")
        if time.monotonic() - start >= args.minutes * 60:
            raise Stop("Time budget reached. Resume from the last complete round.")

    signal.signal(signal.SIGTERM, lambda *_: stop.touch())
    update(state["message"])
    try:
        import torch, numpy as np
        from athlete import model, Policy, Bank, observe, SHA
        from drills import Fast, collect, optimize, evaluate

        if not torch.cuda.is_available():
            raise RuntimeError(
                "Use the CUDA training environment via Train Athletes.sh"
            )
        mode = state["mode"]
        torch.manual_seed(state["seed"])
        torch.set_float32_matmul_precision("high")
        net = model()
        n = 8
        b = Bank(n)
        p = (Fast if mode == "fast" else Policy)(net)
        p.init_adapter(*observe(b.raw(), np.tile([0, 2.75], (n, 1))))
        cfg = CFG[mode]
        opt = torch.optim.AdamW(p.params.values(), lr=cfg["lr"])
        state.update(
            gpu=torch.cuda.get_device_name(),
            trainable=sum(v.numel() for v in p.params.values()),
            prior=SHA,
            available_mb=int(torch.cuda.mem_get_info()[0] / 2**20),
        )

        def save(name, obj):
            tmp = run / (name + ".part")
            torch.save(obj, tmp)
            tmp.replace(run / name)

        def weights():
            return {k: v.detach().cpu().clone() for k, v in p.params.items()}

        def restore(w):
            with torch.no_grad():
                for k, v in p.params.items():
                    v.copy_(w[k])

        def replay(label, frames):
            put(run / (label + ".json"), np.round(frames.astype(float), 4).tolist())

        def peak():
            state["peak_mb"] = int(torch.cuda.max_memory_allocated() / 2**20)

        pool = []
        stale = 0

        def snapshot():
            peak()
            save(
                "resume.pt",
                dict(
                    state=state,
                    weights=weights(),
                    optimizer=opt.state_dict(),
                    pool=pool,
                    stale=stale,
                    rng=torch.cuda.get_rng_state(),
                    config=CFG,
                ),
            )

        if args.resume and (run / "resume.pt").exists():
            snap = torch.load(run / "resume.pt", map_location="cpu", weights_only=True)
            if not (run / "champion.pt").exists():
                raise ValueError("Legacy test format. Start a fresh run.")
            if snap["config"] != CFG or snap["state"]["prior"] != SHA:
                raise ValueError("Curriculum or prior changed, start a fresh run")
            restore(snap["weights"])
            opt.load_state_dict(snap["optimizer"])
            torch.cuda.set_rng_state(snap["rng"])
            state.update(
                {
                    k: snap["state"][k]
                    for k in ("round", "stage", "best", "best_round", "baseline")
                }
            )
            pool = [tuple(x.cuda() for x in entry) for entry in snap["pool"]]
            stale = snap["stale"]
            del snap
            update(f"Restored optimizer and replay samples from round {state['round']}")
        else:
            put(run / "curriculum.json", CFG)
            if refine:
                src = RUNS / state["parent"]
                ck = torch.load(src / "best.pt", map_location="cpu", weights_only=True)
                assert ck["prior"] == SHA and ck["mode"] == mode
                restore(ck["weights"])
                pool = [
                    tuple(x.cuda() for x in entry)
                    for entry in torch.load(
                        src / "resume.pt", map_location="cpu", weights_only=True
                    )["pool"][-2:]
                ]
                opt.param_groups[0]["lr"] *= 0.18
            update("Testing initial weights on eight commands")
            base, frames = evaluate(p, b, check)
            if refine:
                base["stress"] = evaluate(p, b, check, True)[0]["score"]
            state.update(baseline=base, best=base)
            replay("baseline", frames)
            replay("best", frames)
            save("best.pt", dict(weights=weights(), mode=mode, round=0, prior=SHA))
            snapshot()
            save("champion.pt", dict(weights=weights(), optimizer=opt.state_dict()))
        check()
        for _ in range(args.rounds):
            stage = state["stage"]
            rnd = state["round"] + 1
            start_round = time.monotonic()
            update(
                f"Round {rnd} · {STAGES[stage]['name']} · gathering teacher demonstrations"
            )
            blend = (0.45 if mode == "fast" else 0.16) if rnd > 1 else 0.0
            sample = collect(
                p,
                b,
                state["seed"] + rnd,
                3 if refine else stage,
                check,
                blend,
                138 if refine else 106,
            )
            pool = (pool + [sample])[-5:]
            data = tuple(torch.cat(xs) for xs in zip(*pool))
            update(f"Round {rnd} · optimizing on {len(data[0])} physical states")
            before, after = optimize(p, data, opt, cfg["updates"], cfg["batch"], check)
            update(f"Round {rnd} · testing without reference poses")
            m, frames = evaluate(p, b, check)
            retained = accept(m, state["best"], stage)
            if refine:
                m["stress"] = evaluate(p, b, check, True)[0]["score"]
                retained = (
                    passed(m, 2)
                    and min(np.subtract(m["scores"], state["baseline"]["scores"]))
                    >= -CFG["backslide"]
                    and m["stress"] > state["best"]["stress"]
                )
            graduation = False
            if retained:
                stale = 0
                for old in ("challenge.json", "onnx.json", "steering.onnx"):
                    (run / old).unlink(missing_ok=True)
                state.update(best=m, best_round=rnd)
                replay("best", frames)
                save("champion.pt", dict(weights=weights(), optimizer=opt.state_dict()))
                save(
                    "best.pt", dict(weights=weights(), mode=mode, round=rnd, prior=SHA)
                )
                if not refine and passed(m, stage):
                    save(
                        f"stage-{stage}.pt",
                        dict(weights=weights(), mode=mode, round=rnd, prior=SHA),
                    )
                    if stage + 1 == len(STAGES):
                        graduation = True
                    else:
                        state["stage"] += 1
            else:
                stale += 1
                if (stage and not passed(m, stage - 1)) or stale % CFG["patience"] == 0:
                    lr = opt.param_groups[0]["lr"]
                    prev = torch.load(
                        run / "champion.pt", map_location="cpu", weights_only=True
                    )
                    restore(prev["weights"])
                    opt.load_state_dict(prev["optimizer"])
                    del prev
                    if stale % CFG["patience"] == 0:
                        lr *= 0.6
                    for group in opt.param_groups:
                        group["lr"] = max(1e-5, lr)
            state.update(round=rnd, latest=m)
            peak()
            row = dict(
                round=rnd,
                stage=stage,
                retained=bool(retained),
                loss_start=float(before),
                loss_end=float(after),
                lr=opt.param_groups[0]["lr"],
                seconds=round(time.monotonic() - start_round, 2),
                samples=len(sample[0]),
                peak_mb=state["peak_mb"],
                **m,
            )
            with (run / "history.jsonl").open("a") as log:
                print(json.dumps(row, allow_nan=False), file=log)
            snapshot()
            update(
                f"Round {rnd} · {'kept' if retained else 'best unchanged'} · {m['score']:.1f} points · {m['upright']}/8 upright"
            )
            if graduation:
                state["status"] = "graduated"
                update(
                    "All three drill gates passed. Validate on new scenarios before deployment."
                )
                return
            check()
        state["status"] = "complete"
        update("Round budget reached. Best controller and optimizer saved.")
    except (Stop, KeyboardInterrupt) as e:
        state["status"] = "paused"
        update(str(e) or "Interrupted. Last complete round preserved.")
    except Exception as e:
        state["status"] = "failed"
        update(str(e)[:300])
        put(run / "error.log", traceback.format_exc())
        raise


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--mode", choices=["fast", "gpc"], default="fast")
    ap.add_argument("--rounds", type=int, default=8)
    ap.add_argument("--minutes", type=float, default=10)
    ap.add_argument("--seed", type=int, default=95)
    ap.add_argument("--resume")
    ap.add_argument("--parent")
    args = ap.parse_args()
    if not (0 < args.minutes <= 720 and 0 < args.rounds <= 10000):
        ap.error("Check budget")
    main(args)
