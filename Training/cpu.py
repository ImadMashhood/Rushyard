"""No torch, no CUDA, no teacher. Drive independent bodies with the exported policy."""

import numpy as np
import onnxruntime as ort
from physics import Bank, BASE
import time, sys


def verify(folder):
    opt = ort.SessionOptions()
    opt.intra_op_num_threads = 3
    session = ort.InferenceSession(
        str(folder / "steering.onnx"),
        sess_options=opt,
        providers=["CPUExecutionProvider"],
    )
    assert session.get_providers() == ["CPUExecutionProvider"]
    keys = [i.name for i in session.get_inputs()]
    assert keys == [
        "body_pos",
        "body_rot_xyzw",
        "body_vel",
        "body_ang_vel",
        "heading_rad_speed_mps",
    ]
    b = Bank(14)
    latency = []
    roots = []
    for t in range(138):
        start = time.monotonic()
        raw = b.raw()
        roots.append(raw[0][:, 0])
        cmd = np.stack(
            [np.linspace(-0.65, 0.65, b.n) * (t >= 42), np.full(b.n, 2.75)], 1
        )
        cmd[0] = 0
        inputs = {
            k: np.ascontiguousarray(x, dtype="f") for k, x in zip(keys, (*raw, cmd))
        }
        y = session.run(None, inputs)[0]
        b.step(y, (np.arange(b.n) % 2) * 160 * (62 <= t < 65))
        latency.append((time.monotonic() - start) * 1000)
    b.close()
    roots = np.array(roots)
    print(
        "CPU provider, 14 separate worlds, 138 decisions. Median ms including physics",
        round(float(np.median(latency[8:])), 2),
    )
    print("Stayed up", int((roots[:, :, 2].min(0) > 0.6).sum()), "of 14")
    print("Final XY in meters", roots[-1, :, :2].round(2))
    assert np.isfinite(roots).all() and np.linalg.norm(roots[-1, 0, :2]) < 0.45
    assert roots[-1, 1, 1] < -0.45 and roots[-1, -1, 1] > 0.45
    assert "torch" not in sys.modules


if __name__ == "__main__":
    verify(BASE / "releases/steering-01")
