#pragma once
#include "SpecialTeams.h"
#include "KickTracks.h"

// Angles are degrees, joint targets centimetres above the turf. Horizontal
// targets stay in Drive metres so the live pose and review use the same play.
namespace Yard::KickMotion
{
struct Leg {float thigh=0,shin=0,out=0,toe=0;};
struct Arm {float lift=0,width=0,elbow=0,inward=0;};
struct Target {V at{};float z=0,weight=0;};
struct Pose
{
    Leg leg[2]{};
    Arm arm[2]{};
    Target foot[2]{},hand[2]{};
    float body=0,legs=0,arms=0,hip=96,lean=0,twist=0,roll=0,gaze=0;
};
inline float smooth(float a,float b,float x)
{
    const float u=limit((x-a)/(b-a),0,1);
    return u*u*(3-2*u);
}
inline float envelope(float a,float b,float c,float d,float t)
{
    return smooth(a,b,t)*(1-smooth(c,d,t));
}

// CMU soccer plant / athletic kick balance and football reach proxies.
// Sample in *seconds* from the actual strike or challenge, with anticipation
// before frame 22 and a separately captured recovery after it. All final
// toe and glove alignments still come from live ball-space IK.
namespace Study
{
struct Frame
{
    int index,first;
    float delta;
    Frame(int id,float t) : index(id)
    {
        const float f=limit(t*60+22,0,57);
        first=int(f);
        delta=f-first;
    }
    float get(int c) const
    {
        const int a=Movement[index][first][c];
        const int b=Movement[index][first<57?first+1:first][c];
        return (a+(b-a)*delta)/64.f;
    }
    void balance(Pose& p,float amount) const
    {
        p.lean+=(get(0)-p.lean)*amount*.74f;
        p.twist+=(-get(1)-p.twist)*amount*.80f;
        p.roll+=(-get(2)-p.roll)*amount;
        p.gaze+=get(3)*amount*.4f;
        for(int side=0;side<2;++side)
        {
            const int channel=5+side*4;
            auto& arm=p.arm[side];
            arm.lift+=(get(channel)-arm.lift)*amount;
            arm.width+=(get(channel+1)-arm.width)*amount;
            arm.elbow+=(get(channel+2)-arm.elbow)*amount;
            arm.inward+=(get(channel+3)-arm.inward)*amount;
        }
    }
};
}
inline Pose sample(const SpecialTeams& k,const Drive& g,int j)
{
    using K=SpecialTeams;
    Pose p{};
    const float t=k.strikeTime();
    if(g.m[j].down>0)return p;
    if(j==k.kicker)
    {
        const bool punt=k.kind==K::Punt;
        // Keep gait during the approach. The hip leads the shin and the
        // instep accelerates last. Release the support foot into a hop.
        const float load=envelope(-.32f,-.14f,-.13f,.02f,t);
        const float swing=smooth(-.155f,.117f,t);
        const float snap=smooth(-.103f,.008f,t);
        const float recover=smooth(.127f,.415f,t);
        const float hop=envelope(.055f,.188f,.19f,.355f,t);
        const float land=envelope(.245f,.36f,.37f,.52f,t);
        p.body=p.legs=p.arms=envelope(-.35f,-.159f,.34f,.565f,t);
        p.hip=95-7*load+hop*(5+6*k.power)-10*land;
        p.lean=-9-11*load+19*swing-23*recover;
        p.twist=21*load-27*swing+31*recover;
        p.roll=(punt?6.f:13.f)*(1-recover);
        p.gaze=-24+40*smooth(.035f,.32f,t);
        p.leg[0]={11+19*load-22*hop+13*land,-18-21*load-10*hop-29*land,6,-39*hop};
        p.leg[1]={-36+swing*((punt?134.f:114.f)+13*k.power)-70*recover,
                  -106+100*snap-27*recover,7+6*load,-45+30*swing+10*recover};
        p.arm[0]={-16+55*swing,66-31*recover,21+28*recover,8};
        p.arm[1]={37-76*swing+48*recover,32+16*swing,28+24*recover,12};
        const Study::Frame film(int(k.kind),t);
        const float charge=envelope(-.35f,-.226f,.228f,.52f,t);
        film.balance(p,charge*(punt?.45f:.74f));
        const float plant=charge*(1-smooth(-.007f,.18f,t));
        p.hip+=plant*(.32f*film.get(19)-1.8f);
        // Align the loaded thigh, support knee and hands before the swing.
        // Keep the high punt extension and right boot fully authored around
        // contact. The soccer shot has a lower target and a bent knee.
        p.leg[0].thigh+=(film.get(13)-p.leg[0].thigh)*charge*.49f;
        p.leg[0].shin+=(film.get(14)-p.leg[0].shin)*charge*.60f;
        const float freeSwing=charge*(1-envelope(-.118f,-.014f,.093f,.254f,t));
        p.leg[1].thigh+=(film.get(16)-p.leg[1].thigh)*freeSwing*.74f;
        p.leg[1].shin+=(film.get(17)-p.leg[1].shin)*freeSwing*.84f;
        p.leg[1].toe+=(film.get(18)-p.leg[1].toe)*freeSwing*.61f;
        p.foot[0]={k.place+k.axis()*(punt?-.465f:.057f)-k.side()*.31f,.35f,
                   envelope(-.182f,-.082f,.052f,.155f,t)};
        const float travel=limit(t,punt?-.091f:-.052f,.045f)*(10+4*k.power);
        p.foot[1]={k.place+k.axis()*(travel-.038f),
                   (punt?63.f:6.f)+(punt?55.f:23.f)*travel+(punt?21.f:34.f)*travel*travel,
                   envelope(punt?-.148f:-.081f,punt?-.048f:-.014f,.009f,.06f,t)};
        if(punt)
        {
            const float catchSnap=smooth(.61f,1,k.stage==K::Snap?k.age/k.snapTime():k.stage==K::Ready?0.f:1.f);
            const V spot=k.stage==K::Snap?k.snapEnd():g.ball;
            for(int i=0;i<2;i++)
                p.hand[i]={spot,k.stage==K::Snap?128.f:100*g.z,catchSnap*(1-smooth(i?-.34f:-.54f,i?-.247f:-.38f,t))};
        }
    }
    else if(k.goal() && j==k.holder)
    {
        const float set=smooth(-.78f,-.55f,t);
        p.body=p.legs=p.arms=1-smooth(.14f,.59f,t);
        p.hip=52-4*set;
        p.lean=-17-26*set+14*smooth(.02f,.28f,t);
        p.gaze=-11-17*set+41*smooth(.025f,.32f,t);
        p.twist=26*(1-set);
        p.leg[0]={84,-88,14,0};p.leg[1]={1,-93,11,-75};
        const bool receiving=k.stage==K::Ready || k.stage==K::Snap;
        const V at=receiving?k.place+V{.20f,.22f}:k.strikeAt<0?g.ball:k.place;
        for(int i=0;i<2;i++)
        {
            p.arm[i]={55,16,29,16};
            p.hand[i]={at,receiving?54.f:k.strikeAt<0?100*g.z+set*(i?11.f:0.f):27.f,
                       1-smooth(i?-.018f:-.36f,i?.085f:-.15f,t)};
        }
    }
    else if(k.kind!=K::Kickoff && j==k.center)
    {
        const float release=smooth(0,.13f,k.elapsed);
        p.body=p.legs=p.arms=1-smooth(.045f,.27f,k.elapsed);
        p.hip=73+9*release;p.lean=-62+19*release;p.gaze=-15+23*release;
        for(int i=0;i<2;i++)
        {
            p.leg[i]={58,-88,20,0};p.arm[i]={56-51*release,10,10+22*release,8};
            p.hand[i]={{0,k.spot-.85f*release},16+27*release,1-smooth(.077f,.156f,k.elapsed)};
        }
    }
    else if(j==k.returner && k.stage==K::Flight && k.up<0 && g.z<4.4f)
    {
        const float nearBall=1-smooth(.84f,2.9f,(g.ball-g.m[j].p).length());
        p.body=p.arms=nearBall*(1-smooth(1.85f,4.4f,g.z));
        p.lean=-8;p.gaze=23;p.hip=87+4*smooth(.9f,2.2f,g.z);
        for(int i=0;i<2;i++)
        {
            p.arm[i]={64,17,46,28};
            p.hand[i]={g.ball,100*g.z,nearBall*(1-smooth(1.95f,2.8f,g.z))};
        }
    }
    else if(defense(j) && (k.rushAttempt[j].at>0 || k.blocker==j))
    {
        const auto& attempt=k.rushAttempt[j];
        const bool hit=k.blocker==j;
        const float u=k.elapsed-(hit?k.blockAt:attempt.at);
        const float z=hit?k.blockHeight:attempt.height;
        const float high=smooth(1.05f,2.15f,z);
        const float load=envelope(-.26f,-.178f,-.17f,-.082f,u);
        const float air=hi(0,1-((u-.017f)*(u-.017f))/.042f)*high;
        const float land=envelope(.13f,.242f,.255f,.386f,u);
        const float stretch=envelope(-.16f,-.012f,.03f,.195f,u);
        const float recoil=hit?envelope(0,.069f,.07f,.22f,u):0;
        p.body=p.legs=p.arms=envelope(-.274f,-.17f,.259f,.453f,u);
        p.hip=93-16*load+air*(17+.194f*g.ability(j).jump)-15*land;
        p.lean=-16-14*load+stretch*(43*high-26)+12*recoil-19*land;
        p.gaze=-4+23*high;
        p.twist=12*stretch-23*recoil;p.roll=8*stretch;
        for(int i=0;i<2;i++)
        {
            p.leg[i]={17+22*(load+land)+(i?-20:29)*air,-31-28*(load+land)-28*air,10,-31*air};
            p.arm[i]={32-56*load+(45+73*high)*stretch+23*recoil,23,42-36*stretch+40*recoil,10};
            p.hand[i]={hit?k.blockPoint:attempt.point,100*z,envelope(-.125f,-.018f,.012f,.092f,u)};
        }
        // Select a reach by estimated pass height, then smoothly adjust for
        // actual contact without swapping recordings on a successful block.
        const Study::Frame film((attempt.at>0?attempt.height:z)>1.42f?5:4,u);
        const float brace=envelope(-.27f,-.19f,.26f,.45f,u);
        const float release=1-envelope(-.136f,-.05f,.018f,.125f,u);
        film.balance(p,brace*(.22f+.37f*release));
        p.hip+=film.get(19)*brace*.36f;
        for(int i=0;i<2;++i)
        {
            auto& leg=p.leg[i];
            const float flex=brace*(.36f+.2f*release);
            leg.thigh+=(film.get(13+3*i)-leg.thigh)*flex;
            leg.shin+=(film.get(14+3*i)-leg.shin)*flex;
            leg.toe+=(film.get(15+3*i)-leg.toe)*flex*.6f;
        }
    }
    return p;
}
}
