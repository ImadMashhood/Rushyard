#include "../Unreal/Rushyard/Source/Rushyard/Training.h"
#include "../Unreal/Rushyard/Source/Rushyard/PadSweep.h"
#include "../Unreal/Rushyard/Source/Rushyard/BallMotion.h"
#include <cassert>
#include <cstdio>
using namespace Yard;
int main()
{
    TrainingSet run;
    run.kind=TrainingSet::Run;
    for(int i=1;i<=10;++i)
    {
        run.begin();run.stage=TrainingSet::LiveRep;
        run.evade(8,{0,-2},2,false,false,false,.016f);
        assert(run.points==run.prior);
        run.evade(8,{0,1},1,true,false,false,.016f);
        run.evade(8,{0,-2},2,false,false,false,.016f);
        run.evade(8,{0,-2},2,false,false,true,.016f);
        run.evade(7,{0,0},0,false,true,false,.016f);
        run.evade(7,{0,1},1,false,false,true,.016f);
        run.finish(true);run.finish(true);
        assert(run.points==550*i && run.successes==i && run.awards==2*i);
    }
    TrainingSet pass;pass.kind=TrainingSet::Pass;
    pass.begin();pass.finish(true);pass.begin();pass.finish(true,true);
    pass.begin();pass.finish(false);
    assert(pass.points==350 && pass.successes==2);
    // Opposite pad centers swapped in a single long step.
    auto entry=Pads::intercept({-.38f,0},{.37f,0},.32f);
    assert(entry.normal.x<0 && entry.depth>.68f);
    const auto compressed=Pads::intercept({-.38f,0},{.37f,0},.52f);
    assert(.37f+compressed.depth*compressed.normal.x<-.519f);
    assert(!Pads::intercept({-.4f,.55f},{.4f,.55f},.52f).depth);
    assert(Pads::resistance(1.16f,1.2f,2)>Pads::resistance(.94f,.89f,0));
    for(bool narrow:{true,false})
    {
        selectField(narrow);Arena.reset();
        Arena.add({Sideline+5,40},{.32f,3},1.1f);
        float z=.5f,u=0;
        V p={Sideline+6,40},v={23,0};
        assert(Arena.resolve({Sideline+4,40},z,p,z,v,u,.1f));
        assert(p.x<Sideline+4.7f && v.x<0);
        z=2;v={20,0};p={Sideline+6,40};
        assert(!Arena.resolve({Sideline+4,40},z,p,z,v,u,.1f));
        for(int sign:{-1,1})
        {
            BallMotion ball;
            int bounces=0;
            z=4;u=-1;p={sign*(Boards-1),50};v={sign*21.f,0};
            ball.integrateBall(p,z,v,u,bounces,.1f);
            assert(mag(p.x)<Boards && v.x*sign<0);
            z=6;u=0;p={0,sign>0?FieldLength+EndZone:-EndZone};v={0,sign*30.f};
            ball.integrateBall(p,z,v,u,bounces,.3f);
            assert(v.y*sign<0);
        }
    }
    puts("Scoring, anti-farming, sweep order, build resistance, props and boundary bounces passed");
}
