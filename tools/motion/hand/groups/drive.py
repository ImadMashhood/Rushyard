"""Finishes, second contact and recovery, hand keyed in local field coordinates."""

CLIPS = {}
# Frames from the 29.97 fps game tape. Labels describe the reference, not the clip.
LOW = ("2119-2159", "Low reach, runner escapes. ")
REAR = ("2384-2434", "Rear pressure on passer. ")
PAIR = ("3018-3069", "Two defenders converge and fall, grips obscured. ")
DIVE = ("4788-4813", "Incomplete pass, diving defender braces and rolls. ")
DRIVE = ("4984-5023", "Off-ball shoulder drive. ")

# Left and right thighs/knees, then upper arms/elbows. Feet and hands
# open independently so the load can shift before a trunk rotation.
def pose(height, lean, legs, arms, **angles):
    lt, lk, rt, rk = legs
    la, le, ra, re = arms
    return dict(z=height/100, lean=lean, lt=lt, lk=lk, rt=rt, rk=rk,
                la=la, le=le, ra=ra, re=re, **angles)


def mirror(p):
    flip = {'l'+s: 'r'+s for s in 'tksfaewh'}
    flip.update({v:k for k,v in flip.items()})
    return {flip.get(k,k): -v if k in ('roll','twist','side','look') else v
            for k,v in p.items()}


carry = (14,82,5,124)
lock = (9,115,0,130)
wrap = (54,36,56,42)
open_arms = (46,52,42,61)
P = {
    'run': pose(90,18,(55,71,-9,29),(-33,88,2,126),rf=-22,twist=-12,rh=-34),
    'go': pose(91,21,(-8,31,65,89),(42,91,0,125),lf=-29,twist=8,rh=-34),
    'skip': pose(101,14,(82,95,1,75),(-18,85,3,127),rf=-45,side=9,rh=-33),
    'plant': pose(81,27,(48,60,12,54),carry,ls=6,rs=20,lf=6,side=10,rh=-31),
    'pad': pose(76,33,(55,79,15,61),(-5,123,-13,132),ls=12,rs=14,nod=-13,rh=-35,lh=-48),
    'clamp': pose(72,38,(25,74,60,76),(-9,130,-16,134),twist=14,rs=15,rh=-37,lh=-57),
    'turn': pose(81,24,(17,58,43,57),(26,84,-5,125),twist=36,look=-22,side=17,lw=24,rh=-35),
    'stall': pose(84,13,(31,54,29,52),lock,ls=15,rs=17,lh=-60,rh=-31,nod=14),
    'backstep': pose(87,0,(41,44,4,40),lock,lf=13,lh=-53,rh=-35,look=18),
    'heel': pose(74,-7,(48,47,40,27),(64,54,18,124),lf=18,rf=19,lw=37,rh=-40,nod=16),
    'sit': pose(42,-15,(99,51,86,29),(48,40,19,121),lf=27,rf=36,lw=45,rh=-45,nod=20),
    'seat': pose(16,0,(99,69,85,42),(40,74,23,118),fall=-24,lf=60,rf=57,nod=21,rh=-40),
    'rock': pose(16,4,(79,78,63,52),lock,fall=-65,nod=27,rh=-30,lh=-54),
    'kick': pose(19,3,(49,58,31,34),lock,fall=-94,nod=16,lf=-17,rh=-40,lh=-46),
    'back': pose(16,1,(31,56,8,13),lock,fall=-89,nod=6,look=12,rh=-35,lh=-45),
    'flat': pose(16,1,(17,28,5,8),(18,36,23,42),fall=-90,lw=47,rw=32,look=-16),
    'lift': pose(107,24,(53,102,11,78),(36,76,6,124),rf=-49,lf=-26,lw=36,rh=-35),
    'lean': pose(65,16,(61,92,29,72),(51,65,5,121),roll=31,rs=18,lw=15,rh=-40),
    'hip': pose(26,9,(75,102,55,77),(36,68,9,124),roll=66,rh=-32,nod=19,side=-12),
    'side': pose(25,6,(30,52,64,85),(49,78,12,119),roll=88,rh=-39,nod=13,lw=-10,lh=-25),
    'curl': pose(24,12,(69,92,79,105),(29,102,8,127),roll=90,nod=22,lw=-14,lh=-43,rh=-40),
    'tip': pose(71,47,(55,77,-5,60),(28,42,-18,130),rf=-41,lw=20,nod=-9,rh=-38),
    'fold': pose(49,62,(6,95,43,121),(13,50,-30,136),lf=-77,rf=-55,rh=-34,nod=-10),
    'fly': pose(85,19,(7,37,-10,23),(80,35,9,120),fall=49,nod=-20,rh=-39),
    'stretch': pose(64,11,(0,32,3,51),(101,47,155,18),fall=68,nod=-23,lh=18),
    'reach': pose(32,7,(2,46,4,20),(66,86,161,10),fall=81,nod=-27),
    'palm': pose(49,13,(11,30,2,48),(81,34,13,126),fall=68,nod=-21,lw=12,rh=-30),
    'hands': pose(48,14,(5,31,12,64),(81,29,73,34),fall=67,nod=-20,lw=8,rw=6),
    'elbows': pose(24,4,(3,28,2,54),(48,103,44,108),fall=80,nod=-18),
    'slide': pose(16,-5,(2,13,1,42),(27,135,1,147),fall=88,nod=-15,look=26,rh=-27),
    'down': pose(16,-4,(1,6,3,11),(19,142,1,148),fall=89,nod=-10,look=43,rh=-24),
    'prone': pose(15,-3,(2,8,3,12),(17,144,19,141),fall=90,look=48,nod=-6),
    'score': pose(92,2,(19,38,14,27),(140,22,18,122),look=-21,rh=-33),
    # Defensive levels, including the trailing shin and the free hand after release.
    'chase': pose(89,24,(56,77,-8,32),(-21,90,41,73),rf=-26,twist=-11,nod=-9),
    'close': pose(81,32,(9,54,52,68),open_arms,lw=21,rw=19,nod=-13,lf=-21),
    'high': pose(83,20,(44,59,12,51),(74,31,66,44),lw=11,rw=17,lh=-33,rh=-32,nod=-9),
    'grip': pose(73,38,(26,72,54,74),wrap,lw=15,rw=13,lh=-44,rh=-40,nod=-18),
    'push': pose(72,43,(58,77,2,54),(61,25,59,27),rf=-36,lh=-12,rh=-10,nod=-19),
    'waist': pose(60,50,(4,73,68,96),(39,41,45,30),lf=-47,lw=15,rw=16,lh=-44,rh=-40,nod=-20),
    'low': pose(46,67,(12,109,69,123),(24,32,20,34),lf=-74,rw=16,lw=15,lh=-35,rh=-31,nod=-18),
    'knees': pose(44,41,(9,112,21,118),(14,53,22,57),lf=-77,rf=-71,ls=16,rs=14,nod=-9),
    'post': pose(49,97,(5,112,38,131),(8,12,23,30),lf=-75,rf=-65,ls=13,rw=26,nod=-16),
    'lunge': pose(40,8,(1,56,0,21),(123,28,132,24),fall=68,nod=-17,lh=-31,rh=-22),
    'miss': pose(20,-3,(3,34,2,12),(138,28,149,18),fall=88,nod=-18,lw=14,rw=10),
    'brake': pose(71,17,(67,72,27,60),(64,45,57,43),lf=15,rs=21,lw=31,rw=24),
    'recoil': pose(82,-9,(47,50,16,44),(15,68,39,70),twist=20,lw=32,rw=35,nod=17),
    'set': pose(87,13,(22,39,31,51),(18,59,12,63),ls=10,rs=14,look=16),
    'up': pose(94,5,(8,20,15,20),(3,23,-3,26),look=-15),
}


# Each blocking mark is pose/x/y/yaw/height. Distances in cm, times in
# hundredths of a second. A leading minus mirrors only the local skeleton.
def track(marks, times):
    result = []
    for token, t in zip(marks.split(), times, strict=True):
        name, *values = token.split('/')
        p = P[name.lstrip('-')]
        key = mirror(p) if name.startswith('-') else p.copy()
        for k, v in zip(('x','y','yaw','z'),values):
            key[k] = int(v) / (1 if k == 'yaw' else 100)
        result.append((t/100, key))
    return result


def take(code, film, action, times, event, *marks, ball=True):
    frames, seen = film
    clip = dict(actors=[track(m,times) for m in marks], event=event/100,
                ref='629070:'+frames, note=seen+'Staged '+action+'.')
    if ball:
        clip['ball'] = 'right'
    CLIPS[code] = clip


take('DN01', PAIR, 'front wrap, seat then back',
     [0,17,31,48,61,75,101],61,
     'run/-65 plant stall/-6 heel/-35 seat/-63 rock/-72 back/-75',
     'close/131/32/180 grip/84/28/180 push/71/28/179 grip/35/32/186 waist/5/37/192 post/-11/48/199 knees/-9/56/209')
take('DN02', REAR, 'drag into forearm slide',
     [0,16,34,52,66,83,108],66,
     'run/-62 go tip/43 fold/75 elbows/101 slide/120 down/126',
     'chase/-164/29/-10 grip/-68/21/-7 waist/-21/21/-4 low/3/22/-5 lunge/14/18/-6 miss/26/19/-4 prone/32/26')
take('DN03', PAIR, 'hip first, shoulders late and release',
     [0,16,32,49,64,88],49,
     'go/-55 turn lean/28/16 hip/43/42/12 side/48/61/20 curl/50/74/26',
     'close/44/-127/111 grip/32/-72/110 waist/26/-39/92 low/21/-18/78 post/23/-14/66 knees/19/-26/55')
take('DN04', REAR, 'rear pull and escape to outside',
     [0,15,32,49,64,85,110],49,
     'run/-45 plant heel/14 sit/17 seat/17 rock/18 back/22',
     'close/-127/30 grip/-60/28 high/-34/34/-12 waist/-29/52/-30 low/-30/66/-51 knees/-34/84/-61 set/-32/97/-63')
take('DN05', LOW, 'successful low stop, knees fold under tuck',
     [0,18,32,44,61,79,97],44,
     'go/-83 run pad/29 tip/42 fold/48/4/8 slide/68/13/14 down/75/17/16',
     'close/80/-136/121 waist/56/-87/122 low/45/-69/119 lunge/43/-66/110 elbows/37/-64/111 prone/33/-62/113 prone/32/-65/116')
take('DN06', LOW, 'ankle catch and single palm skid',
     [0,16,29,43,56,70,91],56,
     'run/-71 go run/54 tip/104 palm/143 slide/173 down/184',
     'waist/20/124/-104 low/14/91/-91 lunge/13/84/-78 miss/27/73/-53 prone/36/68/-34 prone/37/63/-29 prone/37/62/-26')
take('DN07', PAIR, 'pivot across hips and unwind',
     [0,16,34,52,71,89,114],71,
     'go/-58 pad turn/24/7/32 lean/33/22/74 hip/19/34/109 side/7/37/117 curl/3/40/98',
     'close/94/53/201 grip/54/30/197 waist/62/-3/166 grip/72/-1/157 low/62/-3/149 post/48/-6/141 knees/43/-15/134')
take('DN08', PAIR, 'runner rides defender then rolls clear',
     [0,18,33,48,64,80,106],64,
     'run/-71 pad clamp/34 tip/69 palm/95/10/4/66 slide/125/38/13/36 down/134/62/21',
     'close/141/18/180 grip/87/23/180 heel/103/20/180 seat/124/15/180 rock/133/15/180 back/139/15/180 back/142/8/182')
take('DN09', PAIR, 'legs suspended over two players before knee drops',
     [0,16,33,47,64,87,112],64,
     'go/-84 plant lift/38 fly/68/0/0/91 palm/90/0/0/72 elbows/116/15/8/55 slide/153/28/16',
     'grip/138/-46/139 waist/103/-33/139 low/94/-22/129 hip/91/-4/98 side/92/1/89 curl/91/-2/83 side/85/-12/84',
     'lean/139/27/-90 hip/140/22/-90 side/140/10/-90 curl/143/4/-90 side/149/-3/-90 side/152/-15/-90 curl/153/-29/-89')
take('DN10', DIVE, 'airborne hip contact, ball retained',
     [0,14,28,39,52,68,95],39,
     'plant/-72 skip fly/67 stretch/111 palm/155 slide/198 down/221',
     'chase/83/221/-85 close/89/158/-85 waist/98/112/-87 lunge/101/95/-84 miss/114/82/-71 prone/129/65/-59 prone/135/58/-56')
take('DN11', DRIVE, 'backpedal over heels, feet kick up',
     [0,19,37,54,71,84,110],71,
     'backstep/47 stall backstep/-42 heel/-85 rock/-121 kick/-141 back/-153',
     'chase/185/17/180 close/97/20/180 high/17/19/178 push/-23/24/188 waist/-56/41/198 post/-81/54/207 knees/-92/60/212')
take('DN12', DRIVE, 'spinning collision, opposite exits',
     [0,15,29,43,59,78,105],59,
     'run/-96 plant turn/57/-13/56 lean/97/-36/117 hip/122/-61/166 side/149/-86/200 curl/166/-104/217',
     'chase/39/174/-102 grip/37/73/-111 brake/40/13/-134 lean/34/-41/-164 hip/21/-84/-177 side/8/-135/-198 curl/-2/-162/-214')
take('DN13', DIVE, 'paired sideline tumble',
     [0,15,32,48,64,86,118],64,
     'run/-58/-101/43 turn/0/-48/44 lean/32/4/38 hip/58/52/33 side/79/96/30 curl/103/147/29 side/112/164/28',
     'close/-119/-206/62 grip/-45/-101/56 waist/-18/-49/64 low/5/-7/59 lunge/23/30/63 miss/40/78/69 prone/48/103/73')
P['wall'] = dict(P['heel'],lean=1,lt=56,rt=53,lk=63,rk=58,z=.74)
P['situp'] = dict(P['seat'],fall=0,lt=121,rt=108,lk=75,rk=53)
take('DN14', DRIVE, 'abrupt stop against implied wall and vertical slide',
     [0,17,36,49,67,93],49,
     'plant/79 stall/39 backstep/3 wall sit/0/0/0/41 situp',
     'close/209/19/180 grip/115/20/180 push/76/22/180 grip/67/26/185 waist/68/42/202 knees/74/55/219')
take('DN15', DIVE, 'right arm at full extension then recoil to ribs',
     [0,17,33,46,58,72,95],58,
     'go/-74 plant fly/51 stretch/84 reach/105 slide/121 down/124',
     'chase/-174/23 grip/-64/25 waist/-14/23 low/4/21 lunge/15/19 miss/22/20 prone/25/21')
take('DN16', REAR, 'crossing then turn out of grasp and signal',
     [0,14,30,47,65,88,116],47,
     'go/-126 run/-64 clamp/-14 turn/26/8/32 skip/60/39/66 plant/74/71/90 score/74/80/120',
     'chase/-239/-20 close/-142/-30 grip/-76/-37/14 waist/-22/-37/38 low/19/-40/64 knees/39/-36/74 set/44/-33/80')
take('DN17', PAIR, 'lift from bent knees and dump over hip',
     [0,17,35,51,68,84,112],84,
     'go/-45 pad stall/7 lift/0/9 lean/-13/32/21/91 hip/-29/61/37 curl/-41/78/49',
     'close/121/-76/143 waist/82/-52/146 low/76/-46/143 grip/70/-41/144 waist/57/-28/136 low/40/-2/137 post/27/12/141')
take('DN18', DRIVE, 'powered slide with seated recovery',
     [0,14,28,44,60,78,105,142],60,
     'run/-59 pad heel/-36 sit/-89 kick/-152 back/-218 rock/-259 seat/-271',
     'chase/152/26/180 grip/79/24/182 push/24/26/182 grip/-33/31/185 push/-81/43/192 brake/-113/50/197 set/-135/63/202 up/-146/68/205')

# Second contact. The third track is always the arriving or helping player.
P['rake'] = pose(76,29,(16,62,56,68),(85,29,62,54),twist=18,lh=-35,rh=-48)
take('MT01', PAIR, 'high assist over belt hold',
     [0,17,34,48,65,91],48,
     'run/-65 plant pad/32 turn/49 stall/53 clamp/47',
     'close/53/129/-117 waist/26/80/-118 low/44/77/-110 waist/55/73/-103 waist/54/77/-97 grip/45/80/-92',
     'chase/176/-176/136 close/134/-124/134 close/113/-83/130 high/96/-49/133 grip/94/-54/132 high/88/-50/139')
take('MT02', PAIR, 'high wrap held while knees buckle',
     [0,18,32,48,62,85],48,
     'go/-51 plant stall/21 tip/27 fold/34 slide/49',
     'close/91/84/-143 high/56/44/-148 high/71/44/-148 grip/86/51/-150 waist/99/56/-140 post/107/69/-127',
     'chase/37/-216/93 close/30/-154/100 waist/17/-101/98 low/11/-64/95 lunge/8/-69/90 elbows/7/-62/87')
take('MT03', PAIR, 'simultaneous opposing shoulders',
     [0,17,32,45,58,82],32,
     'run/-98 go/-38 pad clamp/14 stall/16 pad/13',
     'chase/44/170/-103 close/33/110/-104 grip/19/65/-97 grip/33/59/-101 push/38/63/-103 waist/30/64/-99',
     'chase/52/-169/108 -close/44/-105/111 -grip/21/-67/102 high/35/-56/101 -grip/32/-61/96 -grip/25/-62/95')
take('MT04', REAR, 'pursuit turns a moving wrap',
     [0,16,34,50,71,92],34,
     'plant/-74 pad/-30 turn/6/0/16 lean/51/24/27 hip/88/66/42 side/100/89/58',
     'grip/-41/42/-125 waist/-5/38/-118 grip/16/43/-105 waist/49/74/-97 low/89/114/-91 post/98/133/-84',
     'chase/-247/-65/14 close/-149/-45/18 push/-59/-19/20 grip/-9/4/27 waist/44/19/40 post/65/38/51')
take('MT05', PAIR, 'second player rakes at protected ball',
     [0,16,34,45,59,86],45,
     'go/-42 turn stall/23 clamp/31/6/11 pad/28/9/21 stall/24/11/27',
     'close/-87/69/-28 grip/-47/42/-35 grip/-28/38/-30 waist/-20/48/-25 grip/-23/51/-22 high/-23/48/-19',
     'chase/140/-143/124 close/103/-89/129 high/78/-57/133 rake/75/-48/130 high/79/-49/127 set/93/-71/136')
take('MT06', DRIVE, 'blocker drives runner into extra steps',
     [0,18,35,54,74,96],35,
     'plant/-52 pad clamp/19 pad/51 clamp/85 stall/126',
     'close/59/23/180 grip/73/27/185 waist/88/27/180 grip/119/29/182 high/148/32/191 recoil/192/44/195',
     'chase/-199/-49/15 close/-109/-36/16 push/-55/-24/15 grip/-14/-23/12 push/14/-18/9 grip/60/-16/11')
take('MT07', DRIVE, 'shoulder peeled clear to open exit',
     [0,17,33,48,65,87],33,
     'go/-64 plant turn/24/-7/-17 go/67/-33/-26 run/148/-69/-23 go/259/-107/-15',
     'close/64/112/-129 grip/48/73/-135 high/70/63/-125 recoil/94/91/-151 brake/110/119/-173 set/123/136/-184',
     'chase/-160/71/-9 close/-76/57/-7 push/-7/45/-8 grip/29/55/14 push/48/75/23 set/55/83/18')
take('MT08', PAIR, 'grip handover without grounding',
     [0,15,31,49,69,94],49,
     'plant/-61 turn/-16 pad/15 clamp/46 turn/69 stall/77',
     'grip/-46/67/-104 waist/-25/66/-76 high/-11/69/-56 brake/2/86/-41 recoil/-2/108/-29 set/4/118/-35',
     'chase/196/-116/147 close/150/-82/146 close/110/-60/146 grip/99/-38/144 waist/124/-42/138 grip/131/-35/151')
take('MT09', LOW, 'narrow shoulder turn and two missed reaches',
     [0,16,30,43,60,84],30,
     'run/-123 go/-51 turn/9/0/12 skip/73/5/6 run/150 go/269',
     'chase/48/182/-101 close/29/117/-102 high/15/76/-97 lunge/3/66/-92 miss/-8/21/-90 prone/-12/-10/-89',
     'chase/117/-192/105 close/95/-128/108 waist/90/-88/108 high/81/-54/98 brake/76/-16/87 set/75/8/72')
take('MT10', PAIR, 'late arrival chops steps and arcs clear',
     [0,19,36,52,71,98],52,
     'lean hip/21/26 side/32/43 curl/39/48 side/41/50 side/41/51/2',
     'waist/-15/-72/65 low/5/-44/71 post/17/-24/76 knees/15/-27/74 post/12/-29/76 knees/11/-36/79',
     'chase/-247/23 close/-150/30/12 brake/-96/49/38 -brake/-75/77/64 set/-63/114/51 up/-24/141/26')
take('MT11', PAIR, 'staggered knees then shoulder settlement',
     [0,14,31,47,62,82,113],47,
     'pad lean/13/13 hip/24/27 side/28/43 curl/29/49 side/31/52 side/32/52',
     'grip/62/-52/134 waist/58/-43/122 low/54/-34/109 post/51/-25/97 elbows/49/-24/90/39 slide/47/-21/81/32 down/47/-20/81/31',
     'high/-44/44/-34 grip/-38/56/-28 waist/-31/64/-25 low/-27/79/-20 post/-26/87/-21 knees/-26/96/-24 knees/-28/99/-26')
take('MT12', PAIR, 'top player posts as lower players roll clear',
     [0,18,36,54,74,102],36,
     'curl/0/33 side/0/43 hip/5/59 side/8/82 curl/10/95 side/12/111',
     'slide/17/-25/88/42 elbows/17/-30/89/44 post/18/-45/88 knees/15/-63/83 set/11/-89/75 up/3/-110/64',
     'post/-62/40/-12 knees/-69/42/-17 low/-81/43/-19 waist/-97/47/-20 set/-116/49/-20 up/-124/55/-16')
take('MT13', DRIVE, 'pursuit collision after miss',
     [0,15,30,44,61,85],44,
     'go/-53 run/16 turn/94/3/7 go/165/20/11 run/266/42/13 go/401/66/10',
     'chase/22/209/-91 close/16/141/-95 high/13/83/-94 grip/12/37/-96 recoil/3/69/-126 set/-21/86/-143',
     'chase/41/-203/94 -close/35/-136/92 high/33/-80/92 -grip/34/-36/95 -recoil/46/-72/60 -set/67/-89/44',ball=False)
take('MT14', PAIR, 'split two grips with a second leg drive',
     [0,15,33,49,66,87,109],49,
     'plant/-42 pad clamp/17 pad/46 skip/104 run/205 go/323',
     'close/53/120/-123 grip/38/77/-117 waist/46/74/-109 high/52/72/-91 low/74/77/-63 lunge/105/79/-39 miss/138/61/-22',
     'close/74/-91/137 high/42/-55/128 -grip/55/-57/120 -waist/71/-61/108 brake/89/-71/80 recoil/103/-86/44 set/121/-92/29')

# Recovery. Move the head first, shift over the posted hand, plant a
# cleat forward of the hips, then drive through the loaded knee.
P.update({
    'wind': pose(16,-9,(3,9,1,16),(19,136,22,142),fall=89,nod=-20,look=24),
    'see': pose(20,-15,(3,14,2,12),(33,114,38,108),fall=82,nod=-27,look=-14),
    'press': pose(34,-9,(0,30,3,45),(51,50,49,52),fall=65,nod=-22),
    'crawl': pose(46,98,(13,120,21,128),(4,19,10,16),lf=-75,rf=-72,nod=-24),
    'plantarm': pose(45,81,(19,123,88,109),(-9,15,-17,128),side=23,lf=-71,nod=-19,rh=-34),
    'knee': pose(49,23,(13,109,86,97),(15,64,-4,119),lf=-76,rh=-37),
    'load': pose(63,37,(20,87,67,83),(-17,44,-12,129),lf=-44,nod=-13,rh=-36),
    'rise': pose(79,24,(11,56,47,55),(-12,66,0,124),lf=-23,rh=-35),
    'hold': pose(94,6,(12,21,21,32),(11,45,9,123),look=-16,rh=-34),
    'rollup': pose(23,14,(79,106,85,109),(28,95,15,109),fall=-55,roll=48,nod=19),
    'prop': pose(25,7,(108,122,102,122),(-18,30,12,121),roll=48,lw=42,rh=-37,side=-7),
    'rest': pose(49,32,(13,109,84,92),(13,20,11,24),lf=-76,lh=-25,rh=-12,nod=25),
    'heave': pose(64,48,(26,93,72,88),(4,28,0,32),lf=-45,lh=-24,rh=-9,nod=16),
    'spent': pose(84,40,(35,63,42,58),(2,18,1,17),lh=-13,rh=-13,nod=20),
    'offer': pose(77,42,(22,65,57,74),(25,52,56,17),rh=-20,nod=26),
    'pull': pose(82,12,(14,55,46,58),(32,62,51,29),rh=-19,nod=21),
    'accept': pose(17,12,(118,76,108,48),(116,19,2,47),lh=-20,look=9,nod=-20),
    'haul': pose(43,30,(107,108,96,111),(102,16,21,47),lh=-17,nod=-21),
    'trip': pose(80,38,(-4,66,57,85),(88,24,62,39),lf=-45,lw=33,rw=28,nod=-13),
    'reachout': pose(74,52,(54,75,-16,29),(54,27,71,31),rf=-37,lw=20,rw=29,nod=-9),
    'across': pose(20,6,(65,90,72,96),(21,102,27,98),fall=-89,nod=21),
    'look': dict(P['side'],look=-20,nod=-8,rt=60,re=124),
    'draw': dict(P['curl'],look=-8,nod=14,rt=80,le=111),
    'assist': dict(P['plant'],la=41,le=57,lh=-17),
    'stand': dict(P['set'],la=54,le=51,lh=-15),
    'pivot': dict(P['grip'],twist=18,look=-18,ra=60,re=28,rh=-22),
})

def solo(code, film, action, times, event, marks, ball=False):
    take(code,film,action,times,event,marks,ball=ball)


solo('GR01', DIVE, 'two palms absorb the fall before elbows bend',
     [0,16,31,42,54,71,95],42,
     'chase/-117 trip/-51 reachout hands/41 elbows/66 miss/93 prone/109')
solo('GR02', DIVE, 'deceleration on forearms and thighs',
     [0,12,27,42,68,103],27,
     'hands/-90 elbows/-43 miss prone/33 wind/64 prone/74')
solo('GR03', PAIR, 'back impact with a heel rebound',
     [0,17,34,48,63,82,114],48,
     'heel/113 sit/70 seat/32 kick rock/-22 back/-39 flat/-45')
solo('GR04', PAIR, 'shoulder roll across back',
     [0,14,28,44,61,76,94,125],44,
     'lean/0/-86 hip/6/-48 side/8/-22 rollup/8/5 across/7/31 -rollup/4/57 -curl/2/81 -side/0/98')
take('GR05', PAIR, 'post beside opponent then clear to one knee',
     [0,15,33,52,74,98],52,
     'elbows/0/0/0/54 hands/2/12/0/60 crawl/3/35/8/57 plantarm/9/58/14 knee/14/71/20 load/29/80/25',
     'back/30/-4/90 rock/31/-9/90 back/31/-18/90 rollup/34/-27/90 side/22/-33/90 side/19/-36/87',ball=False)
solo('GR06', PAIR, 'guarded right-arm tuck and breathing loop',
     [0,32,69,111,148],69,'side draw curl draw side',True)
solo('GR07', DIVE, 'head lifts above forearms and settles',
     [0,29,55,91,132,162],55,'prone wind see wind wind prone')
solo('GR08', DIVE, 'palms push first then foot threads through',
     [0,18,36,55,74,96,119,145],74,
     'prone wind press crawl/4 plantarm/7 knee/14 rise/37 up/54')
solo('GR09', PAIR, 'rock onto elbow then sit up',
     [0,23,43,66,92,121,151],92,
     'flat back rollup/0/14 side/0/32 prop/3/43 plantarm/12/43 knee/22/44')
solo('GR10', DIVE, 'post and rise facing back toward play',
     [0,17,34,52,69,95,121],52,
     'side look prop/4/0/-8 plantarm/12/1/-18 load/27/-4/-28 set/45/-16/-49 up/50/-31/-66')
solo('GR11', PAIR, 'left palm frees right arm to carry',
     [0,22,45,64,85,106,131,158],64,
     'curl side prop/3 plantarm/10 knee/17 load/30 rise/45 hold/61',True)
solo('GR12', LOW, 'turn from prone to chase',
     [0,12,27,43,57,72,89,108],43,
     'prone press crawl/6 heave/21 chase/55 -chase/120 chase/201 -chase/307')
solo('GR13', PAIR, 'two-stage rise with hands on thigh and late head lift',
     [0,27,59,97,122,156,192,228,264],122,
     'crawl rest/4 knee/5 rest/6 heave/16 spent/30 spent/31 set/34 up/35')
take('GR14', PAIR, 'hand assist with release at standing',
     [0,23,46,65,84,103,126,151],46,
     'seat situp accept haul/18 assist/46 stand/70 up/82 up/87',
     'set/145/22/180 waist/129/26/180 offer/134/0/180 pull/153/1/180 pivot/190/8/180 high/193/-1/180 set/198/7/180 up/206/14/181',ball=False)
take('GR15', LOW, 'trailing foot catches on grounded player',
     [0,15,28,42,55,69,94],28,
     'chase/-90 -chase/-30 trip/19 reachout/65 hands/104 elbows/134 prone/167',
     'prone/0/1/90 prone/0/1/90 wind/0/1/90 see/0/2/90 wind/0/4/90 prone/0/4/90 prone/0/4/90',ball=False)
take('GR16', PAIR, 'tuck past falling body then stand outside',
     [0,17,33,48,67,86,108,134,163],48,
     '-side/0/-4 -rollup/0/19 across/0/43 rollup/0/65 curl/0/91 prop/3/105 plantarm/12/111 rise/40/112 up/56/113',
     'close/-99/-96/28 reachout/-63/-77/21 hands/-33/-58/19 elbows/-12/-42/16 miss/4/-31/12 prone/17/-20/10 wind/22/-19/8 see/22/-19/8 crawl/23/-19/8',ball=False)
