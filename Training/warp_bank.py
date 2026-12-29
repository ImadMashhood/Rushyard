"""GPU-resident physics for training. Shares the CPU rig, time step and reset pose."""

import mujoco_warp as mw
import torch
import warp as wp

from physics import Bank
from turf import set_grip


class WarpBank:
    def __init__(self, n):
        self.n = n
        cpu = Bank(1)
        shoes = set_grip(cpu.m)
        cpu.reset()
        wp.init()
        self.stream = wp.get_stream()
        torch.cuda.synchronize()
        torch.cuda.set_stream(wp.stream_to_torch(self.stream))
        with wp.ScopedStream(self.stream):
            self.m = mw.put_model(cpu.m)
            self.d = d = mw.put_data(cpu.m, cpu.ds[0], nworld=n, nconmax=64, njmax=600)
            self.friction = wp.to_torch(self.m.geom_friction)
            self.default = self.friction.clone()
            self.shoes = torch.as_tensor(shoes, device="cuda")
            self.initial = [
                (wp.to_torch(a), wp.to_torch(a).clone())
                for a in (
                    d.qpos,
                    d.qvel,
                    d.qacc_warmstart,
                    d.time,
                    d.ctrl,
                    d.xfrc_applied,
                )
            ]
            self.views = [
                wp.to_torch(a)
                for a in (
                    d.xpos,
                    d.xquat,
                    d.cvel,
                    d.subtree_com,
                    d.ctrl,
                    d.xfrc_applied,
                )
            ]
            mw.step(self.m, d)
            mw.fwd_position(self.m, d)
            mw.fwd_velocity(self.m, d)
            with wp.ScopedCapture(stream=self.stream) as cap:
                mw.step(self.m, d)
            self.step_graph = cap.graph
            with wp.ScopedCapture(stream=self.stream) as obs:
                mw.fwd_position(self.m, d)
                mw.fwd_velocity(self.m, d)
            self.obs_graph = obs.graph
        cpu.close()
        self.reset()

    def reset(self, grip=1.0, moving=None):
        if not 0.94 <= grip <= 1.06:
            raise ValueError("Grip outside training range")
        for x, initial in self.initial:
            x.copy_(initial)
        if moving is not None:
            rows = torch.as_tensor(moving, device="cuda")
            self.initial[0][0][-len(rows) :, :59].copy_(rows[:, :59])
            self.initial[1][0][-len(rows) :, :58].copy_(rows[:, 59:])
        self.friction[:, self.shoes] = self.default[:, self.shoes] * grip
        wp.capture_launch(self.obs_graph, stream=self.stream)

    def stride_state(self):
        qpos, qvel = self.initial[0][0], self.initial[1][0]
        return torch.cat((qpos[:, :59], qvel[:, :58]), dim=1)

    def raw(self):
        pos, q, cv, com, _, _ = self.views
        x = pos[:, 1:54].clone()
        v = cv[:, 1:54]
        w = v[:, :, :3].clone()
        return (
            x,
            torch.roll(q[:, 1:54], -1, -1),
            v[:, :, 3:] + torch.linalg.cross(w, x - com[:, 1:2]),
            w,
        )

    def step(self, u, f, contact=None):
        *_, ctrl, external = self.views
        ctrl.copy_(u)
        if contact is None:
            external[:, 10, 1] = f
        else:
            rows, bodies, directions = contact
            external[rows, bodies, :2] = f[:, None] * directions
        for _ in range(16):
            wp.capture_launch(self.step_graph, stream=self.stream)
        wp.capture_launch(self.obs_graph, stream=self.stream)
