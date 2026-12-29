#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/FlightGloves.h"
#include <cmath>

using P=PassPractice;

int main()
{
    for(bool narrow:{false,true})
    for(float side:{-1.f,1.f})
    {
        selectField(narrow);
        Drive g;configure(g,0,1);
        P p;
        p.setup(g,P::Go,side);p.snap(g);
        for(int i=0;i<90;++i)p.step(g,Step);
        const V stem=g.m[1].p;
        p.fire(g);
        p.airborne=true;
        p.originTime=g.travel=0;
        g.from=g.ball={stem.x,stem.y-12.f};
        g.z=p.launchZ=1.65f;
        g.duration=.65f;
        g.aim=stem-V{0,.7f};
        p.velocity=(g.aim-g.from)*(1.f/g.duration);
        p.targetZ=.82f;
        p.vz=(p.targetZ-p.launchZ)/g.duration+.5f*g.duration*P::Gravity;
        const V initial=p.velocity;
        p.planCatch(g);
        assert(p.chasing && p.shortPass && p.read.comeback && p.window.low>.48f);
        bool reversed=false;
        for(int i=0;i<39;++i)
        {
            const auto before=g.m[1];
            p.step(g,Step);
            assert((g.m[1].v-before.v).length()<=33.01f*Step);
            assert((g.m[1].p-before.p).length()<8.5f*Step);
            reversed|=g.m[1].v.y<-.5f;
            assert((g.ball-g.from-initial*g.travel).length()<.0001f);
        }
        assert(reversed && p.due(g) && (g.ball-g.m[1].p).length()<.72f);

        const V sideline{side*(Sideline-.08f),32};
        auto bound=CatchRead::read(g,sideline,{0,1},{0,-1},sideline,.41f,1.3f);
        assert(mag(bound.station.x)<=Sideline-.329f && bound.side==side && bound.boundary>.9f);
        assert(bound.deep>.9f);
        // A defender on one side should put the catch across the opposite pad.
        const V contact{0,35},base{0,34.48f};
        auto clear=CatchRead::read(g,contact,{0,1},{0,-1},base,.37f,1.36f);
        g.m[9].p={side*.9f,35};g.m[9].v={};
        auto shield=CatchRead::read(g,contact,{0,1},{0,-1},base,.37f,1.36f);
        assert(clear.pressure==0 && shield.pressure>.7f && shield.station.x*side>.07f);

        FlightGloves f;
        float a=2,b=2;
        f.last[0]={{0,-.25f},0};f.now[0]={{0,.25f},0};
        f.last[1]=f.now[1]={{.70f,0},0};
        assert(!f.gather(0,a,b) && !f.gather(1,a,b) && f.gather(-1,a,b));
        assert(a<.001f && b>.65f);
        f.end=.1f;
        assert(!f.gather(-1,a,b)); // before turf only
        f.end=1;
        f.last[0].xy.y=-2;
        assert(!f.gather(-1,a,b)); // animation reset, impossible hand speed

        // A defender glances a ball, then an unintended teammate can lay
        // out into the new flight before the first bounce.
        g.ball={0,36};g.z=1.45f;g.passing=p.airborne=true;
        p.deflect(g,{side*10.f,0},1.6f,true);
        g.m[2].p={side*3.f,38};g.m[2].v={};
        const auto next=AirDivePlan::find(g,p,2);
        assert(next.assisted() && next.axis.y<-.5f && next.height>p.surface());
        assert(!p.shortPass && !p.read.comeback);
        g.z=p.launchZ=4.9f;
        assert(!AirDivePlan::find(g,p,2).assisted());
    }
    puts("Both widths and sides passed underthrow plant, low catch, boundary, pressure, one-hand sweep, deflected dive and high miss.");
}
