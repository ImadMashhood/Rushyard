#include "../test-fixture.h"
#include "../../Unreal/Rushyard/Source/Rushyard/BlendDrill.h"
#include "../../Unreal/Rushyard/Source/Rushyard/AirMotion.h"
#include <cmath>
static Drive pocket(int side,float flank)
{
    Drive g{};
    g.init();g.side=side;g.spot=30;g.set();g.phase=Live;g.clock=.7f;
    for(int i=0;i<14;i++)g.m[i].p={float(i-7),55};
    g.m[0].p=g.ball={0,30-3.f*g.dir()};
    g.m[11].p=g.ball+V{flank*.90f,0.f};
    g.m[11].v=(g.ball-g.m[11].p).unit()*14;
    g.m[2].p=g.route(2,g.clock);
    return g;
}
int main()
{
    for(int scene=0;scene<4;scene++)
    {
        Drive g{};
        configure(g,0,1);
        bool overlap=false;
        for (int t=0;t<RushDrill::Length;t++)
        {
            RushDrill::Step(g,scene,t);
            overlap|=g.passing && g.travel<=g.releaseSeconds() && g.m[0].down>0;
        }
        if(scene==0) assert(!g.pressuredRelease && g.releaseHit.grip.lead<0);
        if(scene==1) assert(g.pressuredRelease && !g.releaseHit.falling);
        if(scene==2) assert(g.pressuredRelease && g.releaseHit.falling && overlap && !g.injury);
        if(scene==3) assert(g.carrier==2 && g.hit==9 && g.phase==Dead);
    }
    for(int side:{0,1}) for(float flank:{-1.f,1.f}) for(bool bank:{false,true})
    {
        Drive a=pocket(side,flank);
        a.contact(11);
        assert(a.wrap.lead==11);
        a.throwTo(2,bank);
        assert(a.passing && a.pressuredRelease && a.releaseHit.falling && !a.engaged(11));
        assert(a.releaseHit.lateral*flank*a.dir()>0);
        Drive b=pocket(side,flank);
        b.throwTo(2,bank);
        const float duration=b.duration, release=b.releaseSeconds();
        b.travel=release-Step;
        b.stepRelease(Step);
        assert(b.releaseHit.falling && !b.pressuredRelease && b.duration==duration && b.releaseSeconds()==release);
        assert(!b.collision.confirmed && b.phase==Live);
        for(int k=0;k<60;k++) b.stepRelease(Step);
        assert(!b.releaseHit.active());
        b.set(); assert(b.releaseHit.grip.lead==-1);
        Drive c=pocket(side,flank);
        c.throwTo(2,bank);
        c.travel=c.releaseSeconds()+Step;
        c.stepRelease(Step);
        assert(!c.releaseHit.active() && !c.m[0].down);
        Drive d=pocket(side,flank);
        d.contact(11); d.wrap.balance=.10f; d.throwTo(2,bank);
        assert(!d.passing && !d.releaseHit.active() && d.engaged(0));
    }
    puts("PASS clean, light, heavy, catch, pre/post release, late sack gate, both directions and banks");
}
