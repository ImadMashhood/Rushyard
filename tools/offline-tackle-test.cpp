// g++ -std=c++20 tools/offline-tackle-test.cpp -o /tmp/test-shed && /tmp/test-shed
#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/TackleBalance.h"

int main()
{
    for(bool narrow:{false,true})
    for(bool pick:{false,true})
    {
        Yard::selectField(narrow);
        Drive g{};
        g.init();
        const int runner=pick?8:3,defender=pick?3:8;
        auto& r=g.m[runner];auto& d=g.m[defender];
        const float dir=pick?-1.f:1.f;
        r.p={0,22};r.v={0,7*dir};
        d.p={0,22-1.75f*dir};d.v=r.v;
        assert(tackleLine(r,d,.057f,dir).y*dir>.9f);
        d.v={0,2*dir};
        assert(!tackleLine(r,d,.057f,dir).length());
        for(int side:{0,1})
        {
            Drive b{};configure(b,0,1);
            b.carrier=runner;
            int guard=pick?9:2, chaser=defender;
            b.m[guard].p={0,24};b.m[chaser].p={0,24.8f};
            b.m[guard].v={0,side?0.f:8.f};b.m[chaser].v={0,side?-8.f:0.f};
            const int loser=side?guard:chaser;
            assert(b.truck(guard,chaser)==loser && b.m[loser].down>0);
            assert(b.truck(guard,chaser)==-1);
        }
        r.p={0,22};r.v={0,7};
        d.p={0,22.6f};d.v={0,-6};
        const int team=Yard::offense(defender)?g.side:1-g.side;
        const float neutral=tackleMatchup(g,runner,defender);
        auto& strength=g.force[team][d.id];
        strength=.85f;
        assert(tackleMatchup(g,runner,defender)>neutral);
        strength=1.25f;
        assert(tackleMatchup(g,runner,defender)<neutral);
        strength=1.f;
        assert(!shedOffline(g,runner,defender,true,false));
        d.p={0,21.4f};d.v={0,8};
        // Speed alone no longer beats an equally matched pursuit tackle.
        assert(!shedOffline(g,runner,defender,false,false));
        assert(shedOffline(g,runner,defender,false,true));
        assert(d.down>0 && r.contact>0 && r.v.y>0 && r.v.y<7);
        r.v={};d.down=0;
        assert(!shedOffline(g,runner,defender,false,true));
    }
    for(int dir:{-1,1})
    {
        Yard::WrapProgress held{},moving{},slipped{},power{};
        for(int i=1;i<=42;++i)
        {
            assert(held.update(i*8,dir*55.f,.3f,0,true)==(i>=31));
            assert(!moving.update(i*8,dir*55.f+i*.03f,1.8f,0,true));
            assert(!slipped.update(i*8,dir*55.f,0,0,i!=22));
            assert(power.update(i*8,dir*55.f,.3f,20,true)==(i>=39));
        }
        assert(!held.update(42*8,dir*55.f,0,0,true));
    }
    puts("Tackle fallback passed on both fields and returns");
}
