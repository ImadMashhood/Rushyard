#pragma once
#include "PassPractice.h"

namespace Yard::Selection
{
// Anchor to the contest itself. A tipped pass immediately rebases meet, so
// on its first tick use the new landing point until the first pursuit read.
inline V target(const Drive& g,const PassPractice& p,bool spilled,V spill)
{
    if(spilled)return spill;
    if(p.phase==PassPractice::Ready)return {0,g.spot};
    if(g.passing && p.airborne)
        return p.loose && p.left(g)<=0 ? g.aim : p.meet;
    return g.m[g.carrier].p;
}

// A block limits movement, not selection. Keep cycling in roster
// order even when the ball, coverage assignments or proximity change.
inline int cycle(const Drive& g,int current,bool defensive,unsigned unavailable)
{
    const int count=lineupSize();
    for(int step=1;step<=count;++step)
    {
        const int j=(current+step+count)%count;
        if(defense(j)==defensive && !(unavailable&(1u<<j)) && g.m[j].down<=0)return j;
    }
    return current;
}

// Resolve ties by slot, independent of receiver group, player ID or the
// current controller assignment. Do not release a player for an empty slot.
inline int closest(const Drive& g,V focus,int current,bool defensive,unsigned unavailable,bool includeCurrent=false)
{
    int result=current;
    float best=1.e12f;
    for(int j=0;j<lineupSize();++j)
    {
        if((j==current && !includeCurrent) || defense(j)!=defensive || (unavailable&(1u<<j)) ||
           g.m[j].down>0 || g.block[j].other>=0)continue;
        const auto gap=g.m[j].p-focus;
        const float square=gap.x*gap.x+gap.y*gap.y;
        if(square<best){best=square;result=j;}
    }
    return result;
}
}
