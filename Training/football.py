"""Post-running drills. Paired parameter search on small corrections to the frozen runner.

All athletes in a lane share a MuJoCo world. Earlier drill controllers remain
available by name. A new controller inherits a copy, never a mutable alias.
"""

import copy
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor

import mujoco as mj
import numpy as np
import torch

from pathway import PLAN
from physics import FIELD, START
from turf import CLEAT

HANDS = [26, 36]
FEATURES = 22
TRIALS = 8
TICKS = 150
CARRY = {
    "Carry",
    "Protect",
    "Switch hands",
    "Handoff",
    "Run through contact",
    "Power runner",
    "Seven-on-seven run",
}
RECEIVE = {"Reach", "Jump catch", "Contested catch", "Land with ball", "Speed receiver"}
PASS = {
    "Release",
    "Scramble",
    "Throw under pressure",
    "Throw in contact",
    "Seven-on-seven pass",
}
DEFEND = {
    "Wrap",
    "High tackle",
    "Low tackle",
    "Dive",
    "Pursuit",
    "Power tackle",
    "Open field",
    "Two defenders",
    "Pileup",
}
RUSH = {"Bull rush", "Swim", "Rip", "Spin rush", "Live rush"}
BLOCK = {
    "Engage",
    "Pass protection",
    "Run block",
    "Drive block",
    "Mirror",
    "Heavy lineman",
}
SOLO = {
    "Carry",
    "Protect",
    "Switch hands",
    "Absorb",
    "Reach",
    "Jump catch",
    "Land with ball",
    "Speed receiver",
    "Scramble",
    "Release",
}


def actors(stage):
    gen, name, _ = PLAN[stage]
    if gen == 6 or name in SOLO:
        return 1
    if gen == 15:
        return 14
    return {"Two defenders": 3, "Pileup": 4}.get(name, 2)


def make_rig(count, name):
    root = ET.parse(FIELD / "one.xml").getroot()
    world = root.find("worldbody")
    world.remove(world.find("body[@name='projectile_0']"))
    root.remove(root.find("size"))
    root.remove(root.find("custom"))
    # Each copy has a free floating pelvis and its own 52 actuators.
    for j in range(1, count):
        for section in ("worldbody", "contact", "actuator"):
            parent = root.find(section)
            source = (
                [world.find("body")]
                if section == "worldbody"
                else list(parent)[: {"contact": 34, "actuator": 52}[section]]
            )
            for original in source:
                if original.tag == "geom":
                    continue
                item = copy.deepcopy(original)
                for tag in item.iter():
                    for k in ("name", "joint", "body1", "body2"):
                        if k in tag.attrib:
                            tag.set(k, f"{j}_" + tag.get(k))
                parent.append(item)
    ball = ET.SubElement(world, "body", name="football", pos="0 0 1")
    ET.SubElement(ball, "freejoint")
    ET.SubElement(
        ball,
        "geom",
        type="ellipsoid",
        size=".14 .086 .086",
        mass=".41",
        friction="1 .005 .0001",
    )
    eq = ET.SubElement(root, "equality")
    for j in range(count):
        for hand in ("RightHand", "LeftHand"):
            body = (f"{j}_" if j else "") + hand
            ET.SubElement(
                eq,
                "connect",
                body1=body,
                body2="football",
                anchor="0 0 0",
                active="false",
                solref=".012 1",
            )
    m = mj.MjModel.from_xml_string(ET.tostring(root, encoding="unicode"))
    with np.load(FIELD / "settings.npz") as cfg:
        for k, v in cfg.items():
            if hasattr(m.opt, k):
                setattr(m.opt, k, v.item() if not v.ndim else v)
            elif k.startswith("dof_"):
                getattr(m, k)[:-6] = np.tile(v[:58], count)
            elif k == "jnt_stiffness":
                m.jnt_stiffness[:-1] = np.tile(v[:53], count)
            elif k.startswith("actuator_"):
                getattr(m, k)[:] = np.concatenate([v] * count)
    m.opt.timestep = 1 / 480
    # Local offsets for palm-to-ball grip constraints. No grip outside reach.
    m.eq_data[:, 3:6] = [0.0, 0.0, -0.12]
    if name in ("Heavy lineman", "Power runner", "Speed receiver"):
        scale = {"Heavy lineman": 1.28, "Power runner": 1.15, "Speed receiver": 0.9}[
            name
        ]
        m.body_mass[1:54] *= scale
        m.body_inertia[1:54] *= scale
        mj.mj_setConst(m, mj.MjData(m))
    return m


def trajectory(name, speed, t, side):
    """Intent and facing for each agility drill, with mirrored trials."""
    if name == "Cut":
        return (side * 0.79 if t >= 52 else 0.0), speed, 0.0
    if name == "Juke":
        return (
            (side * (0.75 if 40 <= t < 63 else -0.75 if 63 <= t < 91 else 0)),
            speed,
            0.0,
        )
    if name == "Pivot":
        return (side * np.pi if t >= 60 else 0.0), speed, 0.0
    if name == "Shuffle":
        return side * np.pi / 2, speed, 0.0
    if name == "Backpedal":
        return np.pi, speed, 0.0
    if name == "Spin":
        return 0.0, speed, side * 2 * np.pi * np.clip((t - 48) / 38, 0, 1)
    return 0.0, speed, 0.0


class Arena:
    def __init__(self, level, n=TRIALS):
        self.level = level
        self.gen, self.name, self.speed = PLAN[level]
        self.n = n
        self.count = actors(level)
        self.m = m = make_rig(self.count, self.name)
        self.foot = np.isin((m.geom_bodyid - 1) % 53, [43, 44, 51, 52]) & (
            m.geom_bodyid > 0
        )
        m.geom_condim[self.foot] = 6
        self.ds = [mj.MjData(m) for _ in range(n)]
        self.pool = ThreadPoolExecutor(max_workers=min(n, 6))
        self.control = 1 if self.name in DEFEND | RUSH else 0
        self.others = self.count > 1
        self.ball_task = self.name in CARRY | PASS | RECEIVE or self.gen in (9, 13)
        self.ids = np.arange(self.count)
        self.starts = self.ids * 53 + 1

    def close(self):
        self.pool.shutdown()

    def reset(self, seed, grip):
        m = self.m
        m.geom_friction[self.foot] = CLEAT * grip
        rng = np.random.default_rng(seed)
        # Antithetic pairs share identical physical conditions during training.
        k = self.n // 2 if seed else self.n
        sides = (
            rng.choice([-1.0, 1.0], k)
            if seed
            else np.where(np.arange(k) % 2, 1.0, -1.0)
        )
        self.side = np.resize(sides, self.n)
        self.gap = np.resize(rng.uniform(0.0, 0.42, k), self.n)
        self.touch = np.full(self.n, np.nan)
        self.contact = np.zeros(self.n, bool)
        self.latch = np.zeros(self.n, bool)
        self.had_grip = np.zeros(self.n, bool)
        self.released = np.zeros(self.n, bool)
        self.owner = np.full(self.n, -1)
        self.caught = np.zeros(self.n, bool)
        self.drop = np.zeros(self.n, bool)
        self.hand = np.zeros(self.n, int)
        self.angle = np.zeros(self.n)
        self.initial_yaw = np.zeros(self.n)
        self.prev_yaw = np.zeros(self.n)
        self.scored = np.zeros(self.n, bool)
        self.event = np.zeros(self.n, bool)
        self.height = np.zeros(self.n)
        self.down = np.zeros(self.n, bool)
        self.ended_x = np.full(self.n, np.nan)
        for lane, d in enumerate(self.ds):
            mj.mj_resetData(m, d)
            for j in self.ids:
                q = d.qpos[59 * j : 59 * (j + 1)]
                q[:] = START[:59]
                d.qvel[58 * j : 58 * (j + 1)] = START[59:]
                if j:
                    q[:2] = [
                        3.4 + self.gap[lane],
                        self.side[lane] * (0.08 + self.gap[lane]),
                    ]
                    q[3:7] = [0, 0, 0, 1]
                    if self.gen in (8, 10) or self.name in BLOCK:
                        q[0] = 1.35 + self.gap[lane]
                    if self.name == "Pursuit":
                        q[:2] = [-0.7, 0.25 * self.side[lane]]
                        q[3:7] = START[3:7]
                    if self.name == "Handoff":
                        q[:2] = [0.1, -0.75]
                        q[3:7] = START[3:7]
                    if j >= 2:
                        q[0] += 1.4 * (j // 2)
                        q[1] = (-1 if j % 2 else 1) * 0.65
                if self.count == 14:
                    # Seven per team, facing across the line of scrimmage.
                    q[1] = [0, -1.25, 1.25, -3.0, 3.0, -5.0, 5.0][j // 2]
                    q[0] = (3.6 if j % 2 else 0.0) + (1 if j % 2 else -1) * (
                        0.4 if j > 1 else 0.0
                    )
                    if j % 2 == 0:
                        q[3:7] = START[3:7]
            d.qpos[-7:-4] = [-50, 0, 0.1]
            mj.mj_forward(m, d)
            if self.name in RECEIVE:
                d.qpos[-7:-4] = [4.4, -0.18 * self.side[lane], 1.45]
                d.qvel[-6:-3] = [-5.4, 0, 4.1 if self.name == "Jump catch" else 2.7]
            elif self.ball_task:
                d.qpos[-7:-4] = d.xpos[27] + [0.0, 0.0, 0.12]
                self.hold(lane, 0, 0)
            mj.mj_forward(m, d)

    def hold(self, lane, owner, hand):
        d = self.ds[lane]
        self.owner[lane] = owner
        self.hand[lane] = hand
        d.eq_active[:] = 0
        if owner >= 0:
            d.eq_active[2 * owner + hand] = 1

    def raw(self):
        rows = []
        for d in self.ds:
            end = 1 + 53 * self.count
            pos = d.xpos[1:end].reshape(-1, 53, 3)
            quat = d.xquat[1:end].reshape(-1, 53, 4)
            cv = d.cvel[1:end].reshape(-1, 53, 6)
            v = cv[..., 3:] + np.cross(
                cv[..., :3], pos - d.subtree_com[self.starts, None, :]
            )
            rows.append((pos, quat[:, :, [1, 2, 3, 0]], v, cv[..., :3]))
        return tuple(np.concatenate(x) for x in zip(*rows))

    def command(self, t, raw):
        pos = raw[0][:, 0].reshape(self.n, self.count, 3)
        vel = raw[2][:, 0].reshape(self.n, self.count, 3)
        cmd = np.zeros((self.n, self.count, 2))
        spin = np.zeros(self.n)
        for i in range(self.n):
            a, v, spin[i] = trajectory(self.name, self.speed, t, self.side[i])
            cmd[i, 0] = [a, v]
            for j in range(1, self.count):
                target = pos[i, 0] if self.count < 14 or j == 1 else pos[i, j ^ 1]
                x, y = (target - pos[i, j])[:2]
                cmd[i, j] = [np.arctan2(y, x), min(4.8, max(2.5, self.speed))]
                if self.name == "Handoff":
                    cmd[i, j] = [0.0, v]
                if self.name == "Pursuit":
                    cmd[i, j, 1] = 5.0
                if self.name == "Mirror":
                    cmd[i, j, 0] += self.side[i] * 0.5
            if self.name in DEFEND:
                cmd[i, 0, 1] = min(3.0, v)
        j = self.control
        delta = (pos[:, 1 - j] - pos[:, j]) if self.others else np.zeros((self.n, 3))
        ball = np.stack([d.xpos[-1] for d in self.ds]) - pos[:, j]
        direction = cmd[:, j, 0]
        quat = raw[1][j :: self.count, 0]
        x, y, z, w = quat.T
        yaw = np.arctan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z))
        if t:
            self.angle += (yaw - self.prev_yaw + np.pi) % (2 * np.pi) - np.pi
        else:
            self.initial_yaw = yaw
        self.prev_yaw = yaw
        f = np.column_stack(
            [
                np.ones(self.n),
                np.cos(direction),
                np.sin(direction),
                cmd[:, j, 1] / 5,
                np.cos(yaw),
                np.sin(yaw),
                vel[:, j] / 5,
                pos[:, j, 2],
                delta / 4,
                ball / 3,
                self.contact,
                self.latch,
                self.owner == j,
                np.sin(spin),
                np.cos(spin),
                self.side,
            ]
        )
        return cmd.reshape(-1, 2), np.clip(f, -1, 1).astype("f")

    def interact(self, i, t, d):
        name = self.name
        d.xfrc_applied[:] = 0
        if name in ("Absorb", "Protect", "Throw under pressure") and 52 <= t < 55:
            d.xfrc_applied[10, 1] = self.side[i] * (180 + 100 * self.gap[i])
        x = d.xpos[1, 0]
        if 6 <= self.gen <= 9:
            pairs = self.m.geom_bodyid[d.contact.geom]
            soles = pairs[(pairs == 0).any(1)].max(1) - 1 - 53 * self.control
            self.ground[t, i] = [
                np.any((soles == a) | (soles == a + 1)) for a in (43, 51)
            ]
            if self.gen == 7:
                self.balls[t, i] = d.xpos[-1]
                self.owners[t, i] = self.owner[i]
        if self.others:
            # Collision pairs use geom IDs. Ignore floor, ball and self collisions.
            pairs = d.contact.geom
            body = self.m.geom_bodyid[pairs]
            ids = (body - 1) // 53
            mask = (
                (ids == 0).any(1)
                & (ids.min(1) >= 0)
                & (ids.max(1) > 0)
                & (ids.max(1) < self.count)
            )
            if mask.any():
                if self.gen in (8, 9):
                    from football_evidence import body_hit

                    self.body_contact[t, i] = body_hit(name, body[mask])
                if not self.contact[i]:
                    self.touch[i] = (
                        d.xpos[-1, 0] if self.ball_task and self.owner[i] == 0 else x
                    )
                    self.impact[i] = t
                self.contact[i] = True
                hits = d.contact.pos[mask, 2]
                if name == "High tackle":
                    self.event[i] |= hits.max() > 1.0
                if name == "Low tackle":
                    self.event[i] |= hits.min() < 0.65
                if name in ("Two defenders", "Pileup"):
                    self.event[i] |= len(np.unique(ids[mask])) >= 3
            if self.contact[i] and d.xpos[1, 2] < 0.60 and not self.down[i]:
                self.down[i] = True
                self.ended_x[i] = (
                    d.xpos[-1, 0] if self.ball_task and self.owner[i] == 0 else x
                )
            if self.gen in (8, 9, 13) and name not in (
                "Push",
                "Resist",
                "Power tackle",
            ):
                grabber = 0 if name in ("Grip", "Pull") else 1
                target = (1 - grabber) * 53 + (41 if name == "Low tackle" else 10)
                hands = np.array([27, 37]) + 53 * grabber
                offset = d.xpos[target] - d.xpos[hands]
                j = np.argmin(np.linalg.norm(offset, axis=1))
                length = np.linalg.norm(offset[j])
                self.latch[i] = length < (0.48 if self.latch[i] else 0.24)
                if self.gen in (8, 9):
                    self.gripping[t, i] = self.latch[i]
                if self.latch[i]:
                    self.had_grip[i] = True
                    if not self.contact[i]:
                        self.contact[i] = True
                        self.touch[i] = d.xpos[-1, 0] if self.ball_task else x
                        self.impact[i] = t
                    # Bounded compliant grip, with equal and opposite reaction.
                    pull = offset[j] * min(600.0, 150 / max(0.01, length))
                    d.xfrc_applied[hands[j], :3] += pull
                    d.xfrc_applied[target, :3] -= pull
            if self.contact[i] and name in ("Rip", "Swim", "Stiff arm"):
                j = self.control * 53
                r = d.xpos[np.array([27, 37]) + j]
                self.event[i] |= bool(
                    r[:, 2].max() > 1.5
                    if name == "Swim"
                    else r[:, 2].min() < 0.8
                    if name == "Rip"
                    else np.max(r[:, 0] - x) > 0.45
                )
        if not self.ball_task:
            return
        ball = d.xpos[-1]
        if self.owner[i] >= 0:
            palm = 1 + 53 * self.owner[i] + HANDS[self.hand[i]]
            if np.linalg.norm(ball - d.xpos[palm]) > 0.30:
                self.hold(i, -1, 0)
                self.drop[i] = True
        if name in ("Switch hands", "Handoff") and 45 < t < 120 and self.owner[i] == 0:
            receiver = 1 if name == "Handoff" else 0
            if np.linalg.norm(d.xpos[37 + receiver * 53] - ball) < 0.24:
                self.hold(i, receiver, 1)
                self.event[i] = True
        if name in RECEIVE and self.owner[i] < 0 and not self.drop[i]:
            distance = np.linalg.norm(d.xpos[[27, 37]] - ball, axis=1)
            if ball[2] < 0.14:
                self.drop[i] = True
            elif distance.min() < 0.23:
                self.hold(i, 0, int(distance.argmin()))
                self.caught[i] = True
                self.event[i] = d.xpos[1, 2] > 1.075
        if name in PASS:
            launch = self.contact[i] if name == "Throw in contact" else t >= 54
            if self.owner[i] == 0 and launch:
                self.released[i] = True
                self.hold(i, -1, 0)
                self.release_x[i] = ball[0]
            if self.released[i] and not self.drop[i]:
                self.flight[i] = max(self.flight[i], ball[0] - self.release_x[i])
                if ball[2] < 0.14:
                    self.drop[i] = True
                if self.count == 14 and not self.drop[i] and self.owner[i] < 0:
                    for player in range(2, 14, 2):
                        dist = np.linalg.norm(
                            d.xpos[np.array([27, 37]) + 53 * player] - ball, axis=1
                        )
                        if dist.min() < 0.22:
                            self.hold(i, player, int(dist.argmin()))
                            self.caught[i] = True
                            break

    def step(self, d):
        mj.mj_step(self.m, d, nstep=16)
        mj.mj_fwdPosition(self.m, d)
        mj.mj_fwdVelocity(self.m, d)

    def simulate(self, act, weights, seed, grip):
        self.reset(seed, grip)
        self.impact = np.full(self.n, TICKS)
        self.flight = np.zeros(self.n)
        self.release_x = np.zeros(self.n)
        if 6 <= self.gen <= 9:
            self.ground = np.zeros((TICKS, self.n, 2), bool)
            self.body_contact = np.zeros((TICKS, self.n), bool)
            self.gripping = np.zeros((TICKS, self.n), bool)
            if self.gen == 7:
                self.balls = np.zeros((TICKS, self.n, 3))
                self.owners = np.zeros((TICKS, self.n), int)
        frames = []
        yaws = []
        for t in range(TICKS):
            raw = self.raw()
            command, features = self.command(t, raw)
            frames.append(raw[0].reshape(self.n, self.count, 53, 3))
            yaws.append(self.angle.copy())
            corr = np.einsum("ni,nij->nj", features, weights)
            u = act(raw, command, self.control, self.count, corr).reshape(self.n, -1)
            if not np.isfinite(u).all():
                raise ValueError("Invalid joint targets")
            for i, d in enumerate(self.ds):
                d.ctrl[:] = u[i]
                self.interact(i, t, d)
            list(self.pool.map(self.step, self.ds))
        frames.append(self.raw()[0].reshape(self.n, self.count, 53, 3))
        pos = np.asarray(frames)
        if not np.isfinite(pos).all():
            raise ValueError("Invalid pose")
        scores, won, up = self.measure(pos, np.asarray(yaws))
        metrics = {
            "score": float(scores.mean() * 100),
            "up": int(up.sum()),
            "success": int(won.sum()),
            "target": [self.speed] * self.n,
            "hard": self.speed,
            "per_trial": scores.tolist(),
        }
        if 6 <= self.gen <= 9:
            from football_evidence import shape

            evidence, scores = shape(self, pos, scores)
            metrics.update(evidence)
        return metrics, pos[:, -1, self.control], scores

    def measure(self, pos, yaw):
        name = self.name
        roots = pos[:, :, :, 0]
        runner = roots[:, :, 0]
        body = roots[:, :, self.control]
        up = body[:, :, 2].min(0) > 0.60
        duration = (body[:, :, 2] > 0.60).cumprod(0).mean(0)
        x = runner[-1, :, 0]
        advance = np.clip(x / (max(self.speed, 1) * 3), 0, 1)
        ball = (self.owner >= 0) & (~self.drop)
        add = self.contact.astype(float)
        if self.gen == 6:
            v = np.diff(body[:, :, :2], axis=0) * 30
            desired = np.array(
                [
                    [trajectory(name, self.speed, t, side) for side in self.side]
                    for t in range(TICKS)
                ]
            )
            angle = desired[:, :, 0]
            target = np.stack([np.cos(angle), np.sin(angle)], 2) * self.speed
            err = np.linalg.norm(v[35:] - target[35:], axis=2).mean(0)
            look = angle if name in ("Cut", "Pivot", "Juke") else desired[:, :, 2]
            facing = np.cos(yaw[35:] - look[35:]).mean(0)
            skill = np.exp(-err / 2) * 0.65 + 0.35 * (facing + 1) * 0.5
            won = (err < 1.5) & (facing > 0.55)
            if name == "Spin":
                won &= self.angle * self.side > 5.5
            if name == "Juke":
                won &= ((body[63, :, 1] - body[40, :, 1]) * self.side > 0.6) & (
                    (body[63, :, 1] - body[91, :, 1]) * self.side > 0.6
                )
        elif name in PASS:
            skill = np.clip(self.flight / 4, 0, 1)
            won = (self.flight > 2) & self.released
            if name == "Scramble":
                won &= x > 2
            if self.count == 14:
                skill = 0.5 * skill + 0.5 * self.caught
                won &= self.caught & ball
        elif name in RECEIVE:
            skill = 0.35 * self.caught + 0.35 * ball + 0.3 * advance
            won = ball & self.caught
            if name == "Jump catch":
                won &= self.event
            if name == "Contested catch":
                won &= self.contact
            if name == "Land with ball":
                won &= body[-1, :, 2] < 1.1
        elif name in CARRY:
            skill = 0.5 * advance + 0.5 * ball
            won = ball & (advance > 0.65)
            if name in ("Switch hands", "Handoff"):
                won &= self.event
                skill = 0.6 * skill + 0.4 * self.event
            if name == "Run through contact":
                won &= self.contact
        elif name in RUSH | BLOCK:
            rusher = roots[:, :, 1, 0]
            penetration = np.clip((rusher[0] - rusher.min(0)) / 3, 0, 1)
            skill = 0.25 * add + 0.75 * (
                penetration if name in RUSH else 1 - penetration
            )
            won = self.contact & (
                (penetration > 0.85) if name in RUSH else (penetration < 0.55)
            )
            if name in ("Swim", "Rip"):
                won &= self.event
            if name == "Spin rush":
                won &= abs(self.angle) > 4.0
            if name in ("Run block", "Drive block"):
                won &= x > 0.8
            if name == "Mirror":
                won &= abs(roots[-1, :, 1, 1] - runner[-1, :, 1]) < 0.8
        elif name == "Absorb":
            skill = 0.6 * advance + 0.4 * np.exp(-np.abs(runner[-1, :, 1]))
            won = (advance > 0.7) & (abs(runner[-1, :, 1]) < 1.0)
        elif name in ("Grip", "Pull", "Push", "Resist"):
            other = roots[:, :, 1, 0]
            displacement = (
                other[-1] - other[np.minimum(self.impact, TICKS), np.arange(self.n)]
            )
            if name == "Pull":
                displacement = -displacement
            if name == "Resist":
                displacement = x + 0.5
            skill = 0.4 * add + 0.6 * np.clip(0.4 + displacement, 0, 1)
            won = self.contact & (displacement > 0.25)
            if name == "Grip":
                skill = 0.4 * self.had_grip + 0.6 * self.latch
                won = self.latch.copy()
            if name == "Pull":
                won &= self.had_grip
        else:
            end = np.where(self.down, self.ended_x, x)
            if self.ball_task:
                end = np.where(self.down, end, [d.xpos[-1, 0] for d in self.ds])
            yards = np.where(self.contact, (end - self.touch) / 0.9144, 0)
            if name in DEFEND:
                # Forward displacement hurts the defender, even with a strong hit.
                skill = add * (
                    0.45 * self.down + 0.55 * np.clip(0.65 - yards / 5, 0, 1)
                )
                won = self.down & self.contact & (yards <= 1.5)
                if name == "Wrap":
                    won &= self.had_grip
                if name in ("High tackle", "Low tackle", "Two defenders", "Pileup"):
                    won &= self.event
                if name == "Dive":
                    won &= body[:, :, 2].min(0) < 0.75
            else:
                skill = add * (
                    0.6 * np.clip(0.4 + yards / 5, 0, 1) + 0.4 * (~self.latch)
                )
                won = self.contact & (~self.latch) & (yards > 0.8)
                if self.ball_task:
                    won &= ball
                if name in ("Escape", "Break tackle"):
                    won &= self.had_grip
                if name == "Stiff arm":
                    won &= self.event
        if name not in DEFEND:
            won &= up
        survival = np.maximum(duration, won) if name in DEFEND else duration
        return 0.7 * skill + 0.15 * survival + 0.15 * won, won, up


def parent_skill(name, skills):
    """Previously passed policies are immutable. Branch from a related technique."""
    defaults = {
        "Carry": "Cut",
        "Absorb": "Protect",
        "Wrap": "Grip",
        "Engage": "Resist",
        "Reach": "Carry",
        "Release": "Carry",
        "Two defenders": "Wrap",
        "Power runner": "Protect",
        "Speed receiver": "Reach",
        "Heavy lineman": "Drive block",
        "Seven-on-seven run": "Power runner",
        "Seven-on-seven pass": "Release",
    }
    source = defaults.get(name, next(reversed(skills), None))
    return skills.get(source, torch.zeros(FEATURES, 40)).clone()


class Skill:
    def __init__(self, p, level, lanes=TRIALS):
        self.arena = Arena(level, lanes)
        self.name = self.arena.name
        self.p = p

    @torch.no_grad()
    def act(self, raw, cmd, index, count, correction):
        from athlete import observe, tensor

        o, g = observe(raw, cmd)
        z = self.p.predict(o, g)
        z[index::count] += 1.25 * tensor(correction).tanh()
        return self.p.decode(o, z).cpu().numpy()

    def run(self, weights, grip=1.0):
        w = np.broadcast_to(weights.numpy(), (self.arena.n, FEATURES, 40))
        return self.arena.simulate(self.act, w, 0, grip)

    def update(self, weights, rnd, grip, focused):
        # Opposite perturbations share the same starts, so easier starts cannot
        # win the comparison. Keep an independent fixed benchmark for acceptance.
        noise = (
            np.random.default_rng(1545 + rnd)
            .normal(size=(self.arena.n // 2, FEATURES, 40))
            .astype("f")
        )
        batch = weights.numpy() + (0.014 if focused else 0.03) * np.concatenate(
            [noise, -noise]
        )
        m, _, score = self.arena.simulate(self.act, batch, 3000 + rnd, grip)
        delta = score[: self.arena.n // 2] - score[self.arena.n // 2 :]
        direction = np.einsum("n,nij->ij", delta, noise) / (
            np.linalg.norm(delta) + 1e-6
        )
        weights.add_(
            torch.from_numpy(direction.astype("f")), alpha=0.004 if focused else 0.008
        )
        return {
            "samples": self.arena.n * TICKS,
            "reward": float(score.mean()),
            "survived": m["up"],
            "lanes": self.arena.n,
            "training_mechanic": m.get("mechanic_score"),
        }

    def close(self):
        self.arena.close()
