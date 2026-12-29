#include "../Unreal/Rushyard/Source/Rushyard/TackleBalance.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main()
{
    // Distances of replacement tacklers in the two reported clips. Both
    // runners were still airborne at 1.56–1.69 m and had zero steady ticks.
    for(float near:{.73f,1.39f,1.87f})
    {
        for(int tick:{1,5,10,29,48,69,89})
            for(bool lateDive:{false,true})
            {
                assert(!Yard::followUpReady(tick,false,false,lateDive,1.9f,near));
                assert(!Yard::followUpReady(tick,true,false,lateDive,1.9f,near));
            }
        // Independent missed dives can still be replaced. After a brush,
        // the controller must finish its blend before the next takeover.
        assert(Yard::followUpReady(-1,false,false,true,1.9f,near));
        assert(Yard::followUpReady(90,false,true,false,1.9f,near));
        assert(!Yard::followUpReady(90,true,true,false,1.9f,near));
    }
    puts("Hurdle and contact handoffs preserve recovery until a completed blend");
}
