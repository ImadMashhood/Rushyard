#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/FlightGloves.h"
#include <cmath>
int main()
{
    Skill average{};
    average.hands=average.secure=75;
    assert(std::abs(FlightGloves::odds(average,false)-.10f)<1e-6f);
    assert(std::abs(FlightGloves::odds(average,true)-.13f)<1e-6f);
    auto better=average;
    better.secure++;
    assert(FlightGloves::odds(better,false)>.10f);
    better=average;better.hands++;
    assert(FlightGloves::odds(better,false)>.10f);
    Drive g; configure(g,0,1);
    FlightGloves sweep;
    V hands[4]={{0,0},{.6f,0},{0,-.15f},{.8f,0}};
    float height[4]={1,1,1,1};
    g.ball={0,-.4f};g.z=1;
    sweep.sample(g,hands,height);
    g.ball.y=.4f;sweep.sample(g,hands,height);
    assert(sweep.first(0)==-1 && sweep.first(3)==2 && sweep.first(1)==0);
    assert(!sweep.roll(2,average,.101f) && sweep.first(3)==0);
    assert(sweep.roll(0,average,.099f) && sweep.winner==0);
    assert(!sweep.roll(0,average,0));
    // Trap on one tick between physics samples. Reject hands far apart in time.
    sweep={};hands[0]={-.08f,0};hands[1]={.08f,0};
    g.ball.y=-.3f;sweep.sample(g,hands,height);
    g.ball.y=.3f;sweep.sample(g,hands,height);
    float a=0,b=0;
    assert(sweep.dive(a,b) && a<.09f && b<.09f);
    assert(sweep.roll(0,average,.12f) && sweep.both);
    hands[0]={0,-.21f};hands[1]={0,.21f};sweep={};
    g.ball.y=-.3f;sweep.sample(g,hands,height);
    g.ball.y=.3f;sweep.sample(g,hands,height);
    assert(!sweep.dive(a,b));
    assert(sweep.receive(a,b) && lo(a,b)<.001f);
    // Cross the turf and palm on the same tick, in both possible orders.
    for(int k=0;k<2;++k)
    {
        sweep={};hands[0]={0,k?.28f:-.12f};height[0]=.14f;
        g.ball.y=-.4f;g.z=.21f;sweep.sample(g,hands,height);
        g.ball.y=.4f;g.z=.01f;sweep.sample(g,hands,height);
        assert(sweep.first(1)==(k?-1:0));
        sweep.sample(g,hands,height);
        assert(sweep.first(1)<0);
    }
    // One unsuccessful roll, no retries from the other hand against a pinned ball.
    sweep={};hands[0]={0,0};height[0]=1;
    g.ball={};g.z=1;
    sweep.sample(g,hands,height);
    assert(!sweep.roll(sweep.first(1),average,.5f));
    for(int i=0;i<20;++i){sweep.sample(g,hands,height);assert(sweep.first(1)<0);}
    using P=PassPractice;
    P p;p.setup(g,P::Slant,1);p.snap(g);p.fire(g);
    for(int i=0;i<20;i++)p.step(g,Step);
    p.launch(g,{0,11},1.7f);
    while(!p.due(g))p.step(g,Step);
    p.resolve(g,1,1,.5f,true);
    assert(p.loose && g.passing && !p.ended);
    const auto v=p.velocity, target=g.aim;
    p.choose(g,P::LayoutCatch);
    assert(p.intent==P::LayoutCatch && !p.loose);
    assert((p.velocity-v).length()==0 && (g.aim-target).length()==0);
    while(!p.due(g))p.step(g,Step);
    p.resolve(g,.08f,.10f,.5f,true);
    assert(p.phase==P::Complete && p.downOnCatch());
    // Identical flight and glove geometry, on either team, with rolls on
    // opposite sides of each actual athlete's threshold.
    for(int actor=0; actor<2; ++actor)
    for(bool win:{false,true})
    {
        Cornerback cb;
        p.setup(g,P::Go,1);cb.reset(g,1);p.snap(g);p.fire(g);p.launch(g,{0,11},1.6f);
        const int j=actor*2;
        const auto attempts=p.catches;
        sweep={}; hands[j]=g.ball;height[j]=g.z;
        sweep.sample(g,hands,height);
        const int glove=sweep.first(1<<actor);
        assert(glove==j);
        const auto odds=FlightGloves::odds(g.ability(actor?Cornerback::Slot:1),false);
        assert(sweep.contest(g,p,cb,glove,odds+(win?-.001f:.001f))==win);
        assert(!sweep.contest(g,p,cb,glove,0.f));
        if(!win)assert(g.passing && p.loose && p.catches==attempts);
        else if(actor)assert(!g.passing && cb.stolen() && g.carrier==Cornerback::Slot && p.catches==attempts);
        else assert(!g.passing && g.carrier==1 && p.phase==P::Complete && p.catches==attempts+1);
        hands[j]={50,50};
    }
    printf("Falling odds, one roll, glove order, dive sweep, late save and turf cutoff passed\n");
}
