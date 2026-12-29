#pragma once
#include "Drive.h"

// Auxiliary contacts for the athletes outside the primary physics pair.
// Padded volumes use world metres. Interpolate relative motion so reaching
// arms and crossing shoulders cannot step right past each other in a tick.
namespace Yard::Pads {
struct Volume { V p; float z,r; };
struct Body
{
    Volume part[25]{};
    V root{};
    int count=0;
    void add(Volume a){part[count++]=a;}
    void span(Volume a,Volume b,float r){add({(a.p+b.p)*.5f,(a.z+b.z)*.5f,r});}
};
struct Touch { V normal{}; float depth=0; bool brush=false; };
inline float sq(V a){return a.x*a.x+a.y*a.y;}
inline Touch test(const Body& a,const Body& b,V da,V db,const Body* priorA=nullptr,const Body* priorB=nullptr)
{
    Touch hit;
    const bool sweep=priorA && priorB && priorA->count==a.count && priorB->count==b.count;
    for(int i=0;i<a.count;i++)
    {
        const auto& s=a.part[i];
        for(int j=0;j<b.count;j++)
        {
            const auto& t=b.part[j];
            const bool limb=s.r<.11f || t.r<.11f;
            const float r=s.r+t.r;
            V line=(t.p+db)-(s.p+da);
            float h=t.z-s.z;
            V incoming=line;
            if(sweep)
            {
                const auto& u=priorA->part[i];
                const auto& v=priorB->part[j];
                incoming=v.p-u.p;
                const V d=line-incoming;
                const float z=v.z-u.z,dz=h-z,len=sq(d)+dz*dz;
                if(len>.00001f && len<1.44f && sq(incoming)+z*z>=r*r)
                {
                    const float alpha=limit(-(incoming.x*d.x+incoming.y*d.y+z*dz)/len,0,1);
                    line=incoming+d*alpha;h=z+alpha*dz;
                }
            }
            const float d2=sq(line)+h*h;
            if(d2>=r*r)continue;
            const float depth=(r-__builtin_sqrtf(d2))*(limb?.56f:1.f);
            if(depth<=hit.depth)continue;
            const V fallback=sq(incoming)>.00001f?incoming:b.root-a.root;
            const V n=sq(line)>.00001f && line.x*incoming.x+line.y*incoming.y>0?line:fallback;
            hit={sq(n)>.00001f?n.unit():V{1,0},depth,limb};
        }
    }
    return hit;
}
}
