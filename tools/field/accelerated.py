"""Optional fixed-shape CUDA graphs for the live FP32 SOMA controller."""

import hashlib
import os
from pathlib import Path
import numpy as np
import onnxruntime as ort

from field import CACHE, OUTPUT

MODEL = CACHE / "unified_pipeline.onnx"
TARGET = ["joint_pos_targets"]


def artifact():
    # Do not reuse a graph prepared for a different checkpoint or rewrite.
    h = hashlib.sha256(Path(__file__).read_bytes())
    h.update(Path(__file__).with_name("prepare-graphs.py").read_bytes())
    with MODEL.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return OUTPUT / "graphs" / (h.hexdigest() + ".onnx")


class Capture:
    """One serial worker owns the session and keeps all device addresses stable."""

    def __init__(self, path, n):
        opt = ort.SessionOptions()
        opt.intra_op_num_threads = opt.inter_op_num_threads = 1
        opt.log_severity_level = 3
        opt.add_free_dimension_override_by_name("batch_size", n)
        self.session = ort.InferenceSession(
            str(path),
            opt,
            providers=[("CUDAExecutionProvider", {"enable_cuda_graph": "1"})],
        )
        if self.session.get_providers()[0] != "CUDAExecutionProvider":
            raise RuntimeError("graph capture unavailable")
        self.io = self.session.io_binding()
        # The graph retains these addresses. Pack all observations into a
        # single upload to avoid nine synchronous copies per policy tick.
        layout = []
        size = 0
        for x in self.session.get_inputs():
            shape = (n, *x.shape[1:])
            length = int(np.prod(shape))
            layout.append((x.name, shape, size, length))
            size += (length+63)//64*64  # 256-byte aligned CUDA pointers
        self.host = np.zeros(size, np.float32)
        self.device = ort.OrtValue.ortvalue_from_numpy(self.host, "cuda", 0)
        self.seed = {}
        for name, shape, offset, length in layout:
            arr = self.host[offset:offset+length].reshape(shape)
            if name.endswith("_rot"):
                arr[..., 3] = 1.0
            self.seed[name] = arr
            self.io.bind_input(name, "cuda", 0, np.float32, shape,
                               self.device.data_ptr()+4*offset)
        self.out = ort.OrtValue.ortvalue_from_shape_and_type(
            (n, 52), np.float32, "cuda", 0
        )
        self.io.bind_ortvalue_output(TARGET[0], self.out)
        self.infer(self.seed)

    def infer(self, obs):
        if obs is not self.seed:
            for name, value in self.seed.items():
                np.copyto(value, obs[name])
        self.device.update_inplace(self.host)
        self.session.run_with_iobinding(self.io)
        return self.out.numpy()


class Graphs:
    def __init__(self, original, path):
        self.original = original
        self.graphs = {}
        for n in (1, 2, 3, 6, 10, 14, 16):
            capture = Capture(path, n)
            # Exercise graph replay with changed inputs before accepting it.
            obs = capture.seed
            obs["current_rigid_body_pos"][:, :, 2] = 1.0
            obs["mimic_future_pos"][:, :, :, 2] = 1.1
            ref = original.run(TARGET, obs)[0]
            np.testing.assert_allclose(
                capture.infer(obs), ref, atol=2e-5, rtol=2e-5, equal_nan=False
            )
            self.graphs[n] = capture

    def run(self, keys, obs):
        n = len(obs["current_ground_heights"])
        # Round up to the next warmed batch. Inactive rows never feed
        # a live body. The network has no operations between batch rows.
        size = next((k for k in self.graphs if k >= n), n)
        if keys == TARGET and size in self.graphs:
            try:
                graph = self.graphs[size]
                if size == n:
                    return [graph.infer(obs)]
                for name, row in obs.items():
                    graph.seed[name][:n] = row
                return [graph.infer(graph.seed)[:n]]
            except Exception as exc:
                print("Disabling CUDA graph", size, str(exc)[:200], flush=True)
                del self.graphs[size]
        return self.original.run(keys, obs)


def accelerate(net):
    if (
        os.getenv("RUSH_GRAPHS") == "0"
        or net.get_providers()[0] != "CUDAExecutionProvider"
    ):
        return net
    try:
        path = artifact()
        if path.is_file():
            result = Graphs(net, path)
            print("SOMA CUDA graphs ready", tuple(result.graphs), flush=True)
            return result
        print(
            "No graph cache. Run tools/field/prepare-graphs.py to enable it.",
            flush=True,
        )
    except Exception as exc:
        print("Using original ONNX session:", str(exc)[:300], flush=True)
    return net
