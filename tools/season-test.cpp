// Stress the match lifecycle with reproducible input changes.
#include "test-fixture.h"
#include <random>
#include <cmath>
#include <cstring>
int main(int argc,char **argv)
{
    const bool tour=argc==2 && std::strcmp(argv[1],"--tour")==0;
    std::mt19937 gen(747);
    int snaps = 0, home = 0, away = 0, impact = 0, bank = 0, sub = 0;
    int doubles=0,steals=0,combos=0,stops=0,best=0; int tackles=0, alerts=0, dazed=0, knockouts=0;
    for (int a = 0; a < 4; a++)
        for (int b = 0; b < 4; b++)
            if (a != b)
                for (int trial = 0; trial < 10; trial++)
                {
                    Drive d{};
                    configure(d, a, b);
                    if (tour) d.tourRound=(b-a+4)%4-1;
                    if (d.tourRound==2) d.score[1]=2;
                    V stick{};
                    for (int f = 0; f < 60 * 1400 && d.phase != Final; f++)
                    {
                        int press = 0, hold = 0;
                        if (d.phase == Huddle)
                        {
                            press = (gen() % 4 == 0 && !d.side) ? Handoff : Snap;
                            if (gen() % 2)
                                press |= Next;
                            if (tour && d.style==100)
                                press |= d.highlights.stored?Power:StorePower;
                            else if (!tour && d.style==100 && gen()%2)
                                press |= Power;
                            snaps++;
                        }
                        else if (d.phase == Live)
                        {
                            if (f % 13 == 0)
                                stick = V{float(int(gen() % 3) - 1), d.side ? -1.f : 1.f}.unit();
                            if (gen() % 4)
                                hold |= Boost;
                            if (gen() % 20 == 0)
                                press |= Switch;
                            if (gen() % 32 == 0)
                                press |= Move;
                            if (!d.side && !d.passing && !d.committed)
                            {
                                if (gen() % 2)
                                    stick = {};
                                if (d.clock > .5f && gen() % 21 == 0)
                                {
                                    press |= 2 << (gen() % 4);
                                    if (gen() % 2)
                                        hold |= Bank;
                                }
                            }
                            if (gen() % 115 == 0)
                                press |= ShoulderHit;
                            if (gen() % 1300 == 0)
                                press |= Juice;
                        }
                        else if (d.phase == Dead)
                        {
                            if ((d.canCharge() || d.clash.clock>0) && f%10==0)
                                press |= Rally;
                            if (d.after > .6f && !d.canCharge() && !d.clash.clock)
                                press |= Snap;
                            if (d.after > .1f && gen() % 6 == 0)
                                press |= Move;
                            if (gen() % 9 == 0)
                                press |= Finish;
                            if (d.injury && !d.side && d.shots && gen() % 8 == 0)
                                press |= Juice;
                        }
                        if (d.timing && d.meter > .5f && gen() % 10 == 0)
                            press |= Juice;
                        int old = d.phase;
                        d.step(Step, stick, press, hold);
                        if (old == Live && d.phase == Dead)
                        {
                            tackles += d.hit>=7 && d.call!=Pick;
                            if (d.collision.confirmed)
                            {
                                assert(d.hit>=7 && d.call!=Pick && !d.wrap.stopped);
                                if (d.collision.outCold()) { ++knockouts; assert(d.injury==2 && !d.canHit()); }
                                else if (d.collision.dazed()) { ++dazed; assert(d.injury==1); }
                                else { ++alerts; assert(!d.injury); }
                            }
                            impact += d.injury > 0;
                            bank += d.banked;
                        }
                        for (int i = 0; i < 14; i++)
                        {
                            auto& p = d.m[i];
                            int team = i < 7 ? d.side : 1 - d.side;
                            assert(p.id >= 0 && p.id < 10);
                            assert(d.phase == Final || !d.out[team][p.id]);
                            assert(std::isfinite(p.p.x) && std::isfinite(p.p.y));
                            for (int j = i + 1; j < (i < 7 ? 7 : 14); j++)
                                assert(p.id != d.m[j].id);
                        }
                        assert(d.down >= 1 && d.down <= 4 && d.style >= 0 && d.style <= 100);
                        assert(std::isfinite(d.ball.x) && std::isfinite(d.ball.y));
                    }
                    assert(d.phase == Final);
                    doubles+=d.highlights.doubles; steals+=d.highlights.steals;
                    combos+=d.highlights.combos; stops+=d.highlights.stops;
                    if (d.highlights.best>best) best=d.highlights.best;
                    assert(d.highlights.doubles>=d.highlights.steals && best<=4 && d.score[1]>=0);
                    home += d.score[0] == 7;
                    away += d.score[1] == 7;
                    for (auto& team : d.out)
                        for (int lost : team)
                            sub += lost != 0;
                }
    if (tour) assert(doubles>0 && steals>0 && combos>0 && stops>0 && best==4);
    if (tour) printf("Tour gameplay sample (120 matches): %d doubles, %d steals, %d combos, %d stops, best %d\n",doubles,steals,combos,stops,best);
    printf("%d tackles including %d alert, %d dazed and %d KO pad impacts\n",tackles,alerts,dazed,knockouts);
    assert(alerts>dazed && dazed>knockouts && knockouts>0);
    printf("Home %d / CPU %d, %d snaps, %d injury reports, %d banks, %d substitutions\n", home, away, snaps,
           impact, bank, sub);
}
