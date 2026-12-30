#pragma once
#include <cmath>
#include "Drive.h"

namespace Yard
{
// All adjustments are to the receiver's footwork. The ball is read-only.
struct CatchRead
{
    float pressure=0, boundary=0, trailing=0, deep=0, side=0;
    V shield{}, station{};
    bool comeback=false;

    static CatchRead read(const Drive& g,V meet,V lane,V incoming,V plantPoint,
                          float time,float height)
    {
        CatchRead r;
        const V span=meet-plantPoint;
        const float lag=-Drive::dot(lane,span);
        r.trailing=limit((lag-.12f)/.63f,0,1);
        r.comeback=lag>.74f;
        r.deep=limit((-Drive::dot(lane,incoming)-.46f)/.46f,0,1)*(1-r.trailing);
        r.boundary=limit((mag(meet.x)-Sideline+1.42f)/1.25f,0,1);
        r.side=meet.x<0?-1.f:1.f;
        float best=2.15f;
        for(int j=7;j<lineupSize();++j)
        {
            const auto& d=g.m[j];
            if(!defense(j) || d.down>0 || mag(d.p.x)>Sideline+1)continue;
            const V gap=d.p+d.v*lo(.36f,time)-meet;
            const float distance=gap.length();
            if(distance>=best)continue;
            best=distance;
            r.shield=gap.unit();
        }
        // A defender who is closing from the side makes the receiver put
        // his body between the hands and the defender. Limit this adjustment
        // when the ball arrives too soon to plant or too high to lean.
        r.pressure=limit((2.15f-best)/1.6f,0,1);
        const float allowance=limit((time-.11f)*1.7f,0,.78f);
        const float zLoad=limit((height-1.65f)*2.f,0,1);
        V reach=span.length()>.025f?span.unit():incoming;
        if(r.comeback)reach=(reach+incoming*.55f).unit();
        const float length=limit(span.length(),.41f,.58f-.18f*zLoad);
        V wanted=meet-reach*length+r.shield*(.118f*r.pressure*(1-.6f*zLoad));
        const float inside=Sideline-.33f;
        wanted.x=limit(wanted.x,-inside,inside);
        wanted.y=lo(wanted.y,FieldLength+EndZone-.38f);
        const auto correction=wanted-plantPoint;
        r.station=plantPoint+correction.unit()*lo(allowance,correction.length());
        return r;
    }

    // Plan a braking step rather than applying route speed until the
    // catch and snapping backwards. Always pass through zero on reversal.
    static V brake(V gap,V velocity,float time,V steer,float dt)
    {
        const float distance=gap.length();
        const float stopping=std::sqrt(2*24.f*distance);
        const float speed=lo(8.35f,lo(stopping,distance/hi(.058f,time-.05f)));
        const V change=gap.unit()*speed+steer*.82f-velocity;
        const float accel=Drive::dot(change,velocity)<0?33.f:23.f;
        return velocity+change.unit()*lo(change.length(),dt*accel);
    }
};
}
