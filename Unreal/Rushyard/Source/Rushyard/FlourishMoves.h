#pragma once
#include "ExpressionCapture.h"

namespace Yard::Emotion
{
inline const char* flourishName(int id)
{
    return id>=0 && id<9 ? Capture::RunTitles[id] : "";
}

// The control rig owns steering and foot support. The football film owns
// the moving shoulders and arm angles, sampled on its own continuous clock.
inline Pose flourish(int id,const Context& c)
{
    Pose p{};
    if(id<0 || id>=9 || !(c.t>0 && c.t<1))return p;
    const float t=c.t, phase=6.2831853f*c.stride;
    const float hand=Capture::easeTrack(t/.22f)*Capture::easeTrack((1-t)/.23f);
    const float pace=Capture::easeTrack((c.speed-1.7f)/5.9f);
    const float drive=hand*(.68f+.29f*pace)*Capture::clampTrack(.67f+.30f*c.energy,.74f,1);
    const float steer=Capture::clampTrack(c.turn,-1,1);
    const float gait=std::cos(phase), lift=std::sin(phase);
    p.arm[0]={11-42*gait,14+2*lift,73-16*lift,14,drive};
    // An open lane permits a brief display. A defender in reach keeps
    // the grip on the ribs and leaves the free hand to fend or balance.
    if(id<3)
    {
        const float display=Capture::easeTrack((t-.12f)/.25f)*Capture::easeTrack((.91f-t)/.22f);
        p.arm[1]={15+(id==0?96:id==1?24:51)*display,13+(id==1?57:8)*display,
                  103-62*display,21-15*display,drive*display};
    }
    p.lean=drive*(3.6f*pace-2.f*lift);
    p.twist=drive*(-9*gait+steer*6);
    p.roll=drive*(steer*9-2*lift);
    p.headYaw=hand*(c.count>1?.4f*Capture::clampTrack(c.look,-64,64):steer*17);
    Capture::perform(p,Capture::Family::Run,id,c);
    // Countersteer and sustain a little arm drive even near peak motion.
    p.roll+=4*drive*steer;
    p.twist-=3*drive*gait;
    p.arm[0].lift-=4*drive*gait;
    return p;
}
}
