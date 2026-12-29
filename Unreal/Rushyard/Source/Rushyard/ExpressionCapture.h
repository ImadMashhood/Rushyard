#pragma once
#include "Emotion.h"
#include "BallGesture.h"
#include "ExpressionTracks.h"

// Local centimeter and degree trajectories from tracked football footage. The regular
// shoulder cues remain as football-specific targets (tuck, spike, signal,
// etc.). Root motion here is cosmetic. The play owns the athlete's position.
namespace Yard::Emotion::Capture
{
enum class Family { Run, Reaction, Score };
struct Step
{
    float forward=0,side=0,clearance=0;
};
struct Steps
{
    Step shoe[2]{};
    float weight=0;
};

inline float clampTrack(float x,float lo,float hi)
{
    return x<lo?lo:x>hi?hi:x;
}
inline float easeTrack(float x)
{
    x=clampTrack(x,0,1);
    return x*x*(3-2*x);
}

struct Sample
{
    const Take& take;
    float frame;
    float operator()(int channel) const
    {
        const int i=int(frame),j=i+1<take.count?i+1:i;
        const float a=Data[take.first+i][channel];
        const float b=Data[take.first+j][channel];
        return (a+(b-a)*(frame-i))*(1.f/64.f);
    }
};

inline Steps perform(Pose& p, Family family, int id, const Context& c)
{
    Steps feet;
    const bool run=family==Family::Run,score=family==Family::Score;
    if(id<0 || id>=(run?9:score?10:36) || (!run && !score && id%25>=11) ||
        !(c.t>0 && c.t<1)) return feet;
    const int track=run?id:score?31+id:9+id-(id>=25?14:0);
    const auto& pair=Takes[track];
    const bool partner=score && c.role>0;
    const bool duet=partner && c.role==1 && pair[0].first!=pair[1].first;
    const auto& take=pair[duet?1:0];
    // Stagger additional responders. A paired take stays on the same clock.
    const float t=partner && !duet ? c.t-.032f*(1+c.role%3)*4*c.t*(1-c.t) : c.t;
    const Sample motion{take,clampTrack(t,0,1)*(take.count-1)};
    const bool flip=run?!c.ball && c.sign<0:score?partner && !duet && c.role%2==0:c.sign<0 || c.ball;
    const float sign=flip?-1.f:1.f;
    const auto mix=[](float a,float b,float w){return a+(b-a)*w;};
    const float energy=clampTrack(c.energy,.64f,1.16f);
    const float effort=.67f+.33f*energy;
    const float rest=1-easeTrack((c.speed-.08f)/1.65f);
    const float envelope=easeTrack(c.t/(family==Family::Reaction?.18f:.10f))*easeTrack((1-c.t)/.15f);
    const float transition=effort*envelope;
    const float core=transition*(run?.74f:score?.81f:.36f+.34f*rest);

    // Preserve the shoulder-to-hip counterturn, neck lead and body bank
    // independently. The other athlete remains the gaze target when present.
    p.lean=mix(p.lean,motion(0),.64f*core);
    p.twist=mix(p.twist,sign*motion(1),core);
    p.roll=mix(p.roll,sign*motion(2),core);
    p.headPitch=mix(p.headPitch,motion(3),.59f*core);
    p.headYaw+=sign*motion(4)*core*(c.count>1?.23f:.52f);
    for(int k=0;k<2;++k)
    {
        auto& arm=p.arm[k];
        const int from=flip?1-k:k;
        const int col=5+4*from;
        // The carrying hand can be raised by the existing ball-specific
        // targets but must never be pulled out of a secure grip by a step.
        if(c.ball && k && !score && (family!=Family::Run || id>=3))continue;
        if(score && !partner && c.ball && k)
        {
            const auto act=scoreProp(id);
            if(act==BallAct::Carry || act==BallAct::Present ||
               c.t<releaseAt(act)+.13f)continue;
        }
        // Full observed free-arm motion for football. Blend out on
        // a hard turn. Keep the authored pass or spike release independent.
        float imprint=run?.94f-.20f*std::abs(c.turn):score?.91f:.79f;
        if(run && k)imprint=.64f;
        if(score && !partner && c.ball && k)
            imprint*=easeTrack((c.t-releaseAt(scoreProp(id))-.13f)/.15f);
        // Use complete captured reach and recoil around the peak cue.
        const float weight=clampTrack(transition*imprint,0,1);
        arm.lift=mix(arm.lift,motion(col),weight);
        arm.spread=mix(arm.spread,motion(col+1),weight);
        if(partner && c.count>2)
            arm.spread-=clampTrack(arm.spread-37,0,35)*.64f*transition;
        arm.elbow=mix(arm.elbow,motion(col+2),weight);
        arm.inward=mix(arm.inward,motion(col+3),weight);
    }

    if(run)
    {
        // The running gait supplies every footprint. Use the capture's load
        // and lateral shift but scale the leg accent by the active swing leg,
        // never by the step phase of an unrelated recording.
        const float lift=transition*easeTrack((c.speed-1.5f)/3.3f);
        p.forward+=lift*.17f*motion(21);
        p.side+=lift*sign*.23f*motion(22);
        p.height+=lift*.22f*motion(23);
        for(int k=0;k<2;++k)
        {
            const float step=c.stride+k*.5f;
            const float phase=step-std::floor(step);
            const float flight=lift*easeTrack((phase-.30f)/.15f)*easeTrack((.89f-phase)/.17f);
            const int col=13+4*(flip?1-k:k);
            const float fold=motion(col+2)*flight;
            p.leg[k].thigh+=fold*.46f;
            p.leg[k].shin-=fold*.69f;
            p.leg[k].toe+=flight*.31f*motion(col+3);
            p.leg[k].out+=flight*sign*(k?1:-1)*.34f*motion(col+1);
        }
        return feet;
    }

    // Carry the whole change of support through the upper-body action. The
    // IK solve runs after pose continuity so a held contact stays on its mark.
    feet.weight=rest;
    const float width=effort*(partner && c.count>2?.70f:1.f);
    p.forward=.84f*width*rest*motion(21)+.24f*p.forward;
    p.side=.82f*width*rest*sign*motion(22)+.36f*p.side;
    p.height=motion(23)*rest*.89f+.53f*p.height;
    float required=0;
    for(int k=0;k<2;++k)
    {
        const int col=13+4*(flip?1-k:k);
        auto& foot=feet.shoe[k];
        auto& leg=p.leg[k];
        foot.forward=width*motion(col);
        foot.side=width*sign*motion(col+1);
        foot.clearance=effort*motion(col+2);
        // Wide goal celebrations require an extra knee lift where the
        // source is a smaller shuffle. Permit this only in a measured swing.
        foot.clearance+=easeTrack(foot.clearance/3)*clampTrack(leg.thigh,0,50)*.30f;
        const float pitch=motion(col+3);
        leg.toe=mix(leg.toe,pitch,rest);
        leg.shin-=.56f*foot.clearance*rest;
        leg.thigh+=.42f*foot.clearance*rest;
        const float x=(k?11.4f:-6.6f)+foot.forward-p.forward;
        const float y=(k?10.f:-10.f)+foot.side-p.side;
        const float reach=std::sqrt(clampTrack(93.f*93.f-x*x-y*y,1.f,93.f*93.f));
        const float lower=(89.f-reach-foot.clearance)*rest;
        if(lower>required)required=lower;
    }
    p.height=clampTrack(p.height,-20.f,-clampTrack(required,0.f,20.f));
    return feet;
}
}
