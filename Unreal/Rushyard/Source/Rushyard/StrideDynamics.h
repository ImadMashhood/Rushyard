#pragma once

#include <cmath>
#include "StrideData.h"
#include "StrideVariants.h"

// Runtime motion only. No random draws, gameplay timers or changes to top speed.
// The same stance phase drives the mesh, foot pins, cleats, sound and turf.
namespace StrideDynamics
{
inline float Saturate(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
inline float Smooth(float x) { x=Saturate(x); return x*x*(3.f-2.f*x); }
inline float Lerp(float a,float b,float w) { return a+(b-a)*w; }
inline float Limit(float x,float low,float high) { return x<low?low:x>high?high:x; }

// Deck order and slower breathing drift run on different periods. Offset the
// sequence by athlete, preserving it across cuts, changes of pace and handoffs.
struct Rhythm
{
    int From, To;
    float Blend, Effort, Bias, LengthScale;

    Rhythm(unsigned int cycle,float step,unsigned int athlete)
    {
        constexpr unsigned char Deck[]={3,1,2,4,5,3,2,0,1,3,5,2,4,3,1,0,5};
        constexpr float Period[]={-.021f,-.017f,-.006f,.003f,.020f,.013f};
        const unsigned int start=cycle+athlete*7;
        From=Deck[start%17];
        To=Deck[(start+1)%17];
        Blend=Smooth((step-.18f)/.81f);
        const float breath=(float((cycle+athlete*3)%7)+step)*.89759790f;
        Effort=std::sin(breath);
        Bias=std::cos(breath)*.55f+(float(athlete%7)-3.f)*.15f;
        LengthScale=1+Lerp(Period[From],Period[To],Blend)+.009f*Effort;
    }

    StrideVariants::Offset At(float phase) const
    {
        const float index=phase*24;
        const int i=int(index)%24, j=(i+1)%24;
        const float t=index-int(index);
        const auto* a=StrideVariants::Profile[From];
        const auto* b=StrideVariants::Profile[To];
        auto channel=[&](float StrideVariants::Offset::*key) {
            return Lerp(Lerp(a[i].*key,a[j].*key,t),Lerp(b[i].*key,b[j].*key,t),Blend);
        };
        using O=StrideVariants::Offset;
        return {channel(&O::Reach),channel(&O::Lift),channel(&O::Toe),
                channel(&O::Lean),channel(&O::Shoulder),channel(&O::Elbow)};
    }

    void Shape(StrideData::Sample& sample,float phase,float length,float freedom) const
    {
        const auto delta=At(phase);
        // No horizontal, heel-lift or pitch residual at touchdown or under
        // load. The support sweep must still equal the distance travelled.
        const float flight=Smooth((phase-.16f)/.19f)*Smooth((.98f-phase)/.19f)*freedom;
        sample.X+=delta.Reach*flight/length;
        sample.Lift=Limit(sample.Lift+delta.Lift*flight,0.f,78.f);
        sample.Toe+=delta.Toe*flight;
        sample.Hip+=freedom*(.65f*Effort+.62f*Bias*std::cos((phase-.07f)*6.2831853f));
        sample.Lean+=freedom*(delta.Lean+1.35f*Effort);
        sample.Shoulder+=delta.Shoulder*freedom;
        sample.Elbow+=delta.Elbow*freedom;
    }
};

struct Arm
{
    float Shoulder, Spread, Elbow, Inward;
};

// Side-view shoulder and elbow measurements provide the asymmetry of the
// pull-through. The forearm follows the upper arm with a delayed fold.
inline Arm Pump(const Rhythm& cycle,const StrideData::Sample& sample,float direction,
                float counter,float trail,float lean,float power,float quickness,
                float sprint,float exertion,float open,float brake,float outside)
{
    const float extension=direction*counter;
    const float follow=direction*trail;
    const float room=Saturate(1-.58f*open-.30f*brake);
    const float reach=(36+9*power+5*quickness+4*cycle.Effort+direction*cycle.Bias*3)
                      *room*(1-.14f*exertion);
    const float drive=-lean*.78f+extension*reach+open*9;
    const float fold=83+21*extension+12*follow-10*open+4*cycle.Effort;
    const float observed=(.35f+.25f*sprint)*room;
    const float shoulder=Lerp(drive,sample.Shoulder-lean,observed);
    const float elbow=Lerp(fold,sample.Elbow,observed);
    const float spread=10+5*power+14*open+17*outside+9*brake-3*extension+4*follow;
    // Keep the forearm ahead of the pads at the top of the stroke.
    return {Limit(shoulder,-80.f,48.f), Limit(spread,5.f,52.f),
            Limit(elbow,35.f,Limit(151.f-shoulder-lean,88.f,126.f)),
            13+8*extension+4*follow+5*sprint+2*direction*cycle.Bias};
}
}
