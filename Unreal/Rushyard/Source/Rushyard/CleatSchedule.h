#pragma once
#include <cmath>

// Contact windows for the direction-change solver. The plant and release
// frames are distinct. Airborne feet have a positive minimum clearance.
namespace BreakFoot
{
struct Window
{
    int id=0;
    float load=0, offset=0, floor=0;
    static float smooth(float x) {return x<=0 ? 0 : x>=1 ? 1 : x*x*(3-2*x);}
    void add(int key,float centre,float width,float approach,float t)
    {
        const float d=centre-t;
        const float k=smooth(1-(std::abs(d)-width)/approach);
        if(k>load){load=k;id=key;offset=d;}
    }
};

inline Window evasion(float phase,float duration,int k,int first,bool spin,bool back)
{
    Window r;
    const float t=phase*duration;
    // A command may arrive when the pivot leg is still behind the runner.
    // Let it complete the swing before loading the studs. The approach runs
    // from zero at the input edge so there is no first-tick ankle teleport.
    const float push=spin?.211f:back?.18f:.226f;
    const float gather=spin?.48f:back?.49f:.51f;
    const float leave=spin?.795f:back?.752f:.784f;
    // Follow the first plant with a transfer and an exit drive. Keep
    // a running jump between stance intervals, including under steering.
    if(k==first)
    {
        const float width=spin?2.4f:2.8f;
        r.add(1,push*duration,width,t<push*duration?push*duration-width:4.8f,t);
        r.add(3,leave*duration,2.6f,4.6f,t);
    }
    else r.add(2,gather*duration,spin?2.85f:2.4f,4.9f,t);
    r.floor=(1-r.load)*Window::smooth(t/5)*Window::smooth((duration-t)/6)*7;
    return r;
}
inline Window hurdle(int t,int k,int lead)
{
    Window r;
    if(k==lead) r.add(4,49.f,2.0f,3.f,float(t));
    else r.add(5,3.f,2.f,1.2f,float(t));
    return r;
}
}
