#pragma once
#include "Drive.h"

namespace Yard
{
// Solo defense only. Decisions use what the runner could see earlier,
// never the defender's input or the direction of a pending dive.
struct RunnerRead
{
    // Difficulty tuning at 60 Hz. More delay makes the CPU easier to tackle.
    // When difficulty presets are added, vary this value per difficulty.
    static constexpr int ReactionTicks=20; // ~333 ms
    struct Look { V gap, relative; bool launched; };
    Look history[ReactionTicks+1]{};
    int tick=0, ready=0;
    enum Move { Run, Juke, Spin, Hurdle };
    struct Choice { Move move=Run; float side=0; int seen=-1; };

    Choice step(const Man& runner,const Man& defender,int rep,bool free,bool launched=false)
    {
        const int now=tick++;
        constexpr int size=ReactionTicks+1;
        history[now%size]={defender.p-runner.p,defender.v-runner.v,launched};
        if (now<ReactionTicks || now<ready || !free || runner.p.y>FieldLength-1.5f) return {};
        // A visible low launch is easier to read than a change of line.
        // Even this reflex sees a pose from ten ticks ago, never a click.
        const auto& low=history[(now-10)%size];
        if (low.launched && runner.v.y>3.2f)
        {
            const auto d=low.gap, u=low.relative;
            const float t=-(d.x*u.x+d.y*u.y)/hi(1.f,u.x*u.x+u.y*u.y);
            if (d.y>0 && t>.29f && t<.67f && (d+u*t).length()<1.12f)
            {
                ready=now+72;
                return {Hurdle,rep%2 ? 1.f : -1.f,now-10};
            }
        }
        const int seen=now-ReactionTicks;
        const auto& look=history[seen%size];
        const V gap=look.gap, v=look.relative;
        const float speed2=v.x*v.x+v.y*v.y;
        if (speed2<4.f || gap.y<-.6f) return {};
        const float time=-(gap.x*v.x+gap.y*v.y)/speed2;
        const V miss=gap+v*time;
        // A square approach leaves space to cut. A glancing angle
        // favors rolling off a shoulder. Vary close calls across reps.
        const bool shoulder=mag(miss.x)>.58f || mag(v.x)>3.4f;
        const bool spin=shoulder ? rep%4!=3 : rep%4==2;
        const float window=(spin?.49f:.53f)+.02f*(rep%3-1);
        if (time<.06f || time>window || miss.length()>1.85f) return {};
        const float lane=mag(miss.x)>.17f ? miss.x : gap.x;
        float side=mag(lane)>.12f ? (lane>0 ? -1.f : 1.f) : (rep%2 ? -1.f : 1.f);
        if (mag(runner.p.x)>Sideline-2.6f) side=runner.p.x>0 ? -1.f : 1.f;
        // Finish the move and take several strides before another read.
        ready=now+72;
        return {spin ? Spin : Juke,side,seen};
    }
};
}
