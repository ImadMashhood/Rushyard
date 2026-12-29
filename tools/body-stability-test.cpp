#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/BodyStability.h"
#include <cassert>
#include <cmath>

int main()
{
    using namespace Yard;
    BodyStability free, one, set, ready, hard;
    one.feet=1;set.feet=ready.feet=hard.feet=3;
    for(auto p : {&free, &one, &set, &ready, &hard})
        p->disturb({1,0},p==&hard?11:6,75,p==&ready);
    assert(free.reserve<one.reserve && one.reserve<set.reserve && set.reserve<ready.reserve);
    assert(hard.reserve<set.reserve);
    float first=free.reserve;
    for(int frame=0;frame<20;++frame)
        free.step(1.f/60.f,0,true);
    assert(free.reserve==first && free.speedLimit()<9 && free.lean.x>0);
    BodyStability hanging=free;
    for(int frame=0;frame<30;++frame){
        free.step(1.f/60.f,1,false);
        hanging.step(1.f/60.f,0,false);
    }
    assert(free.reserve==1 && hanging.reserve<free.reserve);
    for(int frame=0;frame<240;++frame){
        hard.disturb({0,-1},29,14,false);
        hard.step(1.f/60.f,0,false);
        assert(hard.force.length()<=1.00001f && hard.reserve>=0);
        assert(std::isfinite(hard.lean.y) && hard.speedLimit()>0);
    }
    for(int frame=0;frame<180;++frame)hard.step(1.f/60.f,3,false);
    assert(hard.reserve==1 && hard.load<.01f && hard.force.length()<.001f);
}
