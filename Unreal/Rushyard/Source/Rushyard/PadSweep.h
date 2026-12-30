#pragma once
#include <cmath>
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
// Resolve the first contact along the incoming path. A normal from the
// final positions alone can separate crossed athletes in the wrong order.
inline Touch intercept(V start,V end,float radius)
{
    const V d=end-start;
    const float a=sq(d), b=Drive::dot(start,d), c=sq(start)-radius*radius;
    if(a<1e-8f || b>=0 || b*b<a*c)return {};
    if(c<0)
    {
        // A previous scrum may already have compressed the standing
        // buffer. Preserve side ordering even from that starting point.
        if(sq(start)<.0001f || Drive::dot(start,end)>0)return {};
        const auto normal=start.unit();
        return {normal,radius-Drive::dot(end,normal),false};
    }
    const float t=(-b-std::sqrt(b*b-a*c))/a;
    if(t>1 || t<-.001f)return {};
    const V normal=(start+d*t).unit();
    return {normal,hi(0,radius-Drive::dot(end,normal)),false};
}
inline float resistance(float width,float power,int feet)
{
    return width*width*limit(power,.7f,1.4f)*(1.f+.1f*feet);
}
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
            const float depth=(r-std::sqrt(d2))*(limb?.56f:1.f);
            if(depth<=hit.depth)continue;
            const V fallback=sq(incoming)>.00001f?incoming:b.root-a.root;
            const V n=sq(line)>.00001f && line.x*incoming.x+line.y*incoming.y>0?line:fallback;
            hit={sq(n)>.00001f?n.unit():V{1,0},depth,limb};
        }
    }
    return hit;
}
}
