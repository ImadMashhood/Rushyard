#pragma once
#include "Drive.h"

namespace RushCatch
{
// Angles describe the reach relative to the route, not the stadium camera.
// Commit once when planning the catch. Height remains continuous for hand IK.
struct Window
{
    enum Form { Gather, Stride, Jump, Forms };
    static constexpr int Sectors=8, Count=Sectors*Forms;
    static constexpr float ReviewHeight[Forms]={1.17f,1.49f,2.13f};
    int sector=0, variation=Gather;
    float turn=0, lateral=0, low=0, high=0, load=0, open=0, bank=0, pocket=0, lead=0;
    int index() const {return sector*Forms+variation;}
    static Window solve(Yard::V tangent,Yard::V reach,float z,float speed,float room,
                        float plant,float mirror,int forced=-1)
    {
        Window w;
        if (tangent.length()<.05f) tangent=reach;
        const float dot=tangent.x*reach.x+tangent.y*reach.y;
        const float cross=tangent.y*reach.x-tangent.x*reach.y;
        const float a=__builtin_atan2f(cross,dot);
        w.turn=a*57.29578f;
        w.lateral=__builtin_sinf(a);
        w.sector=int(__builtin_floorf(w.turn/45.f+8.5f))%Sectors;
        w.low=Yard::limit((1.25f-z)/.76f,0,1);
        w.high=Yard::limit((z-1.54f)/.59f,0,1);
        const float back=Yard::limit((Yard::mag(w.turn)-76)/104.f,0,1);
        const bool brake=room<.23f || speed<2.7f || z<1.20f || (back>.68f && speed<5.6f) ||
                         (back>.14f && plant*w.lateral<-.35f);
        w.variation=forced>=0 && forced<Forms ? forced :
            z>1.86f && room>.21f ? Jump : brake ? Gather : Stride;
        const float side=Yard::mag(w.lateral)<.02f?mirror:w.lateral>0?1.f:-1.f;
        w.lead=w.variation==Gather?0:w.variation==Stride?side:-side;
        w.load=(w.variation==Gather?5.f:w.variation==Stride?1.f:3.f)+w.low*27.f;
        w.open=Yard::limit(.46f+.27f*back+(w.variation==Jump?.08f:0.f),.45f,.83f);
        w.bank=-w.lateral*(4+5*w.low)-w.lead*3;
        w.pocket=w.variation==Gather?-.025f:w.variation==Stride?.032f:.012f;
        return w;
    }
};
}
