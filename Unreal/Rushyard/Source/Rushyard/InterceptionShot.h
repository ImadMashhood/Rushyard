#pragma once
#include <cmath>

namespace Yard
{
// Runs on real time. The field continues to simulate at fixed 60 Hz ticks.
// The winning glove is latched through a tackle, a dead ball or a player
// switch. Only a fresh play can rearm the shot.
struct InterceptionShot
{
    int slot=-1;
    float age=0, start=0, sweep=0, arc=0;
    bool low=false;
    static constexpr float Duration=1.18f;

    static float ease(float a,float b,float x)
    {
        if(x<=a)return 0;
        if(x>=b)return 1;
        float t=(x-a)/(b-a);
        return t*t*(3-2*t);
    }
    bool active() const {return slot>=0 && age<Duration;}
    void reset(){*this={};}
    bool begin(int winner,float yaw,float across,float ballHeightCm)
    {
        if(winner<0 || slot>=0)return false;
        slot=winner;
        age=0;
        low=ballHeightCm<115;
        start=std::remainder(yaw,360.f);
        sweep=std::remainder(180.f-start,360.f);
        // Start the orbit from outside the pack when both ways are short.
        if(std::abs(sweep)>162.f && across*sweep>0)sweep+=sweep>0?-360.f:360.f;
        // A deep safety may already face the return end zone. Open out to a
        // three-quarter view in this case and finish facing downfield again.
        arc=(across>=0?1.f:-1.f)*67.f*(1-ease(0,120,std::abs(sweep)));
        return true;
    }
    void advance(float seconds)
    {
        if(active() && seconds>0)age=age+seconds<Duration?age+seconds:Duration;
    }
    float yaw() const
    {
        if(!active() || age>=.92f)return 180.f;
        return start+sweep*ease(.025f,.92f,age)+arc*ease(0,.43f,age)*(1-ease(.43f,.92f,age));
    }
    // Keep the last flight-to-hand interval onscreen for the push-in.
    float rate() const
    {
        if(!active())return 1;
        return .068f+.132f*ease(.17f,.48f,age)+.80f*ease(.58f,1.11f,age);
    }
    float blend() const
    {
        return active()?ease(0,.18f,age)*(1-ease(.70f,Duration,age)):0;
    }
    float gloveWeight() const {return .72f-.48f*ease(.18f,.78f,age);}
    float distance() const {return (low?320.f:385.f)+82*ease(.42f,.98f,age);}
    float lift() const {return (low?119.f:82.f)+94*ease(.14f,.91f,age);}
};
}
