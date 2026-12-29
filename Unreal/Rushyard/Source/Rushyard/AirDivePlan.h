#pragma once
#include "PassPractice.h"

namespace Yard
{
// A committed dive has one fixed launch axis. Compute the runner's displacement
// using the same windup and drag as FDuelMove::Advance at the fixed physics rate.
struct AirDivePlan
{
    V axis{}, goal{}, lastRoot{};
    float speed=0, height=0, quality=0;
    int plant=0, arrival=0;
    bool assisted() const {return arrival>0;}
    bool autoReach(V from,bool loose) const
    {
        const float distance=(goal-from).length();
        return assisted() && arrival<=24 && quality>=.60f && distance>=1.35f &&
               distance<=(loose?2.35f:2.65f) && (loose || height<=1.45f);
    }
    static float smooth(float x){x=limit(x,0,1);return x*x*(3-2*x);}
    static float thrust(int frame,int windup)
    {
        return smooth((frame-windup+4)*.25f)*(1-smooth((frame-windup-26)/13.f));
    }
    static AirDivePlan find(const Drive& g,const PassPractice& p,int slot)
    {
        AirDivePlan result{};
        const auto& m=g.m[slot];
        if(!g.passing || !p.airborne || g.z<=p.surface() || m.down>0)return result;
        const float grade=limit((g.ability(slot).jump-70)*.01f,-.2f,.3f);
        // Cheap broad phase. Even a player already sprinting cannot cover
        // more than this distance before the end of a layout.
        const float nearTime=limit(Drive::dot(m.p-g.ball,p.velocity)/hi(.001f,Drive::dot(p.velocity,p.velocity)),0,.66f);
        if((g.ball+p.velocity*nearTime-m.p).length()>6.2f)return result;
        float best=100;
        for(int tick=5;tick<=38;++tick)
        {
            float t=g.travel+tick/60.f;
            const float h=p.heightAt(t);
            if(h<=PassPractice::Turf)break;
            if(h>1.91f+grade*.6f)continue;
            const V target=p.pointAt(g,t);
            if(mag(target.x)>Sideline+.30f || target.y<-.3f || target.y>FieldLength+EndZone)continue;
            const V delta=target-m.p;
            const float facing=Drive::dot(m.v.unit(),delta.unit());
            const int plant=4+int((1-facing)*3);
            const int air=tick-plant;
            if(air<1 || air>28)continue;
            const float u=air/29.f;
            const float pad=1.22f+.51f*4*u*(1-u)-1.04f*u;
            const float vertical=mag(h-pad);
            if(vertical>.55f+.25f*grade)continue;
            const float reach=.64f+.46f*smooth(air/10.f)-.32f*vertical;
            const V gap=delta-m.v*((plant-1)/120.f);
            const V axis=gap.unit();
            const float cap=6.15f+.33f*hi(0,Drive::dot(m.v,axis))+.80f*grade;
            const float drive=(air+2.5f)/60.f;
            const float speed=limit((gap.length()-reach)/drive,2.5f,cap);
            const float error=mag(gap.length()-drive*speed-reach);
            if(error>.23f)continue;
            const float cost=error*2.5f+.60f*vertical+.007f*tick+.04f*mag(air-13);
            if(cost>=best)continue;
            best=cost;
            result={axis,target,m.p,speed,h,limit(1-error*2-vertical*.5f,.15f,1.f),plant,tick};
        }
        return result;
    }
};
}
