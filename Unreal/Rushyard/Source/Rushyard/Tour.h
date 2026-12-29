#pragma once

namespace Yard
{
// One three-game route per club. Replays can improve individual results.
// Medal bits are always a subset of cleared stops.
struct Tour
{
    int wins=0, medals=0, best=0, guest=-1;
    int kit=0;
    int maxKit() const { return stars()==6 ? 2 : wins==7 ? 1 : 0; }
    void cycleKit() { kit=(kit+1)%(1+maxKit()); }
    static int rival(int home,int stage) { return (home+stage+1)%4; }
    bool cleared(int stage) const { return (wins & (1<<stage))!=0; }
    bool unlocked(int stage) const { return stage>=0 && stage<3 && (!stage || cleared(stage-1)); }
    int next() const { return !cleared(0)?0:!cleared(1)?1:2; }
    int stars() const
    {
        int n=0;
        for(int k=0;k<3;++k) n+=((wins>>k)&1)+((medals>>k)&1);
        return n;
    }
    bool valid() const
    {
        return (wins==0 || wins==1 || wins==3 || wins==7) && (medals & ~wins)==0 &&
            best>=0 && best<=4 && guest>=-1 && guest<3 && (guest<0 || cleared(guest)) &&
            (kit>=0 && kit<=maxKit());
    }
    void cycleGuest(int stage)
    {
        do { guest=(guest+2)%4-1; } while (guest>=0 && (guest==stage || !cleared(guest)));
    }
    void finish(int stage,bool win,bool bonus,int chain)
    {
        if (!unlocked(stage)) return;
        const int prior=maxKit();
        if (chain>best) best=chain;
        if (!win) return;
        const bool first=!cleared(stage);
        wins|=1<<stage;
        if (bonus) medals|=1<<stage;
        if (first) guest=stage;
        if (maxKit()>prior) kit=maxKit();
    }
};
}
