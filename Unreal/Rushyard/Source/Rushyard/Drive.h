#pragma once
#include "Balance.h"
#include "AirData.h"
#include "Ratings.h"
// Horizontal positions, velocities and ball height share SI units with the contact solver.
namespace Yard
{
inline constexpr float YardMetres=.9144f;
inline constexpr float FieldLength=91.44f, Boundary=24.384f, EndZone=9.144f;
inline constexpr float Boards=Boundary+8.5f, StartSpot=10*YardMetres, Series=15*YardMetres;
// Goal lines determine points, never whether a defender can pursue.
inline constexpr float BackLine=EndZone-.35f;
inline constexpr float FieldCm=FieldLength*100.f;
// A separate practice launch selects one field before constructing the arena.
// Keep the seven-a-side slot IDs used by the filmed drills and contact pairs.
inline constexpr int CenterSlot=14, DeepSlot=15, MaxPlayers=16;
inline constexpr bool offense(int i){return i<7 || i==CenterSlot;}
inline constexpr bool defense(int i){return !offense(i);}
inline float Sideline=Boundary;
inline int lineupSize(){return Sideline<Boundary ? MaxPlayers : 14;}
inline void selectField(bool narrow){Sideline=Boundary*(narrow?.75f:1.f);}
// Preserve the arcade wall move across the larger sideline apron.
inline constexpr float VaultSeconds=1.06f, VaultReturn=.6f*VaultSeconds;
inline constexpr float yards(float metres) {return metres/YardMetres;}
inline float lo(float a, float b)
{
    return a < b ? a : b;
}
inline float hi(float a, float b)
{
    return a > b ? a : b;
}
inline float limit(float a, float l, float h)
{
    return lo(h, hi(l, a));
}
inline float mag(float a)
{
    return a < 0 ? -a : a;
}
struct V
{
    float x, y;
    V operator+(V b) const { return {x + b.x, y + b.y}; }
    V operator-(V b) const { return {x - b.x, y - b.y}; }
    V operator*(float k) const { return {x * k, y * k}; }
    float length() const { return __builtin_sqrtf(x * x + y * y); }
    V unit() const { return *this * (1 / hi(.001f, length())); }
};
enum Action
{
    Snap = 1,
    LeftPass = 2,
    RightPass = 4,
    BackPass = 8,
    SlotPass = 16,
    Bank = 32,
    Move = 64,
    Boost = 128,
    Switch = 256,
    Power = 512,
    Next = 1024,
    Juice = 2048,
    Finish = 4096,
    Handoff = 8192,
    SpinMove = 16384,
    HurdleMove = 32768,
    ShoveMove = 65536,
    StorePower = 131072,
    ShoulderHit = 262144,
    Rally = 524288, Swat=1<<20, Pitch=1<<21, Taunt=1<<22, Audible=1<<23, LayoutMove=1<<24
};
enum Phase
{
    Huddle,
    Live,
    Dead,
    Final
};
enum Call
{
    None,
    Tackle,
    Sack,
    Incomplete,
    Pick,
    Touchdown,
    Turnover,
    First,
    Timeout,
    Safety,
    Out
};
struct Man
{
    V p, v;
    float down, dodge, contact, effort;
    int id;
};
// First entry into arm's reach at present velocity. Crossing paths,
// opening gaps and arrivals beyond the goal line are different cases.
inline float wrapTime(const Man& run,const Man& def,float direction)
{
    const V gap=run.p-def.p, v=def.v-run.v;
    constexpr float reach=1.05f;
    const float c=gap.x*gap.x+gap.y*gap.y-reach*reach;
    if (c<=0) return 0;
    const float a=v.x*v.x+v.y*v.y, b=gap.x*v.x+gap.y*v.y;
    const float disc=b*b-a*c;
    if (a<.001f || b<=0 || disc<0) return 99;
    const float t=c/(b+__builtin_sqrtf(disc));
    if ((run.p.y+t*run.v.y-(direction>0?FieldLength:0.f))*direction>=0) return 99;
    return t;
}
// Estimate one intercept at the plant, with no homing after launch.
// In the drill the first part of the plant still carries entry momentum.
inline V tackleLine(const Man& runner, const Man& defender, float plant, float direction)
{
    const V gap=runner.p-defender.p;
    const float distance=gap.length();
    // Only lay out when an upright wrap is unlikely. A trailing defender
    // needs a realistic shot at the heels before the ball crosses the line.
    if (distance>4.3f || distance<1.1f) return {};
    const float eta=wrapTime(runner,defender,direction);
    const float goal=direction>0 ? FieldLength-runner.p.y : runner.p.y;
    const bool rear=gap.y*direction>.45f*distance && runner.v.y*direction>2;
    // At matching speed a runner may stay just outside wrap reach forever.
    // Commit once to the projected hip, even on a return or sideline cut.
    const V runAxis=runner.v.unit();
    if(distance<=2.35f && runner.v.length()>2.f &&
       gap.x*runAxis.x+gap.y*runAxis.y>.68f*distance && eta>.22f)
    {
        constexpr float time=.27f;
        const V aim=gap+runner.v*time-defender.v*plant;
        const V axis=aim.unit();
        const float chase=defender.v.x*axis.x+defender.v.y*axis.y;
        if(chase>3.f && aim.length()<=1.53f+(6.1f+.33f*chase)*(time-plant) &&
           goal>time*runner.v.y*direction && __builtin_fabsf(runner.p.x+runner.v.x*time)<Sideline)
            return axis;
    }
    if (eta<=.50f || (eta<1.20f && goal>4)) return {};
    if (rear && distance>1.4f+.35f*hi(0.f,8.3f-runner.v.length())) return {};
    if (!rear && eta<99) return {};
    if (goal<.16f*runner.v.y*direction) return {};
    const V toBall=gap.unit(), relative=defender.v-runner.v;
    const float closing=relative.x*toBall.x+relative.y*toBall.y;
    if (distance>limit(.95f+.30f*closing,1.45f,5.1f)) return {};
    const float lead=limit((distance-.75f)/hi(closing,1.f),.12f,.36f);
    V aim=(gap+runner.v*lead-defender.v*plant).unit();
    if (aim.length()<.9f) aim=toBall;
    const float approach=defender.v.x*aim.x+defender.v.y*aim.y;
    const float flight=rear ? .36f : lead;
    const V miss=gap+runner.v*flight-defender.v*plant-aim*(8.f*(flight-plant));
    if ((closing>0 || rear) && approach>2.f && miss.length()<1.45f) return aim;
    return {};
}
struct Drive
{
    Man m[MaxPlayers];
    // During a live open-field move Unreal supplies the velocity of the
    // controlled athletes. The drive still owns blockers, downs and possession.
    int motionMask=0, openDefender=-1;
    bool solvingPair=false;
    int injuryTeam() const { return patient>=7 ? 1-side : side; }
    void physicalDown(int defender,int hurt,int zone)
    {
        ball=m[carrier].p;
        if (hurt>=0)
        {
            patient=hurt;
            injury=2;
            clash.zone=zone;
            auto &load=wear[injuryTeam()][m[hurt].id][bodyGroup(zone)];
            load=lo(100,load+80);
            clash.load=load;
            auto &fitness=form[injuryTeam()][m[hurt].id];
            fitness=hi(.68f,fitness-.14f);
        }
        end(distance(ball.y)<=0 ? Safety : Tackle,defender,true);
    }
    bool replayLock = false;
    #include "ContactState.inl"
    #include "Impact.inl"
    float spin = 0, hurdle = 0, shove = 0;
    int powerSlot=-1;
    float powerUntil=-1;
    int picks[2][7];
    float pace[2][10], force[2][10];
    int cpuStyle, cpuPlays;
    int side, phase, play, down, score[2], carrier, ctrl, call, plays, serial, defense, hit;
    // Match-local condition, keyed by roster ID so it follows substitutions.
    float form[2][10], meter, swing, vault, launchX, impact;
    int out[2][10], injury, patient, boostId, attacker, victim;
    bool timing, treated;
    float spot, goal, clock, gain, energy, style, freeze, cool, after, stim, flair, burst;
    bool late, passing, banked, bankIntent, committed;
    int receiver, show, shots;
    struct Credit
    {
        int cue, points;
    };
    Credit credits[5];
    int nCredits, earned, precision, change;
    float follow, resultTime;
    bool secondHit;
    V trim;
    V targetError() const
    {
        const float offset = meter - .64f;
        return {offset * 1.45f + trim.x, offset * (meter - .23f) * 2.2f + trim.y};
    }
    int accuracy() const { return int(limit(100.5f - targetError().length() * 148, 0, 100)); }
    bool counterWindow() const { return follow > .18f && follow < .53f && swing <= 0 && !secondHit; }
    bool canHit() const { return phase == Dead && !late && !collision.outCold() && hit >= 7 && m[carrier].down > 0 && after < 1.3f; }

    V ball, from, aim;
    float z, travel, duration, wall;
    int dir() const { return side ? -1 : 1; }
    float distance(float y) const { return side ? FieldLength - y : y; }
    bool eligible(int i) const { return i == 1 || i == 2 || i == 3 || i == 6; }
    void init()
    {
        *this = Drive{};
        for (int s = 0; s < 2; s++)
            for (int i = 0; i < 10; i++)
            {
                pace[s][i] = force[s][i] = form[s][i] = 1;
                if (i < 7)
                    picks[s][i] = i;
            }
        shots = 2;
        spot = StartSpot;
        goal = StartSpot+Series;
        down = 1;
        set();
    }
    float baseX(int i) const
    {
        const float xs[] = {0, -11, 11, -2.2f, -1.15f, 1.15f, 5.5f};
        return xs[i];
    }
    V route(int i, float t) const
    {
        float x = baseX(i), d = dir(), dist = t * 8.25f;
        float y = dist + (i == 3 ? -5.f : -.4f);
        if (hot && i==6)
        {
            x+=lo(9,dist*.64f);
            y-=lo(7,dist*.48f);
        }
        else if (i == 3)
        {
            x = -2 - lo(12, dist * 1.15f);
            y = dist * .65f - 5;
        }
        else if (play == 0)
        {
            x += limit(dist - 4, 0, 14) * (i == 1 ? .94f : i == 2 ? -.78f : -.45f);
            y -= lo(14, hi(0, dist - 4)) * .26f;
        }
        else if (play == 1)
        {
            x += (i == 1 ? -1 : i == 2 ? 1 : -1) * lo(dist * .44f, 4.f);
        }
        else if (play == 2)
        {
            x += limit(dist - 6, 0, 7) * (i == 1 ? -1 : i == 2 ? 1 : -1.55f);
            y -= limit(dist - 6, 0, 7) * .82f;
        }
        else
        {
            x += i == 1 ? lo(19, dist * .83f) : i == 2 ? lo(3, dist * .6f) : -lo(14, dist * .94f);
            y -= dist * .4f;
        }
        return {limit(x, -Boundary + .85f, Boundary - .85f), limit(spot + d * y, -EndZone+.5f, FieldLength+EndZone-.5f)};
    }
    #include "Clash.inl"
    #include "Style.inl"
    #include "Duels.inl"
    void set()
    {
        motionMask=0; openDefender=-1; solvingPair=false;
        duel={};
        signal=airChoice=0;
        signalTime=pitchTime=0;
        pitchFrom=-1;
        returned=disputed=hot=taunted=false;
        chain={};
        clash={};
        resetContacts();
        replayLock = false;
        spin = hurdle = shove = 0;
        swing = vault = impact = follow = resultTime = 0;
        secondHit = false;
        nCredits = earned = 0;
        injury = 0;
        patient = attacker = victim = -1;
        treated = timing = false;
        clock = after = freeze = cool = stim = flair = burst = 0;
        phase = Huddle;
        carrier = 0;
        ctrl = side ? 3 : 0;
        committed = passing = banked = bankIntent = late = false;
        call = None;
        hit = -1;
        energy = 1;
        show = 0;
        gain = 0;
        for (int i = 0; i < 7; i++)
        {
            float d = dir();
            m[i] = Man{};
            m[i + 7] = Man{};
            m[i].p = {baseX(i), spot + d * (i == 0 ? -3.4f : i == 3 ? -5.f : -.55f)};
            float xs[] = {0, -11, 11, -3, -1.6f, 1.6f, 5.5f};
            float ys[] = {12, 3, 4, 5, 1, 1, 5};
            m[i + 7].p = {xs[i], limit(spot + d * ys[i], -EndZone+.5f, FieldLength+EndZone-.5f)};
            m[i].id = picks[side][i];
            m[i + 7].id = picks[1 - side][i];
        }
        m[CenterSlot]=m[DeepSlot]=Man{};
        ball = m[0].p;
        z = 1.15f;
    }
    void award(int pts, int cue)
    {
        if (!plays && pts > 0)
        {
            // Count only points actually added. Never advertise points lost to the cap.
            int paid = int(lo(100 - style, pts));
            style += paid;
            if (paid > 0)
            {
                earned += paid;
                highlights.styleEarned += paid;
                if (nCredits == 5)
                {
                    credits[1] = {0, credits[0].points + credits[1].points};
                    for (int j = 1; j < 5; j++)
                        credits[j - 1] = credits[j];
                    nCredits--;
                }
                credits[nCredits++] = {cue, paid};
            }
        }
        show = cue;
        flair = 1.15f;
    }
    void end(int what, int who = -1, bool simulated=false)
    {
        if (!cpuPlays)
        {
            int pts = side ? (what == Touchdown ? 28
                              : banked          ? 22
                              : committed       ? 13
                                                : 0)
                           : (who >= 7       ? 16
                              : what == Pick ? 35
                                             : 6);
            cpuStyle = int(lo(100, cpuStyle + pts));
        }
        phase = Dead;
        clash.wind=0;
        call = what;
        hit = who;
        after = 0;
        // Keep the actual spot. Rounding is only for the score display.
        gain = what == Incomplete ? 0 : yards(limit(distance(ball.y),0,FieldLength)-distance(spot));
        totals[side].yards+=int(gain+(gain<0?-.5f:.5f));
        if (what == Touchdown)
        {
            score[side]++;
            if (!side)
                award(25, 5);
        }
        else if (simulated)
        {
            if (who>=7)
            {
                if (patient<7) m[carrier].down=1.5f;
                m[who].down=patient==who ? 6.f : 1.1f;
                if (side && patient!=who) { ++record.hits; award(who==7+ctrl ? 30 : 14,3); }
            }
            burst=.24f;
        }
        else if (what == Tackle || what == Sack || (what == Safety && who >= 7 && !replayLock))
        {
            impact = who >= 7 ? (m[carrier].v - m[who].v).length() * force[1 - side][m[who].id] : 0;
            if (who == wrap.lead && who >= 7) impact = wrap.hitSpeed;
            confirmImpact();
            // Preserve scripted impacts and lower-body injuries.
            const bool legacy = !collision.padContact;
            const float legImpact=wrap.low && !replayLock ? clash.lowClosing : impact;
            if (!wrap.stopped && (collision.dazed() || (legacy && (legImpact>13 || (legImpact>6 && serial%4==0)))))
            {
                patient = carrier;
                injury = collision.confirmed ? (collision.outCold() ? 2 : 1) : (legImpact > 17 ? 2 : 1);
                int id = m[carrier].id;
                form[side][id] = hi(.68f, form[side][id] - .14f);
            }
            registerInjury();
            freeze = .075f;
            burst = .38f;
            m[carrier].down = 1.5f;
            if (who >= 0)
            {
                m[who].down = 1.1f;
                m[carrier].v = m[carrier].v * .35f + m[who].v * .65f;
            }
            if (wrap.stopped && who == wrap.lead && who >= 7)
            {
                freeze = burst = 0;
                m[carrier].down = m[who].down = 0;
                m[carrier].v = m[who].v = {};
            }
            if (side)
                award(who == ctrl + 7 ? 30 : 14, 3);
        }
        if (what == Pick && side)
            award(36, 4);
        if (what != Pick && what != Safety && what != Touchdown)
        {
            if (returned) call=First;
            else if (distance(spot)+gain*YardMetres+.0001f >= distance(goal) && distance(goal)<FieldLength-.0001f)
                call = First;
            else if (down == 4)
                call = Turnover;
            if (!side && gain > 0)
                award(int(lo(16, gain)), 6);
        }
        finishChain(what,who);
    }
    int reserve(int team) const
    {
        for (int id = 0; id < 10; id++)
        {
            if (out[team][id])
                continue;
            bool used = false;
            for (int starter : picks[team])
                if (id == starter)
                    used = true;
            if (!used)
                return id;
        }
        return -1;
    }
    void advance()
    {
        for (auto &club:wear) for (auto &player:club) for (float &region:player) region=hi(0,region-3);
        for (auto &team:recentLoad)
            for (float &load:team) load=hi(0,load-4.f);
        if (injury >= 2 && !treated)
        {
            const int team=injuryTeam();
            int sub = reserve(team);
            if (sub >= 0)
            {
                out[team][m[patient].id] = injury;
                picks[team][patient%7] = sub;
            }
        }
        if (score[0] >= 7 || score[1] >= 7)
        {
            phase = Final;
            return;
        }
        if (plays > 0)
            plays--;
        if (!plays) highlights.swingReady=false;
        if (cpuPlays > 0)
            cpuPlays--;
        if (call == Touchdown || call == Safety)
        {
            side = 1 - side;
            spot = side ? FieldLength-StartSpot : StartSpot;
            down = 1;
        }
        else if (call == Pick || call == Turnover)
        {
            spot = limit(call == Pick ? ball.y : spot + dir()*gain*YardMetres, 2, FieldLength-2);
            side = 1 - side;
            down = 1;
        }
        else
        {
            spot = limit(spot + dir()*gain*YardMetres, 1, FieldLength-1);
            down = call == First ? 1 : down + 1;
        }
        if (down == 1)
            goal = limit(spot + dir()*Series, 0, FieldLength);
        set();
    }
    #include "ReleaseContact.inl"
    void throwTo(int i, bool bank)
    {
        if (vault || passing || committed || carrier != 0 || (ball.y - spot) * dir() > .1f)
            return;
        const auto pending=wrap;
        if (wrap.lead >= 7)
        {
            if (wrap.limp() || wrap.age > .28f || wrap.help >= 7 || wrap.balance < .14f) return;
            releaseGrip(true);
        }
        from = m[0].p;
        receiver = i;
        passing = true;
        bankIntent = bank;
        banked = false;
        travel = 0;
        wall = m[i].p.x < 0 ? -Boards : Boards;
        duration = .55f;
        for (int j = 0; j < 4; j++)
        {
            aim = route(i, clock + duration);
            if (bank)
                aim.x = 2 * wall - aim.x;
            duration = limit((aim - from).length() / ((bank ? 33.f : 26.f)*(arcade && !replayLock?.83f+.002f*ability(0).throwGrade(m[0].v.length()):1.f)*(1-.001f*wear[side][m[0].id][0])), .25f, 2.3f);
        }
        if (arcade && !replayLock)
        {
            ++totals[side].attempts;
            airChoice=0;
            if (side) ctrl=nearest(destination())-7;
        }
        if (pending.lead>=7) retainRelease(pending);
    }
    #include "Response.inl"
    #include "ContactPhysics.inl"
    void contact(int i)
    {
        Man &runner = m[carrier], &def = m[i];
        if (def.down > 0 || runner.down > 0)
            return;
        float dist = (runner.p - def.p).length();
        if (dist > (def.dodge > 0 ? 1.75f : 1.02f))
            return;
        if (!replayLock)
        {
            if (engaged(i) || block[i].other >= 0 || stumble[i] > 0) return;
            if (wrap.lead < 7)
            {
                // A hurdle beats a low tackle at its apex. A stiff arm
                // defeats an upright tackle but leaves the legs exposed.
                const bool evade = spin > .10f && spin < .49f;
                const bool high = hurdle > .13f && hurdle < .51f;
                const bool stiff = shove > .055f && shove < .395f;
                if ((!side && plays > 0) || (side && cpuPlays && !plays && def.dodge <= 0) ||
                    ((runner.dodge > 0 || evade || stiff) && def.dodge <= 0) ||
                    (high && (def.dodge > 0 || leverage(i) < leverage(carrier))))
                {
                    slip(i, stiff ? .68f : .88f);
                    return;
                }
                if (vault > 0) return;
            }
            latch(i);
            return;
        }
        if ((!side && plays > 0) || (side && cpuPlays && !plays && def.dodge <= 0) ||
            (runner.dodge > 0 && def.dodge <= 0))
        {
            def.down = .88f;
            def.v = (def.p - runner.p).unit() * 6;
            burst = .22f;
            if (!side)
                award(18, 2);
            return;
        }
        ball = runner.p;
        end(distance(ball.y) <= 0 ? Safety : (carrier == 0 && !committed ? Sack : Tackle), i);
    }
    void steer(Man &a, V target, float speed, float dt)
    {
        V delta = target - a.p;
        a.v = a.v + (delta.unit() * lo(speed, delta.length() * 12) - a.v) * lo(1, dt * 11);
    }
    int nearest(V p, int skip = -1) const
    {
        int chosen = 7;
        float best = 999;
        for (int i = 7; i < 14; i++)
            if (i != skip && m[i].down <= 0)
            {
                float dist = (m[i].p - p).length();
                if (dist < best)
                {
                    best = dist;
                    chosen = i;
                }
            }
        return chosen;
    }
    void step(float dt, V stick, int press, int hold)
    {
        if (phase == Final)
            return;
        if (duel.active()) {raceStep(dt,press);return;}
        signalTime=hi(0,signalTime-dt);
        pitchTime=hi(0,pitchTime-dt);
        if (clash.cut>0)
        {
            clash.cut=(press & Snap)?0:hi(0,clash.cut-dt);
            if (!clash.cut) clash.reveal=.27f;
            return;
        }
        if (freeze > 0)
        {
            freeze -= dt;
            return;
        }
        burst = hi(0, burst - dt);
        flair = hi(0, flair - dt);
        resultTime = hi(0, resultTime - dt);
        if (timing)
        {
            meter += dt * .78f;
            trim.x = limit(trim.x + stick.x * dt * .77f, -.31f, .31f);
            trim.y = limit(trim.y + stick.y * dt * .77f, -.31f, .31f);
            if ((press & Juice) || meter >= 1)
            {
                timing = false;
                precision = meter >= 1 ? 0 : accuracy();
                bool perfect = precision >= 77;
                resultTime = 1.45f;
                float &stat = form[0][boostId];
                const float old = stat;
                stat = limit(stat + (perfect ? (precision >= 95 ? .16f : .10f) : -.1f), .62f, 1.25f);
                change = int(mag(stat - old) * 100 + .5f) * (stat < old ? -1 : 1);
                if (perfect)
                {
                    energy = 1;
                    stim = 4;
                    treated = phase == Dead;
                    if (treated && clash.zone>=0)
                    {
                        auto &value=wear[0][boostId][bodyGroup(clash.zone)];
                        value=hi(0,value-24);
                        clash.load=value;
                    }
                }
                award(perfect ? 8 : 0, perfect ? 9 : 13);
                if (phase == Dead)
                    after = .8f;
            }
            return;
        }
        if ((press & Juice) && !swing && !clash.clock && !collision.outCold() && shots && stim <= 0 && (phase != Dead || (injury && !injuryTeam() && !treated)))
        {
            shots--;
            timing = true;
            meter = resultTime = 0;
            trim = {};
            boostId = m[phase==Dead && injury ? patient : side ? 7 + ctrl : carrier].id;
            return;
        }
        if (phase==Live || phase==Dead) stepResponses(dt);
        if (phase==Dead && releaseHit.active()) releaseHit.elapsed+=dt;
        if (phase == Dead)
        {
            after += dt;
            afterContact(dt,press);
            return;
        }
        const bool featured=arcade && !replayLock;
        useStyle(press);
        if (featured && plays && cpuPlays)
        {
            plays=cpuPlays=0;
            highlights.swingReady=false;
            notifyPlay(Cancelled);
        }
        if (featured && phase==Huddle && (press&Audible))
        {
            if (side) defense=(defense+1)%3;
            else hot=!hot;
        }

        if (phase == Huddle)
        {
            if (press & Next)
            {
                if (side)
                    defense = (defense + 1) % 3;
                else
                    play = (play + 1) % 4;
            }
            bool handoff = !side && (press & Handoff);
            if (!(press & Snap) && !handoff)
                return;
            if (handoff)
            {
                carrier = 3;
                ball = m[3].p;
                committed = true;
            }
            phase = Live;
            serial++;
            if (side && cpuStyle >= 100 && !cpuPlays)
            {
                cpuStyle = 0;
                cpuPlays = 3;
            }
            if (featured && plays && cpuPlays)
            {
                plays=cpuPlays=0;
                highlights.swingReady=false;
                notifyPlay(Cancelled);
            }
            if (side)
                play = (serial * 3 + down) % 4;
        }
        clock += dt;
        spin = hi(0, spin - dt);
        shove = hi(0, shove - dt);
        hurdle = hi(0, hurdle - dt);
        if (vault>VaultReturn && vault-dt<=VaultReturn && !side && !passing)
            linkMove(VaultLink,20,10);
        vault = hi(0, vault - dt);
        cool = hi(0, cool - dt);
        stim = hi(0, stim - dt);
        if (side && (press & Switch))
            ctrl = nearest(featured && passing ? destination() : ball, ctrl + 7) - 7;
        if (featured && passing && side)
        {
            if (press&Rally) airChoice=Rally;
            if (press&Swat) airChoice=Swat;
        }
        if (featured && (press&ShoveMove)) bumpRoute();
        if (featured && (press&Pitch)) pitch();
        if (featured && !side && committed && !passing && !taunted && !engaged(carrier) && (press&Taunt))
        {
            taunted=true;
            notifyPlay(Showboat);
            linkMove(FlexLink,13,23);
        }
        int human = side ? ctrl + 7 : carrier;
        chargeStep(dt,press,human);
        if (!side && !passing && cool <= 0 && !m[human].down &&
            (press & (SpinMove | ShoveMove | HurdleMove)))
        {
            if (press & SpinMove) spin = .54f;
            else if (press & ShoveMove) shove = .42f;
            else if (!engaged(human)) hurdle = .62f;
            if (spin || shove || hurdle)
            {
                cool = 1.18f;
                if (spin) m[human].v.x += stick.x * 3.6f;
                if (replayLock) award(3, 2);
            }
        }
        if ((press & Move) && cool <= 0 && !passing && m[human].down <= 0)
        {
            cool = 1.4f;
            m[human].dodge = .38f;
            if (!side && !engaged(human) && mag(ball.x) > Boundary - 2.5f)
            {
                launchX = ball.x;
                vault = VaultSeconds;
                m[human].dodge = .68f;
                m[human].v = {ball.x > 0 ? 12.f : -12.f, 12};
                if (replayLock) award(20, 10);
            }
            else if (!side)
            {
                m[human].v.x = mag(stick.x) > .1f ? stick.x * 12 : ball.x > 0 ? -9 : 9;
                if (replayLock) award(3, 2);
            }
            else
                m[human].v = (ball - m[human].p).unit() * 13;
        }
        if (!side)
        {
            int target = press & LeftPass    ? 1
                         : press & RightPass ? 2
                         : press & BackPass  ? 3
                         : press & SlotPass  ? 6
                                             : 0;
            if (target)
                throwTo(target, (hold | press) & Bank);
        }
        else if (!committed && !passing && !carrier && clock > 1.12f + .21f * (serial % 5))
        {
            int best = 1;
            float space = -100;
            for (int i = 1; i < 7; i++)
            {
                if (!eligible(i))
                    continue;
                V p = route(i, clock + .6f);
                float r = (m[nearest(p)].p - p).length() + .08f * distance(p.y);
                if (r > space)
                {
                    space = r;
                    best = i;
                }
            }
            if (serial % 5 == 0)
                committed = true;
            else
                throwTo(best, serial % 6 == 0);
        }
        Man &run = m[carrier];
        if ((run.p.y - spot) * dir() > 0 && !passing)
            committed = true;
        int returnThreats=0x3f80 & ~motionMask; // slots 7 through 13
        bool sprint = (hold & Boost) && energy > 0 && stick.length() > .1f;
        energy = limit(energy + dt * (sprint ? -.31f : .06f), 0, 1);
        for (int i = 0; i < 14; i++)
        {
            Man &a = m[i];
            stumble[i] = hi(0, stumble[i] - dt);
            block[i].shed = hi(0, block[i].shed - dt);
            a.contact = hi(0, a.contact - dt);
            a.down = hi(0, a.down - dt);
            a.dodge = hi(0, a.dodge - dt);
            if (motionMask & (1<<i)) continue;
            int team = i < 7 ? side : 1 - side;
            float speed = (1-.0014f*wear[team][a.id][2]) * form[team][a.id] * pace[team][a.id] *
                          ((!team && plays)               ? 1.25f
                           : (team && cpuPlays && !plays) ? 1.13f
                                                          : 1);
            if (a.down > 0)
            {
                a.v = a.v * (1 - 5 * dt);
                continue;
            }
            if (engaged(i) && i >= 7)
            {
                // A defender can rotate around the runner without dragging
                // the whole group in the same direction.
                const V arm=i==wrap.help ? wrap.support : wrap.normal;
                a.v=wrap.velocity+V{arm.y,-arm.x}*(wrap.orbit*(i==wrap.help?.72f:.66f));
                continue;
            }
            if (!replayLock && i >= 7 && a.dodge > 0 && a.dodge <= dt && !passing &&
                (run.p - a.p).length() > 1.75f)
            {
                a.down = .51f;
                a.v = a.v * .78f;
                detach(i, .25f);
                continue;
            }
            // A committed defender cannot steer a missed dive back onto
            // the carrier. Blocks, engagements and airborne passes take priority.
            if (featured && i>=7 && i!=human)
            {
                if (a.dodge>0) continue;
                if (!passing && !vault && wrap.lead<7 && block[i].other<0 && stumble[i]<=0)
                {
                    const V line=tackleLine(run,a,0,dir());
                    bool screened=false;
                    if(returned && line.length()>.9f)
                        for(int k=0;k<7;++k)screened|=screensLane(k,i);
                    if (!screened && line.length()>.9f)
                    {
                        a.dodge=.38f;
                        a.v=line*limit(11.5f*speed,9.f,13.f);
                        continue;
                    }
                }
            }
            if (i == human && (!passing || side) && (!side || stick.length() > .04f || a.dodge > 0))
            {
                float top = (sprint ? 10.8f : 8.3f) * speed * (stim > 0 ? 1.22f : 1);
                if (!side && signal==Showboat && signalTime>.45f) top*=.77f;
                if (a.dodge < .2f)
                    a.v = a.v + (stick * top - a.v) * lo(1, dt * 14);
            }
            else if (i < 7)
            {
                if (i == carrier)
                {
                    if (side && committed)
                    {
                        V target = {limit(a.p.x + ((serial % 2) ? 2.f : -2.f), -11, 11), -5};
                        // CPU breaks into a sprint with a limited cut when a pursuer closes in.
                        int nearId = nearest(a.p);
                        auto gap = m[nearId].p - a.p;
                        if (!plays && gap.length() < 2.45f && cool <= 0 && serial % 3 != 0)
                        {
                            a.dodge = .31f;
                            cool = 2.15f;
                            a.v = {gap.x > 0 ? -9.f : 9.f, -8.f};
                        }
                        else if (a.dodge < .19f)
                            steer(a, target, 10.3f * speed, dt);
                    }
                    else
                        steer(a, {baseX(0), spot - 4 * float(dir())}, 3, dt);
                }
                else if (returned && committed && !passing && !replayLock)
                {
                    if(block[i].other>=0)continue;
                    V screen;
                    const int threat=returnAssignment(i,returnThreats,dir(),screen);
                    if(threat>=0) returnThreats&=~(1<<threat);
                    steer(a,screen,9.3f*speed,dt);
                }
                else if (eligible(i) && !committed)
                    steer(a, route(i, clock + .11f), 9.6f * speed, dt);
                else if (!committed && i >= 4)
                    steer(a, m[i + 7].p + V{0, -.75f * dir()}, 6.4f * speed, dt);
                else
                    steer(a, m[nearest(a.p)].p, 6.8f * speed, dt);
            }
            else
            {
                int slot = i - 7;
                bool blitz = slot == 4 || slot == 5 || (side && defense == 1 && slot == 3);
                V target = run.p + run.v * .24f;
                if (committed && slot == 0 && (a.p - run.p).length() > 4)
                    target = run.p + run.v * .42f;
                if (!replayLock && committed && !passing)
                {
                    // Pursue the near hip. Keep a safety outside the fastest
                    // chaser's lane so the first cut doesn't beat both.
                    const float yards = (a.p - run.p).length();
                    const float lead = limit(.08f * yards, .06f, slot == 0 ? .47f : .30f);
                    const float offset = slot == 0 ? .33f : .16f;
                    target = run.p + run.v * lead +
                        V{(a.p.x > run.p.x ? 1.f : -1.f) * lo(yards, 1.f) * offset, 0};
                    if (wrap.lead >= 7)
                    {
                        if (wrap.help < 7) target = run.p - wrap.normal * .45f;
                        else target = run.p + (a.p - run.p).unit() * 1.44f;
                    }
                }
                float top = side ? 7.95f : 9.15f;
                if (passing)
                {
                    V landing = route(receiver, clock + duration - travel);
                    if (featured && side && i==7+ctrl && airChoice)
                    {
                        target=destination();
                        top=7.1f+.016f*ability(i).cover;
                    }
                    else if (slot == 0)
                    {
                        // Safety guards the deep lane instead of piling onto the landing point.
                        target = {landing.x * .83f, limit(landing.y + dir() * 6.5f, -EndZone+.5f, FieldLength+EndZone-.5f)};
                        top = side ? 8.6f : 9.4f;
                    }
                    else if (slot == receiver)
                    {
                        target = landing + V{0, dir() * (bankIntent ? 1.45f : .72f)};
                        top = side ? 7.25f : 8.25f;
                    }
                    else
                    {
                        target = landing + V{slot % 2 ? 2.8f : -2.8f, dir() * 2.0f};
                        top = 6;
                    }
                }
                else if (!committed && !blitz)
                {
                    if (slot == 0)
                        target = {run.p.x * .4f, spot + dir() * 13.f};
                    else if (side && defense == 2)
                        target = {baseX(slot), spot + dir() * 7.f};
                    else
                        target = m[slot].p + V{0, dir() * 2.4f};
                    if (!replayLock && slot && mag(m[slot].p.x) < 10 && !(side && defense == 2))
                    {
                        target.x += .105f * m[slot].v.x;
                        target.y -= dir() * limit(.12f * clock, 0.f, .42f);
                    }
                    top = 7.1f;
                }
                if (a.dodge < .24f)
                    steer(a, target, top * speed, dt);
            }
        }
        for (auto &a : m)
        {
            a.p = a.p + a.v * dt;
            if (&a == &run && vault > 0 && !passing)
            {
                // Jump across the apron, plant a foot on the boards, then land in bounds.
                float f = 1 - vault / VaultSeconds, edge = Boards - .5f;
                float lateral = f < .40f ? mag(launchX) + (edge - mag(launchX)) * f / .40f
                                         : edge - (f - .40f) * (edge - Boundary + 2.5f) / .6f;
                a.p.x = launchX > 0 ? lateral : -lateral;
                a.v.y = 10.5f * dir();
                a.v.x = (launchX > 0 ? 1.f : -1.f) * (f < .40f ? 14.f : -14.f);
            }
        }
        for (int i = 0; i < 14; i++)
            for (int j = i + 1; j < 14; j++)
            {
                Man &a = m[i], &b = m[j];
                if ((motionMask & ((1<<i)|(1<<j))) || a.down || b.down || (i == carrier && j >= 7) ||
                    block[i].other == j || (engaged(i) && engaged(j)))
                    continue;
                V gap = b.p - a.p;
                float dist = gap.length();
                if (dist > .93f)
                    continue;
                V push = gap.unit() * ((.94f - dist) * .5f);
                a.p = a.p - push;
                b.p = b.p + push;
                if (!replayLock && i < 7 && j >= 7 && (committed || i == 4 || i == 5))
                    punch(i, j);
                if (replayLock && i < 7 && j >= 7 && (committed || i == 4 || i == 5) && clock < (2.5f * force[side][a.id]))
                {
                    b.v = b.v * .36f;
                    a.contact = b.contact = .14f;
                }
            }
        if (!replayLock) resolveBlocks(dt);
        // Collision separation must not push someone through the boards.
        for (auto &a : m)
        {
            a.p.x = limit(a.p.x, -Boards + .5f, Boards - .5f);
            a.p.y = limit(a.p.y, -EndZone, FieldLength+EndZone);
        }
        stepRelease(dt);
        if (passing)
        {
            travel += dt;
            float f = lo(1, travel / duration);
            ball = from + (aim - from) * f;
            z = 1.55f + f * (1 - f) * lo(16, 4 + duration * 6);
            if (bankIntent && mag(ball.x) >= Boards)
            {
                ball.x = 2 * wall - ball.x;
                if (!banked)
                {
                    banked = true;
                    show = 11;
                    flair = .56f;
                }
            }
            if (f >= 1)
            {
                if (featured) {contestPass();return;}
                passing = false;
                int n = nearest(ball);
                float reach = (m[receiver].p - ball).length();
                if ((!plays || side) && (m[n].p - ball).length() < (side ? .65f : .86f) &&
                    reach > (side ? .52f : .20f))
                {
                    end(Pick, n);
                    return;
                }
                if (reach > 2.25f && !(!side && plays))
                {
                    end(Incomplete);
                    return;
                }
                detach(receiver, 0);
                carrier = receiver;
                committed = true;
                if (!side)
                {
                    if (replayLock) award(banked ? 35 : 13, banked ? 1 : 12);
                    else linkMove(banked ? BankLink : CatchLink,banked ? 35 : 13,banked ? 1 : 12);
                }
                if (side && plays)
                    m[carrier].dodge = 0;
            }
        }
        if (!passing)
        {
            ball = m[carrier].p;
            z = 1.22f;
            if (!vault && mag(ball.x) >= Boundary)
            {
                end(distance(ball.y) <= 0 ? Safety : Out);
                return;
            }
            if (!solvingPair && distance(ball.y) >= FieldLength && mag(ball.x) < Boundary)
            {
                end(Touchdown);
                return;
            }
            if (wrap.lead >= 7)
            {
                // A pocket hit can force a strip even before a scramble. A
                // routine sack still resolves without a button contest.
                const float risk=ability(carrier).stripRisk(wrap.hitSpeed,ability(wrap.lead),carrier==0);
                if (featured && !disputed && (committed || (carrier==0 && risk>14.3f)) && wrap.help<7 &&
                    (!wrap.crush || carrier==0) && wrap.age>=.085f &&
                    (wrap.balance>.14f || carrier==0) && (!wrap.low || carrier==0) && (taunted || wrap.hitSpeed>5.f))
                {
                    disputed=true;
                    race((taunted || risk>14.3f)?Loose:WrapFight,carrier,wrap.lead);
                    return;
                }
                sustain(dt, side ? committed : sprint);
                if (phase != Live) return;
                ball = m[carrier].p;
            }
            for (int i = 7; i < 14 && phase == Live; i++)
            {
                if (((side && plays) || (!side && cpuPlays && !plays)) && m[i].down <= 0 &&
                    (m[i].p - ball).length() < 2.2f)
                {
                    // Overdrive can finish a tackle without entering latch().
                    if (!replayLock && wrap.lead<0)
                    {
                        const V axis=(m[i].p-ball).unit();
                        const float speed=(m[carrier].v-m[i].v).length();
                        padHit(i,axis,axis*-1,limit(speed*.06f,.12f,1.f),
                               limit(speed*.05f,.12f,1.f),m[i].dodge>0);
                    }
                    end(Tackle, i);
                    break;
                }
                if (i!=openDefender && !solvingPair) contact(i);
            }
        }
        if (phase == Live && clock > 18)
            end(passing ? Incomplete : Timeout);
    }
};
} // namespace Yard
