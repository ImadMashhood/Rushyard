"""Paired pose studies. Offsets at each beat are field-aligned metres from runner to defender."""

CLIPS = {}
front = ('3018-3043', 'Two defenders close on a passer. ')
rear = ('2384-2409', 'Rear pressure closes around the torso. The far arm is obscured. ')
ride = ('4984-5009', 'Running shoulder contact is off the ball in the film. ')
low = ('2119-2144', 'A low reach misses the escaping runner. No firm grip is visible. ')
cut = ('3942-3957', 'The runner cuts behind a block. ')
dive = ('4788-4798', 'A diving challenge breaks up a pass. ')


def clip(key, study, action, event, *beats, ball='right'):
    frames = [[], []]
    for time, x, y, carrier, dx, dy, opponent in beats:
        frames[0].append((time, dict(carrier, x=x, y=y)))
        frames[1].append((time, dict(opponent, x=round(x+dx, 4), y=round(y+dy, 4))))
    CLIPS[key] = dict(actors=frames, event=event, ball=ball,
                      ref='629070:'+study[0], note=study[1]+'Authored variation — '+action+'.')


def reverse(p):
    """Change lead foot without changing ball side."""
    return {('r' if k[0]=='l' else 'l')+k[1:]: v for k, v in p.items()}


# Loaded base, short steps, push and recovery. Feet stay wide when the pads meet.
base = dict(lt=37, lk=66, ls=16, rt=27, rk=63, rs=15, z=.78)
plant = dict(lt=52, lk=64, ls=15, rt=6, rk=45, rs=11, rf=-13)
step = dict(lt=19, lk=55, ls=10, rt=54, rk=96, rs=14, rf=-29)
stride = dict(lt=43, lk=43, ls=5, rt=-15, rk=48, rs=6, rf=-45)
knee = dict(lt=78, lk=103, lf=-17, rt=0, rk=34, rf=-11)
P, S, F, K = map(reverse, (plant, step, stride, knee))
tuck = dict(ra=9, re=126, rw=6, rh=-21)
run = stride | tuck | dict(lean=18, la=-33, le=83, twist=-10, nod=-9)
push = knee | tuck | dict(lean=24, la=-23, le=86, twist=-14, nod=-12)
fast = F | tuck | dict(lean=21, la=33, le=86, twist=12, nod=-9)
brace = plant | tuck | dict(z=.80, lean=22, la=23, le=81, lh=-27, nod=-8)
guard = brace | base | dict(la=27, le=104, lh=-57, twist=-12, lean=27)
load = guard | P | dict(lean=36, side=-12, nod=-19, z=.76)
turn = brace | P | dict(yaw=-31, twist=-29, side=-18, la=36, lw=36, nod=-13)
duck = load | dict(lean=57, side=-21, twist=-22, la=-7, le=85, lw=13)
flung = brace | step | dict(la=58, le=30, lw=69, side=-17, lean=13, twist=20)
reach = brace | dict(la=78, le=11, lw=18, lh=12, twist=12)
stop = base | dict(lean=8, z=.81, la=18, le=65, lw=28, ra=16, re=61, rw=24)

# Separate hands on approach, taper forearms in around the belt after contact.
hunt = F | dict(yaw=180, lean=28, nod=-16, la=23, le=61, ra=-20, re=81)
open_arms = plant | dict(yaw=180, lean=31, nod=-16, la=51, le=24, lw=34,
                         ra=58, re=22, rw=26)
wrap = base | dict(yaw=180, lean=30, nod=-18, side=-8, la=52, le=44,
                   lw=17, lh=-45, ra=49, re=44, rw=10, rh=-39)
pin = wrap | P | dict(lean=39, la=43, le=67, ra=46, re=63, lh=-60, rh=-56)
side = wrap | dict(yaw=-90, lean=45, side=6, la=36, le=42, ra=46, re=40)
hip = side | plant | dict(z=.66, lean=65, nod=-24, lt=68, lk=97, rt=25, rk=79,
                          la=40, le=50, ra=29, re=60)
snag = wrap | P | dict(yaw=-48, lean=31, la=-24, le=48, lw=32, ra=66, re=31, rh=-34)
belt = wrap | plant | dict(yaw=0, lean=37, side=-14, la=39, ra=47, lh=-34, rh=-33)
high = belt | dict(la=70, ra=73, le=40, re=40, lean=25)
thigh = hip | dict(lt=87, lk=118, rt=47, rk=108, z=.54, lean=74, la=19, ra=21)
launch = dict(yaw=-50, fall=47, lean=19, z=.59, lt=12, lk=23, rt=-9, rk=40,
              la=96, le=14, ra=90, re=22, nod=-25)
slide = launch | dict(fall=82, lean=3, z=.22, la=155, le=15, ra=153, re=22, lk=16, rk=32)
miss = open_arms | step | dict(yaw=-86, lean=50, la=65, ra=77, twist=-25, side=18)


# Tackle entries
clip('TK01', front, 'isolate a chest fit and lower both grips', .28,
     (0,-.92,0,run,2.42,.18,hunt),
     (.15,-.36,0,brace,1.39,.17,open_arms),
     (.28,0,0,guard,.82,.16,wrap),
     (.38,.07,0,load,.76,.17,pin),
     (.61,.12,-.05,guard|step,.72,.18,wrap|plant))

clip('TK02', front, 'a single low shoulder redirects the near hip', .29,
     (0,-1,0,fast,.98,1.72,hunt|dict(yaw=-95)),
     (.16,-.4,0,run,.47,1.13,open_arms|dict(yaw=-95)),
     (.29,0,0,brace,.1,.66,hip),
     (.42,.23,-.13,flung,-.07,.62,hip|dict(yaw=-67)),
     (.63,.46,-.46,turn,-.21,.59,side|P|dict(yaw=-52)))

clip('TK03', ride, 'angle across the lane and carry the pair sideways', .31,
     (0,-1.16,0,run,.06,1.52,hunt|dict(yaw=-47)),
     (.14,-.6,0,fast,.06,1.05,open_arms|dict(yaw=-57)),
     (.31,0,0,brace,.11,.64,side|dict(yaw=-73)),
     (.45,.31,-.21,turn,-.02,.54,side|step|dict(yaw=-57)),
     (.61,.66,-.54,run|dict(yaw=-40),-.14,.51,belt|dict(yaw=-54)),
     (.78,1,-.93,fast|dict(yaw=-43),-.22,.52,belt|P|dict(yaw=-43)))

clip('TK04', rear, 'move the hidden grip to belt height', .32,
     (0,-.57,0,fast,-1.48,.28,hunt|dict(yaw=-9)),
     (.17,-.28,0,brace,-.93,.21,open_arms|dict(yaw=-8)),
     (.32,0,0,guard,-.55,.16,belt),
     (.46,.23,0,flung,-.48,.13,belt|step),
     (.68,.45,-.02,load,-.54,.12,belt|P))

clip('TK05', low, 'close both arms at thigh level and check the next stride', .3,
     (0,-1.13,0,run,.9,1.6,hunt|dict(yaw=-87)),
     (.17,-.51,0,fast,.49,1.04,hip),
     (.3,0,0,brace,.04,.72,thigh),
     (.42,.19,-.04,flung|dict(rt=72,rk=112),-.13,.68,thigh|dict(yaw=-68)),
     (.59,.27,-.11,guard|P,-.23,.62,thigh|dict(yaw=-62,le=76,re=74)))

clip('TK06', low, 'close on the trailing shoe and pitch the runner forward', .36,
     (0,-1.16,0,run,-.01,1.87,hip),
     (.17,-.6,0,fast,-.45,1.29,launch|dict(yaw=-83)),
     (.36,0,0,push,-.9,.85,slide|dict(yaw=-70,la=143,le=16)),
     (.49,.3,0,run|dict(lean=46,lw=38),-.95,.78,slide|dict(yaw=-52)),
     (.67,.59,-.09,flung|dict(fall=29,lean=37,la=33,le=9,z=.65),-1.25,.66,slide|dict(yaw=-38)))

clip('TK07', rear, 'duck through a high arm and force a second grip', .22,
     (0,-.53,0,fast,-1,.46,hunt|dict(yaw=-21)),
     (.22,0,0,brace,-.45,.29,high|dict(yaw=-21)),
     (.35,.22,-.03,duck,-.39,.33,high|dict(yaw=-31,ra=92)),
     (.49,.42,-.14,turn,-.48,.39,snag),
     (.66,.51,-.2,load,-.42,.35,belt|dict(yaw=-32)))

clip('TK08', ride, 'one hand catches fabric then stretches clear', .24,
     (0,-.96,0,fast,.14,1.48,hunt|dict(yaw=-61)),
     (.13,-.42,0,run,-.14,1.04,open_arms|dict(yaw=-53,la=-31)),
     (.24,0,0,brace,-.31,.72,snag),
     (.39,.49,-.05,flung,-.6,.65,snag|step|dict(ra=78,re=9)),
     (.61,1.38,-.14,run,-1.23,.69,miss|dict(yaw=-22)))

clip('TK09', low, 'a backside dive just misses the lifting heel', .32,
     (0,-1.25,0,fast,-1.81,.55,hunt|dict(yaw=-13)),
     (.15,-.66,0,run,-1.46,.48,launch|dict(yaw=-18)),
     (.32,0,0,fast,-1.35,.41,slide|dict(yaw=-17)),
     (.46,.64,0,push,-1.51,.34,slide|dict(yaw=-14,rk=61,la=172)),
     (.62,1.38,0,run,-2.02,.32,slide|dict(yaw=-10,le=42,rk=19)))

clip('TK10', ride, 'a glancing blow spins the pads apart', .28,
     (0,-1,0,fast,2.13,.94,hunt|dict(yaw=193)),
     (.15,-.43,0,run,1.21,.69,wrap|plant|dict(yaw=196,la=6,ra=8)),
     (.28,0,0,guard,.42,.48,pin|dict(yaw=202,ra=12,la=14)),
     (.41,.38,-.12,flung,-.29,.54,stop|P|dict(yaw=166,side=21)),
     (.6,.94,-.32,fast,-1.33,.91,hunt|dict(yaw=151,look=46)))

clip('TK11', rear, 'delay the head turn then tip away from pressure', .24,
     (0,-.53,0,run,-1.29,.89,hunt|dict(yaw=-32)),
     (.14,-.21,0,fast,-.78,.59,open_arms|dict(yaw=-32)),
     (.24,0,0,brace,-.44,.35,high|dict(yaw=-30)),
     (.32,.17,-.08,flung|dict(twist=-21,look=21),-.39,.34,belt|dict(yaw=-34)),
     (.44,.4,-.25,turn|dict(look=51,roll=-17),-.44,.39,snag),
     (.6,.61,-.58,flung|dict(roll=-47,look=48,z=.52),-.5,.48,hip|dict(yaw=-35)))

clip('TK12', front, 'catch a jumping runner and turn him back onto his feet', .31,
     (0,-.94,0,run,.95,1.42,hunt|dict(yaw=-94)),
     (.17,-.35,0,push|dict(z=1.1),.41,.92,open_arms|dict(yaw=-94)),
     (.31,0,0,flung|knee|dict(z=1.27,rk=86),.1,.63,side|dict(lean=29,la=58,ra=61)),
     (.44,.21,-.13,guard|K|dict(yaw=-22,z=1.1,lk=75),-.11,.6,side|dict(yaw=-72)),
     (.61,.32,-.21,turn,-.16,.55,hip|dict(yaw=-59)))

clip('TK13', dive, 'secure a turning catch and pin the ribs', .29,
     (0,-.61,0,reach|dict(yaw=112,ra=72,re=22,rh=-20),1.74,-.42,hunt|dict(yaw=157)),
     (.15,-.24,0,guard|dict(yaw=76,lean=9),1.07,-.28,open_arms|dict(yaw=159)),
     (.29,0,0,brace|dict(yaw=41,twist=27),.63,-.27,wrap|dict(side=20,yaw=156,la=73,ra=69)),
     (.46,.05,.09,guard|dict(yaw=16),.62,-.32,pin|dict(yaw=164,side=21)),
     (.62,.06,.16,load,.71,-.33,wrap|dict(yaw=169,side=21)))

clip('TK14', rear, 'trap the right elbow and cover the carry', .27,
     (0,-.88,0,fast,-.82,-1.17,hunt|dict(yaw=51)),
     (.15,-.36,0,run,-.56,-.76,open_arms|dict(yaw=46)),
     (.27,0,0,brace,-.34,-.44,high|dict(yaw=41,side=14)),
     (.39,.2,.06,guard|dict(twist=18),-.29,-.41,belt|dict(yaw=44,la=68,side=16)),
     (.57,.38,.14,load|dict(side=14,twist=29),-.34,-.41,belt|P|dict(yaw=41,la=64,side=15)))

clip('TK15', rear, 'hold the other side and post the free hand', .26,
     (0,-.72,0,run,-.93,1.19,hunt|dict(yaw=-49)),
     (.14,-.34,0,fast,-.62,.72,open_arms|dict(yaw=-43)),
     (.26,0,0,brace,-.37,.43,belt|dict(yaw=-39)),
     (.42,.24,-.09,flung|dict(la=-21,lw=49),-.32,.46,snag),
     (.61,.53,-.27,turn|dict(la=-30,lw=61,le=21),-.45,.58,snag|step))

clip('TK16', front, 'drop both pad levels at the line and halt progress', .28,
     (0,-1,0,run,2.51,.27,hunt),
     (.17,-.31,0,load,1.44,.23,open_arms|dict(lean=45)),
     (.28,0,0,guard|dict(lean=43,side=-10),1,.19,pin|dict(lean=49)),
     (.37,.06,0,load|dict(lean=48),.96,.15,pin|base|dict(lean=51)),
     (.6,.01,0,load|step,.96,.17,pin|plant|dict(lean=46)))

clip('TK17', ride, 'extend both hands to send the runner across the boundary', .32,
     (0,-1.03,0,run,-.46,1.48,hunt|dict(yaw=-55)),
     (.16,-.45,0,fast,-.38,1.04,open_arms|dict(yaw=-55)),
     (.32,0,0,brace,-.32,.68,side|dict(yaw=-59,lean=25,la=65,ra=63)),
     (.46,.36,-.25,flung,-.41,.83,side|step|dict(yaw=-54,lean=29,la=83,ra=78,re=9,le=8)),
     (.64,.77,-.77,turn,-.59,1.25,stop|dict(yaw=-50)),
     (.83,1.12,-1.23,fast|dict(yaw=-46),-.69,1.6,stop|P|dict(yaw=-37)))

clip('TK18', cut, 'the defender overshoots the plant and turns to chase', .32,
     (0,-.91,0,run,1.97,.31,hunt),
     (.18,-.26,.05,brace|dict(ls=32),1.12,.2,open_arms),
     (.32,0,-.24,turn|dict(ls=35),.51,.6,miss|dict(yaw=169)),
     (.47,.26,-.77,push|dict(yaw=-50),-.19,1.22,miss|dict(yaw=204,look=45)),
     (.66,.84,-1.2,fast|dict(yaw=-21),-.89,1.52,stop|dict(yaw=262,look=49)))

# Upright contact. Repeating exchanges return to the same lead leg and relative offset.
clip('UP01', front, 'let the hips give before the recovery step', .16,
     (0,-.19,0,brace,1.23,.19,open_arms),
     (.16,0,0,guard,.79,.18,wrap),
     (.25,-.17,0,guard|dict(lt=49,rt=40,lean=36),.82,.18,pin),
     (.41,-.23,0,load|step,.76,.18,pin|step),
     (.59,-.22,0,guard,.74,.19,wrap))

clip('UP02', rear, 'close both elbows then reset the waist grip', .26,
     (0,0,0,brace,-.63,.17,belt|dict(le=20,re=22)),
     (.15,.06,0,guard,-.56,.16,belt|base),
     (.26,.09,0,load,-.49,.15,belt|P|dict(le=69,re=71)),
     (.45,.04,0,guard,-.53,.16,belt|base|dict(le=58,re=56)),
     (.62,0,0,brace,-.63,.17,belt|dict(le=20,re=22)))

clip('UP03', front, 'churn forward in two short steps against resistance', .34,
     (0,0,0,load,.81,.2,wrap|plant),
     (.16,.14,0,load|S,.79,.19,pin|step),
     (.34,.31,.02,load|plant,.77,.17,pin),
     (.5,.44,.01,load|step,.79,.18,wrap|S),
     (.67,.63,0,load,.81,.2,wrap|plant))

clip('UP04', front, 'walk the carrier backward through a skid', .29,
     (0,0,0,brace,.77,.18,pin),
     (.15,-.12,0,guard|dict(lt=51,lk=61),.76,.17,pin|S),
     (.29,-.34,0,guard|P,.74,.18,pin|plant),
     (.49,-.51,-.02,brace|step,.75,.19,pin|step),
     (.68,-.73,0,brace,.77,.18,pin))

clip('UP05', front, 'widen the stance and trade grips in a stalemate', .36,
     (0,0,0,guard,.78,.16,wrap),
     (.17,.04,.04,guard|dict(ls=29,side=9),.76,.2,wrap|dict(rs=25,le=67)),
     (.36,0,.02,guard|dict(ls=27,rs=28,lean=35),.8,.17,pin|base|dict(ls=24,rs=27)),
     (.55,-.05,-.03,guard|dict(rs=24,twist=-2),.77,.14,wrap|dict(ls=22,re=71)),
     (.74,0,0,guard,.78,.16,wrap))

clip('UP06', ride, 'cross-step under lateral pressure', .33,
     (0,0,0,turn,.05,.59,side),
     (.16,.17,-.19,turn|S|dict(ls=-14,rs=21),.02,.57,side|step),
     (.33,.31,-.42,turn|plant|dict(rs=30),-.05,.56,side|P|dict(yaw=-71)),
     (.51,.45,-.6,turn|step,.01,.57,side|S),
     (.7,.6,-.81,turn,.05,.59,side))

clip('UP07', rear, 'lengthen the stride and drag the trailing grip', .31,
     (0,0,0,run|dict(lean=31),-.61,.15,belt),
     (.15,.35,0,flung|K|dict(lean=35),-.72,.16,belt|step|dict(lean=49)),
     (.31,.82,0,fast|dict(lean=37),-.8,.14,belt|P|dict(lean=52,la=61,ra=60)),
     (.48,1.21,0,push|dict(lean=31),-.68,.14,belt|S|dict(lean=44)),
     (.62,1.56,0,run|dict(lean=31),-.61,.15,belt))

clip('UP08', ride, 'one reaching arm tugs the shoulder back', .28,
     (0,0,0,brace,-.39,.58,snag),
     (.15,.23,-.03,flung|step,-.42,.61,snag|S),
     (.28,.53,-.05,load|dict(twist=-36),-.45,.62,snag|plant|dict(lean=44,ra=78,re=12)),
     (.45,.7,-.03,turn|S,-.46,.59,snag|step),
     (.61,.89,0,brace,-.39,.58,snag))

clip('UP09', rear, 'the waist grip slips down the turning hips', .43,
     (0,0,0,guard,-.49,.21,belt),
     (.19,.29,0,brace|S,-.57,.25,belt|P|dict(lean=51,la=28,ra=35)),
     (.31,.51,-.05,turn,-.57,.31,hip|dict(yaw=-29)),
     (.43,.69,-.16,flung|dict(yaw=-24),-.59,.37,thigh|dict(yaw=-35)),
     (.6,.79,-.21,load|dict(yaw=-35),-.6,.36,thigh|dict(yaw=-34,le=61,re=63)))

clip('UP10', low, 'a second plant recovers the waist after a low reach', .37,
     (0,0,0,turn,-.18,.68,thigh|dict(yaw=-70)),
     (.17,.17,-.05,flung|step,-.22,.64,hip|dict(lt=79,lk=105,yaw=-69)),
     (.37,.29,-.11,guard,-.19,.58,hip|P|dict(yaw=-68,z=.74,lean=49)),
     (.5,.32,-.14,brace,-.15,.56,side|dict(yaw=-72)),
     (.68,.36,-.16,guard,-.11,.54,side|dict(yaw=-73,le=62,re=62)))

clip('UP11', rear, 'post the left palm and recover without kneeling', .34,
     (0,0,0,brace,-.54,.19,belt),
     (.19,.27,0,duck|dict(la=31,le=16,side=12),-.54,.21,belt|dict(lean=55)),
     (.34,.54,0,duck|dict(lean=96,side=20,twist=0,la=3,le=4,lw=22,lh=8,lt=91,lk=122,rt=63,rk=128,z=.48),-.55,.23,hip|dict(yaw=-21)),
     (.49,.75,0,load|plant|dict(lean=61,la=-12,le=24),-.6,.21,belt|dict(lean=58)),
     (.68,1,0,fast|dict(lean=35),-.68,.17,belt|P))

clip('UP12', low, 'hop on the right foot before setting the left down', .32,
     (0,0,0,brace,-.21,.62,hip|dict(yaw=-70)),
     (.19,.21,-.08,flung|knee,-.32,.59,thigh|dict(yaw=-58)),
     (.32,.39,-.16,flung|knee|dict(z=1.07,rt=21,rk=62),-.37,.57,hip|dict(yaw=-52)),
     (.48,.55,-.29,guard|knee|dict(rt=34,rk=67),-.42,.55,hip|dict(yaw=-44)),
     (.67,.68,-.39,turn|plant,-.43,.51,side|dict(yaw=-42)))

clip('UP13', rear, 'twist the tucked arm away behind the ribs', .32,
     (0,0,0,brace,-.35,-.48,belt|dict(yaw=54)),
     (.16,.19,0,guard|dict(twist=21,ra=-9),-.31,-.44,belt|dict(yaw=55,la=61)),
     (.32,.36,.07,guard|P|dict(yaw=31,twist=39,ra=-16,re=142,side=16),-.22,-.48,belt|dict(yaw=63,la=63)),
     (.54,.53,.24,guard|dict(yaw=52,twist=17),-.21,-.51,belt|P|dict(yaw=72)))

clip('UP14', rear, 'probe for the exposed carry with a second hand', .33,
     (0,0,0,guard,-.28,-.49,belt|dict(yaw=55)),
     (.17,.15,0,brace|dict(rw=24,re=94),-.24,-.49,belt|dict(yaw=51,ra=66,re=27)),
     (.33,.24,.05,flung|dict(rw=31,re=76),-.17,-.48,high|dict(yaw=49,ra=63,re=39)),
     (.49,.33,.12,guard|dict(twist=17),-.18,-.46,belt|dict(yaw=52,ra=55,re=56)),
     (.64,.37,.14,load,-.25,-.52,belt|dict(yaw=61)))

clip('UP15', front, 'counter a hip turn by widening the outside foot', .36,
     (0,0,0,brace,.14,.66,side),
     (.19,.11,-.08,turn,.22,.6,hip|dict(yaw=-105)),
     (.36,.17,-.23,turn|dict(rs=37,yaw=-49,twist=32),.28,.56,side|dict(yaw=-116)),
     (.52,.22,-.27,brace|dict(rs=25,yaw=-13,twist=27),.44,.59,side|P|dict(yaw=-128,side=-17)),
     (.71,.25,-.25,guard|dict(yaw=21),.59,.57,wrap|dict(yaw=-141,side=-17)))

clip('UP16', rear, 'extend the football then pull it back', .44,
     (0,0,0,guard,-.51,.16,belt),
     (.17,.21,0,load|dict(ra=26,re=85),-.54,.17,belt|P),
     (.32,.4,0,brace|dict(lean=43,ra=62,re=35),-.62,.16,belt|dict(lean=47)),
     (.44,.49,0,load|dict(lean=51,ra=87,re=5,rh=0,twist=17),-.67,.15,belt|dict(lean=52)),
     (.69,.51,0,guard,-.56,.15,belt|base))

clip('UP17', front, 'end the drive and disengage both arms', .41,
     (0,0,0,load,.81,.18,pin),
     (.17,.11,0,guard,.78,.17,wrap),
     (.34,.13,0,brace|dict(lean=12),.7,.14,wrap|dict(lean=13)),
     (.41,.12,0,brace|dict(lean=8),.77,.13,stop|dict(yaw=180)),
     (.62,-.06,-.02,stop|tuck|P,1.18,.17,stop|step|dict(yaw=164)),
     (.85,-.17,-.08,stop|tuck|dict(yaw=-24),1.46,.25,stop|dict(yaw=137)))

# Broken tackles
clip('BR01', ride, 'rip the left elbow up through a single arm', .32,
     (0,0,0,brace,-.25,.57,snag),
     (.17,.23,0,load|dict(la=-26,le=110,lw=11),-.34,.53,snag|step),
     (.32,.5,-.07,push|dict(la=102,le=82,lw=39,twist=-18),-.49,.61,snag|plant|dict(re=13)),
     (.46,.91,-.14,fast|dict(la=61),-.76,.69,miss|dict(yaw=-36)),
     (.64,1.64,-.23,run,-1.19,.72,hunt|dict(yaw=-23)))

clip('BR02', front, 'recoil onto opposite outside feet before resetting', .21,
     (0,-.57,0,run,1.86,.2,hunt),
     (.13,-.19,0,brace,1.11,.17,open_arms),
     (.21,0,0,load,.76,.16,pin),
     (.37,-.21,-.12,flung,1.11,.41,stop|dict(yaw=163,side=-19)),
     (.51,-.33,-.27,turn|dict(rs=32),1.42,.67,stop|P|dict(yaw=188,rs=32)),
     (.71,-.04,-.53,push|dict(yaw=-46),1.17,.95,open_arms|dict(yaw=202)))

clip('BR03', rear, 'shrink under a high wrap and come out low', .34,
     (0,0,0,brace,-.46,.36,high|dict(yaw=-35)),
     (.16,.26,-.05,load,-.36,.41,high|dict(yaw=-38,ra=87)),
     (.34,.62,-.29,duck|dict(yaw=-31),-.46,.59,high|P|dict(yaw=-48,ra=96,re=13)),
     (.48,1,-.53,push|dict(yaw=-29,lean=39),-.64,.76,miss|dict(yaw=-42)),
     (.66,1.68,-.77,fast|dict(yaw=-12),-1.05,.81,stop|dict(yaw=-33)))

clip('BR04', cut, 'spin clockwise off the left hip and straighten upfield', .47,
     (0,0,0,brace,.16,.68,hip),
     (.17,.24,-.03,guard|dict(yaw=-41,twist=-38,ls=24),-.02,.64,hip),
     (.33,.34,-.13,load|dict(yaw=-118,twist=-32),-.19,.72,side|dict(yaw=-72)),
     (.47,.43,-.33,guard|step|dict(yaw=-201,twist=-40),-.32,1.06,miss),
     (.63,.61,-.53,brace|dict(yaw=-297,twist=-34),-.53,.96,miss|dict(yaw=-56)),
     (.81,1.13,-.52,fast|dict(yaw=-358),-.95,.92,stop|dict(yaw=-26)),
     (.98,1.82,-.5,run|dict(yaw=-360),-1.39,.79,hunt|dict(yaw=-14)))

clip('BR05', low, 'clear a momentary heel hook and leave the defender rolling', .32,
     (0,-.57,0,fast,-.68,1.27,launch|dict(yaw=-69)),
     (.18,0,0,run,-1,.78,slide|dict(yaw=-49)),
     (.32,.44,0,flung|K|dict(rt=94,rk=124,z=1),-1.23,.57,slide|dict(yaw=-37,rk=56)),
     (.49,1.12,0,fast,-1.77,.46,slide|dict(yaw=-28,roll=36,la=137)),
     (.68,1.91,0,run,-2.49,.41,slide|dict(yaw=-22,roll=77,la=104,ra=125)))

clip('BR06', low, 'pitch forward and save the run with uneven recovery steps', .4,
     (0,0,0,guard,-.31,.62,hip|dict(yaw=-54)),
     (.18,.4,-.06,duck|dict(la=47,le=25),-.56,.58,thigh|dict(yaw=-36)),
     (.31,.7,-.09,flung|P|dict(lean=69,rt=77,rk=84,la=28,le=13),-.82,.56,launch|dict(yaw=-28)),
     (.4,.87,-.12,brace|dict(lean=54,lt=64,lk=93),-.93,.55,slide|dict(yaw=-24)),
     (.61,1.51,-.14,fast|dict(lean=34),-1.44,.51,slide|dict(yaw=-19,lk=62)),
     (.78,2.17,-.16,run,-2.04,.49,slide|dict(yaw=-17)))

clip('BR07', rear, 'twist the trailing rider off and drive away', .43,
     (0,0,0,guard,-.49,.16,high),
     (.17,.28,0,load,-.51,.19,belt|step),
     (.32,.56,-.05,turn|dict(twist=-34,la=12,lw=41),-.53,.36,belt|P|dict(yaw=-26)),
     (.43,.85,-.23,push|dict(yaw=-28,twist=29),-.69,.57,snag),
     (.62,1.51,-.47,fast,-1.16,.71,launch|dict(yaw=-29)),
     (.82,2.29,-.53,run,-1.64,.69,slide|dict(yaw=-23)))

clip('BR08', rear, 'peel the near wrist down with the free hand', .34,
     (0,0,0,brace,-.41,.33,high|dict(yaw=-26)),
     (.18,.31,0,brace|step|dict(la=21,le=119,lw=14,lh=-38,twist=21),-.39,.35,belt|dict(yaw=-25,la=65)),
     (.34,.56,-.1,load|dict(la=-50,le=67,lw=29,lh=11),-.48,.52,belt|P|dict(yaw=-34,la=35,le=14)),
     (.49,1,-.24,guard|plant,-.79,.64,snag|dict(la=11)),
     (.68,1.69,-.34,fast,-1.25,.67,hunt|dict(yaw=-19)))

clip('BR09', front, 'drive under the pads and topple the defender backward', .43,
     (0,0,0,brace,1.16,.18,open_arms),
     (.15,.38,0,load,.8,.16,pin),
     (.29,.62,0,load|step,.79,.18,wrap|dict(lean=17)),
     (.43,.91,0,guard|plant,.65,.26,stop|dict(yaw=172,fall=-21,la=52,ra=58)),
     (.61,1.25,-.17,turn,.52,.58,stop|dict(yaw=155,fall=-52,lt=69,rt=62,z=.45)),
     (.81,1.86,-.46,run|dict(yaw=-17),.13,1,stop|dict(yaw=143,fall=-85,lt=43,rt=32,lk=52,rk=43,z=.19)))

clip('BR10', ride, 'hold the shoulder away with a straight left arm', .33,
     (0,0,0,run,1.6,.91,hunt|dict(yaw=-135)),
     (.17,.53,0,reach,.98,.74,open_arms|dict(yaw=-124)),
     (.33,.97,-.1,reach|P|dict(lw=53,lh=39),.61,.88,side|dict(yaw=-97,lean=26)),
     (.49,1.52,-.23,push|dict(la=21,lw=79,le=5,lh=62),-.02,1.04,snag|dict(yaw=-66)),
     (.65,2.14,-.4,fast,-.52,1.19,miss|dict(yaw=-48)),
     (.81,2.81,-.46,run,-.98,1.28,hunt|dict(yaw=-33)))

clip('BR11', front, 'collapse the stiff arm into a tight inside wrap', .34,
     (0,0,0,fast,1.58,.77,hunt|dict(yaw=-143)),
     (.18,.52,0,reach|dict(lw=31,lh=18),1,.58,open_arms|dict(yaw=-136)),
     (.34,.81,0,brace|dict(la=42,le=74,lw=48),.61,.48,wrap|dict(yaw=-132)),
     (.48,.91,-.07,guard|dict(lw=26),.48,.54,pin|dict(yaw=-126,side=-14)),
     (.64,.97,-.11,load,.43,.54,side|dict(yaw=-118,side=-10)))

clip('BR12', front, 'shed a defender sideways at peak compression', .26,
     (0,-.62,0,fast,1.86,.53,hunt|dict(yaw=196)),
     (.16,-.14,0,brace,.97,.31,open_arms|dict(yaw=198)),
     (.26,0,0,load,.72,.28,pin|dict(yaw=202)),
     (.39,.29,-.12,reach|dict(lw=54),.45,.68,stop|dict(yaw=164,side=-24,lw=53,rw=61)),
     (.55,.78,-.19,fast,.06,1.16,stop|P|dict(yaw=127,roll=-17)),
     (.74,1.53,-.25,run,-.63,1.42,stop|dict(yaw=72,look=-53)))

clip('BR13', front, 'release the first grip as a second defender takes over', .47,
     (0,0,0,brace,-.36,.44,belt|dict(yaw=-38)),
     (.17,.32,0,load,-.49,.49,snag),
     (.32,.73,-.13,push,-.71,.59,snag|dict(re=8)),
     (.47,1.16,-.21,guard,-1.06,.66,miss|dict(yaw=-44)),
     (.64,1.24,-.14,load,-.99,.74,stop|dict(yaw=-39)),
     (.8,1.28,-.08,guard,-.92,.76,stop|P|dict(yaw=-28)))
CLIPS['BR13']['actors'].append([
    (0,hunt|dict(x=3.2,y=-1.41,yaw=147)),
    (.17,open_arms|dict(x=2.66,y=-1.05,yaw=149)),
    (.32,open_arms|P|dict(x=2.14,y=-.77,yaw=152)),
    (.47,wrap|dict(x=1.86,y=-.61,yaw=155,side=22)),
    (.64,pin|dict(x=1.92,y=-.57,yaw=161,side=22)),
    (.8,wrap|dict(x=1.98,y=-.46,yaw=166,side=22))])

clip('BR14', dive, 'a secured ball spills during separation and both turn toward it', .33,
     (0,0,0,brace,.61,-.42,wrap|dict(yaw=142,side=16)),
     (.15,.21,.07,load|dict(rw=27),.44,-.51,pin|dict(yaw=137,side=18)),
     (.33,.56,.16,flung|dict(ra=31,re=61,rw=27),.11,-.62,side|dict(yaw=107)),
     (.5,.97,.21,turn|dict(look=-32,nod=21,ra=48,re=23),-.31,-.86,stop|dict(yaw=68,look=-36)),
     (.72,1.29,.07,duck|dict(yaw=-62,ra=21,re=12),-.71,-.98,hip|dict(yaw=27,side=-15)),
     (.9,1.49,-.25,duck|dict(yaw=-71,lean=77,ra=12,re=11),-.83,-.84,thigh|dict(yaw=13,side=-15)),
     ball=('release',.33,1.12,-.79,-.45))
