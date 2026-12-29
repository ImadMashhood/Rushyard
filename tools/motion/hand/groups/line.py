"""Lineman exchanges and open-field pursuit. Positions in centimetres, beats in centiseconds."""

CLIPS = {}
DRIVE = ('629070:4984-5023', 'Off-ball shoulder drive')
POCKET = ('629070:2384-2434', 'Pressure from behind, linemen in traffic')
CUT = ('rb:9192-9250', 'Wide plant at 9225 and change of direction')
LOW = ('629070:2119-2159', 'Defender reaches low and misses')
DIVE = ('629070:4788-4813', 'Diving defender braces on turf')


def pose(h, lean, legs, arms, **extra):
    lt, lk, rt, rk = legs
    la, le, ra, re = arms
    return dict(z=h/100, lean=lean, nod=-lean*.62, lt=lt, lk=lk, rt=rt, rk=rk,
                la=la, le=le, ra=ra, re=re) | extra


def flip(p):
    swap = {a+k:b+k for a,b in ('lr','rl') for k in 'tksfaewh'}
    return {swap.get(k,k): -v if k in ('side','twist','look','roll') else v
            for k,v in p.items()}


def at(p, x=0, y=0, yaw=0, **extra):
    return dict(p, x=x/100, y=y/100, yaw=yaw) | extra


def opp(p, x, y=0, yaw=180, **extra):
    return at(p,x,y,yaw,**extra)


def clip(name, ref, invention, event, times, *tracks, ball=None):
    assert event in times and all(len(a)==len(times) for a in tracks), name
    CLIPS[name] = dict(ref=ref[0], note=ref[1]+'. Authored '+invention+'.', event=event/100,
                       actors=[[(t/100,p) for t,p in zip(times,a)] for a in tracks],ball=ball)


# Line set, short load steps, and independent hand fits.
down = pose(60,100,(74,113,37,115),(-4,7,-29,84),ls=16,rs=19,rf=-34,twist=-9,side=18)
guard = pose(78,21,(42,72,22,60),(18,99,16,102),ls=17,rs=17,lw=14,rw=14,lh=-18,rh=-18)
kick = pose(77,16,(47,72,8,53),(26,92,16,101),ls=12,rs=22,rf=-18,twist=-8)
wide = pose(69,19,(48,83,36,79),(26,94,26,94),ls=26,rs=26,lw=15,rw=15,lh=-21,rh=-21)
launch = pose(72,44,(57,89,-16,32),(-16,79,53,60),rf=-37,twist=12,ls=12,rs=11)
punch = pose(79,24,(39,62,10,51),(78,19,76,22),ls=17,rs=16,lh=-10,rh=-10)
fit = pose(76,26,(44,70,15,62),(46,75,49,69),ls=14,rs=16,lw=12,rw=12,lh=-18,rh=-18)
drive = pose(75,34,(49,75,-12,34),(53,69,55,63),ls=11,rs=13,rf=-32,lw=20,rw=20,lh=-16,rh=-16)
brace = dict(wide, la=57,le=65,ra=54,re=72)
give = pose(79,11,(51,70,15,52),(58,53,49,71),ls=15,rs=14,lw=19,rw=19)
openhip = dict(kick, la=78,le=22, lw=38, twist=23, look=16, side=10)
swat = dict(fit, la=9,le=35,lw=54,twist=-19,look=14)
reach = dict(launch, la=82,ra=76,le=16,re=19,lw=18,rw=19)
idle = pose(91,5,(19,30,8,23),(2,23,-4,28),ls=9,rs=9)
# Stride, gather and flight.
run = pose(88,22,(49,59,-20,50),(-34,86,46,87),rf=-50,twist=12)
step = pose(87,20,(15,43,32,101),(10,85,3,84),rf=-32)
cut = pose(73,33,(5,38,54,78),(43,78,-22,77),ls=34,rs=12,side=-12,twist=-22,lf=-19)
stop = pose(78,9,(54,66,21,66),(11,63,-10,65),ls=20,rs=15,lw=39,rw=33,lf=9)
tip = pose(58,0,(44,54,21,25),(47,51,36,61),fall=-38,lw=34,rw=46)
back = pose(17,0,(12,23,48,56),(33,42,57,24),fall=-85,lw=56,rw=36)
fly = pose(68,8,(2,17,-6,29),(165,13,157,18),fall=62)
land = pose(31,0,(5,25,-6,49),(115,17,112,22),fall=82,lw=22,rw=19)
flat = pose(15,0,(0,9,0,25),(146,33,149,31),fall=90,lw=49,rw=45,look=39)
rise = pose(49,8,(83,120,2,73),(44,18,52,11),fall=36,ls=26,rf=-46)
L,R = flip(run),flip(drive)

clip('BK01',CUT,'kick slide and hand set',28,[0,13,28,46,63],
     [down,at(guard,-6),at(kick,-20,-19),at(wide,-35,-28),at(guard,-38,-29)])
clip('BK02',CUT,'paired mirror steps',36,[0,18,36,54,72],
     [guard,at(kick,-6,-24),at(wide,-9,-53),at(flip(kick),-4,-26),guard],
     [opp(guard,136),opp(flip(kick),128,-37),opp(wide,127,-61),opp(kick,133,-15),opp(guard,136)])
clip('BK03',POCKET,'two-hand punch and recoil',32,[0,17,32,43,61],
     [kick,at(guard,-10),at(punch,-6),at(fit,-9),at(brace,-12)],
     [opp(down,158),opp(launch,125),opp(guard,95),opp(drive,83),opp(R,78)])
clip('BK04',POCKET,'alternating hand pressure in a locked pocket',32,[0,16,32,48,64],
     [fit,at(fit,-5,4,twist=6),at(flip(fit),-7,7),at(brace,-3,3),fit],
     [opp(flip(fit),89),opp(drive,89,6),opp(fit,83,8),opp(R,88,2),opp(flip(fit),89)])
clip('BK05',DRIVE,'frontal rush halted by a deep hip drop',46,[0,16,31,46,65],
     [punch,at(give,-14),at(flip(give),-33),at(brace,-41,z=.65,ls=31,rs=31),at(fit,-38)],
     [opp(launch,116),opp(drive,76),opp(R,55),opp(drive,49),opp(fit,51)])
clip('BK06',POCKET,'three retreating steps',36,[0,17,36,54,72],
     [give,at(brace,-19),at(flip(give),-43),at(fit,-62),at(give,-77)],
     [opp(drive,89),opp(fit,72),opp(R,46),opp(flip(fit),29),opp(drive,12)])
clip('BK07',POCKET,'edge ride and late hip opening',46,[0,21,46,67,88],
     [guard,at(punch,-8,11,14),at(openhip,-18,28,40),at(openhip,-51,46,82),at(flip(kick),-101,61,126)],
     [opp(launch,141,23,165),opp(run,94,51,155),opp(L,19,99,158),opp(run,-63,128,174),opp(L,-154,125,192)])
clip('BK08',POCKET,'left wrist knocked away and replaced inside',30,[0,16,30,45,58],
     [fit,at(swat,-4),at(guard,-5,ra=52,re=67),at(fit,-3,la=75,le=26),fit],
     [opp(fit,89),opp(fit,87,ra=55,re=22,rh=48),opp(R,88),opp(give,89),opp(fit,89)])
clip('BK09',DRIVE,'low first step and rising pad contact',30,[0,15,30,47,65,83],
     [down,at(launch,25),at(drive,55),at(R,87),at(drive,121),at(R,160)],
     [opp(guard,167),opp(kick,158),opp(fit,149),opp(give,176),opp(flip(give),211),opp(give,250)])
clip('BK10',DRIVE,'square sustained churn',35,[0,17,35,52,70],
     [drive,at(fit,21),at(R,43),at(flip(fit),63),at(drive,83)],
     [opp(give,89),opp(brace,110),opp(flip(give),132),opp(fit,152),opp(give,172)])
clip('BK11',DRIVE,'inside turn to seal the lane',50,[0,19,35,50,70],
     [guard,at(drive,26),at(fit,45,-14,24),at(R,68,-29,54),at(brace,84,-30,78)],
     [opp(kick,135),opp(fit,118),opp(give,128,21,201),opp(flip(give),120,46,233),opp(fit,103,58,254)])
clip('BK12',CUT,'outside crossover and hook',52,[0,17,35,52,71],
     [down,at(launch,22,32,53),at(run,49,85,51),at(openhip,86,132,-8,twist=-23),at(fit,120,139,-53)],
     [opp(guard,166,50),opp(kick,158,64),opp(guard,152,78),opp(give,162,86,145),opp(fit,174,69,128)])
clip('BK13',DRIVE,'diagonal down block',36,[0,18,36,55,74],
     [down,at(launch,38,-26,-37),at(drive,89,-65,-40),at(R,115,-87,-40),at(brace,138,-104,-40)],
     [opp(guard,179,-138,145),opp(kick,169,-131,142),opp(fit,160,-125,140),opp(give,183,-143,140),opp(flip(give),206,-162,140)])
clip('BK14',CUT,'pull behind line and turn upfield',33,[0,16,33,51,69,87],
     [down,at(kick,-25,17,63),at(launch,-58,59,109),at(L,-65,130,90),at(run,-49,206,61),at(guard,-6,257,22)])
clip('BK15',DRIVE,'lead through hole and shorten into fit',57,[0,18,34,46,57,76],
     [run,at(L,87),at(step,146),at(guard,175),at(drive,195),at(R,233)],
     [opp(guard,337),opp(kick,321),opp(flip(kick),307),opp(guard,297),opp(brace,287),opp(give,324)])
clip('BK16',DRIVE,'right shoulder chip then route release',34,[0,17,34,50,70,89],
     [guard,at(launch,37,8),at(drive,83,22,-9,la=-20,twist=19),at(step,124,48,27),at(run,204,83,19),at(L,300,107,8)],
     [opp(launch,238,-26),opp(run,181,-19),opp(give,156,-18,165),opp(swat,132,-39,133),opp(kick,103,-58,165),opp(launch,51,-49,185)])
clip('BK17',POCKET,'screen invitation and slip into space',48,[0,17,34,48,68,87],
     [guard,at(kick,-27),at(punch,-47),at(cut,-39,-31,-46),at(run,4,-97,-41),at(L,82,-139,-14)])
clip('BK18',CUT,'stalk, match and steer downfield',54,[0,20,38,54,76],
     [run,at(L,80,20,18),at(wide,129,49,14),at(punch,151,66,10),at(fit,177,71,29)],
     [opp(kick,254),opp(guard,246,43),opp(flip(kick),248,76),opp(guard,252,84),opp(give,255,114,210)])
clip('BK19',POCKET,'back crossing to absorb a blitz',46,[0,16,32,46,63,80],
     [at(guard,0,-143,61),at(launch,17,-96,63),at(cut,39,-42,39),at(brace,52,-6),at(give,26),at(brace,12)],
     [opp(run,362),opp(L,278),opp(run,198),opp(drive,144),opp(R,116),opp(fit,100)])
clip('BK20',DRIVE,'two blockers on opposite shoulders',39,[0,19,39,58,78],
     [at(down,0,-67),at(launch,28,-50,18),at(drive,63,-37,23),at(R,95,-36,19),at(fit,133,-38,23)],
     [at(guard,7,66),at(flip(launch),29,53,-20),at(R,58,37,-23),at(drive,97,36,-20),at(flip(fit),131,38,-23)],
     [opp(guard,169),opp(kick,154),opp(brace,144,lw=38,rw=38),opp(give,181),opp(flip(give),214)])
clip('BK21',POCKET,'two guards exchanging a crossing stunt',55,[0,18,36,55,74,92],
     [at(fit,0,-61),at(punch,-11,-58,12),at(openhip,-25,-56,16),at(guard,-38,-55),at(punch,-44,-62),at(fit,-52,-64)],
     [at(guard,0,62),at(kick,-9,66),at(flip(openhip),-17,59,-22),at(fit,-25,57),at(brace,-35,64),at(fit,-41,66)],
     [opp(drive,94,-61),opp(swat,102,-33,142),opp(cut,85,11,126),opp(R,65,57),opp(drive,55,64),opp(fit,48,66)],
     [opp(guard,159,68),opp(cut,195,47,239),opp(L,188,-20,244),opp(run,127,-61,199),opp(guard,57,-62),opp(R,41,-64)])
clip('BK22',DRIVE,'peel to a second-level fit',81,[0,21,42,62,81,99],
     [at(fit,0,38,-24),at(guard,16,76,29),at(run,79,123,18),at(L,161,140),at(punch,222,135),at(drive,249,135)],
     [at(drive,0,-36,21),at(R,20,-20,11),at(fit,39),at(drive,60),at(R,77),at(fit,95)],
     [opp(brace,84),opp(give,108),opp(fit,128),opp(give,150),opp(brace,168),opp(fit,184)],
     [opp(guard,365,132),opp(kick,360,153),opp(guard,347,163),opp(wide,331,139),opp(guard,324,135),opp(give,339,135)])
clip('BK23',DRIVE,'base lost and blocker steps past',48,[0,18,33,48,69,91],
     [drive,at(R,41),at(punch,74),at(launch,115,19,24),at(run,171,66,27,lt=77,lk=94),at(L,240,86)],
     [opp(fit,93),opp(give,131),opp(tip,166,fall=-19,z=.71),opp(tip,198),opp(back,229),opp(back,236,rt=19,rk=32)])
clip('BK24',POCKET,'miss and pivot to chase',33,[0,17,33,51,71,92],
     [guard,at(punch,15,11,9),at(openhip,27,29,44),at(cut,31,49,103),at(launch,-1,79,157),at(L,-77,96,177)],
     [opp(launch,154,5),opp(run,101,42,144),opp(L,41,92,155),opp(run,-46,113),opp(L,-144,100,191),opp(run,-243,79,191)])
clip('BK25',POCKET,'backward fall and rusher veering clear',49,[0,19,34,49,68,87],
     [fit,at(give,-41),at(tip,-79,fall=-17,z=.72),at(tip,-114),at(back,-139),at(back,-147,lt=21)],
     [opp(drive,92),opp(R,49),opp(punch,12,9),opp(cut,-21,44,146),opp(run,-84,86,156),opp(L,-179,103)])
clip('BK26',POCKET,'whistle separation and reset',31,[0,14,31,54,78],
     [fit,at(punch,-7),at(guard,-24,lw=47,rw=50),at(kick,-54),at(idle,-65)],
     [opp(drive,93),opp(fit,97),opp(guard,110),opp(flip(kick),136),opp(idle,158)])

# Rusher leads the actor list, positive x into the pocket.
clip('RS01',DRIVE,'three-point start into first stride',23,[0,10,23,37,53],
     [down,at(down,9,lean=90,rf=-38),at(launch,38),at(L,88,lean=34),at(run,154)])
clip('RS02',CUT,'inward bend around edge',35,[0,17,35,52,70],
     [dict(run,side=21),at(step,65,12,19,side=28),at(L,122,42,37,side=29,rt=39),at(flip(step),165,87,58,side=26),at(run,188,148,77,side=21)])
clip('RS03',DRIVE,'bull rush collapsing the pocket',31,[0,16,31,49,67,86],
     [down,at(launch,38),at(punch,91),at(drive,130),at(R,178),at(drive,225)],
     [opp(guard,195),opp(kick,189),opp(fit,193),opp(give,221),opp(flip(give),269),opp(tip,315,fall=-13,z=.76)])
# Match the blocker's counter on the escape side.
def clear(name,desc,beats,rush,block):
    clip(name,POCKET,desc,beats[2],beats,rush,block)

clear('RS04','inside rip rising past elbow',[0,16,33,50,69],
      [fit,at(launch,23,29,23,ra=-23,side=-23),at(drive,52,59,11,ra=112,re=31,twist=35,side=-19),at(L,109,74,ra=130,re=21),at(run,185,72)],
      [opp(fit,89),opp(punch,109,9,161),opp(flip(openhip),116,19,150,ra=104),opp(swat,122,25,112),opp(guard,133,29,54)])
clear('RS05','overhand swim with right arm',[0,19,39,56,74],
      [punch,at(fit,12,23,ra=115,re=48),at(launch,49,63,ra=170,re=12,rw=22,twist=-31),at(L,111,79,ra=-18,rw=72),at(run,182,71)],
      [opp(guard,100),opp(give,107,4),opp(swat,116,16,151),opp(flip(kick),124,21,119),opp(guard,139,32,65)])
clear('RS06','left forearm club across wrist',[0,15,30,49,68],
      [guard,at(fit,27,-7,la=64,lw=43),at(punch,49,-33,la=57,lh=-48,twist=-24),at(L,108,-71,-13),at(run,193,-83)],
      [opp(guard,121),opp(punch,125),opp(swat,133,-8,199),opp(openhip,144,-20,225),opp(kick,158,-22,272)])
clear('RS07','spin back inside off planted foot',[0,18,36,54,71,91],
      [fit,at(cut,9,18,66),at(guard,21,-1,163,twist=39),at(kick,48,-51,262,twist=35),at(launch,104,-82,337),at(L,191,-84,363)],
      [opp(fit,90),opp(punch,103,13),opp(guard,110,24),opp(openhip,119,7,205),opp(kick,127,-12,259),opp(guard,140,-21,307)])
clear('RS08','left long arm then withdrawal',[0,18,38,59,79],
      [launch,at(punch,43,-9,ra=-16,re=78),at(drive,76,-24,la=83,le=8,ra=7,re=90,twist=-15),at(R,117,-37,la=75,le=19,ra=-13),at(guard,123,-64,-32)],
      [opp(guard,144),opp(fit,145),opp(give,181,-4),opp(flip(give),218,-12),opp(guard,233,-15)])
clear('RS09','push then pull past hip',[0,19,41,60,81],
      [fit,at(punch,29),at(kick,10,24,la=21,le=111,ra=15,re=89,twist=-39),at(cut,39,65,15),at(run,116,83)],
      [opp(fit,89),opp(give,128),opp(reach,99,-11),opp(launch,44,-42,202,lean=58),opp(stop,5,-62,231)])
clear('RS10','stack, locate and shed',[0,19,40,55,76],
      [drive,at(punch,22,look=-35),at(fit,35,-29,twist=31,la=76,le=22),at(launch,72,-76,-31),at(L,153,-112,-10)],
      [opp(fit,94),opp(give,122),opp(swat,124,6),opp(stop,136,30,208),opp(guard,141,37,247)])
clip('RS11',POCKET,'blade shoulders between two blocks',39,[0,18,39,57,78],
     [launch,at(fit,42),at(drive,75,4,22,twist=51,lw=0,rw=0),at(step,132,3,16,twist=44),at(run,223)],
     [opp(guard,144,43,207),opp(fit,128,38,205),opp(give,137,49,219),opp(openhip,151,66,253),opp(kick,156,73,299)],
     [opp(kick,146,-48,157),opp(fit,130,-39,155),opp(swat,138,-52,142),opp(flip(openhip),154,-68,108),opp(guard,161,-72,61)])
clip('RS12',POCKET,'hesitation and delayed blitz',59,[0,27,48,59,77,95],
     [guard,at(guard,3,look=29),at(wide,6,8),at(launch,33,28,30),at(L,104,55,13),at(run,196,60)])
clip('RS13',CUT,'loop around the rush',53,[0,18,36,53,71,90],
     [guard,at(cut,-17,-31,-89),at(run,-18,-106,-81),at(L,14,-179,-46,side=23),at(run,89,-217,-9),at(L,183,-209,15)])
clip('RS14',CUT,'outside contain shuffle',32,[0,16,32,48,64],
     [guard,at(kick,8,-25,look=28),at(wide,13,-55,look=32),at(flip(kick),7,-27,look=18),guard])
clip('RS15',POCKET,'right-hand passing lane bat',41,[0,15,29,41,55,73],
     [fit,at(brace,4),at(punch,12,ra=119,re=36),at(idle,18,z=1.04,ra=174,re=4,la=62,le=53,nod=-24),at(fit,22,ra=115,re=12),at(brace,24)],
     [opp(fit,90),opp(fit,94),opp(give,108),opp(punch,112),opp(fit,114),opp(guard,119)])
clip('RS16',DIVE,'missed sack and recovery',54,[0,19,36,54,77,109,143],
     [run,at(reach,88),at(fly,172),at(land,248),at(flat,307),at(rise,333),at(guard,367)])
clip('RS17',POCKET,'turn out of a lost block',34,[0,17,34,52,71],
     [swat,at(kick,-16,5,37,look=51),at(cut,-9,31,93,look=31),at(launch,-32,89,118),at(L,-81,158,131)])

# Solo pursuit paths share open-field load and recovery shapes.
def pursuit(number, ref, desc, event, *beats):
    times, track = zip(*beats)
    clip('PU%02d'%number,ref,desc,event,times,track)

pursuit(1,POCKET,'near-hip intercept',34,
        (0,at(run,0,0,32,look=-17)),(17,at(step,71,43,30)),(34,at(L,151,82,23,look=-14)),
        (51,at(flip(step),234,114,17)),(68,at(run,323,136,11,look=-9)))
pursuit(2,CUT,'square tackle set',48,
        (0,run),(17,at(L,75)),(34,at(stop,126)),(48,at(wide,146,lw=38,rw=38)),(67,at(launch,169)))
pursuit(3,POCKET,'long chase and trailing reach',63,
        (0,step),(16,at(run,72)),(32,at(L,165)),(48,at(run,273,lt=61)),(63,at(flip(reach),378)),(80,at(reach,478)))
pursuit(4,LOW,'loaded lunge with both hands',43,
        (0,run),(16,at(cut,61)),(28,at(launch,106)),(43,at(reach,176,z=.66,lean=54)),(61,at(flip(step),245,lean=47,lw=42,rw=42)))
pursuit(5,LOW,'low dive and skid',43,
        (0,step),(14,at(launch,46)),(28,at(reach,103,lean=57)),(43,at(fly,168,z=.52,fall=73)),(56,at(land,216)),(78,at(flat,259)))
pursuit(6,LOW,'missed grab and upright stumble',34,
        (0,L),(18,at(reach,86,lw=45,rw=42)),(34,at(fit,151,lean=58,lh=-45,rh=-46)),(52,at(stop,192,31,39,lean=43,lw=69)),(75,at(guard,193,68,127)))
pursuit(7,CUT,'overrun and reverse',35,
        (0,run),(19,at(L,92)),(35,at(stop,154,7,22)),(51,at(cut,169,34,86)),(70,at(launch,139,72,151)),(88,at(L,66,84,179)))
pursuit(8,DIVE,'miss, slide then push-up',49,
        (0,launch),(18,at(reach,78)),(34,at(fly,146)),(49,at(land,209)),(67,at(flat,267)),(96,at(rise,291)))
pursuit(9,CUT,'wrong-footed recoil',37,
        (0,guard),(19,at(kick,18,-37)),(37,at(cut,26,-83,side=32,look=42,rs=41)),
        (56,at(wide,18,-94,side=26,lw=49,rw=59)),(77,at(launch,33,-57,63)))
pursuit(10,CUT,'short steps and detour',44,
        (0,run),(19,at(L,85)),(33,at(step,125)),(44,at(stop,145)),(60,at(cut,152,-29,-54)),(79,at(run,194,-87,-42)),(99,at(L,269,-125,-12)))
clip('PU11',DRIVE,'carrier stiff-arm deflecting pursuer',36,[0,18,36,52,71,89],
     [run,at(launch,68,4),at(give,116,20,twist=27,side=18),at(stop,147,51,12,twist=-47,side=30),at(cut,166,93,-57),at(guard,149,101,-139)],
     [opp(run,355,-21,la=16,le=127,lh=-19),opp(L,266,-17,la=16,le=127,lh=-19),opp(run,210,-16,ra=83,re=16,rw=12,la=16,le=127,lh=-19),
      opp(L,126,-33,ra=68,re=19,rw=69,la=16,le=127,lh=-19),opp(run,44,-41,la=16,le=127,lh=-19),opp(L,-51,-48,la=16,le=127,lh=-19)],ball=lambda time,actors: actors[1][:,20].copy())
pursuit(12,LOW,'duck and trailing arm sweep',35,
        (0,guard),(19,at(wide,26,lean=49)),(35,at(down,55,lean=77,la=64,ra=68,le=19,re=18)),
        (52,at(launch,93,lean=66,la=-27,ra=-31,lw=46,rw=47)),(73,at(step,126,look=47)))
pursuit(13,CUT,'sideline chop with hands up',52,
        (0,run),(17,at(L,79)),(31,at(step,122)),(42,at(stop,144)),(52,at(guard,153,la=86,ra=88,lw=37,rw=33)),(76,at(idle,161,la=49,ra=46,le=101,re=98)))
pursuit(14,DIVE,'avoidance step past downed opponent',36,
        (0,L),(18,at(stop,69)),(36,at(cut,106,-34,-41,twist=53,nod=16)),(54,at(step,142,-82,-35,twist=38)),(74,at(guard,181,-104,-6,look=56)))
pursuit(15,LOW,'rise and resume pursuit',56,
        (0,flat),(27,at(land,9)),(56,at(rise,32)),(81,at(launch,69)),(102,at(L,137)),(121,at(run,219)))
