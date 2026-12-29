"""Compare the same 480 Hz SOMA physics and recorded controls. No optimizer."""

import json
import time

import numpy as np

from physics import BASE, Bank
from turf import set_grip


def controls():
    import onnxruntime as ort

    cfg = ort.SessionOptions()
    cfg.intra_op_num_threads = 2
    actor = ort.InferenceSession(
        str(BASE / "releases/steering-01/steering.onnx"),
        cfg,
        providers=["CPUExecutionProvider"],
    )
    b = Bank(1)
    set_grip(b.m)
    b.reset()
    recorded = []
    for i in range(90):
        x = (*b.raw(), np.array([[0, 3.5]]))
        u = actor.run(
            None, {k.name: v.astype("f") for k, v in zip(actor.get_inputs(), x)}
        )[0]
        b.step(u)
        recorded.append(u[0])
    b.close()
    return np.stack(recorded)


def cpu(n, actions):
    b = Bank(n)
    set_grip(b.m)
    b.reset()
    t = time.perf_counter()
    for u in actions:
        b.step(np.broadcast_to(u, (n, 52)))
    dt = time.perf_counter() - t
    point = b.ds[0].qpos[:3].tolist()
    b.close()
    return {
        "backend": "CPU",
        "lanes": n,
        "decisions_per_s": round(len(actions) * n / dt, 1),
        "end": point,
    }


def gpu(n, actions):
    import mujoco_warp as mw
    import warp as wp

    wp.init()
    b = Bank(1)
    set_grip(b.m)
    b.reset()
    m = mw.put_model(b.m)

    def create():
        return mw.put_data(b.m, b.ds[0], nworld=n, nconmax=64, njmax=600)

    d = create()
    seq = wp.array(
        np.broadcast_to(actions[:, None], (len(actions), n, 52)).copy(),
        dtype=wp.float32,
    )
    wp.copy(d.ctrl, seq[0])
    mw.step(m, d)
    mw.fwd_position(m, d)
    mw.fwd_velocity(m, d)
    wp.synchronize()
    d = create()
    with wp.ScopedCapture() as cap:
        mw.step(m, d)
    with wp.ScopedCapture() as observe:
        mw.fwd_position(m, d)
        mw.fwd_velocity(m, d)
    wp.synchronize()
    t = time.perf_counter()
    for i in range(len(actions)):
        wp.copy(d.ctrl, seq[i])
        for _ in range(16):
            wp.capture_launch(cap.graph)
        wp.capture_launch(observe.graph)
    wp.synchronize()
    dt = time.perf_counter() - t
    pos = d.qpos.numpy()
    b.close()
    return {
        "backend": "Warp",
        "lanes": n,
        "decisions_per_s": round(len(actions) * n / dt, 1),
        "end": pos[0, :3].tolist(),
        "finite": bool(np.isfinite(pos).all()),
    }


if __name__ == "__main__":
    actions = controls()
    rows = []

    def report(x):
        rows.append(x)
        print("RESULT", x, flush=True)
        (BASE / "warp_bench.json").write_text(json.dumps(rows, indent=2))

    for n in (6, 8, 12, 24, 32):
        report(cpu(n, actions))
    for n in (32, 64, 128, 256, 512):
        report(gpu(n, actions))
