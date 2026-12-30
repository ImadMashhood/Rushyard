#pragma once
#include "Drive.h"

namespace Yard
{
// The contact solver reports cumulative grip substeps. Stop a held runner
// after sustained loss of progress, never on a transient pad collision.
struct WrapProgress
{
    int last=0,held=0;
    float best=0;
    bool update(int total,float progress,float speed,float edge,bool eligible)
    {
        const int fresh=total-last;
        last=total;
        if(!eligible || fresh<4 || speed>2.65f || (held && progress>best+.22f))
        {
            held=0;best=progress;
            return false;
        }
        if(!held)best=progress;
        ++held;
        return held>=limit(31.f+edge*.4f,22.f,46.f);
    }
};

// A missed dive can be reassigned before it lands. Once contact starts,
// recovery may be reported while the hurdler is still high in the air.
// Keep that pair intact until the runner has completed the balance blend.
inline bool followUpReady(int tick,bool grounded,bool resumed,bool lateDive,
                          float originalGap,float challengerGap)
{
    if(grounded || challengerGap>=2.85f)return false;
    return tick<0 ? lateDive && originalGap>1.45f : resumed;
}

inline float tackleMatchup(const Drive& g,int runner,int defender)
{
    const auto& carrier=g.ability(runner);
    const auto& stop=g.ability(defender);
    const float power=g.force[offense(runner)?g.side:1-g.side][g.m[runner].id];
    // Timed actions modify leverage only when a real collision occurs.
    const float arm=g.shove>.055f && g.shove<.395f && runner==g.carrier?5.f:0.f;
    const float pad=g.clock<g.powerUntil ? (runner==g.powerSlot ? 6.f : defender==g.powerSlot ? -6.f : 0.f) : 0.f;
    return arm+pad+.65f*carrier.secure+.35f*80.f*power-(.72f*stop.tackle+.28f*stop.impact)
           -9.f*(g.leverage(defender)-1.f);
}

// Used only when the physical controller is offline. Mirror the entry
// leverage in single.py and charge a speed cost for running through an arm.
inline bool shedOffline(Drive& g,int runner,int defender,bool diving,bool evading)
{
    auto& r=g.m[runner];auto& d=g.m[defender];
    const V normal=(d.p-r.p).unit();
    const float speed=r.v.length();
    const float alignment=limit(Drive::dot(r.v,normal)/hi(.1f,speed),0.f,1.f);
    const float closing=hi(0.f,Drive::dot(r.v-d.v,normal));
    const float edge=lo(1.f,speed/5.f)*(1.f-alignment);
    const float advantage=.46f*edge-.21f+.019f*tackleMatchup(g,runner,defender)+.037f*(speed-4.f)
                           -.055f*closing-.18f*alignment;
    if(speed<1.25f || advantage+(evading?.16f:0.f)<(diving?.57f:.42f))return false;
    r.v=r.v*limit(.81f-.035f*closing,.46f,.81f);
    r.contact=.18f;
    d.v={};
    d.down=diving?.82f:.36f;
    return true;
}
}
