#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/Scrimmage.h"

int main()
{
    for (bool narrow : {false, true, false})
    {
        selectField(narrow);
        assert(lineupSize() == (narrow ? 16 : 14));
        assert(mag(yards(2 * Sideline) - (narrow ? 40.f : 160.f / 3)) < .001f);
        assert(mag(yards(FieldLength) - 100) < .001f);
        assert(mag(Scrimmage::carrySpeed(10) - 9.6f) < .001f);
        Drive g;
        configure(g, 0, 1);
        PassPractice pass;
        for (float sign : {-1.f, 1.f})
            for (int route = 0; route < PassPractice::Count; ++route)
            {
                pass.setup(g, route, sign);
                Scrimmage s;
                s.setup(g, sign);
                s.spread = true;
                s.eight = narrow;
                s.alignLine(g);
                pass.swingOrigin = g.m[Scrimmage::Back].p;
                for (int i : {1, 2, 3, 6})
                    for (int tick = 0; tick <= 360; ++tick)
                        assert(mag(pass.routeFor(i, tick * Step).x) < Sideline);
                assert(s.enabled(CenterSlot) == narrow && s.defender(DeepSlot) == narrow);
                for (int i : Scrimmage::Offense) assert(offense(i) && s.enabled(i) == (i < lineupSize()));
                for (int i : Scrimmage::Defense) assert(defense(i) && s.defender(i) == (i < lineupSize()));
                if (narrow)
                {
                    assert(g.m[4].p.x < g.m[CenterSlot].p.x && g.m[CenterSlot].p.x < g.m[5].p.x);
                    g.m[CenterSlot].id = 0;
                    g.m[11].p = {0, g.spot + .3f};
                    g.m[11].v = {0, -5};
                    s.protectMiddle(g, Step, 0, false);
                    assert(g.block[CenterSlot].other == 11 && g.block[11].other == CenterSlot);
                }
                Man runner{}, safety{};
                runner.p = {sign * (Sideline - 2), 30};
                runner.v = {sign * 5, 6};
                safety.p = {0, 48};
                V target = Scrimmage::cutoff(runner, safety, 8, 1, true);
                assert(mag(target.x) < Sideline && target.y > runner.p.y);
            }
    }
    puts("Practice widths, routes, lineup, center block, speed and sideline pursuit passed");
}
