"""Receiver and DB footwork. Beats in centiseconds, field marks in cm.
Player left is inside on the initial stem. Angles stay unwrapped through turns.
"""

CLIPS = {}
CUT = 'rb:9192-9250', 'Wide right step at 9225 opposite a partner. '
ARC = 'rb:47043-47113', 'Left support into a curve before a missed reach. '
BRAKE = 'qb:60202-60245', 'Wide outside foot into reversal at 60229. '
PRESS = '629070:4984-5023', 'Running shoulder contact away from ball. '
REACH = 'rb:47317-47440', 'Extended hands miss the pass at 47382. '
HIGH = 'qb:60255-60292', 'High catch and pull-down through a turn. '
PICK = '629070:4984-5023', 'Leaping interception behind foreground contact. '
DIVE = '629070:4788-4800', 'Defender dives through an incomplete pass. '
CATCH = 'qb:14179-14347', 'Gloves close then withdraw toward chest. '


def pose(z, lean, legs, arms, **kw):
    lt, lk, rt, rk = legs
    la, le, ra, re = arms
    return dict(z=z/100, lean=lean, lt=lt, lk=lk, rt=rt, rk=rk,
                la=la, le=le, ra=ra, re=re, **kw)


def mirror(p):
    flip = {'l'+s: 'r'+s for s in 'tksfaewh'}
    flip.update({v:k for k,v in flip.items()})
    return {flip.get(k,k): -v if k in ('side','twist','look') else v
            for k,v in p.items()}


# L and R name the foot striking. Unload through the opposite knee drive.
stance = pose(79,34,(50,66,5,42),(-15,76,27,83),rf=-18,nod=-20)
low = pose(78,22,(39,68,33,61),(16,87,22,78),ls=17,rs=17,nod=-15)
gather = pose(85,15,(32,54,22,51),(11,86,28,72),ls=5,rs=5)
L = pose(91,15,(30,33,0,86),(-18,82,30,94),rf=-50,twist=-9)
R = mirror(L)
left = pose(96,20,(74,92,-14,32),(-42,79,50,87),rf=-34,twist=-13,nod=-11)
right = mirror(left)
plant = pose(74,24,(39,82,38,47),(-12,83,31,77),rs=32,ls=4,side=15,look=23,lw=23)
reverse = mirror(plant)
brake = pose(77,8,(17,67,54,58),(44,69,-15,83),rs=17,lf=-24,rf=9,rw=25)
step = pose(83,20,(42,54,10,60),(3,75,32,92),ls=11,rf=-27)
tap = mirror(step)
pedal = pose(85,18,(7,44,43,59),(-13,84,29,73),ls=6,rs=5,rf=7,nod=-14)
back = mirror(pedal)
wide = dict(low,ls=35,rs=13,lt=31,lk=58,side=8,look=15)
punch = dict(low,la=73,le=20,ra=69,re=23,lh=-7,rh=-9)
show = dict(la=43,le=68,ra=43,re=68,lh=-27,rh=-27,lean=6)
catch = dict(la=77,le=28,ra=77,re=28,lw=-11,rw=-11,lh=-20,rh=-20,lean=5)
tuck = dict(ra=2,re=131,rh=-35,rw=6)
sky = dict(la=142,ra=142,le=20,re=20,lw=-11,rw=-11,lh=-17,rh=-17,nod=-34,lean=-4)
track = dict(look=63,twist=32,nod=-15)
wave = dict(la=138,le=34,lw=23,look=44,twist=20)
dip = dict(lean=42,side=24,nod=-17,ra=2,re=100,la=-22,le=55)
recoil = dict(lean=-8,la=26,le=83,ra=18,re=92,nod=14)


def k(t, p, x=0, y=0, yaw=0, **angles):
    return t/100, dict(p, x=x/100, y=y/100, yaw=yaw, **angles)


def add(name, ref, event, action, *actors, ball=None):
    CLIPS[name] = dict(actors=list(actors), event=event/100, ref=ref[0],
                       note=ref[1]+'Authored '+action+'.', ball=ball)


start = [k(0,stance), k(12,stance,12,lean=42,lt=39,lk=74)]
stem = [k(0,R), k(11,left,63), k(22,L,132)]
stop = stem + [k(35,brake,193), k(46,plant,218,4,18)]
add('RT01',CUT,23,'three-step launch', start + [
    k(23,right,44,lean=36,z=.88),k(36,R,96,lean=27),k(47,left,147,lean=26),
    k(59,L,212,lean=22),k(70,right,279),k(81,R,350)])
add('RT02',CUT,23,'inside crossing step and stack', start + [
    k(23,plant,28,-7),k(38,left,58,22,41),k(50,L,98,60,38),
    k(62,right,147,84,18),k(74,R,209,94,2),k(86,left,278,94)])
add('RT03',ARC,29,'boundary release', start + [
    k(29,reverse,37,4,-12),k(44,right,62,-39,-60),k(57,R,96,-94,-50),
    k(69,left,147,-131,-23),k(82,L,220,-149,-6)])
add('RT07',CUT,46,'stutter and outside burst', start + [
    k(22,tap,24,-7),k(30,step,34,3),k(38,tap,46,-2),k(46,reverse,53,7),
    k(61,right,83,-21,-35),k(74,R,130,-55,-32),k(87,left,187,-80,-14)])
add('RT08',CUT,24,'split landing and left push', [
    k(0,gather),k(13,gather,10,z=.95,ls=11,rs=11),k(24,low,19,ls=25,rs=25),
    k(34,plant,24,8),k(49,left,56,34,36),k(63,L,110,67,26),k(76,right,173,84,6)])

# Opposing jams. The defender's right hand meets the receiver's left pad.
press = [k(0,low,142,0,180),k(18,gather,135,0,180),k(30,punch,128,0,180)]
rush = start + [k(29,R,38,lean=20,la=56,le=44)]
add('RT04',PRESS,39,'left swipe and escape', rush + [
    k(39,step,64,-19,-24,la=42,le=39,lw=31),k(51,right,99,-53,-36,la=-12,lw=40),
    k(65,R,164,-74,-8),k(80,left,240,-74)],
    press+[k(41,low,145,2,193,la=24,le=21,lw=33),k(60,back,163,-7,217),k(80,step,180,-26,265)])
add('RT05',PRESS,44,'dip and right rip', start + [
    k(27,plant,40,8,14),k(44,step,76,41,38,**dip),k(57,R,119,69,22,ra=98,re=49),
    k(69,left,175,81,6,ra=117,re=24),k(84,L,252,82)],
    press+[k(45,punch,141,8,160,ra=45,rw=25),k(62,low,154,17,135),k(84,tap,181,37,88)])
add('RT06',PRESS,34,'chest stall then reroute', rush + [
    k(37,low,50,**recoil),k(51,brake,45,-4,la=42,le=70),k(65,reverse,53,-11,-20),
    k(80,right,79,-52,-48),k(96,R,131,-91,-24)],
    press+[k(42,punch,129,0,180),k(55,punch,125,-3,184),k(74,wide,135,-22,199),k(96,back,150,-47,225)])
add('CV02',PRESS,30,'press and ride', press + [
    k(43,punch,143,4,168,ra=63),k(59,wide,162,18,151,ra=76,re=21),
    k(73,back,190,40,128,ra=83,re=19),k(90,tap,227,57,77)],
    rush+[k(42,low,60,16,20,**recoil),k(56,step,97,47,33),
          k(73,R,156,89,23),k(90,left,237,116,12)])

add('RT09',CUT,34,'slant and target', stem+[
    k(34,plant,187),k(47,left,232,27,37),k(59,L,278,71,46,**track),
    k(72,right,329,122,49,**show,look=53,twist=42)])
add('RT10',ARC,36,'speed out',stem+[
    k(36,reverse,197,-5,-23),k(50,right,239,-45,-57),k(64,R,253,-115,-86),
    k(77,left,253,-193,-90,look=-57,twist=-27)])
add('RT11',BRAKE,46,'square in',stop+[
    k(59,left,231,37,67),k(72,L,235,99,89),k(84,right,235,166,90),k(96,R,235,239,90)])
add('RT12',BRAKE,60,'hitch and chest target',stop+[
    k(60,step,233,20,93,look=57),k(76,tap,227,29,158),k(89,gather,218,31,180,**show),
    k(104,gather,215,31,180,**catch)])
add('RT13',BRAKE,46,'curl retracing the stem',stop+[
    k(62,step,227,27,104,look=42),k(76,right,196,49,163),k(90,R,137,51,183),
    k(103,left,71,42,191,**show)])
add('RT14',ARC,44,'straight sprint cadence',stem+[
    k(33,right,202),k(44,R,273),k(55,left,345),k(66,L,418),k(77,right,492),k(88,R,567)])
add('RT15',CUT,35,'post with inside look',stem+[
    k(35,plant,205,3,12),k(47,left,265,30,29),k(58,L,320,69,39,look=33),
    k(69,right,374,115,41,**track),k(80,R,429,163,41,**track)])
add('RT16',ARC,44,'deep corner',stem+[
    k(33,right,200),k(44,reverse,266,-3,-14),k(57,right,325,-32,-32),
    k(69,R,379,-81,-44,look=-43),k(81,left,432,-133,-45,look=-65,twist=-29)])
add('RT17',ARC,44,'shallow cross',[
    k(0,R,0,0,81,**track),k(11,left,10,58,81,**track),k(22,L,20,117,81,**track),
    k(33,right,30,177,81,**track),k(44,R,40,236,81,**track)])
add('RT18',BRAKE,74,'inside fake and go',stop+[
    k(60,step,236,39,61,**track),k(74,reverse,258,74,53,look=36),
    k(87,right,300,87,17),k(100,R,365,90),k(112,left,435,90)])
add('RT19',BRAKE,69,'whip back outside',stem+[
    k(35,plant,190,0,19),k(52,step,228,47,58,look=42),k(69,reverse,243,85,44),
    k(85,tap,253,75,-22),k(101,right,267,30,-74),k(115,R,270,-33,-90,look=-50)])
add('RT20',ARC,45,'wheel to deep track',[
    k(0,L,0,0,-90),k(11,right,2,-56,-84),k(23,R,12,-116,-69,side=13),
    k(34,left,41,-173,-53,side=18),k(45,L,89,-217,-32,side=15),
    k(57,right,154,-243,-12,look=39),k(69,R,225,-250,0,**track),k(81,left,301,-250,0,**track)])
add('RT21',CUT,49,'screen delay and retreat',[
    k(0,stance),k(21,low,11),k(35,punch,22),k(49,pedal,7,-11,-14),
    k(66,back,-29,-39,-51),k(84,step,-55,-82,-120),k(102,gather,-81,-106,-159,**show)])
add('RT22',BRAKE,81,'settle and signal',stop+[
    k(57,step,225,18,76),k(69,tap,223,28,135),k(81,gather,216,31,177),
    k(101,gather,209,31,180,**wave),k(120,gather,209,31,180,**show)])
add('RT23',BRAKE,55,'scramble redirect',stem+[
    k(33,right,197,0,0,**track),k(44,R,252,0,8,**track),k(55,plant,289,5,31,**track),
    k(71,step,298,41,104),k(85,right,263,79,138),k(99,R,207,115,152,**show)])
add('RT24',ARC,36,'duck under crossing traffic',stem+[
    k(36,tap,194,12,25,**dip),k(50,left,244,43,18,lean=33),k(63,L,309,51,-5),k(76,right,380,37,-14)])
add('RT25',REACH,57,'delayed hands',stem+[
    k(33,right,198,look=24),k(44,R,264,look=32),k(57,left,335,**catch),k(71,L,399,**show)])
add('RT26',ARC,44,'call in stride',stem+[
    k(33,right,192,la=88,le=67),k(44,R,257,**wave),k(57,left,330,**wave),k(70,L,401,**track)])
add('RT27',PRESS,72,'throttle into block',stem+[
    k(36,brake,193),k(48,step,224),k(59,low,241),k(72,punch,268),k(88,punch,297,lt=13,lk=48,rt=47,rk=66)])

drop = [k(0,pedal),k(11,gather,-28),k(22,back,-59),k(33,gather,-91),k(44,pedal,-122)]
add('CV01',CUT,41,'mirror shuffle',[
    k(0,low),k(14,wide,0,20),k(28,gather,0,47),k(41,wide,0,71,side=-7),
    k(55,mirror(wide),0,53),k(69,gather,0,24),k(84,low)])
add('CV03',CUT,22,'backpedal',drop)
add('CV04',BRAKE,47,'open hip into chase',drop[:4]+[
    k(47,wide,-136,9,47,look=-39),k(62,step,-174,30,104,look=-61),
    k(75,right,-224,53,152),k(89,R,-292,65,175)])
add('CV05',ARC,51,'blind speed turn',[
    k(0,L),k(14,right,74,look=-57),k(27,R,140,7,27,look=-52),k(40,step,181,29,82),
    k(51,tap,181,59,142,look=47),k(66,left,148,72,198,look=29),
    k(80,L,93,49,214),k(94,right,32,4,216)])
add('CV06',ARC,22,'trail and read hands',[
    k(0,R,look=38),k(11,left,67,look=34),k(22,L,133,look=45,la=36,le=50,lw=36),
    k(33,right,200,look=49,lw=17),k(44,R,267,look=38)])
add('CV07',ARC,24,'angled cushion',[
    k(0,L,0,0,24,**track),k(12,right,58,26,24,**track),k(24,R,116,52,24,**track),
    k(36,left,174,78,24,**track),k(48,L,232,104,24,**track)])
add('CV08',CUT,48,'drive out of pedal',drop[:4]+[
    k(48,stance,-117,lean=41),k(62,right,-94,10,16),k(76,R,-42,24,16),k(90,left,27,43,16)])
add('CV09',BRAKE,43,'step across lane',drop[:3]+[
    k(43,plant,-90,7,22),k(57,left,-66,47,63),k(70,L,-44,104,68,look=-46),
    k(82,right,-20,166,62,**show,look=-48)])
add('CV10',CUT,44,'zone drift',[
    k(0,pedal,look=22),k(13,gather,-29,-11,look=26),k(26,back,-62,-24,look=36),
    k(39,low,-83,-37,look=29),k(51,pedal,-98,-42,look=22)])
add('CV11',CUT,35,'zone handoff point',drop[:2]+[
    k(24,back,-56,la=32,lw=42,look=34),k(35,gather,-78,la=86,le=8,lw=71,lh=65,look=55),
    k(52,pedal,-104,la=92,le=6,lw=68,lh=63,look=42),k(70,low,-117)])
add('CV12',BRAKE,46,'bite then deep recovery',stop+[
    k(62,step,225,20,91),k(77,right,195,33,159),k(91,R,135,38,179),k(104,left,67,37,184)])
add('CV13',CUT,66,'containment steps',stem+[
    k(35,brake,190),k(46,step,221,5),k(56,tap,240,1),k(66,low,250),k(81,wide,255,21)])
add('CV14',PRESS,37,'shoulder through screen',stem+[
    k(37,step,189,18,29,**dip),k(52,tap,234,54,38,ra=99,re=33,side=18),
    k(66,left,282,91,34),k(80,L,339,134,34)])
add('CV15',PRESS,35,'collision recoil and pursuit',stem+[
    k(35,brake,191,**recoil),k(48,low,196,-19,-17,side=-24,la=54,lw=43),
    k(63,reverse,199,-43,-38),k(79,right,231,-80,-41),k(94,R,290,-113,-23)])

# Passing lane. Ball coordinates are metres. Possessions follow the right glove.
load = [k(0,gather),k(16,low,14,la=-25,ra=-32,le=36,re=39),k(29,gather,28,**show,z=.96)]
swat = dict(ra=119,re=8,rw=-12,rh=-27,nod=-17,la=-14,lw=33)
land = [k(75,low,102),k(92,step,124),k(109,right,177)]
def flight(*keys):
    return [(t/100,[x,y,z]) for t,x,y,z in keys]


add('PD01',REACH,40,'near-arm breakup',stem+[
    k(40,R,223,**swat),k(55,left,293,ra=66,re=20,rw=-34,rh=-39),k(69,L,363)],
    ball=flight((0,7,0,2),(40,2.85,0,1.69),(69,2,2,.32)))
add('PD02',HIGH,38,'two-hand bat down',load+[
    k(38,gather,35,la=112,ra=112,le=9,re=9,lw=-14,rw=-14,lh=-18,rh=-18),
    k(53,low,50,la=49,ra=49,le=16,re=16,nod=19),k(72,step,83,nod=26)],
    ball=flight((0,6,0,2),(38,1,0,1.65),(61,1.49,0,.11),(72,1.7,0,.23)))
add('PD03',PICK,48,'vertical swat',load+[
    k(40,gather,49,z=1.22,**sky),k(48,gather,61,z=1.31,ra=165,re=6,la=103,le=28,nod=-29),
    k(60,tap,79,z=1.19,ra=104,re=21)]+land,
    ball=flight((0,8,-.2,2.5),(48,.94,-.22,2.41),(75,2,-1,2.55),(109,3,-2,.5)))
add('PD04',CATCH,39,'pick and turn',[
    k(0,low),k(23,gather,22,**show),k(39,step,56,**catch),k(55,tap,85,14,35,**tuck,la=13,le=105,lh=-54),
    k(71,left,118,54,62,**tuck),k(86,L,145,119,73,**tuck)],ball=('catch',.39,-12,0,-1))
add('PD05',PICK,44,'running interception',stem+[
    k(33,right,195,**show),k(44,R,260,**catch),k(55,left,321,**tuck),k(66,L,388,**tuck),
    k(77,right,457,**tuck)],ball=('catch',.44,-10,1,-1))
add('PD06',HIGH,48,'overhead pick and rotation',load+[
    k(48,gather,66,5,17,z=1.26,**sky),k(61,step,83,18,49,z=1.12,**catch),
    k(76,low,97,34,85,**tuck),k(94,right,93,71,112,**tuck),k(110,R,68,134,112,**tuck)],
    ball=('catch',.48,-9,1,-.8))
slide = dict(tuck,la=15,le=137,lw=23,lh=-7,ra=-8,re=142,lt=8,lk=32,rt=11,rk=26)
add('PD07',DIVE,52,'low steal and slide',stem+[
    k(36,right,204,lean=35),k(52,gather,288,z=.78,fall=62,la=148,ra=148,le=13,re=13,lw=-11,rw=-11,lh=-18,rh=-18),
    k(66,step,353,z=.41,fall=79,lean=0,**slide),k(81,gather,397,z=.18,fall=88,lean=-9,**slide),
    k(107,gather,419,z=.16,fall=89,lean=-6,**slide)],ball=('catch',.52,-9,-2,-3))
add('PD08',REACH,40,'upward tip',load+[
    k(40,gather,46,ra=123,re=8,nod=-19),k(53,step,63,ra=154,re=16,nod=-45),k(75,tap,99,nod=-39)],
    ball=flight((0,5,-.2,1.8),(40,1.1,-.21,1.74),(67,1.6,-.55,2.62),(75,1.75,-.66,2.56)))
add('PD09',REACH,38,'bobble and drop',[
    k(0,low),k(23,gather,18,**show),k(38,gather,35,**catch),k(51,low,48,la=41,ra=41,le=41,re=41,nod=23),
    k(68,step,71,lean=46,nod=19),k(91,gather,99,nod=32,lw=29,rw=29)],
    ball=flight((0,6,0,2),(38,1,0,1.45),(51,.94,0,1.06),(79,1.47,0,.11),(91,1.76,0,.27)))

target = [k(0,L,0,52),k(19,R,75,52,**show),k(36,left,142,52,**catch),
          k(51,L,198,52,**tuck),k(68,right,260,52,**tuck),k(85,R,330,52)]
add('PD10',DIVE,51,'rake on tuck',[
    k(0,R,-44),k(20,L,53),k(36,right,134,la=99,le=25,lw=18),
    k(51,R,199,la=38,le=52,lw=9,lh=16),k(68,left,258,la=-36,le=32),k(85,L,314)],target,
    ball=flight((0,6,.52,2),(36,2.07,.52,1.47),(51,2.4,.43,1.25),(85,3,-.53,.14)))
add('PD11',DIVE,36,'swipe through hands',[
    k(0,R,-32),k(19,L,63,look=16),k(36,right,146,la=86,le=12,lw=28,lh=31,look=21),
    k(51,R,201,la=53,le=8,lw=32,look=20),k(68,left,258),k(85,L,319)],target,
    ball=flight((0,7,.52,2),(36,2.07,.52,1.47),(58,3,1.6,1),(85,4,2.5,.1)))
add('PD12',REACH,44,'miss and chase',stem+[
    k(44,R,238,**swat),k(61,step,312,16,24,ra=61,re=12,side=29),k(77,right,362,59,47),k(93,R,404,123,60)],
    ball=flight((0,8,.45,2.45),(44,3.02,.46,2.16),(93,-2,.47,.13)))
add('PD13',BRAKE,46,'return reversal',[(t,dict(p,**tuck)) for t,p in stop]+[
    k(62,step,228,31,107,**tuck),k(77,right,188,50,160,**tuck),k(93,R,121,59,176,**tuck)],ball='right')
add('PD14',PICK,44,'convoy signal',[(t,dict(p,**tuck)) for t,p in stem]+[
    k(33,right,193,la=74,lw=39,look=45,**tuck),k(44,R,255,la=86,le=9,lw=44,lh=46,look=53,**tuck),
    k(55,left,319,la=88,le=12,lw=12,look=22,**tuck),k(66,L,382,**tuck)],ball='right')
