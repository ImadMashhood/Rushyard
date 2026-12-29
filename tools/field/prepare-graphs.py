"""Prepare a local capture-compatible copy of the FP32 policy. Requires onnx."""

import os
import tempfile
from pathlib import Path
from accelerated import artifact, MODEL
import numpy as np, onnx
from onnx import helper as h, numpy_helper as nh


def optimize(m):
    nodes = []

    def const(x):
        name = "constant_" + str(x)
        if name not in constants:
            m.graph.initializer.append(nh.from_array(np.array(x, np.float32), name))
            constants.add(name)
        return name

    constants = set()
    for n in m.graph.node:
        if n.op_type != "Atan":
            nodes.append(n)
            continue
        x = n.input[0]

        def op(key, *args, out=None):
            name = out or "ry_" + str(len(nodes))
            nodes.append(
                h.make_node(
                    key,
                    [const(a) if isinstance(a, (int, float)) else a for a in args],
                    [name],
                )
            )
            return name

        # Range reduction to [-tan(pi/8),tan(pi/8)] before polynomial.
        a = op("Abs", x)
        b = op("Where", op("Greater", a, 1), op("Div", 1, op("Max", a, 1)), a)
        high = op("Greater", b, 0.41421356)
        t = op("Where", high, op("Div", op("Sub", b, 1), op("Add", b, 1)), b)
        s = op("Mul", t, t)
        poly = 1 / 17
        for i in range(7, -1, -1):
            poly = op("Add", (-1) ** i / (2 * i + 1), op("Mul", s, poly))
        y = op("Add", op("Where", high, np.pi / 4, 0), op("Mul", t, poly))
        y = op("Where", op("Greater", a, 1), op("Sub", np.pi / 2, y), y)
        op("Where", op("Less", x, 0), op("Neg", y), y, out=n.output[0])
    m.graph.ClearField("node")
    m.graph.node.extend(nodes)
    return m


if __name__ == "__main__":
    out = artifact()
    out.parent.mkdir(exist_ok=True, parents=True)
    model = optimize(onnx.load(MODEL))
    onnx.checker.check_model(model)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        path = Path(tmp) / "capture.onnx"
        onnx.save(model, path)
        os.replace(path, out)
    print(out)
