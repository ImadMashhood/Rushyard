#pragma once
#include "Drive.h"

// All views run the same simulation. Only stage the initial spacing and pursuit.
namespace RushLens
{
constexpr int Count=3, Frames=144;
inline int Target(int Scene) { return Scene==0?1:Scene==1?3:2; }
inline void Step(Yard::Drive& G,int Scene,int Frame)
{
    const int T=Target(Scene);
    if (!Frame)
    {
        G.spot=32; G.set(); G.phase=Yard::Live; G.play=Scene==0?3:Scene==1?0:1;
        G.serial=3; G.clock=Scene==2?1.05f:.60f;
        G.m[0].p=G.ball={0,29}; G.m[0].v={0,-1.2f};
        G.m[T].p=G.route(T,G.clock);
        for(int J=0;J<14;++J)
            if(J!=0 && J!=T) G.m[J].p={float(J-7)*2,10};
        if (Scene==2)
        {
            G.m[11].p=G.ball+Yard::V{.95f,3.85f};
            G.m[11].v={0,-8};
            G.force[1][G.m[11].id]=.72f;
        }
    }
    int Input=0;
    if (G.phase==Yard::Live && !G.committed && !G.passing &&
        (Scene==2 ? G.wrap.lead>=7 : Frame==26))
        Input=T==1?Yard::LeftPass:T==2?Yard::RightPass:Yard::BackPass;
    if (G.passing && G.travel<.02f)
    {
        G.m[T+7].p=G.aim+(Scene==0?Yard::V{7.1f,3.6f}:Scene==1?Yard::V{-.9f,8.3f}:Yard::V{-8.3f,7.3f});
        G.m[T+7].v={};
    }
    G.step(1.f/60,G.committed?Yard::V{Scene==1?.25f:-.12f,1}:Yard::V{.18f,-.32f},Input,0);
}
}
