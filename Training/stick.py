"""Shared Gen 5.5 stick mapping, command feedback and training trajectories."""

import math
from pathlib import Path

import numpy as np
import torch

ROOT = Path(__file__).resolve().parent
RUN = ROOT / "runs/gen5-5"
HZ = 30
T = 10 * HZ
CAP = 5.33
STICK = [0.10, 0.15, 0.25, 0.50, 0.75, 1.0]
SPEED = [0, 1, 1.75, 3.5, 4.75, 6]
PHASES = [
    "Hold a pace",
    "Accelerate and ease off",
    "Brake and restart",
    "Variable stick pressure",
    "Curves and small corrections",
    "Cuts and reversals",
]
# Perturbation scales for local speed corrections, tracking and steering.
SIGMA = np.array(
    [
        0.05,
        0.07,
        0.09,
        0.12,
        0.11,
        0.085,
        0.04,
        0.10,
        0.08,
        0.07,
        0.14,
        0.12,
        0.06,
        0.09,
    ],
    np.float32,
)
# Decoder residuals for braking, pushing off, and changing heading.
SIGMA = np.concatenate((SIGMA, np.full(120, 0.11, "f")))


def command(forward, right, trigger):
    """Field coordinates. UE right is negative MuJoCo y. One circular deadzone."""
    length = np.hypot(forward, right)
    fraction = np.clip(trigger, 0, 1)
    speed = np.minimum(np.interp(length, STICK, SPEED), 5.0)
    speed += (
        fraction
        * np.minimum(1, length)
        * (CAP - 5.0)
        * np.clip((length - 0.75) * 4, 0, 1)
    )
    return np.stack((np.arctan2(-np.asarray(right), forward), speed), axis=-1).astype(
        "f"
    )


def sticks(speed, heading=0):
    radius = np.where(speed > 5.0, 1.0, np.interp(speed, SPEED, STICK))
    radius = np.where(speed <= 0, 0.0, radius)
    return np.stack(
        (
            radius * np.cos(heading),
            -radius * np.sin(heading),
            np.clip((speed - 5.0) / (CAP - 5.0), 0, 1),
        ),
        axis=-1,
    )


def scenarios(phase, rng=None):
    """8 ten-second physical stick traces. Evaluation uses fixed, unseen commands."""
    t = np.arange(T) / HZ
    traces = []
    for i in range(8):
        sign = (-1) ** i
        a = np.zeros_like(t)
        v = np.full_like(t, [3.85, 3.95, 4.05, 4.15, 4.25, 4.35, 4.5, 5.33][i])
        if phase == 1:
            # Up and down steps, ramps, and recovery from a pace mismatch.
            low = 2.6 + 0.21 * i
            high = 5.33 - 0.06 * i
            if i % 2:
                low, high = high, low
            v = np.interp(
                t,
                [0, 3, 3 + (0.05 if i % 4 < 2 else 2), 7, 7.4, 10],
                [low, low, high, high, 3.6, 3.6],
            )
        if phase == 2:
            v = np.where(t < 3.5, 2.5 + i * 0.4, np.where(t < 6.5, 0, 4.6 - i * 0.32))
            if i % 2:
                v[t >= 8.7] = 0
        if phase == 3:
            src = rng if rng is not None else np.random.default_rng(255 + i)
            v = src.choice([0.0, 1.0, 1.75, 2.6, 3.5, 4.75, 5.0, 5.33], size=4)[
                np.minimum((t / 2.5).astype(int), 3)
            ]
            v = np.clip(v + 0.26 * np.sin(3 * t + i), 0, CAP)
        if phase == 4:
            v = np.full_like(t, 2.8 + 0.32 * i)
            a = (
                sign
                * (0.22 + 0.07 * i)
                * np.sin(np.maximum(t - 1, 0) * (0.7 + 0.1 * i))
            )
        if phase == 5:
            v = np.full_like(t, 2.5 + 0.36 * i)
            a = np.where(
                t < 3,
                0,
                np.where(
                    t < 6,
                    sign * [0.45, 0.69, 0.85, 1.0, 1.25, 1.55, 2.3, math.pi][i],
                    -0.35 * sign,
                ),
            )
            v[(t > 7.8) & (t < 8.5)] = 0
        if rng is not None:
            shift = rng.uniform(-0.3, 0.3)
            clock = np.clip(np.arange(T) + round(shift * HZ), 0, T - 1)
            v = np.clip(v[clock] * rng.uniform(0.92, 1.05), 0, CAP)
            a = a[clock] * rng.uniform(0.8, 1.15)
        traces.append(sticks(v, a))
    return np.stack(traces, axis=1).astype("f")


def targets(phase, rng=None):
    pad = scenarios(phase, rng)
    return command(*np.moveaxis(pad, 2, 0))


class Driver:
    """Bounded feedback policy over the frozen Gen 5 motor network.

    Inputs include filtered horizontal velocity and current stick intent. Output
    is a motion request only. No root, body or foot transforms are assigned.
    """

    def __init__(self, params):
        if params.shape[1] == 14:
            params = torch.nn.functional.pad(params, (0, 120))
        self.weights = params
        self.restart = params.new_zeros(len(params))
        self.motor = params.new_zeros((len(params), 40))
        self.knots = params.new_tensor([1.0, 2.0, 3.0, 3.8, 4.3, 4.75, 5.33])
        self.widths = params.new_tensor([1.0, 1.0, 1.0, 0.7, 0.52, 0.5, 0.58])
        self.velocity = params.new_zeros((len(params), 2))
        self.yaw = params.new_zeros(len(params))
        self.last = params.new_zeros(len(params))

    def step(self, target, root_velocity):
        w = self.weights
        self.velocity.lerp_(root_velocity[:, :2], 0.17)
        angle, speed = target.unbind(1)
        active = speed > 0
        delta = angle - self.yaw
        turn = torch.atan2(delta.sin(), delta.cos())
        effort = self.velocity.norm(dim=1)
        turn_rate = (4.0 + w[:, 10].tanh() * 2.0) / (1 + 0.34 * effort)
        self.yaw += torch.where(
            active, turn.clamp(-turn_rate / HZ, turn_rate / HZ), 0.0
        )
        c, s = self.yaw.cos(), self.yaw.sin()
        vx, vy = self.velocity.unbind(1)
        along = c * vx + s * vy
        cross = c * vy - s * vx
        error = speed - along
        # Linear hat functions in speed localize learning to nearby gaits.
        phi = (1 - (speed[:, None] - self.knots).abs() / self.widths).relu()
        bias = (phi * w[:, :7]).sum(1) / phi.sum(1).clamp_min(1.0)
        feedback = (
            w[:, 7] * error.tanh()
            + w[:, 8] * (-error).relu().tanh()
            + w[:, 9] * (self.last - speed).tanh()
        )
        slowdown = (turn.abs() - 0.25).relu() * (0.68 + 0.3 * w[:, 11].tanh())
        request = (speed + bias + feedback - slowdown).clamp(0, CAP)
        heading = self.yaw - w[:, 12] * cross.tanh() + w[:, 13] * turn.tanh()
        # Only modify the decoder during the relevant maneuver. Each response
        # fades out with the measured state or time since the stick changed.
        releasing = (~active).float()
        braking = releasing * (effort / 2.5).clamp(0, 1)
        self.restart = torch.where(active, (self.restart - 1 / (HZ * 1.25)).relu(), 1.0)
        launching = active.float() * self.restart * (error / 2).clamp(0, 1)
        cutting = active.float() * (turn / 0.75).clamp(-1, 1)
        self.motor = (
            braking[:, None] * w[:, 14:54]
            + launching[:, None] * w[:, 54:94]
            + cutting[:, None] * w[:, 94:134]
        ).clamp(-0.7, 0.7)
        self.last = speed
        return torch.stack((heading, torch.where(active, request, 0.0)), 1)


def load_runner(path, device):
    import copy

    import athlete

    athlete.DEVICE = device
    from drills import Fast, nn

    ck = torch.load(path, map_location="cpu", weights_only=True)
    if ck["mode"] != "fast" or ck["prior"] != athlete.SHA:
        raise ValueError("Wrong Gen 5 foundation")
    p = Fast(athlete.model())
    p.adapter = (
        nn.Sequential(
            nn.Linear(796, 384),
            nn.SiLU(),
            nn.Linear(384, 256),
            nn.SiLU(),
            nn.Linear(256, 40),
            nn.Tanh(),
        )
        .to(device)
        .eval()
    )
    p.adapter.load_state_dict(ck["weights"])
    p.slow = copy.deepcopy(p.adapter)
    p.slow.load_state_dict(ck["slow"])
    return p, ck["round"]
