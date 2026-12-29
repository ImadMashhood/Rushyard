"""Local 30 Hz controller test. Unreal owns the clock and renders the physical body."""

import argparse
import json
import socket
import struct
from collections import deque
from pathlib import Path

import numpy as np
import torch
from athlete import BONES, Bank, observe, tensor
from stick import HZ, RUN, Driver, command, load_runner
from turf import set_grip

PACKET = struct.Struct("<3i3f")
MAGIC = 0x41464435
BODIES = np.asarray(BONES) + 1


class Runner:
    def __init__(self):
        self.net, self.parent = load_runner(RUN / "foundation.pt", "cpu")
        self.b = Bank(1)
        set_grip(self.b.m)
        self.reset()

    def reset(self):
        state = json.loads((RUN / "progress.json").read_text())
        if self.parent != state["parentRound"]:
            raise ValueError("Wrong foundation")
        self.driver = Driver(tensor([state["best"]]))
        self.round = state["bestRound"]
        self.b.reset()
        self.tick = self.done = self.speed = self.goal = 0
        self.track = deque([self.b.ds[0].xpos[1, :2].copy()], maxlen=16)
        print("Ready with round", self.round)

    @torch.no_grad()
    def step(self, forward, right, trigger):
        if self.done:
            return
        target = command(forward, right, trigger)
        self.goal = target[1]
        if not self.tick and not self.goal:
            return
        raw = self.b.raw()
        goal = self.driver.step(tensor(target[None]), tensor(raw[2][:, 0]))
        o, g = observe(raw, goal)
        codes = self.net.predict(o, g) + self.driver.motor
        self.b.step(self.net.decode(o, codes).numpy())
        self.tick += 1
        x, y, z = self.b.ds[0].xpos[1]
        self.track.append(np.array([x, y]))
        self.speed = (
            np.linalg.norm(self.track[-1] - self.track[0]) * HZ / (len(self.track) - 1)
        )
        if z <= 0.6:
            self.done = 1
        elif not -5.5 <= x + 5 <= 65.5 or abs(y) > 18:
            self.done = 2

    def frame(self):
        buf = np.zeros(14 * 23 * 7 + 12, "<f4")
        buf[[0, 1, 4, 8, 10, 11]] = [
            self.tick,
            self.done,
            self.round,
            bool(self.done),
            self.speed,
            self.goal,
        ]
        d = self.b.ds[0]
        pose = buf[12:].reshape(14, 23, 7)[3]
        pose[:, :3] = d.xpos[BODIES]
        pose[:, 0] -= 20
        pose[:, 3:] = d.xquat[BODIES]
        return buf.tobytes()


def serve(port_file):
    runner = Runner()
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.bind(("127.0.0.1", 0))
            port_file.write_text(str(sock.getsockname()[1]))
            peer = None
            last = -1
            while True:
                data, addr = sock.recvfrom(1024)
                if len(data) != PACKET.size or peer not in (None, addr):
                    continue
                magic, seq, action, *axes = PACKET.unpack(data)
                if (
                    magic != MAGIC
                    or action not in (0, 1)
                    or seq < last
                    or not np.isfinite(axes).all()
                ):
                    continue
                if seq != last:
                    if action == 0:
                        runner.reset()
                    else:
                        runner.step(*np.clip(axes, -1, 1))
                    response = struct.pack("<i", seq) + runner.frame()
                    last, peer = seq, addr
                sock.sendto(response, addr)
    finally:
        runner.b.close()


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port-file", type=Path, required=True)
    serve(ap.parse_args().port_file)
