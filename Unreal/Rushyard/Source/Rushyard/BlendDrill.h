#pragma once
#include "Drive.h"
// Reproducible contact drill. Cut to a new setup every 84 simulation ticks.
namespace RushDrill
{
constexpr int Length=84;
constexpr int Count=4;
inline void Step(Yard::Drive& G,int Scene,int Frame)
{
    if (!Frame)
    {
        G.spot=32; G.set(); G.phase=Yard::Live; G.play=2; G.serial=3; G.clock=.6f;
        G.m[0].p=G.ball={0,29}; G.m[0].v={0,-1.2f};
        G.m[2].p=G.route(2,G.clock);
        for(int J=0;J<14;++J)
            if(J!=0 && J!=2) G.m[J].p={float(J-7)*2,56};
        if (Scene==1 || Scene==2)
        {
            G.m[11].p=G.ball+(Scene==1? Yard::V{.95f,3.85f}:Yard::V{-1.45f,4.35f});
            G.m[11].v={0,-8};
            G.force[1][G.m[11].id]=Scene==1?.72f:1.27f;
        }
    }
    int Input=0;
    if (!G.passing && !G.committed && G.phase==Yard::Live)
    {
        if ((Scene==0 && Frame==23) || (Scene==3 && Frame==1) ||
            (Scene==1 && G.wrap.lead>=7) || (Scene==2 && G.wrap.age>.15f))
            Input=Yard::RightPass;
    }
    if (Scene==3 && Frame==2)
    {
        G.m[9].p=G.aim+Yard::V{.16f,6.5f};
        G.m[9].v={};
    }
    G.step(1.f/60,Scene==3?Yard::V{0,1}:Yard::V{.18f,-.32f},Input,0);
}
}
