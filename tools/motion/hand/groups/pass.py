"""Right handed passer. Positions in metres, beats in seconds.

57166..72: lead heel stays down as rear heel lifts and wrist climbs
past shoulder. 120165..70: longer stride, quicker trunk rotation.
58133 is replay: use the width of the stance only.
"""
CLIPS = {}
SET = 'qb:57980-58235'
DRIVE = 'qb:57115-57195'
WIDE = 'qb:120075-120190'
MOVE = 'qb:55922-56030'
HOP = 'qb:56482-56644'
REAR = '629070:2384-2411'
DUAL = '629070:3018-3069'
LOW = '629070:2119-2152'

# Pelvis height, left thigh/knee, right thigh/knee, spread and shoe pitch.
feet = {
 'base': (.865,26,45,20,46,12,12,0,0),
 'load': (.805,45,46,25,64,15,14,5,0),
 'step': (.84,52,72,17,54,12,13,-9,0),
 'plant':(.85,40,31,0,32,8,14,3,-6),
 'drive':(.874,34,31,-6,40,6,10,0,-23),
 'post': (.924,19,23,-16,50,4,9,0,-38),
 'kick': (.93,10,20,-8,82,4,10,0,-54),
 'thru': (.893,9,33,42,77,5,9,-8,-24),
 'end':  (.887,3,32,33,30,9,10,-13,0),
 'cross':(.868,12,40,49,77,7,-18,0,-24),
 'crossL':(.874,43,78,9,41,-19,7,-21,0),
 'push': (.88,-11,35,63,88,7,6,-31,-12),
 'run':  (.88,58,79,-9,40,8,6,-16,-32),
 'reach':(.886,3,36,45,34,7,6,-19,9),
 'wide': (.789,38,52,27,54,25,20,0,0),
 'left': (.817,38,47,19,39,27,7,0,0),
 'right':(.823,21,40,34,51,7,26,0,0),
 'sink': (.643,57,91,48,87,19,18,0,0),
 'up':   (1.025,12,14,5,20,8,8,-22,-24),
 'air':  (1.22,51,71,-12,43,6,9,-26,-37),
 'knee': (.488,79,88,14,102,15,9,0,-75),
 'kneel':(.45,16,109,8,98,13,10,-78,-78),
 'sit':  (.2,101,102,99,82,14,12,4,15),
 'back': (.18,44,62,23,34,13,14,10,18),
 'down': (.16,8,27,1,46,13,15,-18,-34)
}
# Upper arm, elbow, upper-arm spread, forearm spread for each side,
# then lean, twist and gaze compensation. Wide elbow leads the hand.
arms = {
 'ready': (42,67,1,-25,42,67,1,-25,10,0,0),
 'meet': (78,29,0,-27,78,29,0,-27,12,0,0),
 'hold': (27,116,0,-33,24,119,1,-25,9,0,0),
 'read': (32,116,-4,-44,20,121,4,-15,6,-9,16),
 'hide': (9,127,-7,-54,4,137,5,-26,28,-7,4),
 'tuck': (44,87,9,-4,-12,129,8,-23,21,-5,10),
 'split':(64,73,9,-21,19,131,37,4,7,-29,45),
 'draw': (78,46,3,-12,41,131,68,16,0,-44,56),
 'cock': (66,83,8,-24,78,129,72,10,-5,-31,43),
 'lead': (35,104,8,-35,108,108,48,5,-3,-9,16),
 'fire': (1,112,12,-42,130,23,19,1,7,13,-10),
 'chase':(-13,93,17,-22,98,9,0,-23,14,23,-22),
 'cross':(-22,80,23,-19,49,20,-31,-57,24,32,-31),
 'rest': (4,27,10,1,12,27,-8,-12,10,14,-14),
 'reach':(81,13,3,1,81,13,3,1,27,0,0),
 'wrap': (59,55,22,-51,59,55,22,-51,28,0,0),
 'dash': (55,71,6,-1,-32,78,12,2,29,-12,6),
 'swipe':(98,15,7,0,46,61,14,-21,20,9,-3),
 'block':(131,14,15,-6,132,11,15,-6,7,0,0),
 'jump': (163,7,16,-8,171,3,11,-7,-3,0,0),
}

def p(x=0, f='base', a='read', y=0, yaw=0, **edits):
    d = dict(zip('z lt lk rt rk ls rs lf rf'.split(),feet[f]))
    d.update(zip('la le lw lh ra re rw rh lean twist look'.split(), arms[a]))
    return dict(d,x=x,y=y,yaw=yaw) | edits

def add(name, ref, note, times, *actors, event, ball='right'):
    assert all(len(t)==len(times) for t in actors), name
    CLIPS[name] = dict(ref=ref, note=note, actors=[list(zip(times,t)) for t in actors],
                       event=event, ball=ball)

def pocket(n, ref, note, event, times, *poses, ball='right'):
    add('QP%02d'%n,ref,note,times,poses,event=event,ball=ball)

pocket(1,'qb:14179-14347','Two-hand catch and draw in. Shotgun spacing staged.',.24,
       [0,.15,.24,.34,.55,.77], p(a='ready'),p(a='ready',la=65,ra=65),
       p(a='meet'),p(-.04,a='hold',nod=13),p(-.08,'load',yaw=-15),p(-.09,yaw=-17,look=43),
       ball=('catchBoth',.24,-9,0,0))
pocket(2,'qb:60202-60313','Running catch adapted to a staged overhead snap.',.31,
       [0,.19,.31,.43,.62,.8],p(a='ready'),p(a='meet',nod=-23),
       p(0,'up','meet',ra=137,la=137,re=18,le=18,lean=-4,nod=-36),
       p(-.04,'base','meet',la=91,ra=91,re=49,le=49,nod=-9),p(-.08,'load','hold'),p(-.07),
       ball=('catchBoth',.31,-8,0,2))
pocket(3,'qb:14179-14347','Gloves retract as in catch. Low scoop invented.',.29,
       [0,.16,.29,.44,.72],p(a='ready'),p(0,'wide','ready',nod=26,lean=27),
       p(.03,'sink','meet',lean=52,nod=17,ra=9,la=9,re=13,le=13),
       p(.01,'sink','hold',lean=30,nod=19,le=85,re=85),p(-.08),
       ball=('catchBoth',.29,-9,0,-2))
pocket(4,'qb:60202-60313','Outside plant and reach adapted to snap off right hip.',.34,
       [0,.19,.34,.47,.67,.91],p(a='ready'),p(0,'right','ready',-.12,-16),
       p(.05,'wide','meet',-.41,-33,side=-24),p(.04,'base','hold',-.55,-29,side=-12),
       p(.01,'left','hold',-.42,-12),p(0,y=-.29),ball=('catchBoth',.34,-9,-3,0))
pocket(5,DRIVE,'Shortened retreat into filmed two-hand set.',.28,[0,.12,.28,.44],
       p(a='hold',re=98,le=94),p(-.11,'run','hold',yaw=-10,rt=-8,rk=50),
       p(-.28,'load',yaw=-21),p(-.25,'step','split',yaw=-20))
pocket(6,SET,'Wide base after a staged three-step crossover.',.66,[0,.17,.34,.48,.66,.88],
       p(a='hold'),p(-.28,'drive','hold',yaw=-41),p(-.59,'crossL',yaw=-62),
       p(-.83,'right',yaw=-59),p(-1.07,'wide',yaw=-42),p(-.98,'load',yaw=-26))
pocket(7,WIDE,'Long stride reference. Added deeper retreat and braking steps.',1.06,
       [0,.18,.37,.57,.74,.9,1.06,1.24,1.4],
       p(a='hold'),p(-.29,'drive',yaw=-48),p(-.64,'crossL',yaw=-74),p(-1.01,'right',yaw=-69),
       p(-1.39,'crossL',yaw=-66),p(-1.75,'right',yaw=-62),p(-2.01,'wide',yaw=-44,lean=-6),
       p(-2,'step',yaw=-31),p(-1.85,'plant','split',yaw=-18))
pocket(8,SET,'Wide grip stance with authored alternating heel pulse.',.37,[0,.16,.37,.54,.74],
       p(),p(.03,z=.92,rf=-15,rk=51,lk=27),p(.05,y=.03,side=3),
       p(.01,y=.02,z=.918,lf=-13,lk=52,rk=26),p())
pocket(9,SET,'Two-hand stance. Helmet leads a staged progression.',.49,[0,.18,.36,.49,.71,.93],
       p(look=50),p(look=27,twist=10),p(look=-23,twist=6),p(look=-46,twist=-8),
       p(look=-18,twist=-26),p(look=-10,twist=-27,nod=9))
pocket(10,DRIVE,'Heel lift adapted into a two-beat hitch.',.34,[0,.16,.34,.49,.68],
       p(0,'load'),p(.1,'plant'),p(.26,'thru',rt=28),p(.37,'step'),p(.46,'plant','split'))
pocket(11,SET,'Staged shuffle preserves the filmed wide base.',.48,[0,.15,.32,.48,.62,.8],
       p(),p(0,'left',y=.14,lf=-7),p(.02,y=.32),p(.06,'left',y=.46),
       p(.08,'base',y=.63,rf=-10),p(.1,'wide',y=.66))
pocket(12,MOVE,'Running set adapted to a climb between imagined blockers.',.61,[0,.17,.34,.49,.61,.81],
       p(0,'load'),p(.21,'push',lean=17),p(.53,'reach'),p(.81,'run'),
       p(1.12,'plant'),p(1.27,'base',yaw=-19))
pocket(13,SET,'Two-hand base. Invented recoil and second retreat.',.4,[0,.18,.4,.58,.76],
       p(),p(-.13,'plant',lean=-15),p(-.37,'step',lean=-9,la=44,ra=38),
       p(-.58,'drive',lean=-7),p(-.71,'wide',yaw=-22))
pocket(14,MOVE,'Moving grip and turn, redirected toward throwing side.',.43,[0,.13,.29,.43,.6,.77],
       p(),p(.04,'right',y=-.14,yaw=-31),p(.17,'run',y=-.38,yaw=-53,look=58),
       p(.36,'plant',y=-.68,yaw=-61,twist=19,look=38),p(.55,'push',y=-.96,yaw=-55,look=56),
       p(.78,'reach','split',-1.27,-39,twist=11,look=30))
pocket(15,MOVE,'Opposite roll staged with shoulders returning upfield.',.62,[0,.18,.32,.49,.62,.8],
       p(),p(.06,'left',y=.17,yaw=36,look=-21),p(.23,'push',y=.44,yaw=56,look=-34),
       p(.4,'reach',y=.77,yaw=61,twist=-29,look=-32),p(.59,'run','split',1.07,48,look=-21),
       p(.83,'plant','draw',1.28,26,look=18))
pocket(16,'629070:2212-2294','Right arm carry, with grip separation staged.',.27,[0,.14,.27,.43,.6,.77],
       p(),p(.03,'load','hold'),p(.18,'push','tuck'),p(.49,'reach','tuck',la=20),
       p(.83,'run','tuck',la=-35),p(1.26,'plant','tuck',la=-14))
pocket(17,MOVE,'Two-hand moving set with a staged return from tuck.',.43,[0,.16,.31,.43,.59,.74],
       p(0,'run','tuck',la=-27),p(.37,'plant','tuck',la=14),p(.69,'push','tuck',la=35,lh=-24),
       p(.94,'reach','hold'),p(1.13,'step'),p(1.27,'plant','split'))
pocket(18,'629070:3942-3960','Two hands protecting on cut. Full spin added.',.41,[0,.17,.29,.41,.56,.72,.91],
       p(),p(.03,'wide','hide',-.09,-35),p(.05,'crossL','hide',-.28,-102),
       p(.04,'base','hide',-.53,-185),p(.17,'cross','hide',-.72,-258),
       p(.41,'run','hold',-.86,-329),p(.73,'plant','tuck',-.92,-364))
pocket(19,LOW,'Low reach evasion translated to solo shoulder dip.',.37,[0,.17,.37,.53,.69,.88],
       p(),p(.13,'left','hold',.08),p(.36,'sink','hide',.27,24,side=-23,lean=44),
       p(.66,'push','hold',.47,27,lean=31),p(.97,'reach',y=.59,yaw=11),p(1.18,'plant',y=.62))
pocket(20,DRIVE,'Windup interrupted with an authored tuck and run.',.33,[0,.18,.33,.46,.63,.79,.95],
       p(),p(.06,'step','split'),p(.16,'plant','lead',ra=83,re=85),p(.22,'base','hold'),
       p(.42,'push','tuck',-.12,-25),p(.77,'reach','tuck',-.31,-28),p(1.14,'run','tuck',-.55,-30,la=-35))

# Plant is key 2, wrist separation key 4. Keep torso ahead of the
# throwing hand until the last two frames of the acceleration.
def throw(n,ref,note,v=(16,0,3),*,times=(0,.19,.34,.46,.54,.61,.75,1.04),
          path=(0,.04,.17,.29,.39,.46,.54,.69),lateral=(0,)*8,
          head=(-27,-26,-19,-10,-4,2,7,8),edit=None):
    keys=[]
    for i,(x,y,yaw,legs,hands) in enumerate(zip(path,lateral,head,
        'load step plant drive post kick thru end'.split(),
        'read split draw lead fire chase cross rest'.split())):
        d=(edit or {}).get(i,{})
        keys.append(p(x,d.get('f',legs),d.get('a',hands),y,yaw) |
                    {k:w for k,w in d.items() if k not in ('f','a')})
    t=times[4]
    add('TH%02d'%n,ref,note,times,keys,event=t,ball=('release',t,*v))

throw(1,DRIVE,'Six frames from plant to release. Wrist path estimated through blur.')
throw(2,WIDE,'Shortened arm path and stride from wide-step release.',(13,0,1),
      times=(0,.09,.16,.22,.29,.36,.51,.74),path=(0,.02,.07,.1,.13,.17,.23,.34),
      edit={2:dict(ra=49,rw=47,twist=-25),3:dict(ra=92,re=86),4:dict(f='drive',ra=112,re=28)})
throw(3,WIDE,'Wide lead step. Rear load and loft exaggerated.',(21,.4,9),
      times=(0,.28,.49,.59,.66,.75,.94,1.23),path=(0,-.09,.14,.29,.43,.56,.74,1.03),
      edit={1:dict(lean=-14,lt=68,lk=88),2:dict(lt=48,lk=27,lean=-12,twist=-54),
            3:dict(lean=-15,side=8),4:dict(ra=148,lean=-6,nod=-18),6:dict(lean=36)})
throw(4,HOP,'Rising delivery adapted to a lob. Arc estimated.',(10,.5,6.3),
      edit={2:dict(a='cock',lean=-7),3:dict(ra=125,re=83),4:dict(ra=147,re=19,nod=-14),
            5:dict(ra=122,re=20,nod=-19),6:dict(ra=78,re=30,nod=-16,lean=9)})
throw(5,MOVE,'Moving plant and rear heel lift. Rollout extended.',(15,-3,3),
      path=(0,.32,.65,.86,1,1.13,1.41,1.91),lateral=(0,-.27,-.49,-.61,-.7,-.81,-.98,-1.27),
      head=(-45,-45,-40,-29,-20,-19,-23,-31),edit={0:dict(f='push'),1:dict(f='run'),
      3:dict(twist=6),4:dict(side=-7,twist=24),6:dict(f='push'),7:dict(f='reach',la=46,le=62)})
throw(6,MOVE,'Moving plant adapted to off-axis throw against travel.',(13,-5,3.6),
      path=(0,.23,.44,.56,.64,.72,.82,1.1),lateral=(0,.32,.57,.73,.85,.96,1.19,1.48),
      head=(49,42,29,14,2,-4,3,21),edit={0:dict(f='push',look=-45),1:dict(f='run',look=-30),
      2:dict(side=-18,look=-8),3:dict(side=-23),4:dict(side=-19,rw=31,rh=17),
      6:dict(f='cross',lean=31),7:dict(f='left',side=15)})
throw(7,SET,'Wide braking stance. Rollout and delivery joined by hand.',(16,1,3),
      times=(0,.21,.48,.59,.67,.75,.91,1.19),path=(0,.18,.27,.39,.5,.6,.71,.86),
      lateral=(0,-.37,-.63,-.65,-.65,-.65,-.64,-.62),head=(-55,-39,-25,-14,-5,2,7,6),
      edit={0:dict(f='run',look=57),1:dict(f='right',a='read',side=16),2:dict(f='wide',lean=8)})
throw(8,DRIVE,'Filmed weight transfer reversed for a retreating fade.',(13,.3,5),
      path=(0,-.08,-.14,-.19,-.22,-.29,-.4,-.58),edit={2:dict(f='load'),3:dict(f='step',lean=-14),
      4:dict(f='step',lean=-23,ra=145),5:dict(f='load',lean=-12),6:dict(f='plant',lean=-6),
      7:dict(f='base')})
throw(9,DRIVE,'Filmed pivot, invented low outside arm slot.',(14,-2,1.6),
      edit={2:dict(ra=-35,re=105,rw=61),3:dict(ra=32,re=87,rw=69,rh=41,side=-23),
            4:dict(ra=72,re=29,rw=53,rh=27,side=-27),5:dict(ra=66,side=-18)})
throw(10,HOP,'Rising launch extended into a high toe finish.',(14,0,5),
      path=(0,.02,.12,.2,.26,.3,.39,.49),edit={2:dict(a='cock'),3:dict(f='post',ra=126),
      4:dict(f='up',ra=158,re=11,rw=14,nod=-11),5:dict(f='post',ra=119),6:dict(f='base')})
throw(11,HOP,'Rise through release amplified to a jump. Landing staged.',(14,.4,3),
      times=(0,.17,.29,.41,.53,.65,.76,.99),edit={0:dict(f='sink'),1:dict(f='wide'),2:dict(f='up'),
      3:dict(f='air',z=1.2),4:dict(f='air',z=1.27,lt=62),5:dict(f='air',z=1.17,lt=34),
      6:dict(f='wide',lean=33),7:dict(f='base')})
throw(12,MOVE,'Moving base only. Underhand delivery staged.',(8,1,3),
      path=(0,.21,.45,.63,.76,.86,1.08,1.52),edit={1:dict(a='tuck'),2:dict(ra=-43,re=54,rw=19,lean=24),
      3:dict(ra=-12,re=39,rw=14,lean=28),4:dict(ra=44,re=38,rw=4,lean=22),
      5:dict(ra=78,re=31),6:dict(f='push',ra=46,rw=6,rh=-16),7:dict(f='reach')})
throw(13,WIDE,'Wide rotation redirected toward sideline.',(7,16,7),
      head=(-12,6,24,41,58,68,76,80),edit={0:dict(look=60),1:dict(look=68),
      2:dict(look=69),4:dict(ra=147,nod=-16),7:dict(nod=-11)})
throw(14,WIDE,'Long stride extended with crow hop and recovery.',(18,11,9),
      times=(0,.22,.42,.53,.59,.68,.87,1.23),path=(0,.41,.84,1.05,1.19,1.38,1.73,2.05),
      head=(3,-12,-12,4,22,34,47,53),edit={0:dict(f='push'),1:dict(f='crossL',z=1.06,twist=-38),
      2:dict(lt=51,lk=35,lean=-12),3:dict(lean=-17),4:dict(ra=149,side=12),6:dict(f='push',lean=39),
      7:dict(f='wide',side=16)})
def special(n,note,times,poses,event,v=None):
    add('TH%02d'%n,DRIVE,note,times,poses,event=event,ball=('release',event,*v) if v else 'right')
special(15,'Plant and arm rise interrupted by staged fake.',[0,.18,.31,.42,.51,.66,.86],
        [p(),p(.03,'step','split'),p(.15,'plant','cock'),p(.21,'drive','lead',ra=101,re=64),
         p(.22,'drive','cock',ra=64,rw=38),p(.2,'load','hold'),p(.22)],.42)
special(16,'Hand separation reversed before acceleration.',[0,.21,.37,.49,.62,.84],
        [p(),p(.06,'step','split'),p(.14,'plant','draw'),p(.11,'load','split',ra=6,rw=22),
         p(.05,'wide','hide'),p(-.07,'sink','hide',nod=17)],.37)
special(17,'Shoulder crosses after blurred release. Finish extended.',[0,.11,.19,.26,.41,.61,.89],
        [p(0,'plant','cock'),p(.12,'drive','lead'),p(.21,'post','fire'),p(.28,'kick','chase'),
         p(.35,'thru','cross'),p(.52,'end','rest',rw=-19),p(.58,'base','rest',nod=-6)],.19,(17,0,3))
throw(18,DRIVE,'Plant and release with decoy gaze added.',(14,-2,2),
      edit={i:dict(look=h) for i,h in enumerate([66,68,78,55,31,23,-22,-31])})
special(19,'Pivot reference only. Behind-hip toss invented.',[0,.17,.31,.45,.54,.63,.82],
        [p(),p(.05,'load','tuck'),p(.12,'wide','tuck',ra=-52,re=45,rw=23),
         p(.16,'wide','tuck',ra=-71,re=53,rw=-7,rh=-64,twist=-24),
         p(.19,'drive','tuck',ra=-59,re=52,rw=-18,rh=-83,twist=-33,look=68),
         p(.22,'post','rest',ra=-47,rw=-35,rh=-63,look=72),p(.29,'end','rest',yaw=39,look=26)],.54,(-2,6,3))

# Pressure beats: approach, close, impact, reaction, second step, finish.
# Defender locations relative to the passer. Direction points from QB to
# defender. Distance is pelvis separation, not arm length.
from math import radians, sin, cos
def rush(q,angle,style='wrap',dist=None):
    path={
     'wrap': ('dash reach wrap wrap wrap wrap','run plant wide drive step base',[1.69,1.01,.62,.55,.51,.51]),
     'shove':('dash dash reach reach wrap reach','push reach plant drive run plant',[1.92,1.31,.95,.87,.81,.99]),
     'swat': ('dash swipe swipe reach wrap wrap','run reach plant drive thru base',[1.76,1.22,.89,.78,.62,.55]),
     'dive': ('dash reach reach wrap wrap reach','run wide knee kneel down down',[1.83,1.23,.86,.75,.84,1.11]),
     'leap': ('dash block jump jump block reach','run sink up air wide base',[2.1,1.62,1.29,1.19,1.02,.94]),
     'miss': ('dash swipe reach reach dash dash','run reach plant drive push reach',[1.85,1.18,.81,.78,1.07,1.58]),
     'stop': ('dash reach wrap wrap wrap reach','run plant wide load base base',[1.57,.98,.67,.6,.7,1.01])
    }[style]
    out=[]
    for i,(b,a,f,r) in enumerate(zip(q,path[0].split(),path[1].split(),dist or path[2])):
        deg=angle[i] if isinstance(angle,list) else angle
        h=radians(deg)
        d=p(b['x']+r*cos(h),f,a,b['y']+r*sin(h),deg-180)
        if style=='dive':
            d.update(lean=[31,52,63,56,14,8][i],fall=[0,0,0,19,69,84][i])
            # Reach beyond the head so the hands do not lever the prone body up.
            if i==4:d.update(la=142,ra=142,le=31,re=31)
            if i==5:d.update(la=173,ra=168,le=11,re=14,lt=2,rt=1,lk=18,rk=21,fall=89,lean=-6,lf=0,rf=0)
        if style=='swat' and i in (2,3):d.update(ra=113,re=19,lean=16)
        if style=='miss' and i>2:d['yaw']=out[-1]['yaw']+(deg-(out[-1]['yaw']+180))*.24
        out.append(d)
    return out

def contact(n,note,angle,style,hit,react,step,end,v=None,*,at=3,ref=REAR,dist=None,
            start=None,close=None,second=None,times=(0,.2,.36,.47,.64,.9)):
    sack=n>30
    key='SK%02d'%(n-30) if sack else 'PR%02d'%n
    q=[start or p(0,'load'),close or p(.04,'step','split'),hit,react,step,end]
    actors=[q]
    if angle is not None:actors.append(rush(q,angle,style,dist))
    if second:actors.append(rush(q,*second))
    source={REAR:'Rear pressure',DUAL:'Two-man closure',LOW:'Low reach',DRIVE:'Plant to release'}[ref]
    add(key,ref,source+' reference. Authored '+note+'.',times,*actors,
        event=times[2],ball=('release',times[at],*v) if v else 'right')
    return actors

def brace(x,y=0,**kw):return p(x,'wide','hide',y,**kw)
def sling(x,y=0,**kw):return p(x,'drive','fire',y,**kw)
def fold(x,y=0,**kw):return p(x,'knee','hide',y,**kw)
def slump(x,y=0,**kw):return p(x,'kneel','hide',y,**kw)

C=p(.12,'plant','cock')
L=p(.19,'drive','lead')
F=sling(.27)
X=p(.36,'thru','cross')
contact(1,'shortened throw under imagined pressure',None,None,
        p(.08,'base','lead'),sling(.14,ra=116),p(.18,'post','chase'),p(.23,'end','cross'),
        (14,0,2),ref=DRIVE,times=(0,.13,.25,.33,.44,.64))
contact(2,'frontal push and reset',0,'shove',C,p(-.07,'step','split',lean=-24),
        brace(-.34,lean=-4),p(-.51),ref=DUAL)
contact(3,'leaning release under chest push',13,'shove',L,sling(.09,lean=-20),
        p(-.18,'step','chase',lean=-25),p(-.46,'wide','rest'),(9,-2,5),ref=DUAL)
contact(4,'right shoulder jam and tuck',-94,'wrap',C,p(.13,'base','split',.13,side=24),
        brace(.24,.36,side=18),p(.38,'step','tuck',.54))
contact(5,'free arm release and left rib impact',93,'wrap',L,sling(.24,-.12,side=-18),
        p(.32,'cross','cross',-.37,side=-28),p(.41,'wide','rest',-.62),(13,-2,3))
contact(6,'waist restraint and stalled delivery',180,'wrap',C,
        sling(.19,lean=21,ra=116),p(.2,'base','cross'),p(.16,'wide','rest'),(11,0,2))
contact(7,'throwing arm pin',-119,'swat',C,p(.08,'plant','cock',side=-17,rw=61),
        p(.01,'wide','split',-.14,ra=12,rw=46),brace(-.12,-.24))
contact(8,'wrist deflection into a loose ball',-68,'swat',L,sling(.23,rw=65,ra=77),
        p(.29,'wide','chase',nod=34),p(.33,'sink','reach',-.19,nod=31),(2,-3,-1))
contact(9,'late collision after separation',46,'shove',F,p(.31,'kick','chase',-.05,side=-8),
        p(.19,'cross','cross',-.26,lean=-9),p(-.08,'wide','rest',-.54),(16,0,3),at=2,close=C)
contact(10,'tripped lead foot and falling pass',122,'dive',p(.14,'step','lead'),
        sling(.27,lean=31,lk=68),p(.48,'knee','cross',lean=49),p(.68,'kneel','reach',lean=63),
        (11,0,1),ref=LOW)
contact(11,'shove into recovery steps',180,'shove',p(.11,'plant','split'),
        p(.32,'push','hold',lean=38),p(.69,'reach','hold',lean=31),p(.92,'wide'))
contact(12,'retarded shoulder and pull backward',-155,'swat',C,
        p(.08,'plant','lead',twist=-38,lean=-14),sling(-.05,lean=-11,ra=112),
        p(-.27,'wide','cross',lean=-6),(8,-1,3),at=4)
contact(13,'waist turn and low escape throw',[166,157,141,125,105,83],'wrap',
        p(.14,'wide','cock',yaw=-21),sling(.18,-.04,ra=64,re=28,rw=51,side=-18,yaw=-34),
        p(.21,'cross','cross',-.22,-43),p(.33,'right','rest',-.4,-34),(10,-7,2))
contact(14,'kneeling finish after release',157,'wrap',L,sling(.25,z=.72,lk=71,rk=78,lean=24),
        p(.38,'knee','cross'),p(.44,'knee','rest',lean=24),(12,1,2))
contact(15,'backward fall under loft',8,'shove',C,sling(-.06,lean=-27,ra=149),
        p(-.38,'sit','chase',lean=-35),p(-.66,'back','rest',fall=-81),(8,0,6),ref=DUAL)
contact(16,'checked extension at elbow',-81,'swat',L,sling(.24,ra=101,re=57,rw=47),
        p(.29,'base','chase',.1,re=39),p(.35,'wide','rest',.27),(8,-4,3))
contact(17,'left palm brace and tuck',48,'shove',p(.1,'plant','split',la=92,le=14,lw=22),
        p(.04,'load','tuck',-.12,la=81,le=9,lw=31),p(-.05,'right','tuck',-.33,la=72),
        p(.09,'run','tuck',-.57,-51))
contact(18,'arrest against imagined wall and short flip',-16,'shove',
        p(.02,'wide','split',yaw=31),p(-.08,'base','tuck',yaw=49,lean=-9),
        sling(-.08,.11,yaw=61,ra=68,re=37),p(-.07,'wide','rest',.19,55),(3,7,3),at=4,ref=DUAL)
contact(19,'double squeeze and protection',88,'wrap',p(.1,'wide','hold'),brace(.08),
        p(.05,'sink','hide'),fold(.01),ref=DUAL,second=(-96,'wrap'))
trio=contact(20,'blocker driven back into passer',12,'wrap',brace(.02,lean=-6),
        p(-.18,'step','hold',lean=-22),p(-.51,'plant','hold',lean=-17),p(-.73,'wide','hold'),
        ref=DUAL,dist=[1.23,.88,.53,.46,.5,.69],second=(12,'shove',[2.14,1.72,1.31,1.27,1.36,1.58]))
for d in trio[1]:d.update(yaw=12,lean=8,la=68,ra=68,le=39,re=39)
contact(21,'pump and sidestep away from leap',9,'leap',C,p(.16,'drive','lead',ra=82,re=79),
        p(.11,'right','hold',-.24),p(.17,'base','read',-.55),ref=DUAL)
contact(22,'loft past jumping reach',18,'leap',L,p(.26,'up','fire',ra=155),
        p(.34,'plant','cross'),p(.29,'wide','rest',lean=-6),(13,-2,5),ref=DUAL)

# Finish below the standing pad line. Wrap and release are staged where
# helmets overlap and the second defender is hidden in the source.
front=contact(31,'front hit and back landing',9,'wrap',brace(.05),p(-.12,'sink','hide',lean=6),
              p(-.39,'sit','hide',lean=-12),p(-.62,'back','hide',fall=-77,lean=11),ref=DUAL)
blind=contact(32,'blindside turn into forward fall',-136,'wrap',p(.17,'plant','hold',yaw=-17),
              brace(.37,.16,yaw=-36,side=21),fold(.61,.32,yaw=-28,lean=52),
              p(.91,'down','hide',.46,-13,fall=76,lean=6,roll=32))
rear=contact(33,'rear lock and sit',177,'wrap',brace(.12),p(.17,'sink','hide'),
             p(.18,'sit','hide'),p(.14,'sit','hide',lean=-7,lt=92,lk=51,rt=93,rk=53))
for actors in [front,blind,rear]:
    for i,f in [(4,'knee'),(5,'kneel')]:
        actors[1][i].update(zip('z lt lk rt rk ls rs lf rf'.split(),feet[f]))
        actors[1][i].update(lean=48 if actors!=rear else 11)
contact(34,'leg trap and knee drop',-35,'dive',p(.16,'step','hold'),
        p(.28,'sink','hide',side=11),fold(.41,lean=43),slump(.5,lean=49),ref=LOW)
contact(35,'two-handed escape turn',[162,153,139,111,69,28],'miss',brace(.16,yaw=-22),
        p(.23,'cross','hold',-.19,-68),p(.38,'push','hold',-.53,-48),p(.71,'reach','hold',-.87,-32))
contact(36,'duck under high reach',[34,44,66,88,122,158],'miss',p(.14,'sink','hide',-.09,lean=49),
        p(.33,'cross','hide',-.27,-26,lean=55,z=.72,lk=76),p(.59,'reach','hold',-.51,-16),
        p(.83,'wide','read',-.64,look=33))
strip=contact(37,'ball sweep and loose-ball pursuit',-118,'swat',C,
              p(.11,'wide','split',ra=14,rw=56,nod=34),p(.05,'right','reach',-.28,-70,nod=37),
              p(-.12,'knee','reach',-.59,-99,nod=36),(-.8,-2,-1.2))
for d in strip[1][-2:]:d.update(nod=42,lean=46)
contact(38,'high step beyond sliding reach',[45,68,91,110,139,165],'dive',
        p(.21,'run','hold',lt=86,lk=109),p(.52,'plant','hold',rk=94,rf=-44),
        p(.92,'reach','hold'),p(1.21,'wide'),ref=LOW)
contact(39,'churning feet in restraint',151,'wrap',brace(.13),p(.2,'step','hide'),
        p(.26,'thru','hide'),brace(.28))
contact(40,'voluntary kneel with defender easing away',32,'stop',brace(.11),
        p(.13,'sink','hide',nod=14),fold(.14,nod=19),slump(.16,nod=21),ref=DUAL)

# Compare just the drive and follow-through at source speed. The larger
# 57115-57195 study also contains preparation and movement before the set.
CLIPS['TH01']['ref']='qb:57156-57187'
CLIPS['TH17']['ref']='qb:57166-57193'
