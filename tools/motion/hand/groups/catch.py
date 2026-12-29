"""Receiving. QB 59775/79/83: right wrist relative to shoulder in
screen pixels (94,-8), (64,19), (63,49). Fold through the next step.
All flight, timing, footwork and resolutions are staged in 3D.
"""
CLIPS = {}
# Pelvis, opposing legs, shoe pitches, spread.
feet = {
 'set':(.89,23,44,20,41,0,0,9,9),
 'load':(.72,49,87,38,80,0,0,16,15),
 'A':(.89,37,40,-12,59,2,-38,4,4),
 'B':(.89,-12,59,37,40,-38,2,4,4),
 'a':(.91,9,37,55,106,-8,-28,2,3),
 'b':(.91,55,106,9,37,-28,-8,3,2),
 'plant':(.795,32,66,45,34,0,9,7,23),
 'rise':(.99,3,13,10,16,-17,-18,4,5),
 'fly':(1.31,33,62,-8,35,-34,-29,8,6),
 'top':(1.44,20,44,8,24,-21,-30,6,7),
 'tap':(.97,43,89,11,22,-17,-23,5,-5),
 'drag':(.88,24,44,-24,12,0,-40,5,10),
 'kneel':(.48,16,105,9,100,-78,-78,8,8),
 'pick':(.49,79,122,58,126,0,-25,18,22),
 'float':(.79,3,22,-6,21,-30,-30,6,8),
 'down':(.21,3,16,8,26,-40,-48,8,9),
 'sit':(.28,59,82,46,62,4,12,11,13),
}
# Arm angle, elbow, arm and forearm spread.
ready=(13,73,12,-24)
reach=(66,32,0,-24)
high=(146,24,-5,-17)
fold=(1,121,3,-29)
openhand=(58,24,21,2)
low=(9,28,-2,-21)
def hands(l,r=None,**kw):
    return dict(zip('la le lw lh ra re rw rh'.split(),l+(r or l)),**kw)

poses={
 'ready':hands(ready,lean=11,nod=-9),
 'run':hands((-34,84,6,0),(43,88,4,-9),lean=13),
 'pump':hands((43,88,4,-9),(-34,84,6,0),lean=17),
 'aim':hands((34,72,12,-21),lean=6),
 'open':hands(openhand,nod=-10),
 'chest':hands(reach,lean=6),
 'face':hands((103,23,-3,-20),nod=-21),
 'waist':hands((12,47,1,-25),lean=18,nod=13),
 'scoop':hands(low,lean=47,nod=-4),
 'turf':hands((1,8,-4,-20),lean=65,nod=-8),
 'up':hands((81,68,12,-22),nod=-30),
 'high':hands(high,lean=-5,nod=-43),
 'pull':hands((26,91,7,-35),nod=12),
 'lock':hands(fold,lean=13,nod=8),
 'cover':hands((2,119,-7,-39),(0,124,8,-17),lean=26,twist=-9),
 'carry':hands((-20,82,8,0),fold,lean=15),
 'drive':hands((40,85,4,-13),fold,lean=19),
 'left':hands(fold,(15,87,7,3),lean=12),
 'scan':hands(ready,twist=46,look=60,nod=-31),
 'check':hands(ready,twist=-51,look=-52,nod=-35),
 'sky':hands((45,76,12,-18),nod=-56),
 'cross':hands((67,47,23,3),(53,42,-28,-45),twist=38,side=9,look=10),
 'wide':hands((58,26,-34,-56),(78,23,28,12),twist=-44,side=-17,look=-9),
 'basket':hands((22,54,-22,-51),(38,43,21,3),twist=-30,nod=-12),
 'hook':hands(ready,(-42,34,22,7),twist=-54,look=-43,side=-18,nod=19),
 'blind':hands(openhand,(-66,18,3,-30),twist=24,look=28),
 'snag':hands(openhand,(149,14,31,15),side=-20,nod=-39,look=-32),
 'dip':hands((-30,43,48,12),(7,14,12,1),side=-31,lean=36,nod=6,look=-24),
 'spring':hands((-28,35,10,0),lean=29,nod=-36),
 'launch':hands((110,33,-2,-18),fall=33,nod=-48),
 'dive':hands((152,15,-3,-18),fall=70,nod=-49),
 'slide':hands((64,75,6,-30),fall=85,nod=-35),
 'prone':hands((28,105,10,-36),fall=86,nod=-16),
 'back':hands((116,31,-2,-20),fall=-30,nod=-20),
 'seat':hands(fold,fall=-51,nod=24),
 'supine':hands(fold,fall=-89,nod=27),
 'tilt':hands(fold,roll=44,side=-7),
 'side':hands(fold,roll=82,nod=18),
 'balance':hands((12,16,65,12),fold,side=24,lean=16),
 'wrap':hands((58,32,21,-28),lean=31,nod=-17),
 'swat':hands(ready,(119,20,20,12),nod=-24),
 'chase':hands((21,27,32,13),lean=24,nod=18),
 'lowhit':hands(openhand,fall=40,lean=24,nod=-34),
}

sources={
 'front':('qb:14179-14347','Front glove pull'),
 'stride':('qb:59725-59865','Reach in stride'),
 'high':('qb:60202-60313','Overhead catch and turn'),
 'brake':('qb:122362-122477','Sideline brake, contact obscured'),
 'cut':('qb:60338-60474','Plant and reach through turn'),
 'one':('rb:47043-47113','Single-hand miss'),
 'miss':('rb:47317-47440','Extended two-hand miss'),
 'hit':('629070:4984-5023','Off-ball shoulder contact'),
 'rear':('629070:2384-2411','Closing rear wrap'),
 'two':('629070:3018-3069','Two closing defenders'),
 'clip':('629070:2119-2152','Unsuccessful low tackle'),
 'dive':('629070:4788-4800','Defender dive on incompletion'),
}
# A beat gives legs/upper body, then x, y, heading and optional height.
def track(times, beats):
    keys=[]
    for t,beat in zip(times,beats.split(),strict=True):
        name,*vals=beat.split(',')
        leg,arm=name.split('/')
        p=dict(zip('z lt lk rt rk lf rf ls rs'.split(),feet[leg]))
        p.update(poses[arm])
        p.update(zip(('x','y','yaw','z'),map(float,vals)))
        keys.append((t,p))
    return keys

def play(code,src,flight,beats,*others,t=(0,.16,.32,.46,.68),at=2,hand=None):
    ref,seen=sources[src]
    if hand is None:
        # A grasp with a free arm must stay attached to the carrying side.
        free={'carry','drive','snag','dip','hook','blind','balance'}
        arms={beat.split(',')[0].split('/')[1] for beat in beats.split()[at:]}
        hand='catch' if free & arms else 'catchBoth'
    ball=(hand,t[at],*flight) if isinstance(flight,tuple) else flight
    CLIPS[code]=dict(actors=[track(t,b) for b in (beats,*others)],event=t[at],
                     ref=ref,note=seen+' as reference. Flight and finish staged.',ball=ball)

front=(-10,0,-1)
loft=(-6,0,-5)
deep=(9,-2,-6)
side=(-3,10,-2)
run=(0,.13,.26,.39,.53,.68)
jump=(0,.15,.29,.49,.64,.78,.95)
fall=(0,.16,.31,.46,.59,.74,.98)
play('RC01','front',front,'set/ready set/aim set/chest set/pull set/lock')
play('RC02','front',(-9,0,-2),'set/aim load/ready load/waist load/lock set/cover')
play('RC03','front',(-12,1,-1),'set/ready set/up set/face set/pull load/lock')
play('RC04','high',loft,'load/ready set/up rise/high set/pull load/cover')
play('RC05','cut',(-8,1,-3),'A/run,-1 b/ready,-.4 load/scoop B/waist,.36 a/lock,.81 A/carry,1.4',t=run)
play('RC06','stride',front,'B/pump,-1.35 a/aim,-.7 A/chest b/pull,.53 plant/lock,.92 set/cover,1.02',t=run)
play('RC07','stride',(-4,-10,-1),'A/run,-1.6 b/scan,-.8 B/cross a/pull,.8 A/carry,1.6 b/drive,2.5',t=run)
play('RC08','cut',(4,9,-2),'B/pump,-1.3 a/check,-.6 plant/wide,0,0,-48 load/basket,.22,0,-69 set/lock,.26,0,-86')
play('RC09','cut',side,'set/ready set/aim,0,-.12 plant/wide,0,-.38 load/basket,0,-.5 set/lock,0,-.48')
play('RC10','stride',deep,'B/pump,-1.6 a/scan,-.8 A/cross b/pull,.8 B/drive,1.6 a/carry,2.4',t=run)
play('RC11','brake',(10,3,-5),'A/run,-1.7 b/check,-.85 B/sky a/basket,.85 A/cover,1.7 b/drive,2.6',t=run,at=3)
play('RC12','high',(9,0,-8),'A/scan,-1.45 b/sky,-.72 B/high a/up,.72 A/pull,1.48 b/drive,2.3',t=run)
play('RC13','brake',(9,1,-3),'B/check,-1 a/check,-.36 plant/wide,0,0,-94 set/pull,.09,0,-145 load/cover,.02,0,-171')
play('RC14','cut',(8,0,-4),'A/scan,-1.2 b/scan,-.45 plant/ready,0,0,66 load/aim,.1,.16,134 A/face,-.28,.32,178 b/pull,-.9,.35,180 B/carry,-1.7,.35,180',t=fall,at=4)
play('RC15','high',(9,5,-6),'B/check,-2.1 a/check,-1.4 A/sky,-.7 b/scan B/cross,.7 a/lock,1.4',t=run,at=4)
play('RC16','one',(5,7,-2),'A/check,-1.2 b/ready,-.6 B/hook a/basket,.55 A/cover,1.2')
play('RC17','cut',(-7,0,-3),'set/ready load/waist pick/turf pick/waist load/lock')
play('RC18','stride',(-9,-1,-2),'B/run,-1 load/aim,-.4 pick/chest kneel/pull,.35 kneel/lock,.58')
play('RC19','high',loft,'set/ready load/spring rise/up top/high fly/face rise/pull load/cover',t=jump,at=3)
play('RC20','high',side,'A/run,-.5 load/spring,-.15,-.2 rise/check,0,-.46 fly/wide,.12,-.85,-18 fly/basket,.24,-1.1,-36,1.17 tap/lock,.34,-1.3,-58 plant/balance,.46,-1.45,-69',t=jump,at=3)
play('RC21','dive',(9,0,-4),'B/run,-2 load/spring,-1.2 float/launch,-.56 float/dive,.19,0,0,.68 down/slide,.76 down/prone,1.32 down/prone,1.66',t=fall,at=3)
play('RC22','high',(-5,0,-6),'set/sky plant/up,-.18 set/back,-.42 sit/seat,-.68,0,0,.54 down/supine,-.94')
play('RC23','one',(-7,4,-4),'set/ready load/spring rise/snag,0,-.18 plant/wide,0,-.35 set/cover,0,-.4')
play('RC24','one',(-6,4,-3),'B/run,-.8 b/check,-.34 load/dip B/basket,.34 a/cover,.8')
play('RC25','one',(7,3,-2),'A/pump,-1.4 b/check,-.7 B/hook a/dip,.71 A/cover,1.42 b/drive,2.16',t=run)
play('RC26','high',(7,3,-7),'B/check,-1.5 load/spring,-.9 rise/sky,-.4 fly/basket fly/lock,.32,0,0,1.18 tap/cover,.64 A/carry,1.2',t=jump,at=3)
play('RC27','front',(11,1,-1),'set/check,0,0,167 set/aim,0,0,174 set/chest,0,0,174 load/lock,0,0,117 A/carry,.34,.24,24')
play('RC28','stride',(-4,6,-2),'set/check,-.7 A/aim,-.35 b/basket B/cover,.5,-.2,-24 a/carry,1.2,-.65,-31')
play('RC29','cut',[(0,[1,-1,1.4]),(.15,[2,0,.52]),(.32,[.5,0,.67]),(.46,[.42,0,.86]),(.68,[.32,0,1.29])],'set/ready load/aim load/scoop load/waist set/lock')
play('RC30','one',(1,8,-1),'A/run,-.9 b/scan,-.46 B/blind a/hook,.44 A/cover,1.1')

# Opponents share each beat, including through contact.
rear='A/run,-1.45 b/ready,-.97 B/wrap,-.58 load/wrap,-.4 load/wrap,-.21'
hit='A/run,0,1.9,-90 b/ready,0,1.12,-90 B/wrap,0,.59,-90 load/wrap,0,.28,-90 plant/wrap,.1,.06,-90'
press='set/ready,.94,-.64,152 load/up,.9,-.47,157 rise/swat,.84,-.29,167 set/aim,.87,-.33,160 plant/ready,1,-.4,147'
play('CT01','rear',front,'set/scan set/aim set/chest load/pull,.16 load/cover,.36',rear)
play('CT02','hit',(9,2,-6),'A/scan,-1.4 b/sky,-.7 B/basket a/pull,.7,-.17 A/cover,1.4,-.32','B/run,-1.61,.84 a/scan,-.87,.63 A/swat,-.1,.48 b/wrap,.64,.34 B/aim,1.38,.27')
play('CT03','dive',(-7,-2,-4),'A/ready,-.7 b/up,-.34 B/face load/pull,.27 set/cover,.36',press)
play('CT04','dive',(-8,-1,-4),'set/ready load/up rise/face set/pull load/cover','set/ready,1.1,.39,200 load/aim,1,.32,194 rise/chest,.95,.18,190 set/wrap,.89,.22,190 load/ready,.93,.25,194')
play('CT05','hit',front,'B/ready,-.4 a/aim,-.18 plant/chest load/pull,0,-.3 sit/seat,0,-.64',hit)
play('CT06','rear',front,'A/run,-.85 b/chest,-.31 B/lock a/cover,.34 load/cover,.67','B/run,-2.3 a/pump,-1.61 A/ready,-.95 b/wrap,-.2 plant/wrap,.18',at=1)
play('CT07','dive',loft,'set/ready load/spring rise/up top/high fly/pull rise/lock load/cover','A/run,1.35,.3,180 load/spring,.95,.21,180 rise/up,.71,.16,180 top/high,.57,.15,180 fly/open,.61,.18,180 rise/aim,.66,.24,180 load/ready,.82,.32,180',t=jump,at=3)
play('CT08','hit',(-3,6,-3),'set/ready set/aim set/chest plant/pull,-.07 set/cover,-.31','set/ready,1.42,0,180 set/aim,1.31,0,180 set/chest,1.19,0,180 load/chest,.98,0,180 plant/open,1.38,0,180')
play('CT09','rear',loft,'set/scan,.57 plant/open,.24 rise/high set/face,.08 load/cover,.21',rear)
play('CT10','brake',(8,0,-3),'A/check,-1.2 b/check,-.45 plant/wide,0,0,-81 load/pull,.1,0,-140 set/lock,.04,0,-172','B/run,-1.28,.58 a/pump,-.52,.52 A/swat,.28,.51 b/scan,1,.49 B/check,1.74,.6')
play('CT11','dive',deep,'B/check,-1.5 a/up,-.76 rise/snag A/wide,.71 b/cover,1.42','A/run,-1.97,-.8 b/check,-1.14,-.66 B/swat,-.31,-.53 a/up,.38,-.57 A/run,.94,-.67')
play('CT12','hit',(7,-2,-4),'B/scan,-.85 plant/scan,-.22,0,67 set/face,0,0,156 load/cover,.08,-.21,177 sit/seat,.25,-.48,196','A/scan,-1.11,.9 b/up,-.45,.63,57 plant/swat,-.05,.49,128 load/wrap,.06,.31,176 set/ready,.1,.3,201')
play('CT13','hit',(-9,4,-3),'set/scan set/open rise/snag plant/wide,0,-.3 load/cover,0,-.55',hit)
play('CT14','clip',loft,'load/spring rise/up fly/high fly/tilt,0,.28,12,.93 down/side,0,.81,29','A/run,0,-1.79,90 b/ready,0,-1.06,90 float/lowhit,0,-.62,90,.52 down/slide,0,-.29,90 down/prone,0,-.1,90')
play('CT15','brake',side,'B/check,-.49 a/up,-.21 tap/wide drag/basket,.18,-.3 plant/cover,.31,-.54',hit)
play('CT16','two',front,'set/ready set/aim set/face load/pull pick/cover','A/run,0,-1.7,90 b/ready,0,-1,90 B/wrap,0,-.57,90 load/wrap,0,-.47,90 pick/wrap,0,-.45,90','B/run,0,1.7,-90 a/ready,0,1,-90 A/wrap,0,.57,-90 load/wrap,0,.47,-90 pick/wrap,0,.45,-90')
play('CT17','dive',[(0,[3,.1,2.7]),(.16,[1.66,.08,2.34]),(.32,[.22,0,2.06]),(.46,[-.45,.4,2.35]),(.68,[-1.13,.86,1.66]),(.91,[-1.36,.86,1.29])],'set/ready load/up rise/high set/scan plant/scan set/ready','set/ready,.86,-.36,160 load/up,.7,-.26,170 rise/swat,.58,-.26,165 set/scan,.64,-.26,148 plant/scan,.79,-.18,145 set/ready,.87,-.14,139','A/run,-2.35,1.28 b/ready,-2,1.08 set/sky,-1.83,.96 set/up,-1.72,.86 set/face,-1.68,.86 set/lock,-1.68,.86',t=(0,.16,.32,.46,.68,.91))
play('CT18','dive',loft,'load/spring,-.49 rise/up,-.24 top/high,0,0,0,1.6 fly/pull,.18,.22 plant/balance,.47,.49',press)

play('SE01','front',front,'set/aim set/chest set/pull set/lock set/carry',at=1)
play('SE02','front',front,'set/ready set/open set/lock load/cover set/lock')
play('SE03','stride',front,'B/aim,-.58 a/chest A/pull,.54 b/drive,1.23 B/carry,2 a/drive,2.86',t=run,at=1)
play('SE04','cut',front,'A/aim,-.47 b/chest plant/lock,.32,.03,26 load/cover,.47,.21,62 B/carry,.54,.89,83',at=1)
play('SE05','brake',front,'B/aim,-.32 a/chest A/pull,.45,-.05,-27 b/cover,.78,-.45,-62 B/drive,.91,-1.35,-88',at=1)
play('SE06','brake',side,'A/check,-1 b/aim,-.5 plant/wide load/cover,.17 set/lock,.16')
play('SE07','high',loft,'rise/up top/high fly/pull rise/lock load/cover set/lock',t=run,at=1)
play('SE08','high',deep,'rise/sky,-.5 fly/high fly/pull,.39,0,0,1.16 tap/balance,.76 A/drive,1.21 b/carry,1.83',t=run,at=1)
play('SE09','rear',front,'set/aim rise/chest set/lock load/cover,.14 load/lock,.35',rear,at=1)
play('SE10','cut',front,'set/aim,-.3 A/chest plant/pull,.28,.09,60 load/lock,.42,.21,148 B/cover,.38,.4,239 a/drive,.55,.56,328',t=(0,.17,.34,.53,.74,.95),at=1)
play('SE11','brake',side,'rise/check,0,.45 fly/wide,0,.23 tap/basket drag/pull,0,-.16 plant/lock,0,-.34',at=1)
play('SE12','brake',side,'A/check,-.5 b/wide drag/pull,.33,-.12 drag/tilt,.58,-.28 down/side,.81,-.54',at=1)
play('SE13','brake',(-5,-3,-3),'A/aim,0,-.34 tap/face load/pull,0,.12 fly/lock,0,-.15,0,1.15 plant/cover,0,-.46',at=1)
play('SE14','high',loft,'set/up rise/back sit/seat,-.32,0,0,.52 down/supine,-.54 down/supine,-.65,0,12',at=1)
play('SE15','hit',front,'set/aim plant/chest load/lock,0,.18 sit/tilt,0,.43 down/side,0,.7',at=1)
play('SE16','dive',front,'float/launch,-.7 float/dive down/slide,.57 down/prone,1.03 down/prone,1.33',at=1)
def transfer(time, actors):
    # Catch on the right, then move to the left while both hands are close.
    left,right=actors[0][:,20],actors[0][:,40]
    weight=((time[:,None]-.32)/.14).clip(0,1)
    ball=right+(left-right)*weight
    dt=time-.16
    hit=abs(dt).argmin()
    ball[:hit]=ball[hit]+dt[:hit,None]*loft
    ball[:hit,2]-=4.905*dt[:hit]**2
    return ball
play('SE17','stride',transfer,'fly/up fly/face tap/cover set/lock A/left,.39',at=1)
play('SE18','cut',side,'A/check,-.47 b/wide plant/cover,.44,-.17 A/balance,.76,-.31 b/carry,1.08,-.28 B/drive,1.69,-.17',t=run,at=1)

# Redirected passes have independent flight, including the recovery.
def loose(code,src,beats,points,t=(0,.16,.32,.46,.68),at=2):
    play(code,src,list(zip(t,points,strict=True)),beats,t=t,at=at)

loose('DR01','miss','set/ready set/open set/open set/chest plant/scan',[(4,.6,2),(2,.4,1.8),(.54,.19,1.32),(-.78,.34,1.11),(-2.6,.1,.69)])
loose('DR02','miss','A/run,-1.5 b/sky,-.7 B/face a/open,.7 A/chase,1.3',[(-2,0,3.2),(-.53,0,2.7),(.97,0,2.01),(2.28,0,1.18),(4.2,0,.11)])
loose('DR03','front','set/ready set/open set/lock set/open load/chase',[(3.6,0,1.7),(1.86,0,1.48),(.28,0,1.26),(.7,0,1.37),(1.28,0,1.04)])
loose('DR04','front','set/aim set/chest set/open set/face set/lock',[(2,0,1.6),(.62,0,1.36),(.64,.06,1.73),(.54,0,1.63),(.32,0,1.29)],at=1)
loose('DR05','stride','A/aim,-.6 b/chest B/open,.6 a/face,1.17 A/aim,1.72 b/waist,2.27 B/lock,2.9',[(2,0,1.58),(.67,0,1.42),(1.22,.1,1.72),(1.76,.05,1.65),(2.22,0,1.46),(2.73,0,.98),(3.22,0,1.26)],t=fall,at=1)
loose('DR06','miss','set/aim set/face set/sky,0,0,42 plant/scan,0,0,107 set/up,0,0,155 set/chest,0,0,180 set/lock,0,0,180',[(2,0,2),(.57,0,1.66),(.32,.15,2.12),(.04,.22,2.28),(-.29,.13,2.13),(-.62,0,1.4),(-.32,0,1.29)],t=fall,at=1)
loose('DR07','one','set/check load/up rise/snag plant/check set/check',[(3,-1.16,2.8),(1.52,-1,2.54),(.22,-.68,1.97),(-.36,-.77,2.24),(-1.22,-1.17,2.28)])
loose('DR08','miss','A/scan,-1.4 b/scan,-.7 B/sky a/check,.59 plant/chase,1.03',[(-2,-1,3.25),(-.72,-.9,2.73),(.6,-.77,2),(1.81,-.68,1.19),(3.53,-.52,.11)])
loose('DR09','miss','set/ready load/waist pick/turf pick/turf kneel/chase',[(2.91,0,.99),(1.77,0,.69),(.55,0,.1),(.41,0,.28),(.25,0,.1)])
loose('DR10','high','rise/up top/high fly/pull rise/lock load/open load/chase pick/chase',[(1.7,0,3),(.19,0,2.47),(.49,0,1.64),(.31,0,1.37),(.61,-.2,1.23),(.88,-.33,.82),(1.22,-.54,.12)],t=jump,at=3)
loose('DR11','dive','B/run,-1.7 float/launch,-.79 float/dive down/slide,.68 down/prone,1.21 kneel/chase,1.49',[(-.34,-.68,2.1),(.63,-.61,1.56),(1.62,-.54,.92),(2.49,-.48,.11),(3.48,-.38,.44),(4.54,-.31,.11)],t=(0,.17,.34,.49,.7,1.05))
loose('DR12','brake','A/check,-.7 b/aim,-.35 tap/wide drag/dip,.19,-.17 plant/chase,.36,-.35',[(1.2,-3.4,2.05),(.76,-1.93,1.77),(.47,-.57,1.41),(.61,-.94,.94),(.91,-1.63,.12)])

# Trim the direct studies to the keyed beat, retaining the longer window for
# adaptations. Align by event timestamps, never by the best-scoring pose.
for _id,_frame in [('RC01',14228),('RC06',59779),('RC19',60270),('SE01',14268),('SE03',59778),('DR02',47382)]:
    _c=CLIPS[_id]
    _start=_frame-round(30*_c['event'])
    _end=_start+round(30*_c['actors'][0][-1][0])
    _c['ref']=_c['ref'].split(':')[0]+f':{_start}-{_end}'

# Profile review, F59771-59791 at two-frame spacing. Left leg leads as
# the receiver spots the pass, right leg overtakes during the pull-in.
# Keep the left forearm folded at the hip once the other arm drives back.
_carry_in = [
#    z  lean lt lk  rt rk lf rf  la le ra re  twist
(.98,  8, 49,67, -8,44,-17,-53, 51,51,38,108,-12),
(1.01, 9, 50,52,-14,58, -1,-68, 63,51,53, 95,-12),
(.95, 14, 23,41, 12,103, 0,-76, 79,35,61, 80,-14),
(.94, 14, -1,46, 44,109,-34,-52,75,44,59, 83,-14),
(1.00,10,-24,37, 56,75,-56,-20,53,54,40,102,-10),
(1.00,14, -2,94, 42,48,-74, -3,27,72,31,101, -4),
(.93, 20, 29,117,21,58,-64,-12,28,64,34, 79, -2),
(.98, 15, 52,87,-21,35,-36,-42, 7,102,25, 52,  7),
(1.01,13, 40,42,-26,57,-12,-63, 2,115, 7, 26,  8),
(.94, 22, 31,53,  3,108, 4,-81, 3,118,-17,38, 10),
(.96, 21,-12,35, 42,115,-37,-56,8,117,-52,52, 12)]
_track_in=[]
for i, values in enumerate(_carry_in):
    pose=dict(zip('z lean lt lk rt rk lf rf la le ra re twist'.split(),values))
    pose.update(x=(i-4)*.425,nod=-9,look=-24+min(i,8)*3,lw=3,rw=4,
                lh=-45 if i<=6 else -20,rh=-43 if i<=6 else -5)
    _track_in.append((i/15,pose))
def _secure(time,actors):
    a=actors[0]
    lerp=((time-4/15)/.16).clip(0,1)[:,None]
    path=a[:,20]+.5*(1-lerp)*(a[:,40]-a[:,20])
    dt=time-4/15
    d=dt[dt<0]
    path[dt<0]=path[abs(dt).argmin()]+d[:,None]*[-10.,2.,-1.]
    path[dt<0,2]-=4.905*d*d
    return path
CLIPS['RC06'].update(actors=[_track_in],event=4/15,ball=_secure,
                     note='Stride and pull-in keyed every two source frames. Flight and glove depth are estimated.')
