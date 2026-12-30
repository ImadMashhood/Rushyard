#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/Cornerback.h"
#include <cmath>

int main()
{
    using P=PassPractice;
    int cases=0;
    for(bool narrow:{false,true})
    for(float side:{-1.f,1.f})
    for(int club=0;club<4;++club)
    {
        selectField(narrow);
        Drive g; configure(g,club,(club+1)%4);
        P p;
        p.setup(g,P::Go,side);p.script=2;
        V start=p.routeFor(2,0);
        const V other=p.routeFor(1,0);
        p.motionOffset=start.x>0?-2.15f:2.15f;
        assert((p.routeFor(1,0)-other).length()==0);
        assert(std::abs((p.routeFor(2,0)-start).length()-2.15f)<.001f);
        p.snap(g);
        p.discard=true;p.fire(g);
        for(int i=0;i<20;++i)p.step(g,Step);
        assert(!p.airborne && g.passing);
        p.launch(g,{side*3.f,g.spot-4},1.82f);
        assert(g.aim.x*side>Sideline && g.aim.y>g.spot);
        int flight=0;
        while(!p.ended && flight++<140)
        {
            p.step(g,Step);
            assert(std::isfinite(g.ball.x) && g.z>0);
        }
        assert(p.phase==P::Miss && !g.passing && g.call==Incomplete && g.ball.x*side>=Sideline);
        // Requesting a swat gets a deflection even with ideal catch odds.
        for(int intent:{-1,1})
        {
            p.setup(g,P::Go,side);
            assert(!p.discard && p.motionOffset==0);
            p.snap(g);p.fire(g);p.launch(g,g.m[0].p,1.7f);
            Cornerback cb;cb.reset(g,1);
            cb.playIntent=intent;cb.wave=1;cb.readBall=cb.two=true;
            const float z[2]={g.z,g.z};
            const V distant[2]={g.ball+V{2,0},g.ball+V{2,.1f}};
            cb.contact(g,p,distant,z,0);
            assert(!cb.stopped());
            const V near[2]={g.ball,g.ball+V{.06f,0}};
            cb.contact(g,p,near,z,0);
            if(intent<0)assert(!cb.stolen() && cb.stopped() && p.tipped && g.passing);
            else assert(cb.stolen() && !g.passing);
        }
        ++cases;
    }
    printf("%d context cases passed. Slot alignment, throwaway release, sideline cutoff, swat, pick and reach checks.\n",cases);
}
