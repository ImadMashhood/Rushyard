"""Post-play acting. Times in hundredths, root offsets in cm, angles in degrees."""
CLIPS = {}
drive = '629070:4984-5023', 'Pad drive from behind. '
wrap = '629070:3018-3069', 'Wrap, knees drop, bodies tip. '
floor = '629070:2384-2434', 'Grounded player rolls onto side. '
rise = '629070:2212-2294', 'Beaten defender gets to knees. '
cut = 'rb:9192-9250', 'Wide stance and outside plant. '

def add(name,src,note,times,*tracks,hit=2):
    actors = [list(zip([t/100 for t in times],track,strict=True)) for track in tracks]
    CLIPS[name]=dict(actors=actors,event=times[hit]/100,ref=src[0],note=src[1]+'Staged '+note+'.')

def p(z,lean,lt,lk,rt,rk,la,le,ra,re,**a):
    return dict(z=z/100,lean=lean,lt=lt,lk=lk,rt=rt,rk=rk,la=la,le=le,ra=ra,re=re,**a)

def at(pose,x=0,y=0,**a):
    return dict(pose,x=x/100,y=y/100,**a)

def opp(pose,x=0,y=0,yaw=180,**a):
    return at(pose,x,y,yaw=yaw,**a)

# Upright exchange. Stagger hands vertically during the two-way lock.
stand=p(92,4,17,31,10,22,1,17,-7,24,ls=9,rs=9)
step=p(89,13,34,38,-3,31,-15,32,18,38,rf=-23,twist=11)
setback=p(84,12,38,51,7,45,20,57,23,63,ls=13,rs=16,nod=-7)
guard=dict(setback,la=40,le=121,ra=35,re=125,lh=-17,rh=-19)
load=dict(guard,twist=-31,ra=-23,re=101,rw=42,look=25)
reach=dict(setback,lean=17,la=65,ra=63,le=43,re=47,lh=-12,rh=-12,nod=-11)
extend=dict(reach,lean=23,la=81,ra=80,le=17,re=17,lt=49,lk=64,rf=-25)
back=dict(setback,lean=-18,nod=-10,la=5,ra=-16,lw=42,rw=36,twist=16)
add('FT01',cut,'closing step draws a turn',[0,22,49,74,98],
    [at(stand,-81),at(step,-52),at(setback,-32),at(stand,-28,lean=8),at(guard,-32)],
    [opp(stand,35,yaw=85),opp(stand,35,yaw=106,look=52),opp(step,35,yaw=160),opp(setback,34),opp(guard,37)])
add('FT02',drive,'front shove and backward skid',[0,17,32,47,72,101],
    [at(stand,-56),at(guard,-49),at(reach,-40),at(extend,-28),at(setback,-15),at(stand,-13)],
    [opp(stand,40),opp(stand,40,look=16),opp(stand,40),opp(back,53),opp(step,92,lean=-7,lw=53),opp(guard,103)])
lock=dict(reach,lw=26,rw=26,lh=-29,rh=-29)
under=dict(reach,la=45,ra=45,le=68,re=68,lh=-24,rh=-24)
add('FT03',drive,'high grip over low counter-grip',[0,19,37,61,87,113],
    [at(guard,-64),at(reach,-49),at(lock,-40),at(lock,-29,side=7),at(lock,-43,twist=-8),at(guard,-52)],
    [opp(setback,57),opp(guard,46),opp(under,40),opp(under,50,lean=11),opp(under,35,side=8),opp(setback,52)])
swing=dict(guard,ra=87,re=45,rw=4,rh=-29,twist=19,look=-13)
past=dict(swing,ra=91,re=55,rh=-58,twist=38,side=9,la=13)
add('FT04',drive,'short right across the pads and delayed flinch',[0,19,35,50,79],
    [at(guard,-43),at(load,-42),at(swing,-35),at(past,-34),at(guard,-41)],
    [opp(setback,37),opp(setback,37,look=11),opp(setback,37),opp(back,42,look=26),opp(guard,59)])
add('FT05',cut,'slip outside an overreaching swing',[0,23,42,62,96],
    [at(guard,-43),at(load,-39),at(swing,-27),at(past,-10,lean=28),at(setback,-3,yaw=-27)],
    [opp(guard,45),opp(guard,45,-8),opp(setback,45,-39,side=23,lean=31),opp(step,29,-70),opp(guard,18,-83,yaw=131)])
block=dict(guard,la=58,le=93,lw=8,lh=-7,twist=-9)
add('FT06',drive,'forearm check then return push',[0,20,36,54,73,101],
    [at(guard,-53),at(load,-48),at(swing,-47),at(guard,-43),at(back,-50),at(guard,-73)],
    [opp(guard,47),opp(guard,47,la=50),opp(block,46),opp(guard,39),opp(reach,27),opp(setback,27)])
grip=at(reach,-33,la=107,ra=107,le=21,re=21,lh=-20,rh=-20)
lift=at(stand,-30,la=133,ra=131,le=22,re=24,lh=-23,rh=-24,nod=-19)
cock=at(stand,-45,ra=165,re=50,rw=29,la=55,le=45,twist=-26)
add('FT07',drive,'shell grip and lift, prop implied',[0,22,42,69,98],
    [at(guard,-59),at(reach,-44,la=83,ra=81),grip,lift,cock],
    [opp(stand,41),opp(stand,41),opp(stand,38,nod=9),opp(setback,46,nod=21),opp(guard,56)])
duck=opp(setback,67,-21,z=.66,lt=57,lk=94,rt=43,rk=90,lean=49,side=19)
add('FT08',drive,'empty-hand shell arc over a duck',[0,15,36,55,88],
    [cock,at(cock,-42,ra=184),at(swing,-29,ra=116,re=12),at(past,-13,ra=29,re=21,lean=32),at(stand,-8)],
    [opp(guard,56),opp(guard,62),duck,opp(guard,74,-48,side=21),opp(setback,89,-55,yaw=151)])

# Kneeling branch. Exit poses deliberately repeat across neighbouring cuts.
kneel=p(49,29,85,95,0,92,-9,34,13,61,rf=-74)
brace=p(43,58,20,113,31,119,-4,14,-6,18,lf=-77,rf=-79,nod=-25)
post=p(33,85,42,141,42,141,0,4,0,4,lf=-69,rf=-69,nod=-25)
down=opp(brace,98,-15)
ready=at(stand,-30,nod=32)
strain=opp(brace,96,-14,lean=49,twist=-8,nod=-14)
add('FT09',wrap,'separation and hand post after tackle',[0,23,47,75,107],
    [at(post,10,25),at(kneel,0,19),at(kneel,-3,10,lean=16),at(setback,-13,nod=23),ready],
    [opp(post,96,-29),opp(post,97,-24,lean=84),opp(post,98,-15,lean=87),strain,down])
add('FT10',rise,'rocking prompt loop',[0,21,49,76,102],
    [ready,at(setback,-27,nod=19),at(stand,-28,side=-8,nod=33),at(setback,-29,nod=24,side=4),ready],
    [down,strain,opp(brace,101,-13,lean=62,side=-8),opp(brace,99,-14,side=5),down])
check=at(step,-14,nod=23)
add('FT11',rise,'aborted stride and turn away',[0,22,48,78,111],
    [ready,check,at(setback,-9,lean=-4,look=55),at(step,-8,21,yaw=80),at(stand,-21,47,yaw=140)],
    [down,strain,down,opp(kneel,100,-13),opp(kneel,101,-13,lean=13)])
wind=at(stand,1,lt=9,lk=25,rt=-23,rk=88,rf=-70,la=51,le=20,ra=-32,rw=41,lean=10,nod=18)
strike=at(stand,-1,lt=9,lk=17,rt=107,rk=17,rf=10,la=-18,lw=51,ra=22,rw=32,lean=-13,nod=28)
follow=at(strike,-2,rt=123,rk=17,lean=-23,twist=21)
flinch=opp(brace,114,-15,lean=34,nod=-7,la=29,ra=26,side=12)
tip=opp(kneel,128,-19,lean=-19,roll=27,la=37,ra=33,rw=40)
side=p(17,9,30,42,55,79,28,63,32,84,roll=88)
rest=opp(side,145,-71)
add('FT12',cut,'kick load over fixed plant',[0,20,41,63],
    [ready,check,at(step,-5,lt=17,lk=27,rt=-14,rk=45),wind],[down,strain,down,down])
add('FT13',cut,'kick into held shell mark',[0,15,36,55],
    [wind,at(wind,0,rt=35,rk=62,lean=1),strike,strike],[down,down,down,down])
add('FT14',wrap,'recoil out of frozen mark',[0,12,27,47],
    [strike,strike,at(strike,-2,rt=116,rk=17),follow],[down,down,flinch,tip])
replant=at(step,31,lt=-6,lk=20,rt=31,rk=35)
land=opp(side,142,-55,roll=68,la=14,le=34,lw=19)
add('FT15',cut,'high follow-through to replant',[0,22,47,79],
    [follow,at(strike,7,rt=59,rk=24,lean=3),replant,at(stand,42,nod=21)],[tip,land,rest,rest])
add('FT16',floor,'recoil, roll and settle',[0,25,52,81,116],
    [strike,follow,at(strike,10,rt=48),replant,at(stand,48,nod=14)],
    [down,flinch,tip,land,rest])
split=at(stand,0,0,yaw=90,lw=83,rw=83,le=9,re=9)
add('FT17',drive,'teammate wedges arms between pads',[0,26,49,72,105],
    [at(lock,-40),at(guard,-49),at(setback,-68),at(step,-90,lean=-6),at(stand,-111,yaw=59)],
    [opp(under,40),opp(guard,48),opp(setback,68),opp(step,89,lean=-6),opp(stand,112,yaw=131)],
    [at(step,0,-121,yaw=90),at(reach,0,-67,yaw=90,lw=37,rw=37),split,at(split,0,5,look=42),at(stand,0,12,yaw=90,look=-56)])

# Offset the kneeling player to meet the extended toe across the chained shots.
for n in range(9,17):
    tracks=CLIPS['FT%02d'%n]['actors']
    tracks[1]=[(t,dict(q,x=q['x']+.66)) for t,q in tracks[1]]

# Recovery acting. Keep the affected side consistent through each loop.
tired=dict(stand,lean=22,nod=15,la=-7,ra=-9)
bow=p(79,53,39,70,37,71,-24,19,-23,21,ls=9,rs=10,nod=-10)
ribs=dict(tired,side=-13,ra=1,re=118,rh=-48)
sit=p(14,-14,95,22,113,55,-28,8,12,35,lf=60,rf=49)
flat=p(14,4,7,10,18,29,15,12,19,18,fall=-89,lw=33,rw=21)
add('IN01',cut,'fatigue lowers arms',[0,34,76,107,146],
    [setback,stand,tired,dict(tired,lean=16,nod=10),dict(tired,lean=26)])
add('IN02',cut,'breathing over thighs',[0,28,62,108,138],
    [bow,dict(bow,lean=50,nod=-14),dict(bow,lean=48,nod=-11),dict(bow,lean=55),bow])
fold=dict(bow,lean=71,ra=-19,re=110,rh=-42,la=-25,le=114,lh=-39)
add('IN03',wrap,'breath catches then partial rise',[0,14,41,79,136],
    [stand,back,fold,dict(fold,nod=9),ribs])
add('IN04',floor,'post on left and sit up',[0,35,77,119,146],
    [flat,dict(flat,lean=20,nod=23),dict(sit,lean=-45,lt=95,lk=12,la=-34),sit,dict(sit,nod=17,look=17)])
clasp=dict(stand,side=6,la=8,le=126,lh=-45,ra=24,re=108,rh=-62)
add('IN05',drive,'left arm drawn to chest',[0,21,46,75,104],
    [stand,dict(back,lw=16),clasp,at(step,21,la=8,le=124,lh=-38),at(clasp,38,ra=-12,re=41,rh=0)])
wrist=dict(stand,ra=36,re=67,rw=18,look=-26,nod=29)
add('IN06',drive,'check wrist and hold it clear',[0,19,47,71,102],
    [reach,dict(guard,rw=31),wrist,dict(wrist,rw=31,re=91),dict(wrist,look=0,nod=4)])
add('IN07',wrap,'right side guarded on turn',[0,28,53,77,98],
    [stand,ribs,at(ribs,5,yaw=34,twist=23),at(step,31,16,yaw=39,ra=4,re=120,rh=-44),at(ribs,61,41,yaw=39,la=29,le=44)])
left=p(91,11,24,22,-5,21,-9,28,19,36,rf=-17)
right=p(91,9,-4,23,24,22,16,23,-13,34,lf=-21)
skip=dict(left,lt=32,lk=50,rt=9,rk=17,side=-11,rw=27)
short=dict(left,z=.85,lt=31,lk=53,rt=1,rk=45,rf=-8,side=8,nod=12)
add('IN08',cut,'brief left knee loading',[0,33,56,68,107],
    [right,at(skip,19),at(short,31),at(stand,45,lt=14,lk=42,rt=23,rk=47,lw=26),at(right,78)])
toe=dict(short,lf=-28,lk=62,side=-7)
add('IN09',cut,'left toe touch without drive',[0,29,46,64,91],
    [skip,at(left,13,lf=-14),at(toe,24),at(right,39,lw=32),at(skip,61)])
add('IN10',rise,'rise stalls and drops back',[0,39,68,89,125],
    [kneel,dict(kneel,lean=47,la=-9),at(setback,17,lean=27,side=-15),at(kneel,8,lean=54),post])
add('IN11',floor,'breathing on side',[0,52,89,129,183],
    [side,dict(side,lean=7,ra=29),dict(side,lean=5,nod=-4),dict(side,lean=8,nod=1),side])
def helpwalk(y):
    arm=dict(ra=-56,rw=61,re=36,rh=60) if y>0 else dict(la=-56,lw=61,le=36,lh=60)
    return [at(q,x,y,**arm) for x,q in zip([0,18,37,56,74],[right,stand,left,stand,right])]
sling=dict(lw=62,la=-98,le=94,lh=71)
add('IN12',cut,'limp with one shoulder support',[0,25,51,81,102],
    [at(q,x,-1,side=7,**sling) for x,q in zip([0,18,37,56,74],[right,skip,short,toe,right])],helpwalk(59))
carry=dict(kneel,z=.93,lt=48,lk=68,rt=34,rk=61,lean=15,rf=-23,rw=62,ra=-98,re=94,rh=71,**sling)
add('IN13',cut,'two helpers carry weight between them',[0,25,51,81,102],
    [at(carry,0),at(carry,18,nod=8),at(carry,37,z=.96,nod=14),at(carry,56,nod=11),at(carry,74)],
    helpwalk(59),helpwalk(-59))
sub=[opp(q,x,46) for x,q in zip([90,47,1,-48,-98],[step,right,step,right,step])]
add('IN14',cut,'replacement passes tired player',[0,28,58,84,113],
    [at(q,x,-31,lean=21,nod=11) for q,x in zip([left,right,left,right,left],[-78,-42,-5,32,69])],sub)
boost=dict(setback,lean=28,la=14,le=84,ra=14,re=84,lh=-24,rh=-24,nod=13)
add('IN15',cut,'brace and hold for cue',[0,33,66,97,123],
    [tired,bow,boost,dict(boost,lean=24,nod=7),boost])
add('IN16',cut,'snap upright and test knee',[0,18,42,70,101],
    [boost,dict(boost,lean=31),dict(stand,lean=-6,la=-24,ra=-23),dict(skip,lt=72,lk=88,ra=42,re=71),setback])
add('IN17',cut,'false start into protective curl',[0,19,38,60,103],
    [boost,stand,back,fold,ribs])
add('IN18',cut,'stride shortens as arms drop',[0,29,61,101,143],
    [step,at(right,36,la=29,le=54),at(left,71,lean=16),at(right,98,lean=22,nod=9),at(tired,114)])
add('IN19',floor,'seated player tracks reserve',[0,34,68,105,139],
    [dict(sit,look=34),dict(sit,look=51,nod=-7),dict(sit,twist=21,look=59),dict(sit,nod=13),dict(sit,nod=31)],sub)

# External reaction keys only. Duplicate the impact key through the insert window.
def impact(n,src,note,a,b,c,d,e):
    times=[0,24,57,74,108,144] if n in (8,9) else [0,18,39,56,79,111]
    add('XR%02d'%n,src,note,times,[a,b,c,c,d,e])

impact(1,wrap,'freeze at entry to recoil',step,setback,back,dict(sit,lean=-35),flat)
impact(2,wrap,'helmet hold through recoil',guard,setback,dict(back,nod=-23,look=-17),dict(back,nod=11),tired)
impact(3,drive,'left shoulder high then guarded',reach,dict(reach,lw=46),dict(guard,lw=72,side=-19),clasp,dict(clasp,nod=12))
impact(4,floor,'right upper arm landing',setback,dict(kneel,roll=-37),dict(side,roll=-89,ra=12,re=43),dict(side,roll=-81),dict(side,roll=-69,rh=-41,re=108))
impact(5,floor,'bent elbow post',kneel,dict(brace,roll=28),dict(side,roll=68,lw=24,le=83),side,dict(side,la=13,le=109))
impact(6,rise,'palm brace and draw back',setback,kneel,dict(post,lean=87,ra=-6),dict(kneel,ra=23,re=72),dict(kneel,ra=39,re=85,nod=17))
impact(7,wrap,'twist and shield ribs',step,reach,dict(back,twist=35,side=16),ribs,fold)
impact(8,wrap,'back landing then curl',back,dict(sit,lean=-52),flat,dict(flat,nod=18,ra=42),dict(flat,nod=5))
impact(9,floor,'lateral seat and hip check',short,dict(kneel,roll=23),dict(sit,roll=39,la=9),side,dict(side,ra=-9,re=48))
impact(10,cut,'left knee buckles',skip,left,short,dict(kneel,lean=47),post)
impact(11,wrap,'shin caught in low wrap',step,short,kneel,post,dict(side,roll=74))
impact(12,cut,'toe check and unload',right,left,toe,skip,dict(skip,lt=48,lk=72,nod=21))
add('XR13',wrap,'exit from entry mark into backward fall',[0,17,37,60,91],
    [back,back,dict(sit,lean=-35),flat,dict(flat,lean=13,nod=14)])
