#pragma once
#include <cmath>

// Opt-in retargeting of the existing recordings. All distances in cm,
// angles in degrees and event times in seconds relative to first contact.
namespace RushAdapt
{
inline float unit(float x) { return x<0 ? 0 : x>1 ? 1 : x; }
inline float ease(float a,float b,float x)
{
    const float t=unit((x-a)/(b-a));
    return t*t*(3-2*t);
}

// Keep a finite hand velocity at release. A smoothstep here stops the
// wrist at the instant the simulation takes ownership of the football.
inline float extension(float time,float loaded,float release)
{
    const float t=unit((time-loaded)/(release-loaded));
    return t*t*(2-t);
}

struct Reach
{
    float drive=0, lead=0;
    static Reach predict(float age,float distance,float side,float low,float high)
    {
        const float wide=std::abs(side);
        const float need=ease(32,73,distance);
        const float weight=ease(-.34f,-.055f,age)*(1-ease(.025f,.235f,age));
        // Open the chest into the pass. A high ball needs vertical reach,
        // while a low or outside pass can borrow more of the trunk.
        return {weight*(3+8*wide+8*need+4*low)*(1-.64f*high),
                side*ease(-.31f,-.18f,age)*(1-ease(-.18f,-.055f,age))};
    }
};

// Warp only the recovery arc. Ease out before the stud lock so the
// original horizontal sweep still matches field speed during stance.
inline void stride(float phase,float weight,float& forward,float& lift,float& out)
{
    if(weight<=0)return;
    const float swing=ease(.16f,.41f,phase)*(1-ease(.72f,.97f,phase));
    const float drive=ease(.34f,.64f,phase)*(1-ease(.70f,.94f,phase));
    forward+=weight*(6*drive-3*swing);
    lift+=weight*(6*swing+4*drive);
    // A wide base is useful for cuts. Sprint closer to the line of travel.
    out-=weight*(8.3f-4.0f*swing);
}
}
