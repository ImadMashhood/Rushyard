"""Two-player handoff experiment only. No game wrap, timer or chest spring."""
from copy import deepcopy
import os
import numpy as np
import mujoco as mj
from field import world
from equipment import Equipment, shoulder_arch
from fast_scan import Scanner, scan_pairs
from landing import Landing
from air_read import RotationRead
from contact import Pair, coordinates, HEADER, WIDTH


def point_speed(v, offset):
    # These are always two 3-vectors. Avoid NumPy axis handling on every grip substep.
    wx, wy, wz, vx, vy, vz = v
    x, y, z = offset
    return np.array((vx + (wy*z - wz*y), vy + (wz*x - wx*z), vz + (wx*y - wy*x)))


def leverage(velocity, normal, rating, hurdling=False):
    """Runner advantage at first touch, from -1 (square stop) to +1 (edge)."""
    run = velocity[0]
    pace = np.linalg.norm(run)
    alignment = np.clip(run @ normal / max(.1, pace), 0., 1.)
    closing = max(0., (run-velocity[1]) @ normal)
    # A clean head-on hit carries more leverage than a chase reached at
    # full extension. A stationary runner gains no edge from a small angle.
    edge = min(1., pace / 5.) * (1.-alignment)
    # Keep the airborne knee-clip calibration independent of planted tackles.
    boost = (.55*edge - .10 + .021*rating + .045*(pace-4.) if hurdling else
             .46*edge - .21 + .019*rating + .037*(pace-4.))
    return float(np.clip(boost - .055*closing - .18*alignment, -1., 1.))


def pads(root, match=False):
    # Additional uniform shapes collide only with the other player.
    sizes = dict(Chest=".148 .064", Hips=".117 .053", Spine2=".111 .030",
                 RightArm=".073 .101", LeftArm=".073 .101",
                 Head=".102 .108 .126")
    if match:
        # Dedicated floor bit. Uniform pads collide with turf and the other
        # athlete only. No extra contacts against the wearer's own skeleton.
        root.find('./geom[@name="floor"]').set('contype','9')
        sizes.update(Spine1=".112 .042",Head=".123 .126 .144")
        for side in ('Left','Right'):
            for part,size in (('ForeArm', '.064 .110'),('Hand','.068 .043'),
                              ('Arm','.081 .111'),('Foot','.053 .067'),
                              ('Leg','.096 .192'),('Shin','.079 .179'),
                              ('Shoulder','.062 .045')):
                sizes[side+part]=size
    for body in root.iter('body'):
        name = body.get('name')
        if name[3:] not in sizes:
            continue
        i = int(name[1])
        pad = deepcopy(body.find('geom'))
        pad.attrib.update(name=name+'_kit', size=sizes[name[3:]],
                          contype=str(2<<i), conaffinity=str(4>>i), mass="0")
        if match:
            pad.set('solref','.008 1')
            pad.set('priority','1')
            # Keep original shin/turf contacts for knee-down detection.
            # The wider knee shells only protect against the other athlete.
            turf=0 if name.endswith(('Shin','Leg','Hand','ForeArm','Foot','Arm','Head')) else 8
            pad.set('conaffinity',str((4>>i)|turf))
        body.append(pad)
        if match and name.endswith('Shoulder'):
            shoulder_arch(body,i,4>>i)
        if match and name[3:] in ('RightShin','LeftShin'):
            # Cover the uncovered gap at the joint between thigh and shin.
            knee=deepcopy(pad)
            knee.attrib.update(name=name+'_knee',type='sphere',size='.083',pos='0 0 0')
            body.append(knee)
        if match and name.endswith(('Head','Arm')) and not name.endswith('ForeArm'):
            floor_pad=deepcopy(pad)
            floor_pad.attrib.update(name=name+'_floor',contype='0',conaffinity='8',
                size='.102 .108 .126' if name.endswith('Head') else '.073 .101')
            body.append(floor_pad)
        if match and name.endswith('ForeArm'):
            elbow=deepcopy(pad)
            elbow.attrib.update(name=name+'_elbow_kit',type='sphere',size='.078',pos='0 0 0')
            body.append(elbow)


class Single(Pair):
    def __init__(self,net,active_landing=True,match=False):
        super().__init__(net,world(2,lambda root: pads(root,match)))
        self.active_landing = active_landing
        self.defender = None
        self.coverage = False
        self.pressure_limit = self.load = self.peak = 0.
        self.contact_jac = np.empty((3,self.m.nv))
        # Uniform shells and anatomical shapes share these body IDs.
        self.pad_weight = np.ones(54)
        self.pad_weight[[27,37,44,45,52,53]] = .16  # gloves and cleats
        self.pad_weight[[24,34]] = .38            # forearms
        self.pad_weight[[23,33,41,49]] = .62      # upper arms and shins
        self.pad_weight[[40,48]] = .80            # thighs
        self.trained = None
        self.live_controls = match
        self.equipment = Equipment(self.m,2)
        self.report_gear = False
        self.strength = 1.
        self.drive_hit = False
        self.audit = bool(os.environ.get("RUSH_WRAP_AUDIT"))
        self.body = self.m.geom_bodyid
        self.runner_geoms = (self.body>0)&(self.body<=53)
        self.types = self.m.geom_contype.copy()
        self.affinity = self.m.geom_conaffinity.copy()
        self.downed = np.full(2,999)
        if match and net is not None:
            from flight import Flight
            self.air=Flight(net)
        self.event=self.dive=self.injured=0
        self.hand_only=False
        self.square=self.kicked=self.slam=False
        self.rating=None
        self.advantage=0.
        self.heavy=self.out=self.escape=self.hurdles=0
        self.down_fraction=1.
        if match:
            # Limit the combined upper neck and helmet rotation. The old
            # stops allowed each of three links to turn independently.
            for k in (0,1):
                start=k*53+10
                bound=np.array([.40,.29,.38,.16,.47,.28,.34])
                self.m.jnt_range[start:start+7]=np.stack([-bound,bound],1)
                self.damping[k*58+15:k*58+22]=[1.5,1.6,1.7,1.4,1.8,1.8,1.9]
        self.ground = {1,4,7,10,17,40,41,48,49}
        self.scanner = Scanner(self.ground) if scan_pairs else None

    def scanned_touches(self, indices):
        patches = self.d.contact
        for k in indices:
            a,b = self.body[patches.geom[k]]
            yield min(int(a),int(b)),max(int(a),int(b)),patches.pos[k].copy()

    def touches(self):
        # MuJoCo already exposes vector views. Reject turf and same-player
        # pairs in bulk before creating Python objects for the valid grips.
        scanner = getattr(self, "scanner", None)
        if scanner:
            scan = scanner.read(self.m,self.d)
            if scan is not None:
                yield from self.scanned_touches(scan[0])
                return
        c=self.d.contact
        if not len(c):
            return
        ids=self.body[c.geom]
        small=np.minimum(ids[:,0],ids[:,1])
        large=np.maximum(ids[:,0],ids[:,1])
        for i in np.flatnonzero((small>0)&(small<=53)&(large>53)&(c.dist<=0)):
            yield int(small[i]),int(large[i]),c.pos[i].copy()

    def coverage_pressure(self,rate):
        # The poses are still kinematic, so use closing speed and compression
        # as a proxy for pressure. Ignore motion tangent to the pad surface.
        # Use the strongest patch once, even when kit and body overlap.
        peak = 0.
        patches = self.d.contact
        scan = self.scanner.read(self.m,self.d) if self.scanner else None
        contacts = patches if scan is None else (patches[k] for k in scan[0])
        for c in contacts:
            a,b = self.body[c.geom]
            if c.dist>0 or not (0<min(a,b)<=53<max(a,b)):
                continue
            normal = c.frame[:3]
            mj.mj_jac(self.m,self.d,self.contact_jac,None,c.pos,a)
            speed = normal @ (self.contact_jac @ rate)
            mj.mj_jac(self.m,self.d,self.contact_jac,None,c.pos,b)
            closing = speed - normal @ (self.contact_jac @ rate)
            weight = min(self.pad_weight[min(a,b)],self.pad_weight[max(a,b)-53])
            # Equal ratings: a square 5 m/s impact can transfer immediately.
            # Limit the contribution of fast hand swings and deep finger clips.
            force = weight*(min(10.,max(0.,closing))/5. + min(.06,-c.dist)/.05)
            peak = max(peak,force)
        return peak

    def under_pressure(self,force,dt):
        # Integrate only sustained pressure above a light brush. Actual
        # separation breaks the chain, so unrelated touches cannot stack.
        if force<=0:
            self.load=0.
            return False
        self.peak=max(self.peak,force)
        self.load=max(0.,self.load+(force-.20)*dt/.027)
        return force+self.load>=self.pressure_limit

    def probe(self,poses,velocity,dt,kick=False):
        # Keep the first qualifying swept pose and its entry momentum.
        m,d = self.m,self.d
        m.geom_contype[:] = self.types
        m.geom_conaffinity[:] = self.affinity
        prior,now = coordinates(poses.reshape(4, WIDTH), self.limits).reshape(2,-1)
        rate = np.empty(m.nv)
        mj.mj_differentiatePos(m,rate,dt,prior,now)
        for step in range(8 if kick else 1,9):
            d.qpos[:] = prior
            mj.mj_integratePos(m,d.qpos,rate,dt*step/8)
            # Swept samples only need contact patches and Jacobians.
            # Factor inertia and build constraints at actual entry below.
            if hasattr(mj, 'mj_fwdKinematics'):
                mj.mj_fwdKinematics(m,d)
                mj.mj_collision(m,d)
            else:
                mj.mj_fwdPosition(m,d)
            if kick:
                break
            if self.pressure_limit:
                if self.under_pressure(self.coverage_pressure(rate),dt/8):
                    break
            elif next(self.touches(),None) is not None:
                break
        else:
            return False
        start = d.qpos.copy()
        # Reuse the exact entry coordinates already computed above.
        self.reset(poses,velocity,dt,False,np.zeros(2),frames=(prior,now))
        d.qpos[:] = start
        mj.mj_forward(m,d)
        # Correct existing cleat penetration at entry only.
        for foot in range(2):
            depth = min((c.dist for c in d.contact if 0 in c.geom and
                         foot in self.owner[c.geom]),default=0.)
            d.qpos[foot*59+2] -= min(0.,depth)
        mj.mj_forward(m,d)
        if not kick and not any(True for _ in self.touches()):
            return False
        delta=d.xpos[54,:2]-d.xpos[1,:2]
        normal=delta/max(.01,np.linalg.norm(delta))
        self.advantage=leverage(velocity,normal,self.rating,self.hurdles & 1) if self.rating is not None else 0.
        self.anchor_lock=0
        self.fight_ticks=0
        self.assisted_until=0
        self.square=(self.live_controls and not kick and not self.dive and
                     (velocity[0]-velocity[1])@normal>.45 and
                     d.xmat[54].reshape(3,3)[:2,0]@normal<-.7 and
                     abs(d.xpos[54,2]-d.xpos[1,2])<.30)
        self.kicked=kick
        if self.slam:
            # The defender leaves the runner's grip above the turf. Commit
            # the measured last pose with a downward release, no pose snap.
            d.qvel[:2]=velocity[0]
            d.qvel[2]=-2.0
            d.qvel[4]=3.5
            d.qvel[58:60]=velocity[1]
            d.qvel[60]=-6.6
            d.qvel[61:64]=np.clip(d.qvel[61:64],-4,4)
            self.heavy|=2
            self.out|=2
            mj.mj_forward(m,d)
        elif kick:
            self.heavy|=1
            # The paired strike has already made contact. Carry the recoil
            # into the free bodies and keep the motor from undoing the hit.
            d.qvel[:2]=velocity[0]
            d.qvel[2]=3.9
            d.qvel[4]=-9.
            d.qvel[58:60]=velocity[1]
            d.qvel[60]=.35
            d.qvel[61:64]=[1.1,-3.2,1.5]
            # The carrier is upright at contact. Initiate the backward roll
            # with angular velocity and let ground contacts finish it.
            finish=getattr(self,"finish",0)
            if finish==1:
                d.qvel[2]=2.8
                d.qvel[3:6]=[.6,-10.4,1.2]
                d.qvel[60]=-.8
                d.qvel[61:64]=[.4,3.,.6]
                self.injured|=1
            elif finish==2:
                self.heavy=2
                d.qvel[2]=-.7
                d.qvel[3:6]=[.3,-2.,.7]
                d.qvel[60]=3.9
                d.qvel[61:64]=[-.8,-8.2,.6]
            elif finish==3:
                d.qvel[2]=-1.2
                d.qvel[3:6]=[-.7,6.4,.4]
                d.qvel[60]=0
                d.qvel[61:64]=[0.,1.,0.]
            mj.mj_forward(m,d)
        self.hand_only=self.live_controls and not kick
        if self.hand_only:
            for a,b,p in self.touches():
                self.record_contact(a,b,p)
        self.entry,self.reference = [x.copy() for x in self.state()[:2]]
        self.downed[:] = 999
        self.rotation=[RotationRead(d,k) for k in range(2)]
        self.last_touch = 0
        self.grips = {}
        self.previous = {}
        self.grip_steps = 0
        self.reach_wrap = bool(self.live_controls and self.dive & 2 and not
                               (kick or self.coverage or self.slam))
        self.wrap_until = 0
        self.wrap_attempt = self.live_controls and not (kick or self.coverage or self.slam)
        # Distinguish chasing the runner from brushing across the flank.
        # Only a measured touch can reach this path or form an anchor.
        self.rear_wrap = bool(self.wrap_attempt and not (self.hurdles & 1) and
                              velocity[0] @ normal < -max(1.7, .64*np.linalg.norm(velocity[0])) and
                              velocity[1] @ normal < -1.5)
        self.squeeze = np.clip(.20+.80*self.strength,.78,1.48)
        if self.wrap_attempt and self.rating is not None and not (self.hurdles & 1):
            self.squeeze *= 1.04
            if self.rear_wrap:
                self.advantage = max(-1., self.advantage-.18)
        if self.drive_hit:
            self.squeeze *= 1.065
        elif self.reach_wrap:
            self.squeeze *= 1.045
        self.contacts = 1
        self.remainder = 8-step
        self.intent = velocity[0].copy()
        self.landing = Landing(self) if self.active_landing and self.defender is not None else None
        self.resumed = False
        self.lean = 0.
        self.depth=0.
        self.max_depth=0.
        return True

    def record_contact(self,a,b,p):
        # A brush must stay glove-only across *every* substep until separation.
        if b-53 not in (27,37):
            self.hand_only=False
        hit=self.impact(a,b,p)
        if hit and (not self.event or hit==1):
            self.event=hit

    def glove_escape(self):
        return (self.hand_only and self.tick-self.last_touch>=6 and
                self.downed[0]==999 and self.lean<43 and self.d.xpos[1,2]>.71)

    def impact(self,a,b,p):
        # Classify an actual touching pair, independent of the controlled seat.
        d=self.d
        for leg,target in ((a,b),(b,a)):
            j=(leg-1)%53+1
            trunk=(target-1)%53+1
            if j not in (40,41,48,49) or trunk not in (7,10,17):
                continue
            knee=leg+int(j in (40,48))
            if np.linalg.norm(d.xpos[knee]-p)>.112:
                continue
            def speed(i):
                v=d.cvel[i]
                return point_speed(v, p-d.subtree_com[self.m.body_rootid[i]])
            axis=d.xpos[target]-d.xpos[knee]
            if (speed(knee)-speed(target))@axis>5.5*np.linalg.norm(axis):
                self.heavy|=1<<(target>53)
                if trunk==17:
                    self.escape|=1<<(leg>53)
                    self.injured|=1<<(target>53)
                return 1 if trunk==17 else 2
        return 0

    def masks(self):
        # Small sensors extend from each helmet in the local face direction.
        # The helmets themselves have solid ellipsoids, no protruding cage.
        if self.equipment.missing:
            return False
        d=self.d
        a,b=d.xpos[17],d.xpos[70]
        delta=b-a
        if delta@delta>.42**2:
            return False
        u,v=d.xmat[17,::3],d.xmat[70,::3]
        if u@v>-.55 or u@delta<.09 or v@delta>-.09:
            return False
        gap=delta+.108*(v-u)+.05*(d.xmat[70,2::3]-d.xmat[17,2::3])
        return gap@gap<.103**2

    def bent_joint(self):
        # SOMA mirrors left/right hinge signs. Report only overshoot past
        # extension, never normal deep flexion. IDs point to UE landmarks.
        for k,q in enumerate(self.d.qpos.reshape(2,59)[:,7:]):
            for idx,sign,bone in ((39,1,9),(47,-1,8),(22,1,5),(32,-1,4)):
                if q[idx]*sign<-.14:
                    return 100*(1+k)+bone
        return 0

    def observe(self):
        d = self.d
        current = {}
        if self.live_controls and self.dive and self.tick<32 and not self.event and self.masks():
            self.event=3
            self.heavy|=3
        scan = self.scanner.read(self.m,d) if self.scanner else None
        for a,b,p in (self.scanned_touches(scan[0]) if scan is not None else self.touches()):
            self.contacts += 1
            self.last_touch = self.tick
            if self.kicked or self.slam:
                continue
            if self.live_controls:
                self.record_contact(a,b,p)
            if self.coverage:
                continue
            if self.disabled[1] or self.resumed or self.downed[1]!=999 or self.tick<self.anchor_lock:
                continue
            # A shoulder can pinch the jersey while the hands close. Only
            # accept an actual pad/body contact, never a head or foot.
            diving = self.reach_wrap and self.tick < 26
            if ((self.square or self.drive_hit or self.rear_wrap or diving) and self.tick<8 and not self.grips and
                a in (1,4,7,10,20,30,23,33,40,48) and b-53 in (1,4,7,10,20,30,23,33)):
                self.grips[2]=(a,b,*(d.xmat[i].reshape(3,3).T@(p-d.xpos[i]) for i in (a,b)))
                self.square=False
            # A diving defender can hook a lower leg. Never attach to a
            # helmet, a shoe or empty space, even with a perfect dive angle.
            if b-53 not in (24,27,34,37) or (a not in (1,4,7,10,20,30,23,33,40,48) and not (diving and a in (41,49))):
                continue
            arm = int(b-53>=34)
            current[arm] = self.previous.get(arm,0)+1
            required = 1 if diving or self.drive_hit or self.rear_wrap else 2
            if current[arm]>=required and arm not in self.grips:
                def anchor(i):
                    return d.xmat[i].reshape(3,3).T @ (p-d.xpos[i])
                self.hand_only=False
                self.grips[arm] = (a,b,anchor(a),anchor(b))
                if self.wrap_attempt:
                    self.wrap_until = self.tick+(19 if self.rear_wrap else 15 if diving else 9 if self.drive_hit else 5)
        self.previous = current
        if scan is None:
            floor=d.contact
            pairs=floor.geom
            turf=((pairs[:,0]==0)|(pairs[:,1]==0)) & (floor.dist<=0)
            mask=0
            for geom in np.maximum(pairs[turf,0],pairs[turf,1]):
                j = int(self.body[geom])
                if j>0 and (j-1)%53+1 in self.ground:
                    mask |= 1 << ((j-1)//53)
        else:
            mask=scan[1]
        for i in (0,1):
            if mask & (1<<i) and not (i==0 and self.resumed):
                self.downed[i] = min(self.downed[i],self.tick)
                if self.slam and i==1:
                    self.injured|=2

    def close_wrap_arms(self):
        # Drive arms only following physical contact. React the forces at
        # the shoulders of the same body until a genuine hand anchor forms.
        d = self.d
        if (not self.wrap_attempt or self.coverage or self.tick >= 24 or self.downed[1]!=999 or
                self.disabled[1] or self.resumed or self.tick < self.anchor_lock or
                (self.tick-self.last_touch>4 and not self.grips)):
            return
        trunk = d.xpos[[1,7,10,40,48,41,49] if self.reach_wrap else [1,7,10,40,48]]
        for arm, shoulder, wrist in ((0,76,80),(1,86,90)):
            if arm in self.grips:
                continue
            hand = d.xpos[wrist]
            pad = trunk[np.square(trunk-hand).sum(1).argmin()]
            # Pull the glove around the near side of the pad, not through it.
            side = d.xmat[54].reshape(3,3)[:,1] * (-1 if arm==0 else 1)
            aim = pad + side*.135 + d.xmat[54].reshape(3,3)[:,0]*.085
            gap = aim-hand
            if np.linalg.norm(gap)>.46 or np.linalg.norm(aim-d.xpos[shoulder])>.78:
                continue
            push = 510*gap - 9*(d.cvel[wrist,3:]-d.cvel[shoulder,3:])
            push *= min(self.squeeze,115/max(.01,np.linalg.norm(push))) * (1. if self.drive_hit or self.reach_wrap or self.rear_wrap else 0.5)
            d.xfrc_applied[wrist,:3] += push
            d.xfrc_applied[shoulder,:3] -= push

    def grip(self):
        d = self.d
        d.qfrc_applied.fill(0.)
        for arm,(a,b,r,s) in list(self.grips.items()):
            x = d.xpos[a]+d.xmat[a].reshape(3,3)@r
            y = d.xpos[b]+d.xmat[b].reshape(3,3)@s
            gap = y-x
            hold = self.landing.hold if self.landing is not None else 1.
            temporary=arm==2
            # One outstretched arm loses the runner sooner under lateral
            # load. Two arms and arriving help reinforce a proper wrap.
            factor=1.
            exhausted=False
            if self.rating is not None and not temporary and self.downed[0]==999:
                both=0 in self.grips and 1 in self.grips
                wear=max(0,self.fight_ticks-(19 if both else 8))
                help_now=self.tick<self.assisted_until
                if self.hurdles & 1:
                    factor=max(.40,1.09+.18*both+.17*help_now-.43*self.advantage-.017*wear)
                else:
                    factor=max(.56,1.27+.22*both+.29*help_now-.39*self.advantage-.014*wear)
                # A stationary wrap can have near-zero anchor separation
                # indefinitely. Only shed that hold on supported feet.
                exhausted=(self.fight_ticks>=(88 if both else 55)*self.squeeze-16*self.advantage
                           and self.tick>=self.assisted_until and self.lean<27
                           and d.qpos[2]>.78 and abs(d.qvel[2])<1.)
            if not temporary and self.tick < self.wrap_until:
                factor *= 1. + .22*min(1.,(self.wrap_until-self.tick)/5.)
            factor *= self.squeeze
            stretched=np.linalg.norm(gap)>(.2*self.squeeze if temporary else .135*factor)
            if ((temporary and (self.tick>15 or len(self.grips)>1)) or
                self.disabled[1] or self.resumed or hold<=0 or stretched or exhausted):
                del self.grips[arm]
                if not temporary and self.rating is not None and (stretched or exhausted):
                    self.anchor_lock=max(self.anchor_lock,self.tick+(72 if exhausted else 12))
                continue
            def speed(i,p):
                v = d.cvel[i]
                return point_speed(v, p-d.subtree_com[self.m.body_rootid[i]])
            force = (gap*2700+25*(speed(b,y)-speed(a,x)))*self.squeeze
            force *= hold*min(1.,(455*self.squeeze if temporary else 275*factor)/max(np.linalg.norm(force),.01))
            for i,f,p in ((a,force,x),(b,-force,y)):
                mj.mj_applyFT(self.m,d,f,np.zeros(3),p,i,d.qfrc_applied)
            self.last_touch = self.tick
            self.grip_steps += 1

    def step_live(self,pose,resumed):
        d,m = self.d,self.m
        if resumed and not self.resumed:
            # Retire the runner's collider after animation has taken over.
            # The defender may still be settling under physics.
            m.geom_contype[self.runner_geoms] = 0
            m.geom_conaffinity[self.runner_geoms] = 0
            self.resumed = True
            self.downed[0] = 999
        if resumed:
            # The invisible, non-colliding slot follows the animated runner
            # once ownership has returned. Never reposition a live body.
            d.qpos[:59] = coordinates(pose,self.limits)[0]
            d.qvel[:58] = 0
            mj.mj_forward(m,d)
        # A separated, upright runner may seek the moving stride again.
        spine = d.xpos[10]-d.xpos[1]
        self.lean = np.degrees(np.arctan2(np.linalg.norm(spine[:2]),spine[2]))
        clear = self.tick-self.last_touch>=4 and not self.grips
        # A cut can point in any field direction. A stationary player who
        # sheds a grab must also be able to recover to the idle stance.
        pace=np.linalg.norm(self.intent)
        advancing=pace>1.25 and d.qvel[:2]@self.intent>1.25*pace
        settled=self.tick-self.last_touch>=12 and self.lean<22 and abs(d.qvel[2])<.85
        upright=self.lean<43 and d.xpos[1,2]>.71 and (advancing or settled)
        # Brace while still carrying momentum through a glancing hit. Do
        # not wait for a clear frame to start trying to keep the feet under
        # the body. The live grips and down detector remain authoritative.
        fighting=False
        if self.rating is not None and self.downed[0]==999 and not resumed:
            if self.grips:
                self.fight_ticks+=1
            # A clipped hurdler is already airborne. Start bracing before
            # landing without granting an escape from any actual grip.
            brace_edge = .18 if self.hurdles & 1 else .29
            fighting=(self.tick>=2 and self.advantage>brace_edge and advancing and
                      self.lean<34 and d.xpos[1,2]>.77 and
                      self.tick>=self.assisted_until and len(self.grips)<2)
        # After an arm releases, lingering pad contact can prevent a
        # stationary runner from ever entering the balance controller.
        free_stance=(self.live_controls and self.tick>=22 and not self.grips and
                     self.lean<29 and d.xpos[1,2]>.78 and abs(d.qvel[2])<1.)
        if not resumed and not self.kicked and not self.slam and self.downed[0]==999 and (
                self.recovering or (clear and upright) or fighting or free_stance):
            self.guide_stride(pose,self.intent)
        ground = self.landing
        if ground is None:
            stop = self.downed.copy()
            if resumed: stop[0]=0
            self.cut(stop)
        else:
            ground.prepare(self)
            self.disabled[:] = ground.strength<=.05
            if resumed: self.disabled[0] = True
        if self.tick%2==0:
            self.predict(ground if ground is not None and ground.active.any() else None)
        if self.defender is not None:
            if not (self.coverage or self.kicked or self.slam or self.disabled[1]) and self.downed[1]==999:
                self.defender.apply(self)
            if ground is not None:
                ground.drive(self)
        elif not self.disabled[1]:
            # Close the elbows toward a wrap through angular motor targets.
            # No position constraint can exist until the arm actually touches.
            u = d.ctrl[52:]
            for j,sign in ((19,1),(29,-1)):
                aim = np.array([.1,1.08,-.22,.95])*[sign,sign,sign,sign]
                u[j:j+4] += .40*(aim-u[j:j+4])
        if self.live_controls:
            for i in range(2):
                if self.hurdles & (1<<i) and self.downed[i]==999:
                    self.rotation[i].assist(d)
                # Soft active neck brace, even while the limbs relax.
                u=d.ctrl.reshape(2,52)[i]
                u[9:16]=np.clip(.60*u[9:16],-.24,.24)
                # On a kick both players coast from impact until their own
                # first landing. Landing.brace restores each motor on touchdown.
                if self.out & (1<<i) or (self.kicked and self.downed[i]==999):
                    # Passive limbs retain joint stops and viscous damping.
                    start=i*52
                    sl=slice(start,start+52)
                    m.actuator_gainprm[sl,0]=0
                    m.actuator_biasprm[sl,1]=0
                    m.actuator_biasprm[sl,2]=.28*self.bias[sl,2]
                    neck=slice(start+9,start+16)
                    m.actuator_gainprm[neck]=self.gain[neck]
                    m.actuator_biasprm[neck]=self.bias[neck]
        d.xfrc_applied.fill(0.)
        if self.live_controls and ground is not None and self.injured:
            ground.roll_clear(self)
        # The two most recent poses precede the frame being rendered.
        # Integrate the contact fraction as well as the next whole frame.
        self.close_wrap_arms()
        steps = 8+self.remainder
        self.remainder = 0
        for k in range(steps):
            if self.recovering and self.downed[0]==999 and not self.disabled[0] and not k%2:
                self.support()
            if ground is not None and not k%4:
                for rise in ground.rising.values():
                    rise.support(self)
            self.grip()
            mj.mj_step(m,d)
            if self.report_gear:
                self.equipment.sample(m,d)
            if self.coverage:
                # Reject explosive spin from intersecting catch poses.
                # Keep unrelated finishes and return tackles unaffected.
                speed=d.qvel.reshape(-1,58)
                np.clip(speed[:,3:6],-7.,7.,out=speed[:,3:6])
                np.clip(speed[:,6:15],-9.,9.,out=speed[:,6:15])
                np.clip(speed[:,15:22],-8.,8.,out=speed[:,15:22])
                np.clip(speed[:,22:],-23.,23.,out=speed[:,22:])
                np.clip(speed[:,2],-8.,4.7,out=speed[:,2])
            previous_down=self.downed[0]
            self.observe()
            if previous_down==999 and self.downed[0]!=999:
                self.down_fraction=max(0.,(k+1-(steps-8))/8)
        mj.mj_forward(m,d)
        if self.live_controls:
            ids=self.body[d.contact.geom]
            cross=(ids.min(axis=1)>0)&(ids.min(axis=1)<=53)&(ids.max(axis=1)>53)
            self.depth=float(-d.contact.dist[cross].min(initial=0.))
            if self.tick<80 and not self.slam:
                touching=set(ids[(ids==0).any(axis=1)].ravel())
                for i,read in enumerate(self.rotation):
                    if not i and resumed: continue
                    base=53*i
                    # Detect an extreme fold under load, independent of the
                    # camera. Do not schedule an automatic rise on this rep.
                    up=d.xmat[base+10,2::3]@d.xmat[base+17,2::3]
                    if up<.39 and (base+17 in touching or self.last_touch==self.tick):
                        self.out|=1<<i
                        self.heavy|=1<<i
                        if not self.event: self.event=11
                    feet=any(base+j in touching for j in (44,45,52,53))
                    event=read.update(d,self.downed[i]==999,feet,self.escape & (1<<i))
                    if event==8 and not self.hurdles&(1<<i): event=0
                    if event and not self.event and not self.kicked:
                        self.event=event
                        if event!=9: self.heavy|=1<<i
            self.max_depth=max(self.depth,self.max_depth)
        self.tick += 1
        if self.recovering and not self.disabled[0]:
            previous_steady=self.steady
            self.measure()
            # A defender standing up beside a stopped runner may brush pads
            # every few ticks. Require the full balance window, but don't
            # restart it on incidental contact between two quiet bodies.
            quiet = (self.live_controls and self.tick-self.release>=12 and
                     self.lean<10 and d.qpos[2]>.85 and d.qpos[61]>.85 and
                     np.linalg.norm(d.qvel[:3])<.45 and
                     np.linalg.norm(d.qvel[58:61])<.45 and
                     np.linalg.norm(self.intent)<.1)
            # A blocked stride can be balanced despite missing its requested
            # speed. Count supported, upright steps once the grip has cleared.
            # A hit, a loaded grip or losing the feet resets this window.
            if (self.live_controls and self.tick-self.release>=24 and not self.grips
                and self.downed[0]==999 and self.tick>=self.assisted_until
                and self.tick-self.plant<=10 and self.lean<23 and d.qpos[2]>.78
                and abs(d.qvel[2])<1.25 and np.linalg.norm(d.cvel[10,:2])<4.5):
                quiet=True
                self.steady=max(self.steady,previous_steady+1)
            if self.grips or self.tick<self.assisted_until or self.downed[0]<999 or (not quiet and self.tick-self.last_touch<5):
                self.steady=0

    def update(self,cmd):
        self.report_gear = cmd[9]>=2
        self.equipment.fit(self.m,cmd[9])
        self.equipment.impulse.fill(0)
        poses = cmd[HEADER:HEADER+4*WIDTH].reshape(2,2,WIDTH)
        self.event=0
        self.down_fraction=1.
        flags=int(cmd[12])
        # Keep full collision and balance on a contested route. The tackle
        # controller can close its arms only once someone owns the ball.
        self.coverage = bool(flags & 512)
        self.pressure_limit=self.load=self.peak=0.
        if self.coverage and cmd[0]==3 and flags & 1024:
            self.pressure_limit,self.load=map(float,cmd[HEADER+4*WIDTH:])
        if cmd[0]==3:
            # Header 9 = 2 + six kit bits, seven strength bits, drive bit.
            profile=max(0,int(cmd[9])-2)
            self.strength=(((profile>>6)&127) or 80)/80.
            self.drive_hit=bool(profile & 8192) and not self.coverage
            code=(flags>>17)&127
            self.rating=code-64 if code and self.live_controls and not self.coverage else None
            self.finish=(flags>>12)&3
            self.slam=bool(flags&128)
            self.heavy=self.out=self.escape=self.injured=0
            self.hurdles=(flags>>5)&3
            self.dive=int(cmd[12])&3
            airborne=bool(cmd[10] or cmd[11]) and hasattr(self,'air')
            if airborne:
                poses=self.air.follow(poses,cmd)
                if self.audit and max(cmd[10:12]) in (1,8,16,24):
                    print("AirControl",cmd[10:12],self.air.calls,flush=True)
            assert self.live_controls == bool(cmd[9])
            if cmd[3] and self.trained is None:
                from defender import Defender
                self.trained = Defender()
                print("DEFENDER wrap-01",flush=True)
            self.defender = self.trained if cmd[3] else None
            self.active_landing = cmd[3] == 1
            # Don't turn residual overlap after a handoff into a second
            # tackle. Re-arm after separation or a fresh closing movement.
            probe = not (flags & 2048)
            # Rated probes use the game's per-player overlap guard. The
            # previous worker session may have involved another defender.
            if (self.dive and airborne) or self.rating is not None:
                self.resumed=False
            if self.live_controls and getattr(self,'resumed',False):
                delta = poses[1,1,:2]-poses[1,0,:2]
                distance = np.linalg.norm(delta)
                if distance>1.1:
                    self.resumed=False
                elif delta@(cmd[4:6]-cmd[6:8]) <= .2*distance:
                    probe=False
            # A solo flight far from the second athlete cannot touch.
            if airborne and not (flags & 132):
                separation=poses[:,:,0:2]
                probe=probe and np.min(np.sum((separation[:,0]-separation[:,1])**2,axis=1))<3.1**2
            if not probe or not self.probe(poses,cmd[4:8].reshape(2,2),cmd[8],bool(flags & 132)):
                out = np.zeros(185,dtype='<f4')
                out[0] = -2 if airborne else -1
                if airborne: out[6:180]=poses[1].ravel()
                if self.pressure_limit and probe:
                    # On a rejected probe these slots carry no landing state.
                    out[180:182]=self.load,self.peak
                    if self.audit and self.peak:
                        print("Coverage hold",self.peak,self.load,self.pressure_limit,flush=True)
                return out
            if self.audit and self.pressure_limit:
                print("Coverage takeover",self.peak,self.load,self.pressure_limit,flush=True)
        elif cmd[9] and not cmd[2]:
            # The first probe supplies momentum. Following gameplay packets
            # supply live intent, including zero on release. The recovery
            # motors follow it after separation without rewriting qvel.
            self.intent = cmd[4:6].copy()
        # X may arrive a few frames after the first automatic touch. Accept
        # the drive once, without re-probing or reviving a broken grip.
        if (cmd[0]==4 and self.tick<12 and self.rear_wrap and not self.drive_hit and
                not cmd[2] and cmd[9]>=8194 and (int(cmd[9])-2) & 8192 and self.downed[1]==999 and
                (self.grips or self.tick-self.last_touch<=2)):
            self.drive_hit=True
            self.squeeze *= 1.065
        if cmd[0]==4 and flags & 16384 and self.live_controls and self.downed[0]==999:
            self.d.qvel[:2] += np.clip(cmd[6:8],-4.5,4.5)
            # A second impact must unload before a new balance window.
            # A full-speed assist costs up to a third of a second.
            self.assisted_until=self.tick+14+min(6,int(np.linalg.norm(cmd[6:8])))
            self.steady=0
            self.last_touch=self.tick
        self.heavy|=(flags>>3)&3
        self.step_live(poses[1],bool(cmd[2]))
        if self.audit and self.landing is not None:
            land=self.landing
            if self.tick%5==0 or any(r.first==self.tick-1 for r in land.rising.values()):
                print("WrapAudit",self.tick, "hips",self.d.xpos[self.orig,2].round(2),
                      "down",self.downed,"rise",[r.first if r else -1 for r in (land.rising.get(0),land.rising.get(1))],
                      "load",land.load.round(0),"hold",self.grip_steps,"depth_mm",round(self.max_depth*1000,1),
                      "pump",int(getattr(land.rising.get(1),"cheer",False)),flush=True)
        packet=np.r_[self.snapshot(),self.downed[0]<999,self.recovering,
                     self.steady,self.grip_steps,self.lean].astype('<f4')
        if self.live_controls:
            # A real backwards bend beyond the soft hinge stop, never a
            # fabricated fracture. Encode the affected Unreal bone for focus.
            if not self.event and not self.resumed and self.tick<90:
                self.event=self.bent_joint()
            # Slot 2 is unused by the playable 1v1 protocol. The comparison
            # and full match still receive the disabled flag as before.
            if self.event>=100: self.heavy|=1<<(self.event//100-1)
            packet[1]=self.down_fraction
            packet[2]=self.event
            if flags&256:  # Opt-in report for 1v1. Older games read a plain event ID.
                packet[2]+=self.injured*1024+int(self.downed[1]<999)*4096+int(self.glove_escape())*8192
        return packet
