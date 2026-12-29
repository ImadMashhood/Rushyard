#include "../../Unreal/Rushyard/Source/Rushyard/AirMotion.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main()
{
    using namespace Yard;
    int combinations = 0, count = 0;
    for (int side : {0,1}) for (int play=0; play<4; ++play)
    for (int receiver : {1,2,3,6}) for (bool bank : {true,false})
    for (float time : {.11f,.65f,1.33f,2.5f})
    {
        Drive g;
        g.init();
        g.side=side;
        g.spot=side ? 50 : 10;
        g.set();
        g.phase=Live;
        g.play=play;
        g.clock=time;
        assert(!RushAir::ReadCatch(g).reach && !RushAir::ReleaseTime(g,false));
        g.throwTo(receiver,bank);
        assert(g.passing && g.duration>=.25f);
        const auto target = RushAir::Landing(g);
        assert((target-g.route(receiver,g.clock+g.duration)).length()<.35f);
        const auto delay = RushAir::ReleaseTime(g,false);
        assert(delay>.06f && delay<.4f*g.duration);
        assert(RushAir::ReleaseTime(g,true)==lo(.14f,g.duration*.29f));
        g.pressuredRelease=true;
        assert(RushAir::ReleaseTime(g,false)<delay);
        assert(RushAir::ReadPass(g,false).rush==1);
        g.pressuredRelease=false;
        float lastReach=0, lastFinish=0;
        for (int frame=0; frame<=int(g.duration*60)+1; ++frame)
        {
            g.travel = lo(g.duration,frame/60.f);
            const auto p = RushAir::ReadPass(g,false);
            const auto c = RushAir::ReadCatch(g);
            assert(0<=p.cock && p.cock<=1 && p.extend<=p.cock && p.finish<=p.extend);
            assert(p.finish>=lastFinish && c.reach>=lastReach);
            assert(c.lift<=c.reach && c.height>=-27 && c.height<36 && mag(c.lateral)<=1);
            lastReach=c.reach;
            lastFinish=p.finish;
            ++count;
        }
        assert(lastReach==1);
        g.m[receiver].p=target;
        g.m[8].p=target;
        const auto contested=RushAir::ReadCatch(g);
        assert(contested.challenge==1 && contested.missed==0);
        g.m[receiver].p.x+=3;
        assert(RushAir::ReadCatch(g).missed==1);
        if (!side)
        {
            g.plays=1;
            assert(RushAir::ReadCatch(g).missed==0);
        }
        ++combinations;
    }
    std::cout << combinations << " pass scenarios, " << count << " time samples\n";
}
