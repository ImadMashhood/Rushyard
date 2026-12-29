// Match-only arcade damage. These are game units, not medical thresholds.
enum Region { Skull, Brain, NeckZone, Spine, Shoulder, Ribs, Collar, Arm, Hand, Pelvis, Knee, Shin };
struct ContactPlay
{
    int actor=-1, zone=-1, taps=0, blows=0;
    float wind=0, quality=0, message=0, clock=0, tapPulse=0, cut=0, reveal=0, shock=0;
    float age=0, load=0, lowClosing=0;
    bool truck=false, driven=false, missed=false, braced=false, failed=false;
    bool kicking=false, landed=false, scanShown=false;
} clash;
struct ContactRecord { int trucks=0, hits=0, knockouts=0, combos=0; } record;
float wear[2][10][3]{};
static int bodyGroup(int zone) { return zone>=Pelvis ? 2 : zone<=NeckZone ? 0 : 1; }
bool canCharge() const
{
    return phase==Dead && side && late && !secondHit && !clash.failed && !clash.kicking &&
           clash.blows==1 && swing<=0 && clash.clock<=0 && clash.age<1.65f && injury<3 && !collision.outCold() && reserve(side)>=0;
}
bool clashLive() const
{
    return phase==Live && !passing && !replayLock && !vault && !timing && !plays;
}
float gameSpeed() const
{
    if (duel.active()) return 1;
    if (arcade && phase==Live && passing && side && !airChoice) return .68f;
    if (phase==Live && wrap.lead>=7 && wrap.age<.18f && !replayLock) return .72f;
    if (phase!=Dead || timing || clash.cut>0) return 1;
    if (clash.kicking && swing>.13f && swing<.39f) return .34f;
    if (swing>.19f && swing<.31f) return .6f;
    if (!late && after<.35f && (collision.outCold() || injury>=2 || clash.driven)) return .57f;
    return 1;
}
void spendBlow(int i)
{
    clash.wind=0;
    clash.actor=i;
    cool=hi(cool,.85f);
    energy=hi(0,energy-.17f);
}
void chargeStep(float dt,int press,int human)
{
    clash.message=hi(0,clash.message-dt);
    if (clash.wind>0)
    {
        clash.wind=hi(0,clash.wind-dt);
        if (!clash.wind)
        {
            // A missed commitment leaves a real lane for the opponent.
            if (wrap.lead<0 && !passing && !m[clash.actor].down)
            {
                stumble[clash.actor]=.28f;
                m[clash.actor].v=m[clash.actor].v*.46f;
                clash.missed=true; clash.message=.56f;
            }
        }
    }
    if (!(press & ShoulderHit) || !clashLive() || cool>0 || energy<.17f ||
        m[human].down>0 || stumble[human]>0 || block[human].other>=0) return;
    if (wrap.lead>=7)
    {
        if ((!side && wrap.limp()) || wrap.age>.22f || (side && human!=wrap.lead && human!=wrap.help)) return;
        spendBlow(human);
        clash.message=.65f;
        if (side)
        {
            clash.driven=true;
            wrap.velocity=wrap.velocity-wrap.normal*2.25f;
            wrap.balance=hi(0,wrap.balance-.31f);
            if (collision.severity>8) collision.severity+=1.25f;
            react(carrier,wrap.normal*-1.f,wrap.low,.82f,wrap.low?0.f:.82f);
        }
        else
        {
            clash.braced=true;
            wrap.velocity=wrap.velocity+wrap.approach*1.8f;
            wrap.balance=lo(1,wrap.balance+.27f);
            collision.severity*=.86f;
            if (wrap.help<0 && !wrap.low && wrap.balance>.51f &&
                leverage(carrier)+.18f>leverage(wrap.lead)+wrap.hitSpeed*.006f)
                releaseGrip(false);
        }
        return;
    }
    clash.actor=human;
    clash.wind=.46f;
    clash.quality=0;
    clash.missed=clash.braced=clash.driven=clash.truck=false;
    cool=.9f;
    energy=hi(0,energy-.17f);
    if (side) m[human].v=m[human].v*.62f+(ball-m[human].p).unit()*5.6f;
}
// Returns true only if the runner has already beaten this defender.
bool shoulderContest(int i,V axis)
{
    if (clash.wind<=0 || clash.actor!=(side?i:carrier)) return false;
    const float q=limit(1.f-mag(clash.wind-.245f)*5.6f,0,1);
    const float approach=hi(0,dot(m[carrier].v-m[i].v,axis));
    const float square=hi(0,dot(m[clash.actor].v.unit(),axis*(side?-1.f:1.f)));
    clash.wind=0;
    clash.message=.70f;
    clash.quality=q*limit(square*1.6f,0,1);
    if (clash.quality<.32f || approach<3.f || m[i].dodge>0)
    {
        clash.missed=true;
        return false;
    }
    if (side)
    {
        clash.driven=true;
        m[i].v=m[i].v-axis*(3.5f*clash.quality);
        return false;
    }
    if (leverage(carrier)+clash.quality*.45f < leverage(i)+.11f)
    {
        clash.braced=true;
        return false;
    }
    clash.truck=true; ++record.trucks;
    react(carrier,axis*-1.f,false,.68f,.75f);
    slip(i,.74f+.52f*clash.quality);
    m[i].v=axis*(4.5f+clash.quality*4.2f)+m[carrier].v*.22f;
    m[carrier].v=m[carrier].v*.71f;
    stumble[carrier]=.15f;
    freeze=.045f;
    burst=.34f;
    return true;
}
void registerInjury()
{
    if (replayLock || wrap.stopped || hit<7) return;
    if (side) ++record.hits;
    if (!injury) return;
    if (collision.outCold()) ++record.knockouts;
    // Select the illustration from the entry angle, pressure and tackle type.
    const float flank=mag(wrap.flank);
    const bool pair=wrap.help>=7;
    if (wrap.low || !collision.confirmed)
        clash.zone=injury>1 ? (pair ? Pelvis : Shin) : Knee;
    else if (collision.outCold())
        clash.zone=pair ? Spine : wrap.facing<-.45f ? NeckZone : Brain;
    else if (pair) clash.zone=Pelvis;
    else if (carrier==0 && !committed) clash.zone=flank>.48f ? Hand : Arm;
    else if (wrap.facing<-.42f) clash.zone=Spine;
    else if (flank>.76f) clash.zone=Shoulder;
    else if (flank>.42f) clash.zone=Collar;
    else clash.zone=collision.awareness<=34 ? Brain : Ribs;
    auto &damage=wear[side][m[carrier].id][bodyGroup(clash.zone)];
    damage=lo(100,damage+(injury>=2?80:32));
    clash.load=damage;
}
void beginCut()
{
    clash.scanShown=true;
    clash.cut=clash.zone==Skull?1.27f:.78f;
}
void afterContact(float dt,int press)
{
    if (late) clash.age+=dt;
    clash.tapPulse=hi(0,clash.tapPulse-dt);
    clash.shock=hi(0,clash.shock-dt);
    clash.reveal=hi(0,clash.reveal-dt);
    if (!late && !replayLock && injury>=2 && clash.zone>=0 && !clash.scanShown && after>=.25f)
    {
        beginCut();
        return;
    }
    if (clash.clock>0)
    {
        clash.clock=hi(0,clash.clock-dt);
        if (press & Rally)
        {
            ++clash.taps;
            clash.tapPulse=.14f;
        }
        if (clash.taps>=6)
        {
            clash.clock=follow=0;
            clash.kicking=true;
            swing=.68f;
        }
        else if (!clash.clock)
        {
            clash.failed=true;
            follow=0;
            clash.message=.7f;
            style=hi(0,style-10);
        }
        return;
    }
    follow=hi(0,follow-dt);
    if (late && swing>.235f)
    {
        const V gap=m[victim].p-m[attacker].p;
        const float space=clash.kicking?.98f:secondHit?.62f:.94f;
        m[attacker].p=m[attacker].p+gap.unit()*limit(gap.length()-space,-dt*5.f,dt*7.5f);
    }
    if (late && swing>.235f && swing-dt<=.235f)
    {
        // The timer crosses the contact frame exactly once, even with hit stop.
        ++clash.blows;
        clash.shock=.24f;
        V normal=(m[victim].p-m[attacker].p).unit();
        if (normal.length()<.5f) normal={0,float(dir())};
        react(victim,normal,false,clash.kicking?1.f:secondHit?.91f:.72f);
        m[victim].v=normal*(clash.kicking?7.f:secondHit?5.2f:3.4f);
        burst=.46f;
        float &stat=form[1][m[victim].id];
        stat=hi(.68f,stat-(clash.kicking?.14f:secondHit?.04f:.08f));
        if (clash.kicking)
        {
            clash.landed=true; clash.scanShown=false;
            clash.zone=Skull;
            injury=3; patient=victim; treated=false;
            collision.confirmed=true; collision.awareness=0;
            wear[1][m[victim].id][0]=clash.load=100;
            ++record.knockouts; ++record.combos;
            after=1.31f;
            award(20,19);
        }
        else
        {
            award(secondHit?12:10,secondHit?14:7);
            if (secondHit) ++record.combos;
            if (side && injury<2)
            {
                injury=1; patient=carrier;
                clash.zone=secondHit?Ribs:Brain;
                if (collision.confirmed) collision.awareness=int(limit(collision.awareness-(secondHit?17:12),21,60));
            }
            auto &damage=wear[1][m[victim].id][secondHit?1:0];
            damage=lo(100,damage+(secondHit?24:16));
            if (side && injury<2) clash.load=damage;
        }
        freeze=clash.kicking?.052f:.038f;
    }
    swing=hi(0,swing-dt);
    if (clash.landed && swing<.20f && !clash.scanShown) beginCut();
    for (auto &a:m) if (a.down>0)
    {
        a.p=a.p+a.v*dt;
        a.v=a.v*(1-6*dt);
    }
    if ((press & Move) && canHit())
    {
        late=true; follow=1.17f; swing=.58f;
        attacker=side?hit:carrier;
        victim=side?carrier:hit;
        m[attacker].v=m[victim].v={};
    }
    else if (canCharge() && (press & (Finish|Rally)))
    {
        clash.clock=1.48f;
        clash.taps=(press & Rally)?1:0;
        clash.tapPulse=.14f;
        follow=0;
    }
    else if ((press & Move) && counterWindow())
    {
        secondHit=true; follow=0; swing=.58f;
    }
    if ((after>.26f && (press & Snap) && !swing && !clash.clock) ||
        (after>(injury?4.3f:2.1f) && !follow && !swing && !clash.clock))
        advance();
}
