"""Experimental nonblocking Gen 5 running service, independent of tackle simulation."""
import argparse
from pathlib import Path
import socket
import sys
import time

import mujoco as mj
import numpy as np
import onnxruntime as ort
from scipy.spatial.transform import Rotation as Rot
from contact import INDEX, BIND, WIDTH

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "Training"))
from physics import Bank
from turf import set_grip

COUNT = 16
BIND_INV = Rot.from_euler('x', BIND[:,None]).inv()

class Runners:
    def __init__(self, path, round_number=100):
        self.cap = {331: 5.20, 100: 5.60}[round_number]
        self.periodic_reset = round_number == 100
        opt = ort.SessionOptions()
        opt.intra_op_num_threads = 2
        opt.add_session_config_entry('session.intra_op.allow_spinning','0')
        self.policy = ort.InferenceSession(str(path), opt, providers=['CPUExecutionProvider'])
        self.keys = [i.name for i in self.policy.get_inputs()]
        self.bank = b = Bank(COUNT)
        set_grip(b.m)
        self.debt = np.zeros(COUNT)
        self.age = np.zeros(COUNT, int)
        self.steps = self.restarts = 0
        # Seed each independent world with a flying start from this policy.
        # Keep several support phases to reseed long runs before balance fails.
        self.starts = []
        for step in range(86):
            self.step([0], np.array([self.cap]))
            d = b.ds[0]
            if step >= 54:
                self.starts.append((d.qpos.copy(), d.qvel.copy(), d.ctrl.copy()))
        self.coords = np.stack([x[0][7:59] for x in self.starts])
        for i in range(COUNT):
            self.restore(i, 2*i)
        self.now = np.stack([self.pose(i) for i in range(COUNT)])
        self.before = self.now.copy()

    def restore(self, i, j):
        b = self.bank
        d = b.ds[i]
        mj.mj_resetData(b.m,d)
        d.qpos[:], d.qvel[:], d.ctrl[:] = self.starts[j]
        mj.mj_forward(b.m,d)
        self.age[i] = 0

    def pose(self,i):
        d = self.bank.ds[i]
        q = d.xquat[1+INDEX][:,[1,2,3,0]]
        return np.r_[0,0,d.qpos[2], (Rot.from_quat(q)*BIND_INV).as_quat().ravel()]

    def step(self, ids, speed):
        b = self.bank
        worlds = [b.ds[i] for i in ids]
        x = np.stack([d.xpos[1:54] for d in worlds])
        q = np.stack([d.xquat[1:54] for d in worlds])[:,:,[1,2,3,0]]
        v = np.stack([d.cvel[1:54] for d in worlds])
        center = np.stack([d.subtree_com[1] for d in worlds])
        linear = v[:,:,3:] + np.cross(v[:,:,:3], x-center[:,None])
        cmd = np.column_stack((np.zeros(len(ids)),speed))
        data = (x,q,linear,v[:,:,:3],cmd)
        actions = self.policy.run(None,dict(zip(self.keys,[np.ascontiguousarray(a,'f') for a in data])))[0]
        for d,a in zip(worlds,actions):
            d.ctrl[:52] = a
        list(b.pool.map(b.tick, worlds))
        self.steps += len(ids)

    def run(self, dt, speed):
        # Retiming follows game velocity. Never ask a distance runner
        # to simulate a 9 m/s command. Idle actors consume no inference ticks.
        active = speed > 1.6
        target = np.clip(speed, 4.8, self.cap)
        self.debt += active * np.clip(speed / target, .35, 1.85) * min(dt,.065) * 30
        while self.debt.max() >= 1.:
            ids = np.flatnonzero(self.debt >= 1.)
            self.debt[ids] -= 1.
            self.step(ids, target[ids])
            self.age[ids] += 1
            for i in ids:
                d = self.bank.ds[i]
                if (self.periodic_reset and self.age[i] >= 34) or d.qpos[2] < .78 or abs(d.qvel[1])>1.8:
                    j = np.square(self.coords[:22]-d.qpos[7:59]).sum(1).argmin()
                    self.restore(i,j)
                    self.restarts += 1
                self.before[i] = self.now[i]
                self.now[i] = self.pose(i)
        # Align quaternion hemispheres before sub-tick sampling.
        prev = self.before[:,3:].reshape(COUNT,21,4)
        curr = self.now[:,3:].reshape(COUNT,21,4)
        curr[(prev*curr).sum(2)<0] *= -1
        out = self.before + self.debt[:,None]*(self.now-self.before)
        assert out.shape == (COUNT,WIDTH) and np.isfinite(out).all()
        return out.astype('<f4')

if __name__ == '__main__':
    a=argparse.ArgumentParser()
    a.add_argument("model")
    a.add_argument("address")
    a.add_argument('--round',type=int,choices=[100,331],default=100)
    args=a.parse_args()
    players = Runners(args.model,args.round)
    with socket.socket(socket.AF_UNIX,socket.SOCK_SEQPACKET) as s:
        s.bind(args.address)
        s.listen(1)
        print(f"Gen 5 round {args.round} at {players.cap:.2f} m/s ready", flush=True)
        conn,_ = s.accept()
        with conn:
            while True:
                msg=conn.recv((COUNT+1)*4)
                if not msg:
                    break
                control=np.frombuffer(msg,'<f4')
                data=players.run(control[0], control[1:])
                conn.sendall(data.tobytes())
                if players.steps//1000 != getattr(players,'reported',-1):
                    players.reported=players.steps//1000
                    print("Policy steps",players.steps,"phase resets",players.restarts,flush=True)
    players.bank.close()
