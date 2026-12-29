"""Cadence, backfield exchanges and recoveries. Distances in field coordinates."""
CLIPS={}
SET='qb:57980-58235'
DROP='qb:57115-57195'
SHIFT='rb:9192-9250'
EDGE='qb:122362-122477'
MESH='629070:5295-5314'
CROSS='629070:3942-3960'
PUNCH='629070:4984-5023'
LOOSE='629070:4788-4813'
DIVE='629070:2119-2152'
CURL='629070:3018-3069'

def add(name,ref,note,event,*actors,ball=None):
    CLIPS[name]=dict(ref=ref,note=note,event=event,actors=list(actors),ball=ball)

def at(p,x=0,y=0,yaw=0,**changes):
    return dict(p,x=x,y=y,yaw=yaw,**changes)

def mirror(p):
    return {(('r' if k[0]=='l' else 'l')+k[1] if len(k)==2 else k):
            -v if k in ('yaw','twist','look','side','y','roll') else v for k,v in p.items()}

def keys(times,*poses):
    assert len(times)==len(poses)
    return list(zip(times,poses))

def base(z,lean,left,right,spread,arms):
    a,e,w,h=arms
    return dict(z=z,lean=lean,nod=-lean*.47,lt=left[0],lk=left[1],rt=right[0],rk=right[1],
                ls=spread,rs=spread,la=a,ra=a,le=e,re=e,lw=w,rw=w,lh=h,rh=h)

ready=base(.94,16,(31,39),(12,40),10,(30,72,9,-22))
clap=dict(ready,la=39,ra=39,le=80,re=80,lw=-6,rw=-6,lh=-47,rh=-47)
chest=dict(clap,la=6,ra=6,le=131,re=131,lw=2,rw=2,lh=-38,rh=-38)
back=base(.84,32,(44,64),(27,71),14,(-9,23,10,-9))
guard=base(.78,39,(49,77),(35,83),16,(3,70,20,-15))
db=base(.87,27,(48,58),(12,55),11,(6,51,13,-8))
center=dict(base(.56,119,(82,97),(80,95),23,(-6,9,-10,-24)),la=-34,le=65,lw=16,lh=0,nod=-54)
under=dict(base(.78,42,(52,77),(28,82),15,(23,14,0,-40)),la=28,le=20)
push=base(.80,42,(61,73),(-8,32),10,(64,29,4,-8))
stride=dict(base(.90,22,(52,60),(-12,60),5,(-35,80,9,-4)),ra=36,re=91,rf=-38)
other=mirror(stride)
lift=dict(base(.93,14,(65,118),(12,42),4,(-24,64,8,0)),ra=29,re=105,lf=-46)
carry=dict(stride,ra=-10,re=128,rw=4,rh=-25)
tuck=dict(other,ra=-16,re=134,rw=4,rh=-26)
fold=dict(back,la=6,ra=-6,le=105,re=98,lw=3,rw=1,lh=-45,rh=-44)
target=dict(ready,la=65,ra=65,le=37,re=37,lw=-5,rw=-5,lh=-25,rh=-25)

def stance(n,p,ref,note,weight,check,ball=None):
    add('PS%02d'%n,ref,note,.56,keys([0,.29,.56,.94,1.32],p,dict(p,**weight),
        dict(p,**check),dict(p,look=check.get('look',0)*.45,nod=p['nod']-3),p),ball=ball)

def breakaway(x,y,angle,turn,dx,dy):
    return keys([0,.22,.4,.59,.82,1.04],at(ready,x,y,angle),at(clap,x,y,angle),
        at(back,x,y,angle+turn*.45),at(lift,x+dx*.16,y+dy*.16,angle+turn),
        at(other,x+dx*.5,y+dy*.5,angle+turn),at(stride,x+dx,y+dy,angle+turn))
add('PS01',SHIFT,'Drill first step after a staged three-player clap.',.22,
    breakaway(-.66,0,0,145,-1.4,1),breakaway(.35,.65,-118,174,1,1.45),breakaway(.35,-.65,118,-168,1,-1.35))
add('PS02',EDGE,'Shorten the sideline braking step into a line set.',.63,
    keys([0,.21,.43,.63,.83,1.1],at(stride,-1.8),at(other,-1),at(lift,-.37),at(db,-.07),back,guard))
stance(3,ready,SET,'Open gloves before the slow replay catch. Hold extended.',dict(lean=18),dict(look=15,la=34,ra=34))
stance(4,under,MESH,'Exchange seen above traffic. Low receiving stance staged.',dict(lean=44),dict(look=-18,nod=-29))
stance(5,center,MESH,'Line obscures snapper. Hand and stance constructed.',dict(la=-28),dict(look=13,nod=-60),[(0,[.45,0,.11]),(1.32,[.45,0,.11])])
stance(6,guard,PUNCH,'Widen pursuit base for a staged guard set.',dict(le=79,re=80),dict(lean=43,look=11))
stance(7,dict(center,rw=7,rh=0,lean=125,ra=1),MESH,'Low line posture with supporting arm inferred.',dict(lw=20),dict(look=-14,la=-27))
stance(8,dict(db,lt=53,rt=1,rk=48,la=-23,ra=24,look=28),EDGE,'Rework receiver split step into a held release.',dict(lean=30),dict(look=42,ra=28))
stance(9,back,SHIFT,'Hands low and broad feet from rear drill view.',dict(nod=-19),dict(lean=36,look=-12))
stance(10,dict(guard,lt=61,rt=18,rk=73,la=26),PUNCH,'Stagger and hand readiness drawn from pursuit.',dict(side=4),dict(look=18,re=83))
stance(11,dict(db,twist=26,look=28,side=6),CROSS,'Invented cushion before the approaching defender closes.',dict(look=36),dict(twist=16,look=14))
signal=[0,.2,.36,.48,.7,.96]
add('PS12',SET,'Use receiving window for an invented cadence clap.',.36,
    keys(signal,ready,dict(ready,lw=38,rw=38),clap,dict(clap,lean=19),target,ready))
add('PS13',DROP,'Add protection signal to bouncing quarterback set.',.48,
    keys(signal,ready,dict(ready,look=42),dict(ready,la=51,lw=22,look=35),
        dict(ready,la=88,le=4,lw=35,lh=29,look=32),dict(ready,la=60,lw=16,look=20),ready))
add('PS14',SET,'Two-arm check and confirmation staged from catch stance.',.48,
    keys(signal,ready,dict(ready,look=-48),dict(ready,ra=141,re=23,look=-40),
        dict(ready,la=93,ra=113,lw=46,rw=45,le=15,re=27,look=-53),
        dict(ready,ra=88,rw=46,look=-37,nod=10),ready))
add('PS15',SHIFT,'Extend wide opening step into across-field motion.',.43,
    keys([0,.2,.43,.65,.87,1.09],back,at(db,0,.17,46),at(stride,-.1,.76,94),at(other,-.16,1.72,90),at(stride,-.14,2.86,86),at(other,0,4.16,82,look=-43)))
wide=dict(back,ls=42,rs=8,side=14)
add('PS16',SHIFT,'Wide outside plant adapted to a defensive slide.',.38,
    keys([0,.19,.38,.55,.79],guard,at(wide,0,.13),at(mirror(wide),0,.57),at(back,0,.88),at(guard,0,.96)))
add('PS17',DROP,'Pocket retreat follows an invented blitz threat.',.53,
    keys([0,.27,.53,.71,.92,1.14],db,at(mirror(db),.25),at(guard,.55,lean=49),at(db,.37,lean=6),at(mirror(db),-.1),at(db,-.61)))
add('PS18',SHIFT,'Interrupt first step with an authored recoil.',.31,
    keys([0,.19,.31,.48,.78],guard,dict(guard,lean=42),at(guard,.09,lean=56,ra=27,rt=18),at(guard,.03,lean=29),guard))
add('PS19',EDGE,'Staged acknowledgement from receiver crouch.',.46,
    keys([0,.26,.46,.66,1],db,dict(db,twist=-19,look=-48),dict(db,twist=-21,look=-51,ra=129,re=43,rw=40,nod=4),dict(db,ra=89,re=42,look=-40),db))

# Each knot is either a field point or a live grip. Between grip knots we
# blend the two moving wrists, including corrections made during foot lock.
Q=(0,20,40)
R=(0,40)
B=(1,20,40)
BR=(1,40)
def path(*points):
    def follow(time,actors):
        result=[]
        j=0
        for i,t in enumerate(time):
            while j+2<len(points) and points[j+1][0]<t:j+=1
            a,u=points[j]
            b,v=points[j+1]
            def locate(g):
                if isinstance(g,list):return g
                return sum(actors[g[0]][i,k] for k in g[1:])/(len(g)-1)
            r=max(0,min(1,(t-a)/(b-a)))
            point=[x*(1-r)+y*r for x,y in zip(locate(u),locate(v))]
            point[2]=max(.10,point[2])
            result.append(point)
        return result
    return follow

wind=dict(center,ra=-44,re=7,rw=-16,rh=-32)
snap=dict(center,ra=-94,re=8,rw=-17,rh=-32,lean=102,la=5,le=38)
rise=dict(guard,lean=58,ra=-47,re=37,la=52,le=33)
clock=[0,.18,.29,.39,.55,.77,1]
line=keys(clock,center,center,wind,snap,rise,at(push,.21),at(guard,.46,la=66,ra=60,le=26,re=24))
add('EX01',MESH,'Line rises in front of exchange. Deep snap arc inferred.',.39,line,
    ball=path((0,[.42,0,.1]),(.18,[.42,0,.1]),(.28,R),(.39,R),(.61,[-2.6,0,1.22]),(.82,[-4.92,0,1.08])))
add('EX02',MESH,'Under-center grip obscured. Direct withdrawal staged.',.39,line,
    keys(clock,at(under,-.74),at(under,-.74),at(under,-.74),at(under,-.74),
         at(fold,-.97),at(chest,-1.36,-.1,-32),at(chest,-1.66,-.31,-59)),
    ball=path((0,[.42,0,.11]),(.18,[.42,0,.11]),(.28,R),(.36,R),(.42,B),(1,B)))
add('EX03',SET,'Two-hand reception lowered for a direct snap to the back.',.34,
    keys([0,.2,.34,.49,.69,.9,1.11],back,ready,target,fold,at(carry,.49),at(tuck,1.29),at(carry,2.4)),
    ball=path((0,[4,0,.69]),(.17,[2.33,0,1.21]),(.34,Q),(.49,Q),(.62,R),(1.11,R)))

offer=dict(ready,la=57,ra=57,le=9,re=9,lw=-9,rw=-9,lh=-22,rh=-22)
pocket=dict(fold,la=17,le=106,ra=7,re=80)
def exchange(name,beat,entry,aim,read,runner_exit,qb_exit,note,retain=False,spill=False):
    # Aim is the QB's heading as he opens toward the back. The back
    # crosses the origin exactly as the hands settle around the ball.
    ts=[0,beat*.38,beat-.17,beat,beat+.13,beat+.34,beat+.56,beat+.78]
    qb=keys(ts,entry,at(chest,-.12,-.79,aim*.3,look=-14),
        at(fold,-.15,-.73,aim,look=read),at(offer,0,-.64,90,look=read),
        at(offer,.25,-.6,77,look=read),*qb_exit)
    rb=keys(ts,at(back,-1.72,.14),at(stride,-1.41,.06),at(other,-.96),
            at(pocket,-.42),at(fold,-.08),*runner_exit)
    ball=path((0,Q),(beat,Q),(beat+.07,B),(beat+.14,B),(beat+.26,BR),(ts[-1],BR))
    if retain:ball=path((0,Q),(ts[-1],Q))
    if spill:ball=path((0,Q),(beat,Q),(beat+.12,[.32,.03,.91]),(beat+.43,[.97,.03,.11]),
                        (beat+.58,[1.19,-.12,.36]),(ts[-1],[1.48,-.22,.12]))
    add(name,MESH,'Fold across belly visible. '+note,beat,qb,rb,ball=ball)

through=[at(carry,.63,.08),at(tuck,1.55,.14),at(carry,2.72,.2)]
peel=[at(db,.24,-.81,29),at(guard,.34,-.93,6),at(push,.72,-.98)]
exchange('EX04',.46,at(ready,0,-.84),92,-23,through,peel,'Inside lane and lead step inferred.')
exchange('EX05',.52,at(chest,-.31,-.93),106,12,
    [at(carry,.53,.4,39),at(tuck,1.09,1.17,59),at(carry,1.55,2.23,70)],
    [at(ready,.25,-.57,65),at(db,.49,-.35,42),at(push,.87,-.13,24)],'Outside stretch and turn staged.')
exchange('EX06',.78,at(chest,.39,-.79,-23),82,-42,
    [at(carry,.52),at(tuck,1.38,-.05),at(carry,2.53,-.09)],peel,'Delay after a staged pass set.')
exchange('EX07',.6,at(ready,-.19,-.79),79,-67,
    [at(carry,.52,.16,21),at(tuck,1.32,.5,22),at(carry,2.32,.95,23)],
    [at(back,.41,-.72,-4),at(stride,.86,-1,-36),at(other,1.43,-1.58,-48)],'Read and empty quarterback boot invented.')
exchange('EX08',.59,at(ready,-.12,-.84),86,-71,through,
    [at(fold,.36,-.79,-8),at(dict(stride,**{k:fold[k] for k in ('la','le','ra','re','lw','rw','lh','rh')}),.82,-1.18,-49),
     at(fold,1.21,-1.94,-64)],'Keep and runner decoy staged.',retain=True)
exchange('EX09',.5,at(chest,0,-.84),95,-18,through,
    [at(fold,.01,-.92,102),at(chest,-.4,-1.04,51),at(chest,-.68,-1.09,19,look=-19)],
    'Fake and return to passing set staged.',retain=True)
reach=dict(guard,lean=77,la=23,ra=16,le=14,re=12,nod=-19)
exchange('EX10',.48,at(ready,.06,-.82),91,-18,
    [at(back,.27,.21,-11,nod=28),at(reach,.58,.35,-31),at(reach,.9,.36,-38,lean=91)],
    [at(back,.3,-.63,43,nod=19),at(reach,.51,-.55,48),at(reach,.66,-.52,31)],
    'Loss and two reaching players invented.',spill=True)

swing=dict(back,ra=-42,re=23,look=-36,twist=-23)
pitch=dict(db,ra=71,re=28,rw=19,rh=5,twist=-26,look=-27)
add('EX11',DROP,'Use plant before rotation for a staged underhand shovel.',.48,
    keys([0,.18,.32,.48,.69,.93],fold,at(swing,-.13,-.07,-49),at(swing,-.22,-.17,-93),
        at(pitch,-.21,-.31,-107),at(db,-.21,-.43,-112,ra=114),at(db,-.22,-.46,-82)),
    ball=('release',.48,-4,-5,2.1))
add('EX12',CROSS,'Adapt banking carry to a moving backward release.',.51,
    keys([0,.2,.38,.51,.69,.9],carry,at(tuck,.79,-.09,-17,twist=-32,look=-41),
        at(carry,1.39,-.35,-35,twist=-47,look=-34),at(pitch,1.72,-.57,-49,rw=71,rh=65),
        at(other,2.11,-.94,-26,ra=114,rw=66),at(stride,2.8,-1.14,-9)),
    ball=('release',.51,-3.6,-6.2,2))
add('EX13',PUNCH,'Rear pressure visible. Last-second fling staged.',.44,
    keys([0,.2,.34,.44,.6,.82],carry,at(tuck,.74),at(back,1.26,-.12,-21),
        at(swing,1.49,-.18,-31,ra=-83,re=7,rw=24),at(reach,1.73,-.28),at(guard,1.88,-.29)),
    keys([0,.2,.34,.44,.6,.82],at(other,-1.53,.21),at(stride,-.35,.24),at(push,.41,.18),
        at(push,.83,.19),at(guard,1.2,.19),at(guard,1.32,.08)),ball=('release',.44,-4,-2,2.2))
add('EX14',CROSS,'Carry lean followed by an invented pump and hard return.',.38,
    keys([0,.21,.38,.51,.69,.91],carry,at(swing,.54,0,-24),at(pitch,.83,-.22,-51),
         at(fold,1,-.31,-14),at(tuck,1.53,-.15,28),at(carry,2.24,.33,34)),ball='right')

reverse=[0,.23,.46,.6,.76,.97,1.2]
add('EX15',MESH,'Visible exchange repeated with a staged crossing third player.',.6,
    keys(reverse,at(offer,-1,-.64,90),at(guard,-.93,-.79),at(push,-.64,-.83),at(db,-.43,-.78),
         at(stride,-.09,-.89),at(other,.57,-.96),at(push,1.35,-1.05)),
    keys(reverse,at(fold,-1.42),at(carry,-.98),at(fold,-.46,.09,26),at(offer,-.05,.16,67),
         at(back,.23,.17,21),at(stride,.82,.23),at(push,1.74,.26)),
    keys(reverse,at(back,2.04,.75,180),at(other,1.53,.75,180),at(stride,.89,.75,180),at(fold,.55,.76,180),
         at(tuck,.02,.85,167),at(carry,-.78,1.04,170),at(tuck,-1.79,1.21,171)),
    ball=path((0,Q),(.09,B),(.56,B),(.65,(2,20,40)),(.73,(2,40)),(1.2,(2,40))))
add('EX16',LOOSE,'Use sideline bounce for a staged chase of an errant snap.',.38,
    keys([0,.18,.38,.6,.79,1.03],ready,target,at(db,-.19,.07,72,look=56),at(stride,-.51,.49,151),
         at(other,-1.2,.64,172),at(reach,-1.98,.73,178)),
    ball=[(0,[2,0,1.21]),(.17,[.63,.47,1.04]),(.38,[-.86,.7,.11]),(.65,[-1.96,.73,.55]),(1.03,[-2.68,.74,.11])])
add('EX17',MESH,'Line engagement with snapping hand recovery inferred.',.77,line,
    keys(clock,at(guard,1.94,0,180),at(guard,1.94,0,180),at(db,1.9,0,180),at(db,1.84,0,180),
         at(stride,1.65,0,180),at(push,1.34,0,180),at(guard,1.41,0,180,la=58,ra=58)),
    ball=CLIPS['EX01']['ball'])

# Loose ball. One clock per collision, including the first uncontrolled bounce.
expose=dict(back,ra=42,re=46,rw=24,rh=-5,la=16,le=75)
rake=dict(guard,la=83,le=8,lw=3,lh=-14,ra=27,re=33)
watch=dict(db,nod=27,lean=38,ra=18)
low=dict(center,lean=115,la=8,ra=8,le=11,re=11,lw=-12,rw=-12,lh=-26,rh=-26,nod=-39)
sweep=dict(low,la=-51,le=27,lw=25,lh=-4,lt=113,lk=131,rt=42,rk=94,rf=-43)
kneel=dict(reach,z=.44,lt=79,lk=95,rt=2,rk=100,rf=-69,lean=71)
dive=dict(target,z=.5,fall=56,lean=9,lt=8,lk=20,rt=-3,rk=32,la=125,ra=125,le=32,re=32)
cover=dict(fold,z=.22,fall=85,lean=0,nod=-13,lt=10,lk=27,rt=8,rk=15,lf=52,rf=52,la=32,ra=32,le=132,re=132)
settle=dict(cover,fall=90,lk=18,rk=13,roll=9,ls=14)
t=[0,.21,.4,.56,.78,1.01]
loss=keys(t,carry,at(tuck,.7),at(expose,1.22),at(watch,1.51,ra=57,rw=43),at(reach,1.9,-.13),at(watch,2.19,-.37))
spill=path((0,R),(.4,R),(.63,[2.34,-.58,.8]),(.83,[2.59,-.7,.1]),(1.01,[2.82,-.79,.38]))
add('FB01',LOOSE,'Ball separates by the stripe. Reaching recovery invented.',.4,loss,ball=spill)
add('FB02',PUNCH,'Reach from pursuit turned into a staged near-side punch.',.4,loss,
    keys(t,at(other,2.38,-2.3,122),at(stride,2.03,-1.78,114),at(rake,2.12,-1.20,91,la=72),at(push,2,-1.19,99),
         at(guard,1.77,-.93,122),at(db,1.47,-.78,147)),ball=spill)
add('FB03',CURL,'Wrap timing adapted to a two-handed strip attempt.',.56,
    keys(t,carry,at(tuck,.6),at(expose,1),at(expose,1.07,-.13,-13,twist=-27),at(fold,1.08,.04,22),at(tuck,1.52,.35,33)),
    keys(t,at(stride,2.24,-2.21,126),at(other,1.96,-1.65,109),at(offer,1.64,-1.05,93),at(fold,1.65,-1.01,102),
         at(target,1.62,-1.18,117),at(guard,1.53,-1.3,105)),ball='right')
add('FB04',LOOSE,'Follow the bouncing ball with shortened search steps.',.56,
    keys(t,stride,at(other,.78),at(watch,1.26,-.06,-11),at(mirror(watch),1.52,-.15,-28,look=25),at(watch,1.81,-.21,5),at(reach,2.19,-.09,14)),
    ball=[(0,[1.18,.4,.56]),(.26,[1.69,0,.11]),(.47,[2.01,-.24,.37]),(.7,[2.37,-.4,.1]),(1.01,[2.81,.01,.12])])
add('FB05',LOOSE,'Bouncing ball redirected into a staged one-hand scoop.',.4,
    keys(t,stride,at(reach,.68),at(sweep,1.1),at(fold,1.43),at(tuck,2.11),at(carry,3.09)),
    ball=path((0,[2.07,-.22,.46]),(.21,[1.86,-.15,.11]),(.4,R),(1.01,R)))
def smother(y=0):
    return keys(t,at(stride,-2.1,y),at(back,-1.38,y),at(kneel,-.91,y),at(cover,-.62,y),at(settle,-.49,y),at(cover,-.48,y))
add('FB06',DIVE,'Knees then chest hit turf. Ball coverage staged.',.56,smother(),
    ball=path((0,[.26,0,.11]),(.45,[.11,0,.11]),(.6,Q),(1.01,Q)))
add('FB07',SHIFT,'Deepen the drill start to reach a stationary ball.',.56,
    keys(t,db,back,reach,low,fold,chest),ball=path((0,[.53,0,.12]),(.49,[.53,0,.12]),(.56,Q),(1.01,Q)))
add('FB08',LOOSE,'Sideline bounce with a staged fingertip deflection.',.4,
    keys(t,other,at(reach,.57),at(sweep,1),at(reach,1.32,ra=48),at(watch,1.73,-.17,-16),at(stride,2.29,-.39,-21)),
    ball=path((0,[1.94,0,.11]),(.18,[1.78,-.04,.35]),(.4,R),(.59,[2.13,-.31,.39]),(.83,[2.84,-.59,.1]),(1.01,[3.34,-.72,.26])))
add('FB09','qb:14179-14347','Red gloves draw in a catch. Rebound origin invented.',.4,
    keys(t,watch,ready,target,chest,at(tuck,.33,.21,47),at(carry,.88,.87,54)),
    ball=path((0,[1.91,.49,.11]),(.19,[1.35,.18,1.19]),(.4,Q),(.56,Q),(.74,R),(1.01,R)))
add('FB10',LOOSE,'Bounce near cleats reimagined as a shin deflection.',.4,
    keys(t,back,db,dict(db,lt=49,lk=48,nod=18),dict(lift,lt=83,lk=102,nod=22),at(watch,.25,.13,53),at(db,.34,.46,95)),
    ball=[(0,[1.94,-.04,.11]),(.22,[1.09,.04,.37]),(.4,[.43,.2,.31]),(.59,[.5,.79,.46]),(.82,[.59,1.43,.11]),(1.01,[.67,1.83,.28])])
miss=keys(t,at(other,2.29,.61,185),at(back,1.55,.53,187),at(kneel,.96,.4,191),at(cover,.57,.39,188,roll=-16,la=46,le=106,lh=17),
          at(settle,.44,.58,183,roll=-68),at(settle,.31,.81,180,roll=-112))
add('FB11',DIVE,'Falling reach mirrored for a contested staged recovery.',.56,smother(-.13),miss,ball=CLIPS['FB06']['ball'])
add('FB12',CURL,'Collapse timing adapted to three converging players.',.56,smother(-.13),miss,
    keys(t,at(stride,-.2,-2.61,90),at(other,-.22,-1.86,90),at(back,-.24,-1.35,90),
         at(dive,-.29,-1.04,90,z=.78),at(cover,-.24,-.83,90,z=.59),at(settle,-.19,-.7,90,z=.52)),
    ball=CLIPS['FB06']['ball'])
add('FB13',CURL,'Wrap and fall visible. Pull on ball arm invented.',.56,
    keys(t,carry,at(tuck,.55),at(expose,.87),at(kneel,1.11,ra=54,rw=29),at(cover,1.37,roll=38),at(settle,1.51,roll=70)),
    keys(t,at(stride,2.53,-1.6,139),at(other,2.26,-1.2,135),at(offer,1.95,-.87,138),
         at(kneel,2.06,-.91,121),at(cover,2.03,-.81,151),at(settle,1.91,-.74,159,roll=32)),
    ball=path((0,R),(.56,R),(.8,[2.24,-.51,.11]),(1.01,[2.67,-.56,.22])))
add('FB14',LOOSE,'Sideline bounce visible. Pullback and signal staged.',.56,
    keys(t,stride,at(other,.78),at(reach,1.27),at(watch,1.51,la=-25,ra=-32),at(db,1.58,la=91,lw=68,ra=91,rw=68),at(ready,1.53,look=53)),
    ball=[(0,[1.12,.38,.51]),(.23,[1.57,.24,.11]),(.4,[2,.03,.44]),(.64,[2.57,-.3,.11]),(1.01,[3.31,-.81,.13])])
add('FB15',EDGE,'Sideline braking step adapted to a return and pursuit reversal.',.4,
    keys(t,watch,at(reach,.44),at(low,.78),at(fold,.78,.12,63),at(tuck,.42,.52,148),at(carry,-.47,.74,173)),
    keys(t,at(other,-.83,-.85),at(stride,-.14,-.82),at(watch,.4,-.79),at(db,.6,-.65,63),at(other,.39,-.27,124),at(stride,-.1,.06,154)),
    ball=path((0,[1.67,.12,.39]),(.19,[1.51,.06,.12]),(.4,Q),(.56,Q),(.74,R),(1.01,R)))
