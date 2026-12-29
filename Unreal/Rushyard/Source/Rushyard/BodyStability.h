#pragma once
#include "Drive.h"

namespace Yard {
// A small state per athlete for contacts outside the main SOMA pair.
// Reserve is normalized ability to redirect, not a random knockdown chance.
struct BodyStability {
    float reserve=1, load=0, delay=0;
    V force{},lean{};
    int feet=0,opponent=-1;
    bool paired=false;
    void disturb(V away,float closing,float skill,bool brace) {
        const float resistance=limit(1.12f-.005f*(skill-65),.83f,1.25f);
        const float impulse=limit(.045f+.049f*closing,0.f,.69f)*resistance*
            (feet==3?.66f:feet?.83f:1.09f)*(brace?.84f:1.f);
        reserve=hi(0,reserve-impulse);
        force=force*.58f+away*impulse;
        if(force.length()>1) force=force.unit();
        delay=.11f+.18f*impulse;
    }
    void step(float dt,int planted,bool controlled) {
        delay=hi(0,delay-dt);
        if(!controlled && delay<=0){
            // Only a new support can recapture balance quickly. Allow slow
            // recovery for animations with no exported foot constraints.
            if(planted & ~feet)reserve=lo(1,reserve+.12f);
            reserve=lo(1,reserve+dt*(planted?1.5f:.49f));
        }
        feet=planted;
        force=force*hi(0,1-dt*(delay>0?2.6f:7.f));
        lean=lean+(force-lean)*lo(1,dt*19.f);
        load+=((1-reserve)-load)*lo(1,dt*13.f);
    }
    float speedLimit()const {return 9.8f-5.2f*load;}
};
}
