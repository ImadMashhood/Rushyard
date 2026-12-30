"""Replay controller inputs, compare motor targets and stress independent slots."""

import argparse
import time
import mujoco as mj
import numpy as np
from accelerated import Graphs, artifact
from contact import Pair, WIDTH
from field import engine
from recovery import RecoveryPool
from single import Single
from test_coverage_pressure import poses


def scan_test():
    sim = Single(None, match=True)
    if not sim.scanner:
        raise RuntimeError("Build fast_scan.py before comparing native filters")
    count = 0
    for gap in (0.15, 0.21, 0.32, 0.46, 0.72):
        sim.reset(
            poses(gap, gap), np.zeros((2, 2)), 1 / 60, False, np.array([1.0, 0.0])
        )
        for _ in range(96):
            mj.mj_step(sim.m, sim.d)
            ids, mask = sim.scanner.read(sim.m, sim.d)
            scanner = sim.scanner
            sim.scanner = None
            old = [(a, b, tuple(p)) for a, b, p in sim.touches()]
            sim.scanner = scanner
            new = [(a, b, tuple(p)) for a, b, p in sim.scanned_touches(ids)]
            assert new == old
            expect = 0
            for c in sim.d.contact:
                if 0 in c.geom and c.dist <= 0:
                    j = sim.body[max(c.geom)]
                    if (j - 1) % 53 + 1 in sim.ground:
                        expect |= 1 << ((j - 1) // 53)
            assert mask == expect
            count += len(ids)
    assert count > 0
    print("480 native scans matched, including", count, "cross-body patches")


def policy_test(ref, opt):
    rng = np.random.RandomState(28)

    class Compare:
        def __init__(self):
            self.errors = []
            self.reduced = []
            self.times = []

        def run(self, keys, obs):
            start = time.perf_counter()
            original = ref.run(keys, obs)[0]
            middle = time.perf_counter()
            fast = opt.run(keys, obs)[0]
            end = time.perf_counter()
            self.times.append([(middle - start) * 1000, (end - middle) * 1000])
            self.errors.append(np.max(np.abs(original - fast)))
            # Evaluate loss of precision in transport without changing weights.
            low = opt.run(
                keys,
                {k: x.astype(np.float16).astype(np.float32) for k, x in obs.items()},
            )[0]
            self.reduced.append(np.max(np.abs(original - low)))
            return [original]

    for count in (2, 1):
        log = Compare()
        p = Pair(log)
        for _ in range(5):
            seed = np.zeros((2, 2, WIDTH))
            seed[..., 2] = 1.05
            seed[:, 1, 0] = 1.0
            seed[..., 6::4] = 1.0
            seed[..., 3:] += rng.randn(*seed[..., 3:].shape) * 0.04
            p.reset(seed, rng.randn(2, 2) * 2, 1 / 60, False, np.array([1.0, 0.0]))
            p.disabled[count:] = True
            for _ in range(30):
                p.predict()
                mj.mj_step(p.m, p.d, nstep=8)
        print(
            count,
            "bodies, median ms (original, graph)",
            np.median(log.times, axis=0),
            "max motor difference rad",
            np.max(log.errors),
            "FP16 input difference",
            np.max(log.reduced),
        )
        assert count in opt.graphs and np.max(log.errors) < 0.001


def row_test(ref, opt):
    # Mix different poses and vary the batch in both directions so stale
    # padded rows or a wrong athlete-to-output mapping cannot go unnoticed.
    rng = np.random.default_rng(305)
    sim = Pair(ref)
    sim.reset(poses(0.9, 0.8), np.zeros((2, 2)), 1 / 60, False, np.array([1.0, 0.0]))
    _, inputs = sim.observations(None)
    worst = 0.0
    for n in (16, 15, 14, 5, 2, 9, 4, 7, 3, 13, 1, 6, 10, 11, 12, 8):
        obs = {
            k: np.ascontiguousarray(v[np.arange(n) % 2], dtype=np.float32)
            for k, v in inputs.items()
        }
        obs["current_rigid_body_vel"] += rng.normal(
            size=obs["current_rigid_body_vel"].shape
        )
        keys = ["joint_pos_targets"]
        a = ref.run(keys, obs)[0]
        b = opt.run(keys, obs)[0]
        assert np.isfinite(b).all() and b.shape == a.shape
        worst = max(worst, float(np.max(np.abs(a - b))))
    print("Batch sizes 1-16, maximum motor difference in radians", worst)
    assert set(opt.graphs) == {1, 2, 3, 6, 10, 14, 16} and worst < 0.001


def rate_test():
    # Offline only. Compare the same release and fixed motor targets at both
    # rates. No timestep change is made in practice.
    sim = Pair(None)
    paths = []
    for hz in (480, 240):
        tracks = []
        sim.m.opt.timestep = 1 / hz
        for speed in (2.0, 4.0, 6.0, 8.0):
            sim.reset(
                poses(3.0, 3.0),
                np.array([[speed, 0.0], [0.0, 0.0]]),
                1 / 60,
                False,
                np.array([1.0, 0.0]),
            )
            sim.d.qvel[2:6] = [-1.0, 0.5, 3.0, 0.6]
            sim.d.ctrl[:] = sim.d.actuator_length
            sim.m.actuator_gainprm[:] = 0.0
            sim.m.actuator_biasprm[:, :2] = 0.0
            sim.m.actuator_biasprm[:, 2] *= 0.15
            trace = []
            for _ in range(90):
                mj.mj_step(sim.m, sim.d, nstep=hz // 60)
                mj.mj_kinematics(sim.m, sim.d)
                trace.append(sim.d.xpos[[1, 17, 44, 52]].copy())
            tracks.append(trace)
        paths.append(np.array(tracks))
    print(
        "480 vs 240 Hz, peak displacement in meters (hip, head, feet)",
        np.max(np.linalg.norm(paths[0] - paths[1], axis=-1), axis=(0, 1)),
    )


def batch_test(net):
    class Counter:
        def __init__(self):
            self.rows = []

        def run(self, keys, obs):
            self.rows.append(len(obs["current_ground_heights"]))
            return net.run(keys, obs)

    wrapped = Counter()
    pool = RecoveryPool(wrapped, reserve=16)
    commands = np.zeros((16, 7 + 2 * WIDTH), dtype="<f4")
    commands[:, 0] = 6
    commands[:, 1] = np.arange(16)
    commands[:, 3] = np.linspace(1, 7, 16)
    commands[:, 5] = 1 / 60
    commands[:, 6] = 42
    commands[:, 7:] = poses(1.0, 1.0)[:, 0].ravel()
    for n in (1, 2, 3, 7, 14, 16):
        elapsed = []
        wrapped.rows.clear()
        for tick in range(1, 25):
            commands[:, 2] = int(tick == 1)
            start = time.perf_counter()
            out = pool.batch(commands[:n])
            elapsed.append(1000 * (time.perf_counter() - start))
            assert np.array_equal(out[:, 0], np.arange(n)) and (out[:, 1] == tick).all()
            assert np.isfinite(out).all() and out.shape == (n, 93)
        assert wrapped.rows == [n] * 13, wrapped.rows
        print(
            n,
            "recoveries, 13 shared evaluations in 24 ticks, median/p95 ms",
            np.percentile(elapsed, [50, 95]),
        )


def pileup_test(net):
    """Exercise the switch to fewer substeps and reuse each slot after rising."""
    pool = RecoveryPool(net, reserve=16)
    for n in (2, 5, 9, 14, 16):
        commands = np.zeros((n, 7+2*WIDTH), dtype="<f4")
        commands[:, 0] = 6
        commands[:, 1] = np.arange(n)
        commands[:, 3] = np.linspace(1, 7, n)
        commands[:, 5] = 1/60
        commands[:, 6] = 45
        commands[:, 7:] = poses(1., 1.)[:, 0].ravel()
        elapsed = []
        reduced = False
        for tick in range(260):
            commands[:, 2] = int(tick == 0)
            begin = time.perf_counter()
            result = pool.batch(commands)
            elapsed.append((time.perf_counter()-begin)*1000)
            assert np.isfinite(result).all()
            assert np.array_equal(result[:, 0], commands[:, 1])
            for actor in pool.active.values():
                if not tick:
                    assert actor.m.opt.timestep == 1/480
                reduced |= bool(actor.half_steps)
            complete = result[:, 4] > 0
            assert (result[complete, 8] > .78).all(), "did not rise"
            commands = commands[~complete]
            if not len(commands):
                break
        assert reduced == (n >= 3)
        assert not pool.active and len(pool.free) == 16
        print(n, "fall to stand, median/p95/p99 ms", np.percentile(elapsed[4:], [50, 95, 99]))


if __name__ == "__main__":
    args = argparse.ArgumentParser()
    args.add_argument("--cpu", action="store_true")
    args.add_argument("--pileup", action="store_true")
    flags = args.parse_args()
    cpu = flags.cpu
    scan_test()
    rate_test()
    net = engine(not cpu)
    if not cpu:
        fast = Graphs(net, artifact())
        policy_test(net, fast)
        row_test(net, fast)
        net = fast
    batch_test(net)
    if flags.pileup:
        pileup_test(net)
