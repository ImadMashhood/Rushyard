// One chain per snap. Links describe what happened, never the input itself.
enum Link { CatchLink, BankLink, VaultLink, CutLink, SpinLink, ArmLink, HurdleLink,
            HitLink, LossLink, PickLink, StopLink, FinishLink, TruckLink, SwatLink, PitchLink, FlexLink };
struct Chain
{
    unsigned seen=0;
    int count=0, links[4]{}, bonus=0;
    bool collected=false, stolen=false;
} chain;
struct Highlights
{
    int best=0, combos=0, stops=0, steals=0, doubles=0, styleEarned=0;
    bool stored=false, swingReady=false;
} highlights;
int tourRound=-1;
void linkMove(Link move, int points, int cue)
{
    if (plays || replayLock || chain.collected || (chain.seen & (1u<<move))) return;
    chain.seen|=1u<<move;
    if (chain.count<4) chain.links[chain.count++]=move;
    if (points) award(points,cue);
}
void beatDefender()
{
    if (side || plays) return;
    if (replayLock) { award(18,2); return; }
    if (clash.truck && clash.message>0) linkMove(TruckLink,24,20);
    else if (spin>0) linkMove(SpinLink,18,2);
    else if (shove>0) linkMove(ArmLink,18,2);
    else if (hurdle>0) linkMove(HurdleLink,18,2);
    else linkMove(CutLink,18,2);
}
void finishChain(int what, int who)
{
    if (replayLock) return;
    const bool takeaway=side && (what==Pick || what==Safety || call==Turnover);
    if (takeaway) ++highlights.stops;
    if (highlights.swingReady && ((!side && what==Touchdown) || takeaway) && score[1]>0)
    {
        --score[1];
        highlights.swingReady=false;
        chain.stolen=true;
        ++highlights.steals;
    }
    if (plays) return;
    if (side)
    {
        if (what==Pick) linkMove(PickLink,0,0);
        else if (who>=7 && (what==Tackle || what==Sack || what==Safety))
        {
            linkMove(HitLink,0,0);
            if (gain<0 || what==Sack) linkMove(LossLink,0,0);
        }
        if (takeaway) linkMove(StopLink,tourRound==1 ? 25 : 0,18);
    }
    else
    {
        if (what==Pick || what==Incomplete || what==Safety || call==Turnover || what==Timeout) return;
        if (what==Touchdown || call==First) linkMove(FinishLink,0,0);
        else if (gain<5) return;
    }
    if (chain.count<2) return;
    chain.collected=true;
    ++highlights.combos;
    if (chain.count>highlights.best) highlights.best=chain.count;
    const int before=earned;
    award(12*(chain.count-1),15);
    chain.bonus=earned-before;
}
void useStyle(int press)
{
    if (plays) return;
    if ((press & StorePower) && !highlights.stored && style>=100)
    {
        highlights.stored=true;
        style=0;
        award(0,16);
        return;
    }
    if (!(press & Power) || (!highlights.stored && style<100)) return;
    highlights.swingReady=highlights.stored && style>=100;
    if (highlights.swingReady) ++highlights.doubles;
    if (!highlights.stored || highlights.swingReady) style=0;
    highlights.stored=false;
    if (phase==Huddle) nCredits=earned=0;
    plays=3;
    award(0,highlights.swingReady?17:8);
}
