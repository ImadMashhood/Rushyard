#pragma once
#include "CatchWindows.h"
#include "ReceiverFilm.h"

namespace RushCatch
{
// Angles and distances here are derived from the original measured joints.
// The flight solver sets the contact point. No hand-authored pose bank.
struct ReceiverFrame
{
    struct Pose {float Weight=0,V[21]{};} pose;
    RushFilm::Sample film{};
    float turn=0, spread=0, load=0;
};
inline ReceiverFrame SampleReceiver(int track,float age,bool missed)
{
    ReceiverFrame out;
    if(track<0 || track>=Window::Count)return out;
    out.film=RushFilm::receive(track,age);
    const auto& film=out.film;
    const int form=track%Window::Forms;
    const bool jump=form==Window::Jump, stride=form==Window::Stride;
    const float start=jump?-.50f:stride?-.34f:-.41f;
    const float finish=jump?.48f:stride?.28f:.38f;
    const float entering=RushFilm::smooth(start,-.085f,age);
    const float leaving=1-RushFilm::smooth(.045f,finish,age);
    const float weight=entering*leaving*film.weight*(missed?1-RushFilm::smooth(0,.12f,age):1.f);
    if(weight<=0)return out;
    out.pose.Weight=weight;
    out.turn=weight;
    out.load=film.load*.6f*weight;
    out.pose.V[1]=RushFilm::cap(-7,23,5+film.sway*.35f-film.load*.24f);
    out.pose.V[2]=film.sway;
    out.pose.V[3]=film.bank;
    out.pose.V[4]=film.load*.35f;
    const float before=1-RushFilm::smooth(-.17f,-.045f,age);
    out.spread=RushFilm::cap(-2,8,(film.width-17.f)*.26f)*weight*before*
        film.limb[0].armQuality*film.limb[1].armQuality;
    for(int side=0;side<2;++side)
    {
        const auto& part=film.limb[side];
        float* hand=out.pose.V+13+side*4;
        float* foot=out.pose.V+5+side*4;
        hand[0]=RushFilm::cap(-25,151,58+part.elbow*2.15f);
        hand[1]=RushFilm::cap(6,46,9+film.width*.32f);
        hand[2]=part.fold;
        hand[3]=RushFilm::cap(-35,40,(part.wrist-part.elbow)*.66f);
        foot[0]=RushFilm::cap(-16,108,(part.thigh+46)*1.95f);
        foot[1]=part.knee;
        foot[2]=-1.75f*part.pitch;
        foot[3]=RushFilm::cap(3,18,7+(side?1:-1)*film.bank*.44f);
    }
    return out;
}
}
