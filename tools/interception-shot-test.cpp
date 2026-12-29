#include "../Unreal/Rushyard/Source/Rushyard/InterceptionShot.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main()
{
    int cases=0;
    for(float halfWidth:{18.288f,24.384f})
    for(float across:{-halfWidth+.1f,0.f,halfWidth-.1f})
    for(float heading:{-175.f,-15.f,0.f,90.f,180.f})
    for(float height:{32.f,208.f})
    for(int fps:{30,60,144})
    {
        Yard::InterceptionShot shot;
        assert(!shot.begin(-1,heading,across,height));
        assert(shot.blend()==0 && shot.rate()==1);
        assert(shot.begin(9,heading,across,height));
        assert(shot.low==(height<115));
        float previous=shot.yaw(), simulated=0;
        assert(std::abs(previous-heading)<.01f);
        for(int frame=0;frame<fps*2;++frame)
        {
            assert(!shot.begin(8,heading,across,height));
            assert(shot.slot==9 && shot.blend()>=0 && shot.blend()<=1);
            assert(shot.rate()>0 && shot.rate()<=1);
            assert(shot.distance()>=320 && shot.distance()<500 && shot.lift()>0);
            assert(std::abs(std::remainder(shot.yaw()-previous,360.f))<418.f/fps);
            previous=shot.yaw();
            simulated+=shot.rate()/fps;
            if(frame==fps/5)assert(simulated<.017 && shot.blend()>.94f);
            shot.advance(1.f/fps);
        }
        assert(!shot.active() && shot.rate()==1 && shot.blend()==0 && shot.yaw()==180);
        shot.reset();
        assert(shot.begin(7,0,across,height));
        ++cases;
    }
    std::printf("%d low and airborne shot timing, angle, latch and rearm cases passed\n",cases);
}
