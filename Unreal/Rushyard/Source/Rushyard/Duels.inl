// All indices in a race are team indices. The play freezes on the contested
// sample, so frame rate and hit slow-down never change the tap window.
enum Contest { Free, HighBall, WrapFight, Loose };
enum Signal { Quiet, Secured, Breakup, ReturnPick, Broken, Wrapped, Recovered,
              Stripped, Pitched, NoOutlet, Cancelled, Showboat, MissedPick, Jammed, Beaten };
struct Race
{
    int kind=Free, actor[2]{}, rating[2]{}, taps[2]{};
    float fill[2]{}, elapsed=0, next=.29f, last=-1;
    bool active() const {return kind!=Free;}
} duel;
struct Totals
{
    int attempts=0, completions=0, interceptions=0, swats=0, wins=0, yards=0, pitches=0, takeaways=0;
} totals[2];
Skill skill[2][10]{};
bool arcade=false, returned=false, disputed=false, taunted=false, hot=false;
int airChoice=0, signal=Quiet, pitchFrom=-1;
float signalTime=0, pitchTime=0;
V pitchStart{};
const Skill& ability(int i) const {return skill[Yard::offense(i)?side:1-side][m[i].id];}
V destination() const {return {bankIntent?2*wall-aim.x:aim.x,aim.y};}
void notifyPlay(int cue)
{
    signal=cue;
    signalTime=1.18f;
}
void race(int kind,int challenger,int defender)
{
    duel={};
    duel.kind=kind;
    duel.actor[side]=challenger;
    duel.actor[1-side]=defender;
    for (int t=0;t<2;++t)
    {
        int i=duel.actor[t];
        const auto& s=ability(i);
        float value;
        if (kind==HighBall)
            value=(t==side?.67f*s.hands+.19f*s.jump+.14f*ability(0).pass:.59f*s.cover+.25f*s.hands+.16f*s.jump)
                  -5*(m[i].p-ball).length();
        else if (kind==Loose)
            value=.52f*s.hands+.48f*(t==side?(i==0?s.pocket:s.secure):.6f*s.tackle+.4f*s.impact);
        else
            value=.72f*(t==side?s.secure:s.tackle)+21.f*leverage(i);
        const float boost=(t?cpuPlays:plays)?13.f:0;
        duel.rating[t]=int(limit(value*form[t][m[i].id]+boost,35,99));
    }
}
void receiveBall()
{
    passing=false;
    ++totals[side].completions;
    detach(receiver,0);
    carrier=receiver;
    committed=true;
    ball=m[carrier].p;
    z=1.22f;
    if (!side) linkMove(banked?BankLink:CatchLink,banked?35:13,banked?1:12);
    if (side && plays) m[carrier].dodge=0;
}
void runBack(int winner,bool interception)
{
    // Keep the live players at their world locations. Exchange the two
    // seven-slot groups once so pursuit, fatigue and substitutions still use
    // each player's own club. A return ends with a fresh series.
    ++totals[1-side].takeaways;
    if (interception) ++totals[1-side].interceptions;
    if (side)
    {
        ++highlights.stops;
        if (highlights.swingReady && score[1]>0)
        {
            --score[1]; ++highlights.steals; highlights.swingReady=false; chain.stolen=true;
        }
        linkMove(interception?PickLink:StopLink,36,interception?4:18);
    }
    else if (!cpuPlays) cpuStyle=int(lo(100,cpuStyle+35));
    for (int j=0;j<7;++j)
    {
        const Man original=m[j];
        m[j]=m[7+j]; m[7+j]=original;
    }
    resetContacts();
    clash={};
    side=1-side;
    carrier=winner-7;
    ball=m[carrier].p;
    ctrl=nearest(ball)-7;
    z=1.22f;
    passing=bankIntent=banked=false;
    committed=returned=disputed=true;
    spin=hurdle=shove=vault=stim=cool=pitchTime=0;
    pitchFrom=-1;
    spot=limit(ball.y,0,FieldLength);
    goal=limit(spot+dir()*Series,0,FieldLength);
    down=1;
    clock=0;
    notifyPlay(interception?ReturnPick:Stripped);
    if (distance(ball.y)<=0)
    {
        ball.y=spot=side?FieldLength-StartSpot:StartSpot;
        goal=limit(spot+dir()*Series,0,FieldLength);
        end(First);
    }
}
void deflect()
{
    passing=false;
    ++totals[1-side].swats;
    if (side) linkMove(SwatLink,16,21);
    notifyPlay(Breakup);
    end(Incomplete);
}
void contestPass()
{
    const int n=side && airChoice ? 7+ctrl : nearest(ball);
    const float reach=(m[receiver].p-ball).length(), gap=(m[n].p-ball).length();
    const auto& s=ability(n);
    const bool ready=m[n].down<=0 && mag(m[n].p.x)<Boundary;
    const bool pick=side ? airChoice==Rally : (s.cover>=76 || gap<.88f || serial%3!=0);
    const bool swat=side ? airChoice==Swat : !pick;
    const bool reachable=reach<1.42f+.009f*ability(receiver).hands+.006f*(ability(receiver).jump-75) && m[receiver].down<=0;
    if (ready && swat && gap<1.18f+.010f*s.cover) {deflect(); return;}
    if (ready && pick && gap<.71f+.009f*s.cover)
    {
        if (!reachable || gap+.98f<reach) {runBack(n,true); return;}
        race(HighBall,receiver,n);
        return;
    }
    if (ready && !airChoice && side && gap<.62f && reach>.5f) {deflect();return;}
    if (!reachable) {passing=false; end(Incomplete);return;}
    if (side && pick) {stumble[n]=.38f; m[n].v=m[n].v*.4f; notifyPlay(MissedPick);}
    receiveBall();
}
static float perTap(int rating) {return .078f+.00094f*rating;}
void raceStep(float dt,int press)
{
    auto& r=duel;
    r.elapsed+=dt;
    const bool taps[2]={(press&Rally)!=0 && r.elapsed-r.last>=.062f,r.elapsed>=r.next};
    for (int t=0;t<2;++t)
    {
        if (!taps[t]) continue;
        if (t) r.next+=.168f+.009f*((serial+3*r.taps[t])%5);
        else r.last=r.elapsed;
        r.fill[t]=lo(1,r.fill[t]+perTap(r.rating[t]));
        ++r.taps[t];
    }
    if (r.elapsed<1.78f && r.fill[0]<1 && r.fill[1]<1) return;
    const int winner=r.fill[0]==r.fill[1]?side:(r.fill[0]>r.fill[1]?0:1);
    ++totals[winner].wins;
    const int kind=r.kind, defender=r.actor[1-side];
    r.kind=Free;
    if (kind==HighBall)
    {
        if (winner==side) {receiveBall();notifyPlay(Secured);}
        else runBack(defender,true);
    }
    else if (kind==Loose)
    {
        if (winner!=side) runBack(defender,false);
        else {releaseGrip(false);notifyPlay(Recovered);}
    }
    else if (winner==side)
    {
        releaseGrip(false);
        notifyPlay(Broken);
    }
    else
    {
        // Let the existing two-body fall run to the whistle.
        wrap.balance=0;
        spin=shove=m[carrier].dodge=0;
        notifyPlay(Wrapped);
    }
}
void bumpRoute()
{
    if (!side || committed || cool>0 || energy<.14f) return;
    const int n=7+ctrl;
    if (m[n].down>0 || block[n].other>=0 || stumble[n]>0) return;
    int target=-1;
    float range=1.76f;
    for (int i=1;i<7;++i)
    {
        const float gap=(m[i].p-m[n].p).length();
        if (eligible(i) && !m[i].down && gap<range) {range=gap;target=i;}
    }
    cool=1.05f;
    energy-=.14f;
    if (target<0)
    {
        m[n].v=m[n].v*.33f;
        stumble[n]=.29f;
        notifyPlay(Beaten);
        return;
    }
    const V axis=(m[target].p-m[n].p).unit();
    const float strength=limit(.52f+.007f*(ability(n).cover-ability(target).hands)+.48f*(leverage(n)-leverage(target)),.25f,.91f);
    m[n].contact=m[target].contact=.2f;
    m[target].v=m[target].v*(1-strength)+axis*(strength*6);
    m[n].v=m[n].v*.47f-axis;
    react(target,axis,false,strength);
    react(n,axis*-1,false,.28f);
    notifyPlay(Jammed);
}
void pitch()
{
    if (side || !committed || passing || wrap.lead>=7 || vault>0 || pitchTime>0) return;
    int n=-1;
    float best=10;
    for (int i=0;i<7;++i)
    {
        const V offset=m[i].p-ball;
        if (i==carrier || m[i].down>0 || offset.y*dir()>-.25f || mag(m[i].p.x)>=Boundary || block[i].other>=0) continue;
        if (offset.length()<best) {best=offset.length();n=i;}
    }
    if (n<0) {notifyPlay(NoOutlet);return;}
    ++totals[side].pitches;
    pitchStart=ball;
    pitchTime=.22f;
    pitchFrom=carrier;
    carrier=n;
    ball=m[n].p;
    spin=hurdle=shove=0;
    notifyPlay(Pitched);
    linkMove(PitchLink,11,22);
}
