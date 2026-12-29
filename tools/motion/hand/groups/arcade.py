"""Boards, style and whistle. Time in centiseconds, distance in centimetres."""
CLIPS = {}
CUT = 'rb:9192-9250', 'Wide outside plant. '
RUN = '629070:2212-2294', 'Right tuck by pylon. '
HIT = '629070:4984-5009', 'Off-ball shoulder drive. '
MISS = '629070:2119-2152', 'Low attempt misses. '
PASS = 'qb:57115-57195', 'Plant and arm follow-through. '
CATCH = 'qb:60255-60292', 'Overhead reception through turn. '
BRAKE = 'qb:122362-122477', 'Extended braking step near stripe. '
DROP = 'rb:47317-47440', 'Two-hand reach on a miss. '

def pose(z,lean,lt,lk,rt,rk,la=0,le=24,ra=0,re=24,**a):
    return dict(z=z/100,lean=lean,lt=lt,lk=lk,rt=rt,rk=rk,
                la=la,le=le,ra=ra,re=re,**a)

def k(t,p,x=0,y=0,yaw=0,**a):
    return t/100,dict(p,x=x/100,y=y/100,yaw=yaw,**a)

def add(name,src,note,event,*actors,ball=None):
    CLIPS[name]=dict(ref=src[0],note=src[1]+'Staged '+note+'.',
                     event=event/100,actors=list(actors),ball=ball)

tuck=dict(ra=0,re=127,rh=-31)
A=pose(90,17,55,60,-12,30,-31,85,44,78,rf=-26,twist=-10)
B=pose(90,18,-11,30,56,61,42,79,-31,85,lf=-28,twist=11)
a=dict(A,**tuck)
b=dict(B,**tuck)
plant=pose(79,25,6,43,51,56,30,68,14,55,rs=21,lf=-23,side=12,nod=-12)
load=pose(69,34,49,84,40,81,-23,41,-24,44,ls=9,rs=14,nod=-17)
land=pose(76,29,47,72,15,70,30,43,12,39,lw=36,rw=37,lf=4,rf=-24)
hold=pose(83,15,33,58,25,53,18,112,10,124,lh=-51,rh=-32)
guard=pose(81,22,35,63,33,63,35,52,37,51,lw=19,rw=18,rs=18,ls=18)
drive=pose(75,33,57,78,0,46,59,25,60,30,rf=-34,nod=-16,lh=-18,rh=-17)
grip=pose(73,31,22,70,55,78,41,54,46,54,ls=19,rs=16,lw=17,rw=16,lh=-42,rh=-42)
cock=pose(82,-8,42,47,-4,37,77,23,200,92,rw=26,twist=-40,look=32)
fire=pose(89,9,30,39,-15,24,0,100,123,14,rf=-32,twist=23,nod=-9)
follow=pose(89,26,18,43,-12,60,-25,68,31,18,rh=-58,rw=-24,twist=48,look=-30)
rise=pose(111,4,75,94,-13,26,90,43,88,44,rf=-42,nod=-26,lh=-30,rh=-30)
high=pose(133,-5,35,63,5,48,140,17,140,17,nod=-39,lh=-24,rh=-24,lw=-12,rw=-12)
secure=dict(hold,z=1.12,lt=12,lk=26,rt=58,rk=78,twist=14)
def bank(time, actors):
    path=actors[0][:,40].copy()
    release=round(.45*60)
    x,y,z=path[release]
    for i in range(release+1,len(time)):
        dt=time[i]-time[release]
        # Reflect the lateral velocity at the board 0.20s after release.
        path[i]=[x+10.8*dt,y-7.88*min(dt,.2)+7.2*max(0,dt-.2),z+1.3*dt-4.905*dt**2]
    return path

def spike(time, actors):
    path=actors[0][:,40].copy()
    release=round(.46*60)
    x,y,z=path[release]
    impact=.1
    for i in range(release+1,len(time)):
        dt=time[i]-time[release]
        u=dt-impact
        height=z+((.10-z)/impact+4.905*impact)*dt-4.905*dt**2 if u<0 else .10+2.7*u-4.905*u**2
        path[i]=[x+1.3*dt,y,height]
    return path

# Wall plane at x=0. The bent right leg takes over from the left toe.
step=pose(101,7,-14,21,112,53,60,73,-30,90,rf=86,lf=-43)
press=pose(117,-11,29,102,126,92,91,42,-29,63,rf=90,lf=-55)
push=pose(130,-17,74,86,96,17,144,22,75,77,rf=90,lf=-27)
floatL=pose(118,-5,48,55,21,82,57,46,42,63,lw=48,rw=49,lf=12,rf=-42)
brace=pose(83,17,45,48,4,49,88,10,0,127,rh=-31,rf=-23)
recoil=pose(74,20,61,79,17,61,55,64,0,128,rh=-32,rf=-19)
add('WL01',BRAKE,'shortened last step toward boards',43,
    [k(0,a,-287),k(18,b,-177),k(33,a,-109,lt=38),k(43,plant,-77,**tuck),k(62,hold,-64)],ball='right')
add('WL02',CUT,'vertical right sole and knee compression',33,
    [k(0,A,-195),k(17,load,-116),k(33,step,-94),k(47,press,-71)])
add('WL03',CUT,'wall extension into a field-side leap',16,
    [k(0,press,-71),k(8,press,-93,z=1.24,rt=111,rk=54,lt=50,lk=97,la=116,ra=20),k(16,push,-98),k(28,floatL,-127,12,21,z=1.4),k(49,land,-190,41,70),k(68,B,-224,73,124)])
add('WL04',BRAKE,'lateral landing into accelerating stride',25,
    [k(0,floatL,-88,0,70,z=1.35),k(16,floatL,-138,27,96,ls=19),k(25,land,-164,49,115,ls=24,side=-19),k(38,plant,-188,73,141),k(56,A,-253,116,151)])
add('WL05',PASS,'tilted delivery and bank off the side board',45,
    [k(0,hold,-45),k(25,cock,-22,0,-19),k(45,fire,0,0,-28,side=26,rw=30),k(60,follow,19),k(90,hold,32)],
    ball=bank)
add('WL06',CATCH,'early head turn to follow a bank',36,
    [k(0,A,-170,0,4,look=20),k(21,B,-92,9,20,look=35),k(36,guard,-74,26,43,look=-56,nod=-14),
     k(55,hold,-85,58,60,look=-31,la=63,ra=63,le=43,re=43),k(71,hold,-104,72,83)],ball=('catchBoth',.55,-6,4,-2))
add('WL07',CATCH,'hands rise after wall kick and close before landing',40,
    [k(0,press,-71),k(8,press,-93,z=1.24,rt=111,rk=54,lt=50,lk=97,la=116,ra=20),k(16,push,-98),k(40,high,-159,21,62,z=1.49),k(57,secure,-209,43,112),k(68,hold,-239,58,132,lean=26)],ball=('catchBoth',.4,-5,-4,-1))
add('WL08',PASS,'airborne rotation and delivery away from wall',39,
    [k(0,press,-71,**tuck),k(7,press,-93,z=1.24,rt=111,rk=54,lt=50,lk=97,la=116,**tuck),k(14,push,-98,**tuck),k(26,cock,-126,17,58,z=1.44,rt=14,rk=70),
     k(39,fire,-166,33,121,z=1.33,lt=56,lk=87),k(55,follow,-216,54,147,z=1.02),k(69,land,-246,63,158)],ball=('release',.39,-8,10,3))
add('WL09',CUT,'sole slides down into a braced crouch',31,
    [k(0,step,-92),k(14,press,-71),k(31,floatL,-65,rt=72,rk=64,rf=64,z=.88,lean=-27),
     k(46,load,-63,lean=-6,lt=65,lk=95,rt=75,rk=87,lw=53,rw=61),k(75,guard,-87)])
add('WL10',BRAKE,'palm stops forward travel then pushes sideways',26,
    [k(0,b,-217),k(14,a,-131,la=48),k(26,brace,-78),k(38,recoil,-68),k(59,plant,-90,37,81,**tuck)],ball='right')
add('WL11',HIT,'upright rear pin to boards',38,
    [k(0,a,-202),k(21,brace,-79),k(38,recoil,-66),k(53,recoil,-65,look=-26),k(71,hold,-59,0,-22)],
    [k(0,A,-338,22),k(21,drive,-174,22),k(38,grip,-119,20),k(53,drive,-120,19),k(71,guard,-129,12)],ball='right')
add('WL12',HIT,'rebound turns into a waist wrap',47,
    [k(0,brace,-78),k(13,recoil,-68),k(30,hold,-101,10,81),k(47,hold,-143,21,158,side=13),k(66,load,-139,26,171,**tuck)],
    [k(0,guard,-382,39),k(13,A,-318,39),k(30,drive,-247,40),k(47,grip,-217,49),k(66,grip,-211,59,lean=38)],ball='right')
add('WL13',MISS,'defender misses outside and checks momentum with both hands',40,
    [k(0,a,-143),k(18,b,-103,24,68),k(40,a,-101,136,98),k(61,b,-143,248,119)],
    [k(0,B,-308,-31),k(18,drive,-189,-32),k(40,brace,-78,-26,ra=85,re=12,rh=0),k(61,guard,-86,-23,look=44)])
add('WL14',CATCH,'two players contest a redirected high ball',44,
    [k(0,plant,-158),k(24,rise,-85,13,33),k(44,high,-58,43,75),k(60,secure,-54,71,111),k(77,hold,-73,95,131)],
    [k(0,B,-280,166,-37),k(24,guard,-156,143,-22),k(44,rise,-108,117,-43,ra=148,re=13,rh=-20),k(60,floatL,-85,144,-4),k(77,land,-61,162,24)],ball=('catchBoth',.44,-6,2,-1))
add('WL15',CATCH,'defender jumps the exit lane and turns upfield',39,
    [k(0,guard,-171,0,23,look=-32),k(17,load,-131,-10,-21),k(39,high,-78,-62,-54,side=18),k(58,secure,-86,-101,-110),k(74,a,-133,-140,-151,la=18,le=112,lh=-51)],ball=('catchBoth',.39,-8,-2,-2))
add('WL16',CUT,'alternating wall steps before field-side descent',41,
    [k(0,A,-161),k(17,step,-92,41),k(29,press,-71,82,lt=87,lk=107),
     k(41,push,-91,123,lt=111,lk=52,lf=90,rt=49,rk=98,rf=30,la=-27,ra=115),
     k(54,floatL,-101,161,lt=97,lk=15,lf=90,z=1.45),k(70,floatL,-128,218,71),k(85,land,-165,262,115)])
add('WL17',CUT,'shoulders lead reversal over right foot',32,
    [k(0,a,-178),k(18,step,-94,**tuck),k(32,press,-71,twist=52,look=33,**tuck),k(48,floatL,-104,11,111,**tuck),k(69,hold,-171,19,176),k(86,b,-232,18,180)],ball='right')
add('WL18',PASS,'backward lateral after leaving board',34,
    [k(0,press,-71,**tuck),k(8,press,-93,z=1.24,rt=111,rk=54,lt=50,lk=97,la=116,**tuck),k(16,push,-98,**tuck),k(34,floatL,-149,11,-101,ra=81,re=15,twist=-26),k(51,land,-198,25,-169),k(70,drive,-243,35,-192)],ball=('release',.34,-4,-6,1.7))

# Power and style
flag=dict(a,la=154,le=14,lw=24,lt=91,lk=95)
prance=dict(b,la=133,le=36,lw=25,rt=92,rk=102)
burst=dict(a,lt=80,lk=88,rt=-18,rk=34,z=1.01,la=-43)
stride=dict(b,rt=81,rk=92,lt=-17,lk=32,z=1.01,la=62)
add('ST01',RUN,'left fist pump',40,[k(0,a),k(20,b,96),k(40,flag,192),k(60,b,288,la=91),k(80,a,384)],ball='right')
add('ST02',RUN,'longer flight on each step',12,
    [k(0,burst),k(12,b,107,rt=12,rk=31,lt=32,lk=109),k(24,stride,214),k(36,a,321,lt=13,lk=31,rt=33,rk=110),k(48,burst,428)],ball='right')
add('ST03',CUT,'deep outside load and left burst',23,
    [k(0,a),k(16,plant,90,rs=30,**tuck),k(23,load,113,9,14,side=25,rs=33,**tuck),k(41,burst,153,82,59),k(65,stride,222,231,64)],ball='right')
add('ST04',MISS,'wrap breaks into backward tumble',32,
    [k(0,b),k(18,a,102),k(32,hold,165,lean=30),k(48,plant,225,-19,**tuck),k(70,burst,349,-55)],
    [k(0,A,320,27,180),k(18,guard,239,26,180),k(32,grip,241,24,180),k(48,guard,286,43,180,z=.63,fall=-46,lt=64,rt=78),
     k(70,A,356,74,180,z=.18,fall=-96,lt=72,rt=36,lean=6)],ball='right')
add('ST05',HIT,'wide defender arrests the runner and pushes back',35,
    [k(0,guard,248,19,180),k(19,guard,223,21,180,ls=28,rs=27),k(35,grip,235,23,180,ls=28),k(55,drive,198,22,180),k(72,grip,157,19,180)],
    [k(0,A),k(19,B,117),k(35,hold,158,lean=29),k(55,hold,120,lean=7),k(72,plant,79,lean=-9)])
add('ST06',HIT,'opposed shoulder hit with symmetric recoil',30,
    [k(0,A),k(15,plant,79),k(30,drive,146),k(47,guard,102,lean=-18),k(71,guard,119)],
    [k(0,B,359,26,180),k(15,land,279,26,180),k(30,grip,218,26,180),k(47,plant,263,32,180,lean=-22),k(71,guard,250,22,180)])
add('ST07',PASS,'deep coil with rapid cross-body finish',50,
    [k(0,hold),k(30,cock,13,twist=-55,lean=-17),k(41,cock,34,ra=159,re=73),k(50,fire,52),k(64,follow,69),k(87,guard,83)],ball=('release',.5,16,1,4))
add('ST08',CATCH,'higher leap with delayed tuck',45,
    [k(0,A),k(16,load,64),k(29,rise,110),k(45,high,165,z=1.55),k(65,secure,234,z=1.26),k(81,hold,279)],ball=('catchBoth',.45,-8,0,-2))
add('ST09',CATCH,'lane break into theft and return',50,
    [k(0,guard),k(19,plant,19,4,25,side=27),k(36,rise,49,67,72),k(50,high,59,122,97,side=28,la=107,ra=107),k(69,hold,30,185,141),k(89,b,-58,213,171,la=18,le=112,lh=-51)],ball=('catchBoth',.5,9,1,-1))
add('ST10',RUN,'arm and shoulder relax over three steps',41,
    [k(0,burst),k(21,stride,148),k(41,a,273,lean=9,la=-14),k(62,b,382,lean=6,la=20)],ball='right')
add('ST11',RUN,'high knee skip with raised free hand',28,
    [k(0,flag),k(14,flag,51,lt=21,lk=42,rt=25,rk=103),k(28,prance,102),k(42,prance,153,rt=22,rk=44,lt=26,lk=98),k(56,flag,204)],ball='right')
add('ST12',RUN,'exposed ball and quick retuck',37,
    [k(0,a),k(17,b,62,ra=35,re=75,rh=0),k(37,a,133,ra=96,re=5,rw=24,rh=10),k(54,b,194,ra=87,re=11,rh=4),k(78,hold,244)],ball='right')
add('ST13',CUT,'full pivot with sweeping leg',39,
    [k(0,b),k(19,plant,76,19,40,**tuck),k(39,a,123,58,174,ls=47,lt=25,lk=28,rt=20,rk=40),k(57,hold,176,64,305),k(77,b,262,52,360)],ball='right')
add('ST14',HIT,'rear shove cuts off raised hand',41,
    [k(0,prance),k(22,flag,70),k(41,prance,125),k(54,land,192,lean=41,**tuck),k(77,a,295,47,24)],
    [k(0,B,-237,15),k(22,A,-98,15),k(41,drive,42,15),k(54,grip,125,15),k(77,guard,174,17)],ball='right')
add('ST15',RUN,'front somersault beyond the line',60,
    [k(0,b),k(19,load,91,**tuck),k(32,flag,152,z=1.06,lt=22,lk=31),k(46,hold,205,z=1.56,fall=62,lt=79,rt=84,lk=111,rk=107),
     k(60,hold,255,z=1.79,fall=171,lt=104,rt=103,lk=131,rk=124),k(77,hold,314,z=1.52,fall=284,lt=73,rt=67,lk=95,rk=94),
     k(94,land,373,fall=360,**tuck),k(123,hold,392,fall=360,la=163,le=7,lh=0)],ball='right')

# Dead ball
stand=pose(93,2,11,22,10,21,ls=7,rs=8)
walk=pose(91,6,25,19,-7,21,-13,20,22,23,rf=-13)
other=pose(91,5,-9,21,26,20,21,21,-11,21,lf=-14)
point=dict(stand,ra=94,re=4,twist=12,look=-10)
up=dict(stand,la=154,ra=155,le=10,re=12,lw=25,rw=24,lean=-7,nod=-15)
down=dict(stand,lean=14,nod=23,la=-14,ra=-15,le=85,re=84,lw=28,rw=27,lh=-29,rh=-30)
add('WH01',BRAKE,'braking arc to walk',40,
    [k(0,A),k(18,B,96,18,19),k(40,walk,166,59,42,lean=-7,lt=35),k(74,other,201,103,55),k(111,walk,228,153,66)])
add('WH02',BRAKE,'spot check then backward step',36,
    [k(0,walk),k(36,stand,26,nod=34,lean=17),k(68,other,7,nod=22),k(97,stand,-25)],ball=[(0,[.74,0,.11]),(.97,[.74,0,.11])])
add('WH03',RUN,'underhand return',43,
    [k(0,hold),k(24,stand,9,ra=-27),k(43,walk,28,ra=63,re=15),k(61,stand,42,ra=77),k(96,other,53,15,52)],ball=('release',.43,3,0,1))
add('WH04',BRAKE,'first-down point and turn toward teammates',46,
    [k(0,other),k(18,stand,15,ra=32,re=104,rh=-44),k(46,point,23),k(78,point,23,look=48),k(113,walk,31,21,74)])
add('WH05',BRAKE,'look along marker then slump',45,
    [k(0,walk),k(22,stand,23,look=51),k(45,down,25,look=37),k(81,other,19,21,89,nod=24)])
add('WH06',HIT,'defenders point as opponent turns away',48,
    [k(0,walk),k(21,stand,25),k(48,point,25),k(89,point,25,look=32)],
    [k(0,other,-81,98),k(21,walk,-39,96),k(48,point,-11,96,ra=112),k(89,up,-5,96)],
    [k(0,stand,146,-53,180),k(21,down,146,-53,180),k(48,walk,134,-78,244),k(89,other,163,-124,324)])
add('WH07',DROP,'check empty palms after missed ball',47,
    [k(0,A,la=88,ra=86,le=17,re=21),k(23,land,79),k(47,stand,102,nod=28,la=31,ra=33,le=68,re=69),k(84,other,99,27,88)])
add('WH08',DROP,'incomplete signal with two outward sweeps',33,
    [k(0,stand),k(15,hold),k(33,stand,lw=78,rw=78,lh=75,rh=75),k(53,hold),k(75,stand,lw=85,rw=85,lh=78,rh=78)])
add('WH09',MISS,'defender gets up and flexes',67,
    [k(0,load,z=.46,lt=6,lk=107,rt=89,rk=112,lf=-77),k(31,land),k(52,up),k(67,stand,lw=76,rw=76,le=145,re=145,nod=18),k(98,stand)])
add('WH10',HIT,'right to left high five',38,
    [k(0,walk,-110),k(22,stand,-77,ra=77,re=59),k(38,stand,-58,ra=108,re=10),k(53,stand,-66,ra=66),k(82,other,-99)],
    [k(0,other,117,0,180),k(22,stand,83,0,180,la=76,le=64),k(38,stand,58,0,180,la=108,le=10),k(53,stand,62,0,180,la=52),k(82,walk,93,0,180)])
add('WH11',RUN,'slow after line and raise ball',63,
    [k(0,a),k(19,b,93),k(41,walk,163,ra=105,re=19),k(63,up,206),k(97,stand,219,ra=171,re=6)],ball='right')
add('WH12',PASS,'overhand spike with short bounce',46,
    [k(0,hold),k(25,up,4,la=36),k(46,stand,22,lean=31,ra=44,re=7),k(62,land,22,ra=-25),k(95,stand,-4,nod=24)],
    ball=spike)
add('WH13',RUN,'scorer greeted by two teammates',60,
    [k(0,b,-185),k(30,hold,-47),k(60,up),k(98,hold,0,0,51)],
    [k(0,A,113,212,-128),k(30,walk,46,118,-128),k(60,stand,24,75,-104,ra=68,re=35),k(98,other,46,121,-81)],
    [k(0,B,148,-244,129),k(30,other,75,-139,129),k(60,stand,37,-82,117,la=74,le=48),k(98,walk,44,-119,148)],ball='right')
add('WH14',RUN,'conceding defender dips helmet and sets hands on hips',53,
    [k(0,guard),k(26,stand,look=24),k(53,down),k(89,down,nod=11,look=-18)])
add('WH15',BRAKE,'coast through buffer and turn back',66,
    [k(0,B),k(21,A,111),k(46,other,199,23,35),k(66,stand,228,58,88,look=43),k(99,walk,188,88,158)])
add('WH16',RUN,'three-player victory pose',75,
    [k(0,a,-167),k(29,hold,-32),k(53,stand,ra=110),k(75,up),k(112,up,look=34)],
    [k(0,B,-225,187,-32),k(29,walk,-104,123,-31),k(53,stand,-41,92),k(75,up,-28,85,la=114,ra=23),k(112,point,-28,85,ra=29,la=161)],
    [k(0,A,-253,-178,28),k(29,other,-125,-123,28),k(53,stand,-66,-91),k(75,point,-43,-86,ra=127),k(112,up,-43,-86,la=38)],ball='right')
add('WH17',BRAKE,'slow walk with dropped shoulders',55,
    [k(0,down),k(29,stand,10,nod=25,lean=12),k(55,walk,48,nod=26,lean=15),k(96,other,96,nod=22,lean=15),k(135,walk,148,nod=17,lean=11)])
add('WH18',CATCH,'both arms beckon to stands',42,
    [k(0,stand),k(23,guard,nod=-36),k(42,up),k(65,stand,lw=57,rw=57,le=91,re=91),k(89,up,look=26),k(123,stand,look=-23)])
