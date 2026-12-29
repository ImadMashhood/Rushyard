#pragma once
#include "CatchChoiceData.h"

namespace RushCatch
{
struct Pose
{
    float Weight=0;
    float V[21]{};
};

// Clip-local seconds around the interception. Long jumps start earlier,
// two-hand gathers hold longer and RAC blends back into stride sooner.
inline Pose Sample(int index,float age,float side,bool missed)
{
    Pose out;
    if (index<0 || index>=90) return out;
    constexpr float beats[][7]={
        {-.42f,-.28f,-.14f,0,.11f,.26f,.48f},
        {-.36f,-.23f,-.12f,0,.12f,.27f,.54f},
        {-.32f,-.21f,-.09f,0,.07f,.18f,.34f}
    };
    const auto& t=beats[index/30];
    if (age<=t[0] || age>=t[6]) return out;
    int k=0;
    while(k<5 && age>t[k+1]) ++k;
    auto smooth=[](float a){return a*a*(3-2*a);};
    const float u=smooth((age-t[k])/(t[k+1]-t[k]));
    out.Weight=k==0?u:k==5?1-u:1;
    if (missed) out.Weight*=age>=.12f?0:1-smooth(age/.12f);
    const auto& track=Keys[index];
    for(int j=0;j<21;++j)
    {
        const int key=side>0 || j<5?j:((j-5)%8<4?j+4:j-4);
        const float sign=(j==2 || j==3)?side:1.f;
        out.V[j]=sign*(track[k][key]+(track[k+1][key]-track[k][key])*u);
    }
    return out;
}
}
