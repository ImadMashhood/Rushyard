#pragma once
#include "ReceiverFilmData.h"

// Dimensions are centimetres, angles degrees, measured in camera projection.
// Keep real weight transfer, reach and release timing. A single camera cannot
// establish 3D depth or hand contact, so those remain ball- and IK-driven.
namespace RushFilm
{
struct Side
{
    float wrist, elbow, fold, knee, thigh, pitch, armQuality, legQuality;
};
struct Sample
{
    Side limb[2]{};
    float sway=0,bank=0,load=0,width=0,weight=0;
    int take=-1;
};
inline float cap(float a,float b,float x) {return x<a?a:x>b?b:x;}
inline float smooth(float a,float b,float x)
{
    float v=cap(0,1,(x-a)/(b-a));
    return v*v*(3-2*v);
}
inline Sample at(int take,float age,bool mirror=false)
{
    Sample sample;
    if(take<0 || take>=TakeCount || !(age>-.60f && age<.60f)) return sample;
    sample.take=take;
    const float phase=18+age*(30000.f/1001);
    const int k=int(phase);
    const auto& frames=Measurements[take];
    const auto read=[&](int j){
        return (frames[k][j]+(frames[k+1][j]-frames[k][j])*(phase-k))*.01f;
    };
    const float fitEnd=cap(.08f,.34f,FitEndMs[take]*.001f);
    sample.weight=smooth(-.60f,-.36f,age)*(1-smooth(fitEnd,fitEnd+.26f,age));
    sample.sway=read(0)*(mirror?-1.f:1.f);
    sample.bank=read(1)*(mirror?-1.f:1.f);
    sample.load=read(2);
    sample.width=read(3);
    for(int arm=0;arm<2;arm++)
    {
        const int b=4+8*(mirror?1-arm:arm);
        sample.limb[arm]={read(b),read(b+1),read(b+2),read(b+3),
            read(b+4),read(b+5),read(b+6),read(b+7)};
    }
    return sample;
}
inline Sample receive(int track,float age)
{
    if(track<0 || track>=SlotCount)return {};
    return at(Choice[track],age,Mirrored[track]);
}

// Guide the approach with a measured path. The last 50 ms are reserved
// for converging on the real contact location. Never alter ball flight.
inline float handAdjustment(const Side& part,float age,float target,float weight)
{
    const float before=1-smooth(-.205f,-.05f,age);
    const float after=smooth(.04f,.18f,age)*(1-smooth(.20f,.33f,age));
    return weight*part.armQuality*(.83f*before+.43f*after)*cap(-36,25,part.wrist-target);
}
}
