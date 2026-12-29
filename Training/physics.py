"""MuJoCo worlds shared by training and the CPU-only player."""

from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import mujoco as mj

BASE = Path(__file__).resolve().parent
FIELD = BASE.parent / "art/Field/Controller"


class Bank:
    """Independent athletes sharing one immutable model. GPU policy, threaded CPU physics."""

    def __init__(self, n):
        self.support = None
        self.n = n
        self.m = m = mj.MjModel.from_xml_path(str(FIELD / "one.xml"))
        with np.load(FIELD / "settings.npz") as cfg:
            for k, val in cfg.items():
                if hasattr(m.opt, k):
                    setattr(m.opt, k, val.item() if not val.ndim else val)
                else:
                    getattr(m, k)[:] = val
        m.opt.timestep = 1 / 480
        self.ds = [mj.MjData(m) for _ in range(n)]
        self.pool = ThreadPoolExecutor(max_workers=min(6, n))
        self.reset()

    def reset(self):
        for d in self.ds:
            mj.mj_resetData(self.m, d)
            d.qpos[:59] = self.initial
            d.qvel[:58] = self.velocity
            mj.mj_forward(self.m, d)

    @property
    def initial(self):
        return START[:59]

    @property
    def velocity(self):
        return START[59:]

    def raw(self):
        xx = np.stack([d.xpos[1:54] for d in self.ds])
        qq = np.stack([d.xquat[1:54] for d in self.ds])
        vv = np.stack([d.cvel[1:54] for d in self.ds])
        com = np.stack([d.subtree_com[1] for d in self.ds])
        return (
            xx,
            qq[:, :, [1, 2, 3, 0]],
            vv[:, :, 3:] + np.cross(vv[:, :, :3], xx - com[:, None]),
            vv[:, :, :3],
        )

    def tick(self, d):
        mj.mj_step(self.m, d, nstep=16)
        if self.support is not None:
            from pace import contacts

            self.support[id(d)] = contacts(self.m, d)
        mj.mj_fwdPosition(self.m, d)
        mj.mj_fwdVelocity(self.m, d)

    def step(self, controls, force=0.0, contact=None):
        if not np.isfinite(controls).all():
            raise ValueError("Non-finite control")
        forces = np.broadcast_to(force, (self.n,))
        for i, (d, u, f) in enumerate(zip(self.ds, controls, forces)):
            d.ctrl[:52] = u
            if contact is None:
                d.xfrc_applied[10, 1] = f
            else:
                # One fixed contact point per runner until the next reset.
                bodies, directions = contact
                d.xfrc_applied[bodies[i], :2] = f * directions[i]
        list(self.pool.map(self.tick, self.ds))

    def close(self):
        self.pool.shutdown()


START = np.load(BASE / "stance.npy")
