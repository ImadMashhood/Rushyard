#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/CornerMotion.h"
#include <cmath>
int main()
{
    Drive g{};
    PassPractice p;
    Cornerback c;
    using CB=Cornerback;
    using P=PassPractice;
    // Higher defender ratings should reach contact sooner. Better
    // receivers should be harder to dislodge under the same load.
    Skill wr{},db{};
    assert(wr.catchPressureThreshold(db)==1.f);
    db.impact+=15;
    assert(wr.catchPressureThreshold(db)<1.f);
    const float impact=wr.catchPressureThreshold(db);
    db.tackle+=15;
    assert(wr.catchPressureThreshold(db)<impact);
    wr.secure+=25;
    assert(wr.catchPressureThreshold(db)>1.f);
    const float grip=wr.catchPressureThreshold(db);
    wr.hands+=10;
    assert(wr.catchPressureThreshold(db)>grip);
    int reps=0, high=0, swats=0, mirror=0;
    for(int club=0;club<4;++club)
    for(int mode=1;mode<=3;++mode)
    for(int lane=0;lane<P::Count;++lane)
    for(int kind=0;kind<3;++kind)
    for(int sign:{-1,1})
    {
        configure(g,club,(club+1)%4);
        p.setup(g,lane,sign);
        c.reset(g,mode);
        auto& db=g.m[CB::Slot];
        assert(c.active && !c.readBall && db.p.y>g.m[1].p.y);
        for(const auto& skill:g.skill[1]) assert(g.ability(CB::Slot).cover>=skill.cover);
        auto start=db.p;
        p.snap(g);
        for(int k=0;k<68;++k)
        {
            p.step(g,Step);c.advance(g,p,Step);
            if(k<4) assert((db.p-start).length()<.00001f);
            assert(!c.readBall && !c.wave && !c.leap);
        }
        p.fire(g);
        for(int k=0;k<20;++k)
        {
            p.button(g,k<(kind==0?3:kind==1?12:26));
            p.step(g,Step); c.advance(g,p,Step);
        }
        p.launch(g,{0,11},1.75f);
        const V end=g.aim;
        for(int k=0;k<240&&!p.due(g);++k)
        {
            p.step(g,Step); c.advance(g,p,Step);
            if(k<5)assert(!c.readBall);
            assert(std::isfinite(db.p.x)&& std::isfinite(db.p.y));
            assert((db.p-g.m[1].p).length()>.60f);
            assert((end-g.aim).length()<.0001f);
            assert(c.wave>=0 && c.wave<=1 && c.leap>=0 && c.leap<=.5f);
            assert(db.v.length()<11);
            high+=c.leap>.01f;
            swats+=c.action==CB::SwatLeft || c.action==CB::SwatRight;
        }
        if(sign<0 && db.p.x<0) ++mirror;
        assert(c.readBall && p.due(g));
        ++reps;
    }
    assert(high && swats && mirror);
    // The ball crosses the palms completely in one tick. Only two
    // reachable gloves can secure a pick. A distant defender gets nothing.
    for(int test=0;test<5;++test)
    {
        configure(g,0,1);p.setup(g,P::Go,1);c.reset(g,1);
        p.snap(g);p.fire(g);p.launch(g,{0,11},1.75f);
        c.readBall=true; c.wave=1; c.two=test!=2;
        const V hands[2]={{-.08f,15},{test==3?.7f:.08f,15}};
        const float heights[2]={1.6f,1.6f};
        g.z=1.6f;g.ball={test==0?1.f:0.f,14.78f};
        c.contact(g,p,hands,heights,0);
        assert(!c.stopped());
        g.ball.y=15.22f;
        c.contact(g,p,hands,heights,test==4?1.f:0.f);
        if(!test){assert(g.passing && !c.stopped());continue;}
        assert(!p.due(g) && p.catches==0);
        assert(c.stolen()==(test==1));
        if(test==1)assert(p.ended && !g.passing && g.carrier==CB::Slot && g.call==Pick);
        else assert(c.result==CB::Breakup && p.tipped && p.loose && g.passing);
        for(int i=0;i<100;i++)
        {
            c.advance(g,p,Step);
            if(!test || c.stolen()) continue;
            p.step(g,Step);
            if(g.z<=P::Turf){ p.incomplete(g); break; }
        }
        if(test!=1)assert(g.z<=.111f && p.ended && g.call==Incomplete);
        p.setup(g,P::Go,1);c.reset(g,0);
        assert(!c.active && !c.stopped() && !p.ended);
    }
    // A manually aimed dive can touch a pass before automatic reach begins.
    // The same pass must miss if the gloves are low or the dive never starts.
    for(int test=0;test<4;++test)
    {
        configure(g,0,1);p.setup(g,P::Go,1);c.reset(g,1);
        p.snap(g);p.fire(g);p.launch(g,{0,11},1.75f);
        const V hands[2]={{-.08f,15},{test==3?.7f:.08f,15}};
        const float height=test==1?1.f:1.6f;
        const float heights[2]={height,height};
        g.z=1.6f;g.ball={0,14.78f};
        assert(!c.playingBall());
        c.contact(g,p,hands,heights,0,test!=0);
        g.ball.y=15.22f;
        c.contact(g,p,hands,heights,0,test!=0);
        if(test<2) assert(!c.stopped() && g.passing);
        if(test==2) assert(c.stolen() && g.carrier==CB::Slot);
        if(test==3) assert(c.result==CB::Breakup && p.tipped && g.passing);
    }
    p.setup(g,P::Go,1);
    p.snap(g);c.reset(g,1);p.phase=P::Complete;p.since=.25f;
    g.m[CB::Slot].p=g.m[1].p+V{0,.75f};
    // A close corner cannot whistle a reception dead. The contact solver
    // owns both athletes as soon as this pass becomes a live catch.
    c.advance(g,p,Step);
    assert(!p.ended && c.result==CB::Open);
    printf("%d route and coverage reps, swept glove contact, deflection, return, reset and live catch passed\n",reps);
}
