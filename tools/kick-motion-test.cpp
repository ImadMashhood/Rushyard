#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/KickMotion.h"
#include <cmath>

using K=SpecialTeams;
using KickMotion::sample;

static void exercise(K::Kind kind,float steer,float dt)
{
    Drive g{};configure(g,0,1);K k;
    k.setup(g,kind,kind==K::Punt?29:kind==K::Kickoff?32:65);
    if(kind!=K::Kickoff)assert(sample(k,g,k.center).hand[1].weight==1);
    k.kick(g,steer,.9f,0);
    int held=0,plant=0;
    while(k.stage<K::Flight)
    {
        const auto old=g.ball;const float z=g.z;
        const bool receiving=k.stage==K::Approach;
        k.step(g,dt);
        const auto p=sample(k,g,k.kicker);
        assert(std::isfinite(p.hip) && p.hip>60 && p.hip<112);
        if(receiving)
        {
            assert((old-g.ball).length()<.16f && mag(z-g.z)<.09f);
            if(p.foot[0].weight>.99f)plant++;
            if(kind==K::Punt && p.hand[1].weight>.95f)held++;
            if(k.goal() && sample(k,g,k.holder).hand[1].weight>.95f)held++;
        }
    }
    assert(plant>4 && (kind==K::Kickoff || held>14));
    const auto boot=sample(k,g,k.kicker);
    assert(k.strikeTime()==0 && boot.foot[1].weight==1 && boot.foot[0].weight==1);
    assert((boot.foot[1].at-g.ball).length()<.05f && mag(boot.foot[1].z-100*g.z)<11);
    const float first=boot.leg[1].thigh;
    k.step(g,.13f);
    assert(sample(k,g,k.kicker).leg[1].thigh>first+25);
    k.step(g,.51f);
    assert(sample(k,g,k.kicker).body==0);
}

static void rush()
{
    Drive g{};configure(g,0,1);K k;
    k.setup(g,K::FieldGoal,65*YardMetres);k.kick(g,0,.9f,0);
    bool prepared=false;
    while(!k.blocked && k.elapsed<2)
    {
        k.step(g,Step,10,(k.place-g.m[10].p).unit());
        if(!k.blocked && sample(k,g,10).hand[1].weight>.02f)prepared=true;
    }
    assert(prepared && k.blocked && k.blocker==10);
    const auto p=sample(k,g,10);
    assert(p.hand[1].weight==1 && (p.hand[1].at-g.ball).length()<.001f);
    k.elapsed+=.47f;
    assert(!sample(k,g,10).body);
    // On a clean kick the automated edge rusher jumps, misses and lands.
    // The attempt radius must never grant contact by itself.
    k.setup(g,K::FieldGoal,65*YardMetres);k.kick(g,0,.9f,0);
    float highest=0,lowest=120;
    while(k.strikeTime()<.6f)
    {
        k.step(g,Step);
        const auto pose=sample(k,g,10);
        if(k.strikeTime()>0)highest=hi(highest,pose.hip);
        if(k.strikeTime()>.2f)lowest=lo(lowest,pose.hip);
    }
    assert(!k.blocked && highest>108 && lowest<86 && !sample(k,g,10).body);
}

static void timing()
{
    // A high-speed frame between two capture samples must interpolate all
    // channels. Calls outside the recording clamp both endpoints safely.
    for(int id=0;id<6;++id)
    {
        using namespace Yard::KickMotion::Study;
        float swing=0;
        for(int channel=0;channel<20;++channel)
        {
            assert(Frame(id,-2).get(channel)==Movement[id][0][channel]/64.f);
            assert(Frame(id,2).get(channel)==Movement[id][57][channel]/64.f);
            for(int frame=0;frame<57;++frame)
            {
                const float a=Movement[id][frame][channel]/64.f;
                const float b=Movement[id][frame+1][channel]/64.f;
                const float mid=Frame(id,(frame-21.5f)/60.f).get(channel);
                assert(mag((a+b)*.5f-mid)<.0002f);
                if(channel==16 || channel==17)swing+=mag(a-b);
            }
        }
        assert(swing>10);
    }
    // The FG and PAT use the same placement solver, with independently
    // captured balance through the same plant and follow-through.
    Drive g{};configure(g,0,1);
    K k;k.setup(g,K::FieldGoal,65*YardMetres);
    k.strikeAt=k.elapsed=1;
    const auto fg=sample(k,g,k.kicker);
    k.kind=K::ExtraPoint;
    const auto pat=sample(k,g,k.kicker);
    assert(mag(fg.arm[0].lift-pat.arm[0].lift)>1);
    assert(mag(fg.leg[0].shin-pat.leg[0].shin)>.1f);
    assert((fg.foot[1].at-pat.foot[1].at).length()==0 && fg.foot[1].z==pat.foot[1].z);
}

static void filmedBlock()
{
    // Keep the visible blocker responsible for the event in RY146. Other
    // defenders set up deeper in this drill to leave one clear rush lane.
    for(int offenseClub=0;offenseClub<4;++offenseClub)
        for(int defenseClub=0;defenseClub<4;++defenseClub)
        {
            Drive g{};configure(g,offenseClub,defenseClub);
            K k;k.setup(g,K::FieldGoal,65*YardMetres,17);
            g.m[10].p={-3.f,k.spot+3.2f};
            for(int j=0;j<lineupSize();++j)
            {
                if(defense(j) && j!=10)g.m[j].p.y=k.spot+14;
                if(offense(j) && j!=k.kicker && j!=k.holder && j!=k.center)
                    g.m[j].p.x=j%2?9.f:-9.f;
            }
            k.kick(g,0,.9f,0);
            int frame=18;
            while(!k.blocked && frame<96)
            {
                k.step(g,Step,10,(k.place-g.m[10].p).unit());
                ++frame;
            }
            assert(k.blocked && k.blocker==10 && frame-1>=93 && frame-1<=94);
            assert(k.rushAttempt[10].height>0 && k.rushAttempt[10].height<1.42f);
            const auto p=sample(k,g,10);
            for(const auto& hand:p.hand)
                assert(hand.weight==1 && (hand.at-g.ball).length()<.001f && mag(hand.z-100*g.z)<.001f);
        }
}

int main()
{
    for(bool narrow:{false,true})
    {
        selectField(narrow);
        for(auto kind:{K::Kickoff,K::Punt,K::FieldGoal,K::ExtraPoint})
            for(float angle:{-.75f,0.f,.75f})for(float dt:{Step,Step*.5f})
                exercise(kind,angle,dt);
        rush();
        timing();
        filmedBlock();
        puts(narrow?"8v8 special team poses passed":"7v7 special team poses passed");
    }
}
