"""Reopen retained weights, run an unseen evaluation, and export the compact actor."""

import argparse, time, warnings
import numpy as np
import torch
from athlete import (
    Bank,
    Policy,
    model,
    observe,
    SHA,
    tensor,
    BONES,
    sense,
    calc_heading,
)
from drills import Fast, running_codes
from run import RUNS, put


def load(folder):
    ck = torch.load(folder / "best.pt", map_location="cpu", weights_only=True)
    if ck["prior"] != SHA:
        raise ValueError("Incompatible foundation")
    p = (Fast if ck["mode"] == "fast" else Policy)(model())
    p.init_adapter(torch.zeros(2, 793, device="cuda"), torch.zeros(2, 3, device="cuda"))
    assert p.params.keys() == ck["weights"].keys()
    for k, v in p.params.items():
        v.copy_(ck["weights"][k])
    if "slow" in ck:
        import copy

        p.slow = copy.deepcopy(p.adapter).requires_grad_(False).eval()
        p.slow.load_state_dict(ck["slow"])
    p.adapter.eval()
    return p, ck["round"]


@torch.no_grad()
def challenge(p, folder, seed):
    # Two independent batches of 14 athletes, each in its own world.
    start = time.perf_counter()
    rng = np.random.default_rng(seed)
    b = Bank(14)
    rows = []
    timing = []
    for batch in range(2):
        b.reset()
        angles = rng.uniform(0.28, 0.86, b.n) * np.where(np.arange(b.n) % 2, 1, -1)
        speeds = rng.uniform(2.2, 3.05, b.n)
        switch = rng.integers(24, 59, b.n)
        push = rng.uniform(100, 270, b.n) * rng.choice([-1, 1], b.n)
        if batch == 0:
            push[:] = 0
        strike = rng.integers(60, 83, b.n)
        frames = []
        for i in range(138):
            raw = b.raw()
            frames.append(raw[0][:, BONES])
            cmd = np.stack([angles * (i >= switch), speeds], axis=1)
            o, g = observe(raw, cmd)
            t = time.perf_counter()
            u = p.act(o, g).cpu().numpy()
            if i >= 10:
                timing.append(1000 * (time.perf_counter() - t))
            b.step(u, push * (i >= strike) * (i < strike + 3))
        x = np.asarray(frames)[:, :, 0]
        success = x[:, :, 2].min(axis=0) > 0.6
        v = x[-1, :, :2] - x[-31, :, :2]
        error = np.linalg.norm(
            v - np.stack([np.cos(angles), np.sin(angles)], axis=1) * speeds[:, None],
            axis=1,
        )
        direction = (x[-1, :, 1] - x[switch, np.arange(b.n), 1]) * np.sign(angles) > 0.4
        for j in range(b.n):
            rows.append(
                dict(
                    angle=float(angles[j]),
                    speed=float(speeds[j]),
                    turn_tick=int(switch[j]),
                    force=float(push[j]),
                    push_tick=int(strike[j]),
                    up=bool(success[j]),
                    direction=bool(direction[j]),
                    err=float(error[j]),
                    pass_trial=bool(success[j] and direction[j] and error[j] < 1.0),
                )
            )
    b.close()
    result = dict(
        seed=seed,
        count=len(rows),
        passed=sum(r["pass_trial"] for r in rows),
        upright=sum(r["up"] for r in rows),
        direction=sum(r["direction"] for r in rows),
        err=float(np.mean([r["err"] for r in rows])),
        batch14_ms=float(np.median(timing)),
        wall_seconds=time.perf_counter() - start,
    )
    print("Challenge", result)
    put(folder / "challenge.json", dict(**result, rows=rows))
    return result


class Deploy(torch.nn.Module):
    """A self-contained state + command -> joint targets graph, with no teacher."""

    def __init__(self, p):
        super().__init__()
        self.actor = p.adapter
        self.slow = getattr(p, "slow", None)
        self.decoder = p.net.latent_decoder
        self.scale = p.scale
        self.offset = p.offset

    def forward(self, x, r, v, w, cmd):
        from tensordict import TensorDict

        obs = sense(x, r, v, w, torch.zeros_like(x[:, 0, 0]), anchor_body_index=9)
        a = cmd[:, 0] - calc_heading(r[:, 9], True)
        sp = cmd[:, 1] / 2.75
        goal = torch.stack([torch.cos(a) * sp, torch.sin(a) * sp, 2 * sp - 1], 1)
        codes = running_codes(self.actor, self.slow, obs, goal)
        td = TensorDict({"max_coords_obs": obs}, batch_size=[x.shape[0]], device="cuda")
        return self.offset + self.scale * self.decoder.decode(td, codes)


@torch.no_grad()
def export(p, folder):
    import onnxruntime as ort

    b = Bank(8)
    graph = Deploy(p).eval()
    keys = [
        "body_pos",
        "body_rot_xyzw",
        "body_vel",
        "body_ang_vel",
        "heading_rad_speed_mps",
    ]
    raw = b.raw()
    ex = tuple(map(tensor, (*raw, np.tile([0, 2.75], (8, 1)))))
    path = folder / "steering.onnx"
    temp = folder / "writing.onnx"
    with warnings.catch_warnings():
        warnings.simplefilter("ignore")
        torch.onnx.export(
            graph,
            ex,
            temp,
            opset_version=18,
            input_names=keys,
            output_names=["joint_pos_targets"],
            dynamic_axes={k: {0: "athletes"} for k in keys + ["joint_pos_targets"]},
            dynamo=False,
        )
    b.close()
    options = ort.SessionOptions()
    options.intra_op_num_threads = 3
    session = ort.InferenceSession(
        str(temp), sess_options=options, providers=["CPUExecutionProvider"]
    )
    diff = 0
    for n in [1, 14]:
        b = Bank(n)
        for i in range(100):
            cmd = np.stack(
                [np.linspace(-0.6, 0.6, n) * (i >= 36), np.linspace(2.4, 2.8, n)],
                axis=1,
            )
            raw = b.raw()
            u = p.act(*observe(raw, cmd)).cpu().numpy()
            y = session.run(
                None,
                {
                    k: np.ascontiguousarray(v, dtype="f")
                    for k, v in zip(keys, (*raw, cmd))
                },
            )[0]
            if not np.isfinite(y).all() or y.shape != (n, 52):
                raise ValueError("Invalid output")
            diff = max(diff, float(np.max(abs(u - y))))
            b.step(y)
        print(n, "end heights", b.raw()[0][:, 0, 2].round(2))
        b.close()
    if diff > 1e-3:
        raise ValueError(f"ONNX parity failure {diff}")
    temp.replace(path)
    put(
        folder / "onnx.json",
        dict(max_abs_error=diff, inputs=keys, steps=100, batches=[1, 14]),
    )
    print("ONNX verified", diff)


@torch.no_grad()
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run")
    ap.add_argument("--seed", type=int, default=7081)
    args = ap.parse_args()
    folder = RUNS / args.run
    if folder.parent.resolve() != RUNS.resolve():
        raise ValueError("Expected a local run id")
    torch.set_float32_matmul_precision("high")
    import fcntl

    lock = (RUNS / ".worker").open("a")
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    p, step = load(folder)
    print("Loaded", folder.name, step)
    challenge(p, folder, args.seed)
    if isinstance(p, Fast):
        export(p, folder)


if __name__ == "__main__":
    main()
