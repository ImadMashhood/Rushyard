"""Independent SOMA bodies for missed dives and released tacklers.

One net is shared with the tackle solver. Each slot has its own MuJoCo
state, landing clock and rise target. Only occupied slots are stepped.
"""

from concurrent.futures import ThreadPoolExecutor
import os
import numpy as np
from flight import Flight
from recover_step import Job, load
import mujoco as mj
from contact import WIDTH, BIND, INDEX, predict_group, coordinates, FUTURE

# Fixed wrist bind correction. Only the live body of each isolated
# recovery contributes a pose. q * rotation_x(-bind) in XYZW order.
_C, _S = np.cos(-BIND/2), np.sin(-BIND/2)
_JOINTS = np.asarray(INDEX+1, dtype=np.int32)


def pack(sims, out):
    q = np.stack([s.d.xquat[_JOINTS] for s in sims])
    w,x,y,z = q.transpose(2,0,1)
    angles = out[:,9:].reshape(len(sims),len(BIND),4)
    angles[:,:,0] = x*_C+w*_S
    angles[:,:,1] = y*_C+z*_S
    angles[:,:,2] = z*_C-y*_S
    angles[:,:,3] = w*_C-x*_S


def predict_solo(requests):
    # All active slots have the same joint order. Build one state tensor
    # directly, instead of allocating a dozen arrays per isolated player.
    n = len(requests)
    if n < 2:
        return predict_group(requests)
    sims = [s for s, _ in requests]
    pos = np.stack([s.d.xpos[1:] for s in sims])
    rot = np.stack([s.d.xquat[1:] for s in sims])
    vel = np.stack([s.d.cvel[1:] for s in sims])
    com = np.stack([s.d.subtree_com[1] for s in sims])
    linear = vel[:,:,3:]+np.cross(vel[:,:,:3], pos-com[:,None])
    entry = np.concatenate([s.entry for s in sims])
    root = pos[:,:1]
    speed = np.stack([s.drive*np.exp(-s.tick/22) for s in sims])
    base = entry-entry[:,:1]+root
    base[:,:,2] += np.clip(entry[:,:1,2]-root[:,:,2],-.08,.14)
    target = np.repeat(base[:,None],7,axis=1)
    target[...,:2] += speed[:,None,None]*(FUTURE/30.)[None,:,None,None]
    future = np.repeat(np.concatenate([s.reference for s in sims])[:,None],7,axis=1)
    motion = np.zeros_like(target)
    motion[...,:2] = speed[:,None,None]
    for i,(s,ground) in enumerate(requests):
        if ground is None:
            continue
        g = ground.ref
        g.qpos[:7] = s.d.qpos[:7]
        g.qpos[7:] = ground.goal[0]
        ground.rising[0].guide(g)
        mj.mj_kinematics(s.m,g)
        target[i] = g.xpos[1:]
        future[i] = g.xquat[1:][:,[1,2,3,0]]
        motion[i] = 0.
    obs = dict(current_ground_heights=np.zeros(n),current_rigid_body_pos=pos,
               current_rigid_body_rot=rot[:,:,[1,2,3,0]],current_rigid_body_vel=linear,
               current_rigid_body_ang_vel=vel[:,:,:3],mimic_future_pos=target,
               mimic_future_rot=future,mimic_future_vel=motion,
               mimic_future_ang_vel=np.zeros_like(target))
    inputs = {key:np.ascontiguousarray(value,dtype=np.float32) for key,value in obs.items()}
    action = sims[0].net.run(['joint_pos_targets'], inputs)[0]
    if action.shape != (n,52) or not np.isfinite(action).all():
        raise ValueError('Invalid recovery targets')
    for sim,row in zip(sims,action):
        sim.d.ctrl[:] = row
        sim.calls[0] += 1


def animate_rise(sim):
    """Drive the existing side-specific get-up curve without integrating a world."""
    d, m = sim.d, sim.m
    rise = sim.landing.rising[0]
    previous = d.qpos.copy()
    # Ease into the authored pose, including the shortest quaternion arc.
    blend = min(1., sim.animated / 18.)
    goal = previous.copy()
    goal[2] = rise.height
    goal[3:7] = rise.target
    goal[7:] = sim.landing.goal[0]
    mj.mj_differentiatePos(m, d.qvel, 1., previous, goal)
    d.qvel[2] = np.clip(d.qvel[2], -.055/blend, .055/blend)
    np.clip(d.qvel[3:], -.20/blend, .20/blend, out=d.qvel[3:])
    mj.mj_integratePos(m, d.qpos, d.qvel, blend)
    # Correct turf penetration before publishing the pose. No force solve.
    mj.mj_fwdPosition(m, d)
    if d.ncon:
        lift = max(0., -float(d.contact.dist.min()))
        if lift:
            d.qpos[2] = min(d.qpos[2]+lift, previous[2]+.062)
            mj.mj_kinematics(m, d)
    mj.mj_differentiatePos(m, d.qvel, 1./60, previous, d.qpos)
    d.qacc_warmstart.fill(0.)
    d.xfrc_applied.fill(0.)
    d.ctrl[:] = d.qpos[7:]


class RecoveryPool:
    def __init__(self, net, reserve=2):
        self.net = net
        # Compiling a new world can cost two full frames. Reserve the lineup
        # before the match socket opens, without stepping idle slots.
        self.free = [Flight(net, independent=True) for _ in range(reserve)]
        self.limits = self.free[0].limits.copy()
        self.active = {}
        workers = min(4, max(1, int(os.getenv("RUSH_RECOVERY_THREADS", "4"))))
        self.workers = workers
        self.native = load()
        self.pool = ThreadPoolExecutor(max_workers=workers) if workers > 1 and not self.native else None
        self.steps = (Job*16)()
        for row in self.steps:
            row.joints, row.cosine, row.sine = _JOINTS.ctypes.data, _C.ctypes.data, _S.ctypes.data

    @staticmethod
    def finish(job):
        try:
            next(job)
        except StopIteration as end:
            return end.value
        raise RuntimeError("recovery requested two inferences in one tick")

    def update(self, cmd):
        return self.batch(cmd[None, :])[0]

    def batch(self, commands):
        actors = commands[:, 1].astype(int)
        if not 1 <= len(commands) <= 16 or len(set(actors)) != len(commands):
            raise ValueError("invalid recovery group")
        # Each job owns a distinct mjModel/mjData pair. Keep ONNX and the
        # slot map on this thread. Only independent solves may run together.
        # Once the get-up motor owns all joints there is no animation
        # target to convert. Retain full tracking through the landing.
        starts = np.flatnonzero((commands[:, 2] != 0) | (np.array([i not in self.active for i in actors])))
        if len(starts):
            tracks = coordinates(commands[:, -WIDTH:], self.limits)
        else:
            moving = [k for k,i in enumerate(actors) if not self.active[i].landing.active[0]]
            tracks = np.zeros((len(commands),59))
            if moving:
                tracks[moving] = coordinates(commands[moving,-WIDTH:],self.limits)
        # Only new bodies need the previous skeleton. Batch both coordinate
        # transforms instead of invoking the converter twice per new athlete.
        prior = {}
        if len(starts):
            old = coordinates(commands[starts, 7:7+WIDTH], self.limits)
            prior = dict(zip(starts, old[:, None, :]))
        jobs = [self.advance(cmd, tracks[i:i+1], prior.get(i), len(commands))
                for i, cmd in enumerate(commands)]
        requests = [next(job) for job in jobs]
        predict_solo([r for r in requests if r is not None])
        out = np.empty((len(actors), 6+WIDTH), dtype="<f4")
        if self.native:
            # The generator retains each rise target until this barrier completes.
            for actor, job, row, answer in zip(actors, jobs, self.steps, out):
                sim = self.active[actor]
                row.steps, rise = next(job)
                if not row.steps:
                    if (sim.m.nq, sim.m.nv, sim.m.nu) != (59,58,52):
                        raise ValueError("Unexpected get-up skeleton")
                    row.goal = sim.landing.goal[0].ctypes.data
                    row.blend = min(1., sim.animated / 18.)
                row.rotations = answer[9:].ctypes.data
                sim.native_row = row
                row.model, row.data = sim.m._address, sim.d._address
                row.target = rise.target.ctypes.data if rise else None
                if rise:
                    row.height, row.stand, row.power = rise.height, rise.stand, rise.power
            self.native(self.steps, len(jobs), min(self.workers, len(jobs)))
        if len(jobs) > 1 and self.pool:
            results = list(self.pool.map(self.finish, jobs))
        else:
            results = [self.finish(job) for job in jobs]
        out[:,:9] = results
        if not self.native:
            pack([self.active[k] for k in actors], out)
        for actor, row in zip(actors, results):
            if row[4]:
                self.free.append(self.active.pop(actor))
        return out

    def advance(self, cmd, track, prior, count):
        # [6, actor, start mode, forward, left, dt, minimum hold, ...two poses]
        actor, mode = map(int, cmd[1:3])
        if not 0 <= actor < 16 or cmd.size != 7 + 2 * WIDTH:
            raise ValueError("invalid recovery request")
        if mode or actor not in self.active:
            if actor not in self.active:
                self.active[actor] = self.free.pop() if self.free else Flight(self.net, independent=True)
            sim = self.active[actor]
            sim.last.fill(0)
            sim.m.opt.timestep = 1./480
            sim.phase = 0
            sim.detached = mode in (2, 3)
            sim.passive_fall = mode == 3
            sim.landing.strength[0] = 0.15 if sim.passive_fall else 1.0
            sim.minimum = int(cmd[6])
            sim.ground_ticks = 0
            sim.landing.rising.clear()
            sim.landing.active[:] = False
            sim.raw_control = None
            sim.light_ticks = sim.animated = sim.settled = 0
        sim = self.active[actor]
        # The hold field is only used on launch. On continuation -1 is a
        # per-tick permit from the field predictor. Fail closed on a new body.
        continuation = not mode and sim.phase >= 9
        sim.cpu_background = (continuation and cmd[6] == -3
                              and (not sim.passive_fall or sim.landing.active[0]))
        sim.allow_light = sim.cpu_background or (continuation and cmd[6] == -1
                           and sim.ground_ticks >= 6 and sim.landing.active[0])
        # Keep the current body, rise clock and floor contacts on a second
        # collision. Advance the motor even between normal decision ticks.
        sim.rise_hit = (continuation and cmd[6] == -2
                        and (not sim.passive_fall or sim.landing.active[0]))
        # -4 is a revocable grant from the authoritative game. Never use
        # it during launch, a roll, or a new impact, even on a malformed grant.
        animate = (continuation and cmd[6] == -4 and sim.landing.active[0]
                   and sim.landing.rising[0].elapsed >= 12
                   and (sim.animated or sim.settled >= 6))
        if sim.animated and not animate:
            sim.animated = sim.settled = 0
            # Rebuild velocity/contact caches from the last displayed pose.
            # light_ticks forces inference even between normal decision ticks.
            mj.mj_forward(sim.m, sim.d)
        if sim.rise_hit:
            sim.d.qvel[:2] += np.clip(cmd[3:5], -3., 3.)
            mj.mj_forward(sim.m, sim.d)
        sim.defer_step = self.native is not None
        sim.phase += 1
        # Active pair contact stays at 480 Hz. Independent recovery worlds
        # have no cross-body contacts. Reduce substeps under pile-up load
        # once the pads settle, keeping motor policy and output at full rate.
        sim.half_steps = count >= 3 and sim.ground_ticks >= 6 and not sim.rise_hit
        if animate:
            sim.tick = sim.phase
            rise = sim.landing.rising[0]
            rise.prepare(sim, sim.landing.goal[0])
            sim.animated += 1
            yield None
            if sim.defer_step:
                yield 0, rise
            else:
                animate_rise(sim)
            sim.last[0] = sim.phase
            sim.light_ticks = 6
        elif sim.defer_step and sim.landing.active[0] and sim.phase>9 and not (sim.allow_light or sim.light_ticks or sim.rise_hit):
            # After the first rise frame there is no more launch, input
            # tracking, or impulse work. Keep both support solves per tick.
            sim.tick = sim.phase
            sim.d.xfrc_applied.fill(0.)
            rise = sim.landing.rising[0]
            rise.prepare(sim, sim.landing.goal[0])
            # During crowded get-ups the support motor still tracks every
            # tick. Reuse only the residual policy between evaluations,
            # never on launch, impact or the first part of a rise.
            interval = 4 if count >= 5 and rise.elapsed >= 12 else 2
            if sim.tick % interval == 0:
                yield sim, sim.landing
                sim.raw_control = sim.d.ctrl.copy()
            else:
                yield None
            sim.d.ctrl[:] = .27*sim.raw_control+.73*sim.landing.goal[0]
            steps = 4 if sim.half_steps else 8
            sim.m.opt.timestep = 1./(steps*60)
            yield steps, rise
            sim.last[0] = sim.phase
        else:
            poses = cmd[7:].reshape(2, 1, WIDTH)
            args = np.zeros(13)
            args[4:6], args[8], args[10], args[12] = cmd[3:5], cmd[5], sim.phase, 32768
            yield from sim.advance_flight(poses, args, track, prior)
        # Count actual contact with the turf, only after the launch.
        if not animate and (sim.detached or sim.phase > 12):
            contacts = sim.d.contact
            floor = False
            if sim.defer_step:
                floor = sim.native_row.grounded
            elif sim.d.ncon and sim.d.qpos[2] < .68:
                a, b = contacts.geom.T
                floor = np.any(((a == 0) | (b == 0)) &
                               (sim.owner[np.maximum(a,b)] == 0) & (contacts.dist <= .003))
            stable = (floor and np.linalg.norm(sim.d.qvel[:3]) < 1.2
                      and np.linalg.norm(sim.d.qvel[3:6]) < 3.)
            sim.settled = sim.settled + 1 if stable else 0
            if floor:
                sim.ground_ticks += 1
        rise = sim.landing.rising.get(0)
        elapsed = rise.elapsed if rise else 0
        xyz = sim.d.xpos[1]
        ready = elapsed >= 118 and xyz[2] > 0.78 and sim.d.xmat[1, 8] > 0.75
        done = ready or elapsed >= 150 or sim.phase >= 270 + sim.minimum
        return actor, sim.phase, sim.ground_ticks, elapsed, done, sim.calls[0], *xyz
