#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/FlightGloves.h"
#include <cmath>

int main()
{
    int cases=0;
    for(bool narrow:{false,true})
    {
        selectField(narrow);
        Drive g;
        configure(g,0,1);
        PassPractice p;
        p.setup(g,PassPractice::Go,1);
        g.passing=p.airborne=true;
        p.phase=PassPractice::Flight;
        g.travel=p.originTime;
        g.ball=g.from={0,20}; g.z=p.launchZ=1.7f;
        p.velocity={0,20};p.vz=0;
        const V drop=p.landingPoint(g);
        assert(drop.y>26 && std::abs(p.heightAt(p.originTime+(drop.y-20)/20)-PassPractice::Turf)<.001f);
        AirDivePlan gate{};
        gate.arrival=16; gate.quality=.85f; gate.height=1.2f;
        assert(gate.autoReach({0,2},true));
        assert(!gate.autoReach({0,2.5f},true) && gate.autoReach({0,2.5f},false));
        assert(!gate.autoReach({0,3},false) && !gate.autoReach({0,1},true));
        for(int j=0;j<lineupSize();j++)
        {
            g.m[j].id=j%7;
            g.m[j].p={2,26};g.m[j].v={};
            // More than six metres from the ball, within a lateral dive of
            // its future path. This must work for linemen and DBs alike.
            const auto dive=AirDivePlan::find(g,p,j);
            assert(dive.assisted() && dive.axis.x<-.4f);
            assert((dive.goal-p.pointAt(g,g.travel+dive.arrival*Step)).length()<.0001f);
            assert(dive.height>PassPractice::Turf);
            assert(g.ball.y==20 && g.z==1.7f && p.velocity.y==20);
            g.m[j].p.x=12;assert(!AirDivePlan::find(g,p,j).assisted());
            g.m[j].p.x=2;
            g.m[j].down=1;assert(!AirDivePlan::find(g,p,j).assisted());
            g.m[j].down=0;
            g.z=p.launchZ=5;assert(!AirDivePlan::find(g,p,j).assisted());
            g.z=p.launchZ=PassPractice::Turf;assert(!AirDivePlan::find(g,p,j).assisted());
            g.z=p.launchZ=1.7f;
            ++cases;
        }
        // A tip creates an entirely new flight. No stale assist point.
        p.deflect(g,{-10,0},.1f,true);
        g.m[2].p={-3,22};
        auto redirected=AirDivePlan::find(g,p,2);
        assert(redirected.assisted() && redirected.axis.y<-.5f && redirected.goal.x<0);
        FlightGloves f;
        FlightGloves::Touch first;
        auto sweep=[&](int j,float dy,float offset)
        {
            f.sweepDive(j,{{-.08f,dy},0},{{offset,dy},0},g.ability(j),first);
        };
        // Overlapping dives use actual first entry irrespective of loop order.
        sweep(2,-.3f,.08f); sweep(10,-.2f,.50f);
        sweep(2,.2f,.08f);  sweep(10,.3f,.50f);
        assert(first.player==10 && !first.pocket && first.probability>0);
        f.diver[10].touched=true;
        auto glancing=first.probability; first={};
        sweep(10,-.2f,.5f); assert(first.player<0);
        sweep(2,-.3f,.08f); assert(first.player==2 && first.pocket && first.probability>glancing);
        first={};f.end=.1f;
        sweep(2,.3f,.08f);assert(first.player<0);
        // A ball crossing both gloves broadside at 20 m/s reaches a second
        // glove a fraction of a frame later while still touching the first.
        f={};first={};
        f.sweepDive(1,{{0,-.259f},0},{{0,-.407f},0},g.ability(1),first);
        f.sweepDive(1,{{0,.074f},0},{{0,-.074f},0},g.ability(1),first);
        assert(first.player==1 && first.pocket);
    }
    puts("Direction, assisted range, all 30 lineup slots, deflection, overlapping reaches, one roll and turf cutoff passed");
    assert(cases==30);
}
