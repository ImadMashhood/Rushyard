"""Field movement, ball security and sideline performances.

Angles below are poses, not raw camera coordinates. In the dash side view
the projected left thigh/shin go 37/9, 24/0, 8/-29, -14/-41 degrees
at 542–545. The opposite foot strikes six frames later. Open the recovery
knee as the heel comes forward, then reverse the sequence on the other side.
"""
CLIPS = {}
DASH = 'dash:540-556'
START = 'dash:505-529'
PLANT = 'rb:9214-9234'
TURN = 'qb:60218-60238'
CROSS = 'combine:32852-32876'
CARRY = '629070:2215-2263'
BLOCK = '629070:3942-3958'
LOW = '629070:2120-2148'
HIT = '629070:4984-5020'
DIVE = '629070:4788-4800'


def mirror(p):
    def flip(k):
        return ('r' if k[0] == 'l' else 'l') + k[1] if len(k) == 2 else k
    return {flip(k): -v if k in ('side','twist','look','yaw','y','roll') else v for k,v in p.items()}


def key(t,x,p,y=0,yaw=0,**change):
    return t, dict(p,x=x,y=y,yaw=yaw,**change)


def layer(seq, **changes):
    return [(t,dict(p,**changes)) for t,p in seq]


def add(name,ref,event,note,seq,*others,ball=None):
    CLIPS[name] = dict(ref=ref,event=event,note=note,actors=[seq,*others],ball=ball)


def carry(name,ref,event,note,seq,*others,ball='right'):
    # Keep the ball forearm pinned even in flight. The far arm remains free.
    add(name,ref,event,note,[(t,TUCK | p) for t,p in seq],*others,ball=ball)


SET = dict(z=.88,lt=37,lk=58,rt=24,rk=58,ls=12,rs=12,lean=22,nod=-15,
           la=15,le=64,ra=21,re=65,lw=13,rw=13)
UP = dict(z=1.01,lt=16,lk=22,rt=7,rk=22,ls=6,rs=6,lean=5,la=-6,ra=2,lw=9,rw=9)
LOAD = dict(SET,z=.72,lt=59,lk=89,rt=36,rk=89,lean=38,nod=-21,la=-28,ra=37)
PUSH = dict(z=.86,lt=78,lk=100,rt=-19,rk=32,rf=-42,lean=35,nod=-20,
            la=-52,le=78,ra=46,re=95,twist=9)
WIDE = dict(SET,z=.75,lt=41,lk=88,rt=39,rk=46,rs=45,ls=5,side=22,
            twist=12,look=18,la=8,le=74,ra=-22,rw=46)
STOP = dict(SET,z=.81,lt=49,lk=31,lf=11,rt=24,rk=80,lean=6,la=-12,ra=29,lw=24,rw=27)
SINK = dict(SET,z=.69,lt=58,lk=76,rt=43,rk=91,lean=30,nod=-12,la=14,ra=6)
# Left foot arrival, load, extension, then flight with a folded trailing leg.
LAND = dict(z=.96,lt=36,lk=28,rt=-6,rk=96,rf=-77,lean=18,nod=-11,
            la=-43,le=78,ra=29,re=96,twist=10,lw=9,rw=8)
PASS = dict(LAND,z=.98,lt=17,lk=34,rt=19,rk=127,rf=-60,la=-12,ra=-6,twist=0)
TOE = dict(LAND,z=.96,lt=-13,lk=28,lf=-38,rt=54,rk=124,rf=-33,la=24,le=102,ra=-54,re=78,twist=-10)
AIR = dict(TOE,z=1.04,lt=-23,lk=48,lf=-67,rt=63,rk=79,rf=-12,la=40,ra=-62)
R = mirror(LAND)
A = mirror(AIR)
LIFT = dict(AIR,z=1.24,rt=94,rk=93,lt=-8,lk=74,la=88,le=56,ra=-36)
SUMMIT = dict(LIFT,z=1.39,rt=85,rk=60,lt=58,lk=112,la=105,ra=13,lean=29)
TUCK = dict(ra=2,re=136,rw=4,rh=-24)
COVER = dict(TUCK,la=20,le=111,lw=-19,lh=-53,rh=-34,twist=0)
MESH = dict(ra=16,re=111,rw=-8,rh=-40,la=16,le=111,lw=-8,lh=-40,twist=0)
# Explicit arm accents in a carry are applied after the underlying locomotion.
def run(p,**change):
    return p | TUCK | change


def stride(step,length,poses):
    # One full cycle, with the timing of each accent set as a fraction of a step.
    keys=[]
    for i in (0,1):
        for f,p in poses:
            keys.append(key(round((i+f)*step,5),round((i+f)*length,5),mirror(p) if i else p))
    return keys + [key(2*step,2*length,poses[0][1])]


sprint = [(0,LAND),(.24,PASS),(.49,TOE),(.72,AIR),(.87,dict(AIR,lt=-14,lk=75,rt=50,rk=45,rf=-4,z=1.02))]
fast = [(0,dict(LAND,lean=14,la=-32,ra=23,rt=-8,rk=82)),
        (.29,dict(PASS,lean=14,rt=12,rk=111)),(.58,dict(TOE,rt=42,rk=97,la=19,ra=-36)),
        (.8,dict(AIR,rt=51,rk=65,la=29,ra=-39,lean=14))]
jog = [(0,dict(LAND,lt=28,lk=22,rt=-13,rk=48,lean=9,la=-22,ra=15)),
       (.31,dict(PASS,lt=21,lk=41,rt=6,rk=83,lean=10,rf=-42)),
       (.66,dict(TOE,lt=-5,lk=22,rt=32,rk=75,la=11,ra=-16,lean=12,lf=-22)),
       (.84,dict(AIR,rt=35,rk=45,lt=-16,lk=35,la=17,ra=-26,lean=9,z=1.02))]
walk = [(0,dict(UP,lt=27,lk=10,lf=14,rt=-11,rk=24,rf=-24,la=-17,ra=19,z=.96)),
        (.25,dict(UP,lt=21,lk=19,rt=-3,rk=48,rf=-42,la=-14,ra=12,z=.99)),
        (.53,dict(UP,lt=5,lk=10,rt=23,rk=59,rf=-17,la=0,ra=-2,z=1.03)),
        (.8,dict(UP,lt=-8,lk=11,rt=32,rk=34,la=14,ra=-14,z=1))]
K=key
add('MV01',PLANT,.7,'Adapt the drill stance to a breathing weight shift.',
    [K(0,0,SET),K(.35,0,SET,.038,side=4,look=9),K(.7,0,SET,.05,side=6,lean=19),
     K(1.35,0,SET,-.05,side=-5,look=-16),K(1.9,0,SET)])
add('MV02',DASH,.52,'Slow the profile stride to authored heel rolls and double support.',stride(.52,.71,walk))
add('MV03',DASH,.29,'Shorten the profile stride and relax the elbows.',stride(.29,1.01,jog))
add('MV04',DASH,.23,'Reduce knee lift and lengthen support from the dash.',stride(.23,1.53,fast))
add('MV05',DASH,.20,'Six frames between strikes in profile. Depth and travel estimated.',stride(.20,1.77,sprint))
add('MV06',START,.17,'Adapt the low drive to a staggered start.',
    [K(0,0,LOAD),K(.09,.04,LOAD,lean=48),K(.17,.27,PUSH),K(.29,.72,LAND,lean=32),
     K(.41,1.34,TOE,lean=28),K(.51,1.94,R,lean=26),K(.63,2.73,mirror(TOE))])
OPEN = dict(SET,ls=35,lt=39,lk=60,rs=7,rt=27,rk=62,side=13)
CLOSE = dict(SET,rs=-1,ls=9,rk=80,rt=46,side=6)
add('MV07',PLANT,.16,'Turn the angled drill push into a wide leftward start.',
    [K(0,0,SET),K(.16,.03,WIDE,.04),K(.29,.08,OPEN,.33),K(.4,.13,CLOSE,.59),K(.55,.16,OPEN,.87)])
add('MV08',TURN,.21,'Turn off the outside leg into an authored retreat.',
    [K(0,0,SET),K(.12,-.04,STOP),K(.21,-.18,SINK,.01,34,twist=-22),
     K(.34,-.4,WIDE,.12,94),K(.5,-.76,PUSH,.19,164),K(.66,-1.45,LAND,.22,180)])
add('MV09',PLANT,.24,'Keep the shoulders square through a repeating lateral plant.',
    [K(0,0,OPEN),K(.11,.02,SET,.22,rs=28,side=9),K(.24,0,CLOSE,.43),
     K(.34,0,SET,.57,lt=47,lk=84),K(.47,0,OPEN,.81)])
add('MV10',CROSS,.19,'Cross-step from the shuttle, repeated with shoulders held open.',
    [K(0,0,LAND,0,57,twist=-39),K(.11,.13,TOE,.42,68,twist=-46),
     K(.19,.21,R,.8,78,rs=-18,twist=-56),K(.33,.3,mirror(TOE),1.36,66,twist=-48),
     K(.44,.42,LAND,1.78,57,twist=-39)])
add('MV11',TURN,.22,'Keep the long braking step and settle instead of turning.',
    [K(0,0,R),K(.11,.43,A),K(.22,.8,STOP),K(.36,.99,SINK),K(.61,1.02,SET)])
add('MV12',TURN,.44,'Break the long deceleration into progressively shorter contacts.',
    [K(0,0,LAND),K(.1,.75,TOE),K(.21,1.49,mirror(STOP)),K(.33,2.1,mirror(SINK)),
     K(.44,2.53,STOP),K(.59,2.83,SINK),K(.72,2.91,mirror(SET)),K(.93,2.94,UP)])
add('MV13','rb:47085-47105',.21,'Curve support mirrored for a shallow left break.',
    [K(0,0,LAND),K(.1,.6,TOE),K(.21,1.26,R,rs=17,side=13),K(.32,1.85,mirror(TOE),.11,14,side=16),
     K(.43,2.46,LAND,.34,22),K(.56,3.16,TOE,.65,22)])
add('MV14',TURN,.24,'Exaggerate outside leg extension for a square cut.',
    [K(0,0,LAND),K(.11,.64,TOE),K(.24,1.19,WIDE),K(.35,1.39,LOAD,.23,48),
     K(.46,1.46,PUSH,.61,80),K(.58,1.5,LAND,1.15,90),K(.71,1.51,TOE,1.85,90)])
add('MV15',CROSS,.31,'Extend the cone turn to a complete reversal.',
    [K(0,0,R),K(.2,.75,STOP),K(.31,.93,SINK,.06,38,twist=34),
     K(.44,.96,WIDE,.23,106),K(.56,.72,PUSH,.37,162),K(.73,.03,LAND,.4,180)])
add('MV16','rb:47085-47105',.22,'Increase the bank across two contacts on an arc.',
    [K(0,0,LAND,side=8),K(.11,.72,TOE,.05,8,side=15),K(.22,1.4,R,.22,20,side=20,rs=13),
     K(.33,2,mirror(TOE),.51,32,side=17),K(.44,2.56,LAND,.92,40,side=8)])
add('MV17',CROSS,.4,'Lead into the crossover with two retreating steps.',
    [K(0,0,SET),K(.1,-.27,SET,rt=49,rk=84),K(.2,-.54,mirror(SET)),K(.31,-.81,SET,lt=47,lk=92),
     K(.4,-1.01,WIDE,.05,55),K(.54,-1.26,PUSH,.28,131),K(.68,-1.83,LAND,.47,168)])
add('MV18',TURN,.4,'Hold the brake, then drive forward in the original lane.',
    [K(0,0,R),K(.2,.86,STOP),K(.34,1.05,SINK),K(.47,1.06,LOAD),K(.6,1.39,PUSH),
     K(.74,1.99,LAND),K(.88,2.76,TOE)])
add('MV19',PLANT,.34,'Extend the angled push into an invented skid and recovery.',
    [K(0,0,LAND),K(.18,.78,WIDE),K(.34,1.14,WIDE,-.13,rs=67,ls=22,lk=112,z=.56,side=-28,lw=75),
     K(.53,1.31,SINK,-.29,lw=48,rw=60),K(.8,1.43,SET,-.33)])
DOWN = dict(z=.15,fall=88,lt=4,lk=14,rt=15,rk=41,la=140,ra=99,lw=30,rw=56)
def prone(x,y,end):
    return [K(t,x,DOWN,y,90,nod=n) for t,n in [(0,-24),(.2,-15),(.49,-22),(end,-31)]]
add('MV20',LOW,.36,'Raise the escape step over a player already down.',
    [K(0,0,LAND),K(.14,.52,TOE),K(.27,1.01,LIFT),K(.36,1.36,SUMMIT,z=1.22),
     K(.53,1.97,R),K(.66,2.5,mirror(TOE)),K(.77,3,LAND)],prone(1.35,0,.77))
add('MV21',HIT,.29,'Reduce the shoulder collision to a brush between teammates.',
    [K(0,0,LAND),K(.14,.59,TOE,.12),K(.29,1.15,R,.23,side=-6),K(.44,1.54,OPEN,.08),K(.62,2.2,LAND,-.07)],
    [K(0,.15,R,1),K(.14,.68,A,.85),K(.29,1.2,LAND,.74),K(.44,1.84,TOE,.88,side=9),K(.62,2.53,R,.99)])
add('MV22',BLOCK,.32,'Use the blocker overlap to stage a narrow shoulder turn.',
    [K(0,0,LAND),K(.13,.56,TOE,twist=31),K(.22,.95,R,twist=54),
     K(.32,1.34,mirror(PASS),twist=69,look=-48),K(.46,1.96,LAND,twist=30),K(.6,2.62,TOE)])
add('MV23',LOW,.42,'Develop the escape into a single-foot running jump.',
    [K(0,0,LAND),K(.12,.57,TOE),K(.26,1.24,LIFT),K(.42,1.99,SUMMIT),
     K(.58,2.71,AIR,z=1.23),K(.71,3.29,R),K(.83,3.87,mirror(TOE)),K(.94,4.41,LAND)])
SQUAT=dict(LOAD,lt=57,rt=57,lk=105,rk=105,la=-51,ra=-51,le=22,re=22)
EXT=dict(UP,lt=5,rt=5,lk=11,rk=11,lf=-35,rf=-35,la=112,ra=112,le=32,re=32,z=1.13)
TOP=dict(EXT,z=1.6,la=163,ra=161,le=14,re=12,lk=33,rk=37,nod=-21)
add('MV24',START,.58,'Adapt low drive to a two-foot vertical jump. Flight invented.',
    [K(0,0,SET),K(.22,0,SQUAT),K(.39,.05,EXT),K(.58,.08,TOP,z=1.53),K(.7,.1,TOP),
     K(.91,.14,TOP,z=1.39,la=112,ra=117),K(1.03,.16,EXT),K(1.17,.17,SINK),K(1.47,.18,SET)])
add('MV25',TURN,.34,'Use the braking flexion for an invented hard landing.',
    [K(0,0,TOP),K(.21,.12,EXT,z=1.39,la=76,ra=81),K(.34,.22,EXT,la=19,ra=23),
     K(.51,.31,SQUAT,z=.57,lk=121,rk=121,lean=53),K(.67,.33,SINK),K(.96,.35,SET)])
add('MV26',CARRY,.43,'Add a look back to the sideline stride.',
    [K(0,0,LAND),K(.12,.54,TOE,look=53),K(.24,1.08,R,look=70,twist=26),
     K(.43,1.91,LAND,look=75,twist=54),K(.55,2.47,TOE,look=43,twist=31),K(.66,3.02,R)])
add('MV27',DASH,.35,'Point into a new lane over the running cadence.',
    [K(0,0,LAND),K(.12,.63,TOE,lw=42),K(.23,1.2,R,la=56,lw=58,le=26,lh=59),
     K(.35,1.8,A,la=85,lw=63,le=4,lh=63,look=37),K(.48,2.45,LAND,lw=42),K(.6,3.1,TOE)])
add('MV28',DASH,.14,'Isolate the left foot roll from the profile and slow it for inspection.',
    [K(0,0,A),K(.08,.29,LAND),K(.14,.57,PASS),K(.23,.99,TOE),K(.31,1.4,AIR),K(.4,1.83,R)])
add('MV29',PLANT,.27,'Amplify the counterbalance arm over the right plant.',
    [K(0,0,LAND),K(.12,.48,TOE),K(.23,.9,WIDE,rw=58),K(.27,.99,WIDE,.08,14,rw=76,rh=65,side=34),
     K(.41,1.19,PUSH,.47,58,rw=41),K(.59,1.54,LAND,1.16,68)])

# Ball carriers. Retain only the free arm swing from an unladen gait.
def runner(p, **kw):
    return run(p, **kw)
L, B, F, H, D, P, W, G, V = map(runner,[LAND,R,TOE,AIR,A,PUSH,WIDE,SET,SINK])
SHIELD = dict(SINK,**COVER)
CAP = dict(LAND,**COVER)
BRACE = dict(SET,la=53,le=46,ra=59,re=44,lean=35)
def lead(end,side=0):
    return [K(t,x,p,y+side) for t,x,p,y in [(0,1.05,BRACE,0),(.19,1.57,dict(BRACE,lt=54,lk=90),0),
        (.36,1.96,BRACE,.14),(.54,2.3,dict(BRACE,rt=61,rk=92),.4),(end,2.8,BRACE,.74)]]
def opponent(end):
    return [K(0,2.45,SET,.42,180),K(.18,2.09,LOAD,.36,180),K(.34,1.92,BRACE,.31,180),
            K(.5,2.13,mirror(STOP),.47,170),K(end,2.36,SET,.69,147)]
carry('RU01',CARRY,.26,'Right tuck seen by the pylon. Add the preceding two-hand gather.',
      [K(0,0,SET,**MESH),K(.15,.47,CAP),K(.26,.91,F),K(.38,1.5,B),K(.52,2.22,D)])
carry('RU02',CARRY,.23,'Keep the right elbow close through a run cycle.',layer(stride(.23,1.5,fast),**TUCK))
carry('RU03',BLOCK,.29,'Two hands across the ball throughout the direction change. Adapt to a loop.',
      layer(stride(.29,1.02,jog),**COVER))
carry('RU04',BLOCK,.37,'Use the two-hand cover as an invented transfer through center chest.',
      [K(0,0,L),K(.15,.6,F),K(.23,.95,R,**COVER),K(.32,1.34,mirror(PASS),**MESH),
       K(.42,1.77,A,**MESH),K(.51,2.18,mirror(B),**mirror(COVER)),K(.65,2.86,mirror(L))],
      ball=('switch',.32,.42))
carry('RU05',BLOCK,.36,'Shorten the approach behind the blocker before accelerating.',
      [K(0,0,L),K(.16,.53,B),K(.36,.94,SHIELD),K(.54,1.33,P,-.12,-21),
       K(.68,1.99,L,-.4,-18),K(.81,2.66,F,-.63,-12)],lead(.81))
carry('RU06',BLOCK,.28,'Cut behind the visible block. Exit path inferred after overlap.',
      [K(0,0,B),K(.15,.59,D,.14,12),K(.28,1.06,mirror(WIDE),.29,4,**COVER),
       K(.41,1.36,mirror(PUSH),.1,-48,**COVER),K(.56,1.8,B,-.47,-45),K(.77,2.7,L,-1.22,-26)],lead(.77))
carry('RU07',BLOCK,.46,'Stage the runner waiting at the blocker’s right hip.',
      [K(0,0,G,-.26),K(.2,.54,L,-.28),K(.33,.97,F,-.25),K(.46,1.3,SHIELD,-.22),
       K(.61,1.87,P,-.28),K(.78,2.76,L,-.32)],lead(.78))
carry('RU08',BLOCK,.31,'Extend the cut around a congested lane to an outside race.',
      [K(0,0,L),K(.17,.69,F),K(.31,1.12,W),K(.44,1.35,P,.35,65),
       K(.59,1.59,L,1.05,66),K(.72,2.01,F,1.62,44),K(.84,2.59,B,2.03,24)],lead(.84,-.44))
carry('RU09',HIT,.37,'Borrow the shoulder drive and add a protected ball.',
      [K(0,0,L),K(.13,.67,F),K(.24,1.16,B,lean=31),K(.37,1.55,SHIELD,lean=54,nod=-34),
       K(.51,1.87,P,lean=43),K(.65,2.36,L,lean=35)])
carry('RU10',HIT,.34,'Off-ball collision adapted to a left shoulder charge.',
      [K(0,0,L),K(.16,.53,F),K(.27,.93,V,twist=-21,lean=43),K(.34,1.06,V,lean=48,twist=-30),
       K(.48,1.25,P,lean=38),K(.72,1.8,L)],opponent(.72))
carry('RU11',PLANT,.26,'Add a right fake and widen the support from the drill.',
      [K(0,0,L),K(.13,.55,F,-.13,-13,look=-21),K(.26,1.01,W,-.29),K(.4,1.33,P,.04,42),
       K(.54,1.81,L,.49,37),K(.67,2.39,F,.87,24)])
carry('RU12',PLANT,.48,'Pair the wide plant with a second mirrored fake.',
      [K(0,0,L),K(.21,.91,W,-.14),K(.35,1.31,P,.14,29),K(.48,1.72,mirror(WIDE),.42,8,**COVER),
       K(.63,2.08,mirror(PUSH),.18,-38,**TUCK),K(.79,2.67,B,-.26,-30)])
carry('RU13',TURN,.35,'Suspend the free knee above the braking foot before bursting.',
      [K(0,0,B),K(.18,.62,L,lt=41,lk=52,rt=43,rk=87),K(.35,.77,G,lt=27,lk=54,rt=58,rk=80,lean=8),
       K(.44,.81,G,rt=52,rk=78,lean=26),K(.58,1.18,F),K(.74,1.94,B)])
carry('RU14',BLOCK,.42,'Turn the two-arm shield into a full invented spin.',
      [K(0,0,L),K(.17,.65,SHIELD,0,35),K(.29,.88,CAP,.1,102),K(.42,1.11,SHIELD,.27,190),
       K(.56,1.34,R,.47,284,**COVER),K(.7,1.69,P,.56,349),K(.86,2.42,L,.58,360)])
carry('RU15',HIT,.34,'Interrupt an invented spin at shoulder contact.',
      [K(0,0,L),K(.17,.58,SHIELD,0,-38),K(.28,1.02,CAP,.02,-86),K(.34,1.29,SHIELD,.02,-109),
       K(.51,1.26,W,-.16,-82),K(.72,1.33,G,-.31,-48)],opponent(.72))
carry('RU16',HIT,.34,'Redirect the contact into a free-arm post against the pad.',
      [K(0,0,L),K(.17,.6,F,la=49,le=75),K(.28,.91,B,la=78,le=29),
       K(.34,1.06,run(PASS),la=90,le=6),K(.49,1.54,D,-.08,-12,la=64,le=39,lw=17),
       K(.71,2.56,L,-.5,-20)],opponent(.71))
def reach(end):
    return [K(0,1.45,LOAD,1.55,-90),K(.16,1.44,SINK,1.23,-90,lean=54),K(.3,1.42,DOWN,.91,-90,fall=69,la=163,ra=153),
            K(.45,1.44,DOWN,.73,-90,la=167,ra=162),K(end,1.49,DOWN,.67,-90)]
carry('RU17',LOW,.35,'Lift the escape over the low reach into an invented hurdle.',
      [K(0,0,L),K(.12,.52,F),K(.25,1.1,run(LIFT)),K(.35,1.54,run(SUMMIT)),
       K(.49,2.15,H,z=1.2),K(.62,2.73,B),K(.76,3.32,D)],reach(.76))
carry('RU18',LOW,.29,'Emphasize the high stride past the falling defender.',
      [K(0,0,L),K(.14,.7,F),K(.23,1.11,H,rt=88,rk=108),K(.29,1.39,B,lt=68,lk=124),
       K(.41,1.94,D,lt=92,lk=109),K(.56,2.69,L),K(.68,3.3,F)],reach(.68))
carry('RU19',HIT,.34,'Change the contact height for a duck beneath the reach.',
      [K(0,0,L),K(.16,.73,F),K(.27,1.22,SHIELD,-.06,lean=45),K(.34,1.55,SHIELD,-.13,lean=62,side=-18),
       K(.51,2.19,P,-.27,-11),K(.67,2.99,L,-.39,-6)],
      [K(0,2.45,SET,.59,180),K(.21,2.18,UP,.55,180,la=72,lw=43),K(.34,1.99,UP,.49,180,la=86,lw=70,lh=65),
       K(.51,1.81,SET,.44,197),K(.67,1.7,SET,.36,225)])
carry('RU20',PLANT,.34,'Add two-foot flight to the lateral push.',
      [K(0,0,G),K(.16,.19,W),K(.26,.37,G,.29,lf=-32,rf=-35,z=1),
       K(.39,.58,G,.69,z=1.15,lk=77,rk=84),K(.55,.81,mirror(WIDE),1.15,**TUCK),K(.74,1.13,P,1.32)])
carry('RU21',BLOCK,.36,'Overlap hides the exact spacing. Stage a guiding palm behind the blocker.',
      [K(0,0,L,-.19),K(.19,.77,B,-.12,la=65,le=37),K(.36,1.25,L,-.08,la=71,le=18),
       K(.54,1.64,B,.04,la=69,le=15,lw=15),K(.68,2.09,P,-.09,-26),K(.84,2.76,L,-.43,-18)],lead(.84))
carry('RU22',CARRY,.34,'Pylon approach adapted to two narrow boundary strikes.',
      [K(0,0,L),K(.13,.66,F,-.17,-12),K(.24,1.19,B,-.28,rs=-5,side=18),
       K(.34,1.68,D,-.28,side=24,lw=39),K(.45,2.23,L,-.19,10,side=17),K(.59,2.91,F,.03,21)])
PRONE = run(DOWN,fall=78,la=117,le=45,nod=-32,lean=0,roll=15)
# Let the free elbow fold outward against the turf as the torso settles.
SETTLE = dict(PRONE,la=167,le=31,lw=30,lh=8)
carry('RU23',DIVE,.47,'Borrow the defender’s dive silhouette and invent a secured tuck.',
      [K(0,0,L),K(.14,.69,F,fall=15,lean=23),K(.27,1.38,PRONE,z=.92,fall=49),
       K(.47,2.38,PRONE,z=.57,fall=70),K(.61,3.02,SETTLE,z=.2,fall=86),K(.87,3.53,SETTLE,fall=91)])
carry('RU24',CARRY,.44,'Add a one-handed extension beyond the filmed tuck.',
      [K(0,0,L),K(.16,.7,F),K(.28,1.24,B,ra=47,re=79),K(.44,1.9,D,ra=99,re=5,rh=0,twist=18),
       K(.56,2.44,L,ra=71,re=43),K(.75,3.17,SHIELD)])
carry('RU25',LOW,.45,'Heighten the escape into an invented leap and two-hand reach.',
      [K(0,0,CAP),K(.15,.55,SHIELD),K(.27,1.01,run(LIFT)),K(.45,1.67,SUMMIT,z=1.61,fall=24,la=123,ra=123,le=14,re=14,lw=-18,rw=-18,lh=-26,rh=-26),
       K(.63,2.29,PRONE,z=1.35,fall=47),K(.81,2.94,PRONE,z=.81,fall=62),K(1,3.51,SETTLE,z=.2,fall=84)])
carry('RU26',CARRY,.51,'Pylon approach seen. Invent the outward dive and stretch.',
      [K(0,0,L),K(.15,.68,F,-.16,-13),K(.29,1.31,PRONE,-.39,-19,z=1,fall=39,roll=-22,ra=99,re=48),
       K(.51,2.24,PRONE,-.76,-18,z=.63,fall=66,roll=-45,ra=152,re=9,rh=0),
       K(.69,2.96,PRONE,-1.06,-14,z=.23,fall=84,roll=-52,ra=136,re=17),K(.94,3.47,PRONE,-1.27,-10,roll=-59)])
SEAT = dict(COVER,z=.17,lt=49,lk=8,rt=71,rk=48,fall=-45,lean=17,nod=14,lf=43,rf=37)
carry('RU27',TURN,.46,'Use the extended braking leg to enter an invented feet-first slide.',
      [K(0,0,B),K(.2,.96,STOP,**COVER),K(.34,1.54,SEAT,z=.55,fall=-26),K(.46,2.01,SEAT),
       K(.68,2.68,SEAT,fall=-54,lt=38),K(1.06,3.07,SEAT)])
KNEEL = dict(COVER,z=.53,lt=89,lk=91,rt=7,rk=99,rf=-73,lean=23,nod=-6)
carry('RU28',BLOCK,.52,'Retain the two-hand shield through an invented kneel.',
      [K(0,0,CAP),K(.22,.49,SHIELD),K(.39,.64,KNEEL,z=.69,lt=71,rt=12,rk=87),
       K(.52,.68,KNEEL),K(.81,.68,KNEEL,lean=15,nod=7)])

# Character and sideline accents. Equipment has no independent transform
# here, so use body follow-through and a delayed head recoil.
add('ID01',DASH,.19,'Quicker recovery than the six-frame dash step.',
    stride(.19,1.61,[(0,LAND),(.25,PASS),(.47,TOE),(.73,dict(AIR,rt=69))]))
add('ID02',DASH,.26,'Broaden the profile gait and stay loaded longer.',
    stride(.26,1.42,[(0,dict(LAND,lt=42,lk=46,ls=9,rs=8)),(.33,dict(PASS,lt=28,lk=52,ls=11,rs=8,z=.9)),
                     (.62,dict(TOE,lt=-6,lk=32,ls=11,rs=9)),(.84,dict(AIR,rt=46,ls=9,rs=9))]))
add('ID03',HIT,.27,'Adapt the short shoulder drive to a wide blocking gait.',
    layer(stride(.27,.73,jog),lw=38,rw=38,la=31,ra=31,le=82,re=82,lean=33,nod=-24,ls=16,rs=16))
add('ID04',BLOCK,.48,'Mirror the ball cradle, shift weight and unload the guide hand.',
    [K(0,0,SET,**MESH),K(.21,0,SET,.03,8,**mirror(COVER)),
     K(.48,0,SET,.06,14,**mirror(TUCK),ra=36,re=78,twist=22),K(.8,0,SET,.05,10,**mirror(TUCK))],ball='left')
add('ID05',CARRY,.37,'Invent a scan with the helmet leading the chest.',
    [K(0,0,SET),K(.17,0,SET,look=-43),K(.37,0,SET,look=-61,twist=-23,nod=-28),
     K(.6,0,SET,look=-9,twist=-29),K(.91,0,SET)])
add('ID06',BLOCK,.32,'Settle the hands together. Individual finger pressure is untracked.',
    [K(0,0,SET,ra=39,re=72,rh=-27),K(.15,0,SET,**MESH),K(.32,0,SET,**COVER),K(.64,0,G)],ball='right')
add('ID07',HIT,.33,'Stage a short free-hand brace on a nearby player.',
    [K(0,0,SET),K(.17,.19,SET,la=52,le=51),K(.33,.36,SET,la=73,le=23),
     K(.51,.28,SET,la=59,le=42),K(.77,.12,UP)],
    [K(0,1.34,SET,.17,180),K(.26,1.19,SET,.17,180),K(.44,1.25,SET,.19,180),K(.77,1.43,UP,.22,180)])
add('ID08',HIT,.27,'Shoulder recoil stands in for gear movement. Cloth is untracked.',
    [K(0,0,BRACE),K(.21,.33,BRACE),K(.27,.32,SET,lean=6,twist=23,lw=39),
     K(.39,.26,SET,lean=18,twist=-11,rw=36),K(.54,.21,SET,twist=5),K(.75,.2,SET)])
add('ID09',HIT,.34,'Suggest shell movement with head recoil and a manual reseat. Helmet stays attached.',
    [K(0,0,SET),K(.22,.26,SET,lean=8),K(.34,.23,SET,nod=22,look=25),K(.5,.17,UP,nod=-16),
     K(.78,.17,UP,ra=75,re=111,rh=-25,nod=12),K(1.15,.17,UP)])
add('ID10',PLANT,.92,'Relax the wide stance into an invented selection pose.',
    [K(0,0,UP),K(.43,0,UP,.04,twist=9,look=-7),K(.92,0,UP,.06,twist=14,look=-14,le=41),
     K(1.57,0,UP,-.04,twist=-8),K(2.14,0,UP)])
add('ID11',START,.46,'Turn the first drive into a single lineup step.',
    [K(0,0,UP),K(.18,.07,SET),K(.31,.26,walk[2][1]),K(.46,.51,mirror(walk[0][1])),
     K(.7,.69,UP,twist=11),K(1,.7,UP)])
def entrance(offset,y,turn):
    path=stride(.26,1.13,jog)
    return [(t,dict(p,x=p['x']+offset,y=y+turn*t)) for t,p in path]+[
        K(.77,3.13+offset,mirror(STOP),y+turn*.77),K(.99,3.58+offset,SINK,y+turn),
        K(1.27,3.68+offset,SET,y+turn)]
add('ID12',DASH,.77,'Stage three runners spreading into formation from profile strides.',
    entrance(0,0,0),entrance(-.68,.93,.81),entrance(-.94,-.98,-.89))
add('ID13',CARRY,.76,'Pylon action motivates an invented sideline cheer.',
    [K(0,0,UP),K(.24,0,UP,look=38),K(.5,.03,SET,look=49,twist=18),
     K(.76,0,UP,la=146,ra=164,lw=28,rw=19,look=35),K(1.1,0,UP,la=57,ra=69),K(1.43,0,UP)])
add('ID14',CARRY,.49,'Stage a sideline step away from the approaching runner.',
    [K(0,0,UP,0,-90),K(.19,0,SET,0,-90,look=-52),K(.32,0,STOP,.21,-90,lw=58),
     K(.49,.02,mirror(SET),.66,-90,lean=-9,rw=45),K(.7,.06,UP,.82,-90,look=47),K(.96,.04,UP,.78,-90)],
    [K(0,-2.46,LAND,-.86,14),K(.23,-1.19,R,-.54,14),K(.46,.04,LAND,-.23,14),
     K(.7,1.32,R,.11,14),K(.96,2.65,LAND,.46,14)])

# Second look at the profile sprint. Separate the passing arms from the
# leg cycle. The original wrist detector swaps hands around F542/548,
# so blend those frames through rather than snapping.
_run_keys = [
# z,lean,twist, left/right leg angle+knee, shoe, left/right arm and elbow
(.885,20, 12, 39,29, -8, 95,  3,-72, -58, 78, -8, 70),
(.931,20,  8, 24,24,  4,119,  0,-83, -21, 74,-32, 52),
(.932,21,  1,  8,37, 23,129, -3,-76,   5, 79,-50, 47),
(.949,21, -8,-14,27, 46,119,-35,-48,  14,109,-68, 53),
(1.01,19,-13,-24,38, 57, 85,-56,-24,  17,126,-77, 59),
(1.02,18,-15,-18,64, 53, 52,-74, -6,  12, 94,-75, 65),
(.893,17,-12,-11,92, 42, 31,-78,  2,   0, 57,-64, 72),
(.936,16, -5, -1,104,25, 18,-80,  0, -16, 49,-31, 76),
(.926,15,  1, 24,120,12, 27,-72,  0, -34, 51,  0, 91),
(.954,14, 11, 42,112,-10,34,-45,-32, -51, 69, 14,110),
(1.01,14, 21, 52, 83,-24,32,-28,-51, -70, 79, 25,119),
(1.02,17, 19, 48, 50,-16,68, -4,-69, -65, 88,  9,110)]
CLIPS['MV05'].update(ref='dash:542-554',actors=[[
    K(i/30, i*.295, dict(z=z,lean=ln,twist=tw,nod=-ln*.68,
    lt=lt,lk=lk,rt=rt,rk=rk,lf=lf,rf=rf,la=la,le=le,ra=ra,re=re,
    lw=9,rw=9,lh=-13,rh=-13)) for i,(z,ln,tw,lt,lk,rt,rk,lf,rf,la,le,ra,re) in enumerate(_run_keys+_run_keys[:1])
]])


# Projection polish on those keys, using the calibrated rig segment lengths.
# The passing arm travels out of the camera plane. Keep the toe contact and
# phase from the hand keys and add shoulder roll and upper-arm abduction.
_sprint_channels = 'lt lk rt rk ls rs la le ra re lw lh rw rh twist lean side'.split()
_profile = [
    (45.1, 33.8, -7.4, 85.6, -0.9, -0.7, -62.1, 86.0, -12.7, 77.7, 25.1, -23.4, 12.7, 4.8, 15.8, 21.9, -7.6),
    (34.2, 29.9, 4.0, 110.0, -5.9, -5.5, -20.3, 73.9, -34.0, 43.2, 19.1, -20.8, 5.0, -9.9, 16.2, 20.9, -8.6),
    (12.9, 47.5, 27.1, 123.6, 3.0, -10.3, 1.9, 84.1, -51.6, 35.7, 23.3, -28.4, 5.6, -1.0, 12.0, 21.1, -8.7),
    (-14.6, 32.3, 51.4, 117.4, 7.5, -10.1, 7.8, 115.5, -74.6, 47.8, 38.7, -34.4, 9.0, -8.5, -0.1, 26.0, -2.3),
    (-26.4, 38.8, 62.0, 86.0, 3.9, -7.1, 9.2, 133.2, -85.1, 56.5, 44.6, -35.9, 6.4, -9.2, -5.5, 24.4, -1.3),
    (-20.0, 63.2, 55.0, 50.3, 0.7, -5.2, 0.9, 102.7, -80.4, 57.7, 47.7, -42.9, 10.5, -8.9, -6.2, 25.7, -2.3),
    (-10.0, 93.0, 44.2, 31.5, 2.7, -1.3, -13.5, 65.2, -65.8, 68.6, 39.2, -39.9, 12.1, -6.5, -6.9, 23.9, -5.2),
    (3.9, 108.2, 28.0, 22.8, 3.8, 2.0, -23.5, 54.7, -31.4, 76.5, 18.2, -43.8, 9.9, 5.3, -6.3, 23.2, -10.5),
    (29.6, 125.5, 20.8, 43.0, 1.7, 13.7, -36.4, 63.6, -0.8, 87.5, 15.5, -42.4, 3.9, 8.9, -0.3, 20.2, -12.2),
    (49.1, 118.2, -16.6, 28.5, 6.0, 5.5, -48.6, 94.8, 13.1, 107.0, 9.4, -37.8, 3.6, 0.2, 22.5, 6.6, -13.9),
    (60.1, 89.8, -28.6, 24.0, 5.5, 7.5, -74.6, 98.6, 26.6, 119.5, 23.5, -38.8, 3.5, -3.8, 27.8, 6.3, -13.2),
    (55.2, 55.2, -20.4, 56.0, 1.8, 5.4, -69.3, 107.4, 10.2, 117.7, 21.8, -30.9, 8.3, 2.4, 26.7, 11.9, -11.9),
]
for (_t, _p), _a in zip(CLIPS['MV05']['actors'][0], _profile + _profile[:1]):
    _p.update(zip(_sprint_channels,_a))
