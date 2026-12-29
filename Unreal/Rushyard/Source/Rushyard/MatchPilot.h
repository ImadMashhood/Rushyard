#pragma once
#include "Drive.h"
namespace Yard {
// Deterministic controller for match replays. It can only send normal input.
// No edits to score, locations, possession, eligibility or CPU state.
inline void playInput(Drive& g,V& stick,int& tap,int& hold,int seed=0)
{
    tap=0; hold=Boost; stick={};
    const int sequence=g.serial+seed;
    if (g.phase==Huddle)
    {
        if (g.style>=100) tap|=Power;
        if (sequence%3) tap|=Next;
        if (sequence%6==3 && !g.side) tap|=Audible;
        tap|=(!g.side && sequence%7==4)?Handoff:Snap;
    }
    else if (g.phase==Dead)
    {
        if (g.after>.75f || g.clash.cut>0) tap|=Snap;
    }
    else if (g.duel.active())
    {
        int cadence=9+(sequence+seed)%6;
        int frame=int(g.duel.elapsed*60+.5f);
        if (frame>=14 && (frame-14)%cadence==0) tap|=Rally;
    }
    else if (g.side)
    {
        if (g.passing && !g.airChoice && g.travel>=.14f) tap|=(sequence%3==0)?Swat:Rally;
        if (!g.passing && g.committed)
        {
            const V gap=g.ball-g.m[7+g.ctrl].p;
            if (gap.length()>7 && g.nearest(g.ball)!=7+g.ctrl) tap|=Switch;
            else stick=gap.unit();
        }
    }
    else if (!g.committed && !g.passing)
    {
        if (g.clock>.70f+.18f*(sequence%6))
        {
            constexpr int Throws[]={LeftPass,RightPass,SlotPass,BackPass};
            tap|=Throws[(sequence/2+sequence)%4];
            if (sequence%5==3) hold|=Bank;
        }
    }
    else if (g.committed)
    {
        stick=V{limit(-g.ball.x*.066f,-.42f,.42f),1}.unit();
        if (!g.taunted && sequence%5==0) tap|=Taunt;
        if (sequence%11==6 && g.pitchFrom<0 && g.clock>2.2f) tap|=Pitch;
        if (g.cool<=0 && (g.ball-g.m[g.nearest(g.ball)].p).length()<2.6f && sequence%3==2) tap|=SpinMove;
    }
}
inline void playTick(Drive& g,int seed=0)
{
    int tap,hold;
    V stick;
    playInput(g,stick,tap,hold,seed);
    g.step(1.f/60,stick,tap,hold);
}
}
