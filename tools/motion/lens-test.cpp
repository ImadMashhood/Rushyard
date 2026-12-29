#include "../test-fixture.h"
#include "../../Unreal/Rushyard/Source/Rushyard/LensDrill.h"
#include "../../Unreal/Rushyard/Source/Rushyard/AirMotion.h"

int main()
{
    for (float height : {RushAir::Low, RushAir::Mid, RushAir::High})
    {
        auto previous=RushAir::ReadGather(0,height);
        assert(!previous.pull && !previous.tuck);
        for(int i=1;i<=1000;i++)
        {
            auto next=RushAir::ReadGather(i*.001f,height);
            assert(next.pull>=previous.pull && next.tuck>=previous.tuck);
            assert(next.tuck<=next.pull && next.pull<=1);
            previous=next;
        }
        assert(previous.tuck==1 && previous.pull==1);
    }
    assert(RushAir::SecureTime(RushAir::Low)<RushAir::SecureTime(RushAir::Mid));
    assert(RushAir::SecureTime(RushAir::Mid)<RushAir::SecureTime(RushAir::High));
    // Keep the mobile frame buttons tied to actual gameplay transitions.
    const int cues[][4]={{34,51,72,96},{180,208,216,232},{324,383,388,405}};
    for(int scene=0; scene<RushLens::Count; ++scene)
    {
        Drive g{};
        configure(g,0,1);
        int found=0;
        for(int tick=0;tick<RushLens::Frames;tick++)
        {
            RushLens::Step(g,scene,tick);
            bool cue[] = {g.passing && g.travel>RushAir::ReleaseTime(g,false),
                !g.passing && g.carrier==RushLens::Target(scene),
                g.carrier!=0 && g.wrap.lead==7+g.carrier, g.phase==Yard::Dead && g.hit==7+g.carrier && g.call==Yard::First};
            if (found<4 && cue[found])
            {
                assert(cues[scene][found]==scene*RushLens::Frames+tick);
                ++found;
            }
        }
        assert(found==4);
    }
    puts("3 catch heights and 12 play cues passed");
}
