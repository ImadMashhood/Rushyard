#pragma once
#include "ExpressionCapture.h"
namespace Yard::Emotion
{
inline const char* scoreName(int id)
{
    return id>=0 && id<10 ? Capture::ScoreTitles[id] : "";
}

inline Pose score(int id,const Context& c,Capture::Steps* marks=nullptr)
{
    Pose p{};
    if(marks)*marks={};
    if(id<0 || id>=10 || !(c.t>0 && c.t<1))return p;
    const auto smooth=[](float x){return Capture::easeTrack(x);};
    const auto blend=[](float a,float b,float w){return a+w*(b-a);};
    const float t=c.t;
    const float fade=smooth(t/.14f)*smooth((1-t)/.18f);
    const bool carrying=c.ball && !c.role;
    const float gaze=Capture::clampTrack(c.look,-55,55);
    p.headYaw=fade*gaze*.47f;
    p.arm[0]={8,14,32,8,fade};
    p.arm[1]=carrying?Arm{11,14,104,22,fade}:p.arm[0];
    if(carrying)
    {
        const BallAct act=scoreProp(id);
        float w=0;
        Arm goal{};
        if(act==BallAct::Present)
        {
            w=smooth((t-.24f)/.18f)*smooth((.8f-t)/.19f);
            goal={116+18*std::sin(9*t),33,22,7};
            p.headYaw+=w*9;
            p.twist+=w*7;
        }
        else if(act==BallAct::Drop)
        {
            w=smooth(t/.08f)*smooth((.285f-t)/.14f);
            goal={9,28,18,4};
        }
        else if(act!=BallAct::Carry)
        {
            const bool spike=act==BallAct::Spike;
            const float swing=smooth((t-releaseAt(act)+.074f)/.148f);
            w=smooth(t/.165f)*smooth((.58f-t)/.18f);
            goal=spike ? Arm{151-147*swing,26-8*swing,52-38*swing,12} :
                         Arm{-14+130*swing,32-6*swing,24+10*swing,8};
            const float load=smooth((t-releaseAt(act)+.115f)/.175f);
            p.lean=blend(p.lean,spike?10-34*load:-10+19*load,w);
            p.twist=blend(p.twist,16-28*load,w);
            p.headPitch=blend(p.headPitch,spike?3-21*load:-7+24*load,w);
        }
        auto& a=p.arm[1];
        a={blend(a.lift,goal.lift,w),blend(a.spread,goal.spread,w),
           blend(a.elbow,goal.elbow,w),blend(a.inward,goal.inward,w),a.weight};
    }
    const auto feet=Capture::perform(p,Capture::Family::Score,id,c);
    if(marks)*marks=feet;
    // End both channels continuously even outside the live player mixer.
    p.lean*=fade;p.twist*=fade;p.roll*=fade;p.headYaw*=fade;p.headPitch*=fade;
    p.height*=fade;p.side*=fade;p.forward*=fade;
    for(auto& leg:p.leg)
    {
        leg.thigh*=fade;leg.shin*=fade;leg.toe*=fade;leg.out*=fade;
    }
    return p;
}
}
