"""Compliant shoulder arches and per-piece contact impulses in world N s."""
import numpy as np
import mujoco as mj
from xml.etree.ElementTree import SubElement


def shoulder_arch(body, actor, other):
    # The end of the clavicle carries the arch independently of arm rotation.
    # A rounded undercut lets an arriving body slide below the cap, levering up
    # the ipsilateral shoulder through the solver, even with no chest contact.
    side = 'Left' if body.get('name').endswith('LeftShoulder') else 'Right'
    offset = .201 if side == 'Left' else -.201
    SubElement(body, 'geom', name=f'p{actor}_{side}Arch_kit', type='sphere',
               pos=f'-.038 {offset} .045', size='.115', mass='0',
               contype=str(2 << actor), conaffinity=str(other | 8),
               solref='.016 1', solimp='.55 .91 .035', priority='2',
               friction='.65 .008 .001')


class Equipment:
    """Read constraint forces after integration. Never reapply solver momentum."""
    def __init__(self, m, count):
        self.impulse = np.zeros((count, 3, 3), dtype='<f4')
        self.part = np.full(m.ngeom, -1, dtype=int)
        for i in range(m.ngeom):
            name = m.geom(i).name
            if name.endswith('LeftArch_kit'):
                self.part[i] = 0
            elif name.endswith('RightArch_kit'):
                self.part[i] = 1
            elif name.endswith(('Head_kit', 'Head_floor')):
                self.part[i] = 2
        self.actor = (m.geom_bodyid-1)//53
        self.helmets = np.flatnonzero(self.part==2)
        self.original = m.geom_size[self.helmets].copy()
        self.missing = 0
        self.force = np.empty(6)

    def fit(self,m,code):
        # Two bits per athlete in current solver order. Keep the broad-phase
        # bounds conservative while shrinking the contact patch to the head.
        missing=max(0,int(code)-2) & 63
        if missing!=self.missing:
            for i,size in zip(self.helmets,self.original):
                bare=missing & (2 << (2*int(self.actor[i])))
                m.geom_size[i]=(.078,.08,.108) if bare else size
            self.missing=missing

    def sample(self, m, d):
        if not d.ncon:
            return
        c = d.contact
        a, b = c.geom.T
        for k in np.flatnonzero((self.part[a]>=0) | (self.part[b]>=0)):
            i, j = a[k], b[k]
            if c.efc_address[k]<0 or self.actor[i]==self.actor[j]:
                continue
            mj.mj_contactForce(m, d, k, self.force)
            delta = (self.force[:3] @ c.frame[k].reshape(3,3))*m.opt.timestep
            if self.part[i]>=0:
                self.impulse[self.actor[i],self.part[i]] -= delta
            if self.part[j]>=0:
                self.impulse[self.actor[j],self.part[j]] += delta
