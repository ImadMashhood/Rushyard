#pragma once
#include <initializer_list>
#include "Drive.h"

namespace Yard
{
// Gameplay runs in field metres, with X across the field. The stadium
// registers the same prop transforms that it uses to draw the sidelines.
struct Perimeter
{
    struct Box {V center,half;float bottom,top;};
    Box boxes[128]{};
    int count=0;
    void add(V p,V half,float height,float low=0)
    {
        if(count<128)boxes[count++]={p,half,low,height};
    }
    void reset()
    {
        count=0;
        const float mid=FieldLength*.5f, end=mid+EndZone;
        for(int s:{-1,1})
        {
            add({s*(Boards+1),mid},{1,end+10},32);
            add({0,mid+s*(end+8.2f)},{Boards+2,1},32);
            add({0,mid+s*(end+1.75f)},{.27f,.27f},2.18f);
            for(int k:{-1,1})
            {
                add({k*(Sideline+.0508f),mid+s*mid},{.051f,.051f},.457f);
                add({k*(Sideline+.0508f),mid+s*end},{.051f,.051f},.457f);
            }
        }
    }
    // Sweep a padded point through the slabs. Only entering faces count.
    // A rebounding dead ball cannot alter the spot or relight possession.
    bool resolve(V from,float z0,V& p,float& z,V& velocity,float& up,float radius,bool athlete=false) const
    {
        if(mag(p.x)+radius<Sideline && p.y>-EndZone+radius && p.y<FieldLength+EndZone-radius &&
           mag(from.x)+radius<Sideline && from.y>-EndZone+radius && from.y<FieldLength+EndZone-radius)return false;
        float first=2,sign=0;
        int face=-1;
        const float start[]={from.x,from.y,z0},delta[]={p.x-from.x,p.y-from.y,z-z0};
        for(int i=0;i<count;++i)
        {
            const auto& b=boxes[i];
            if(athlete && b.top<.5f)continue;
            float enter=-1,exit=1;
            int axis=-1;
            const float lower[]={b.center.x-b.half.x-radius,b.center.y-b.half.y-radius,b.bottom-radius};
            const float upper[]={b.center.x+b.half.x+radius,b.center.y+b.half.y+radius,b.top+radius};
            for(int k=0;k<3;++k)
            {
                if(mag(delta[k])<1.e-7f)
                {
                    if(start[k]<lower[k] || start[k]>upper[k]){exit=-2;break;}
                    continue;
                }
                const float a=(lower[k]-start[k])/delta[k],c=(upper[k]-start[k])/delta[k];
                if(lo(a,c)>enter){enter=lo(a,c);axis=k;}
                exit=lo(exit,hi(a,c));
            }
            if(enter<0 || enter>exit || enter>=first || axis<0)continue;
            first=enter;face=axis;sign=delta[axis]>0?-1.f:1.f;
        }
        if(face<0)return false;
        const float bounce=athlete?.08f:.42f;
        auto hit=[&](int k,float& pos,float& speed){
            if(face==k)
            {
                pos=start[k]+first*delta[k]+.002f*sign;
                speed=-speed*bounce;
            }
            else speed*=.86f;
        };
        hit(0,p.x,velocity.x);hit(1,p.y,velocity.y);hit(2,z,up);
        return true;
    }
};
inline Perimeter Arena;
}
