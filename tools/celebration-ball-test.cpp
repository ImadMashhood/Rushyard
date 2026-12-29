#include "../Unreal/Rushyard/Source/Rushyard/ExpressionPlan.h"
#include "../Unreal/Rushyard/Source/Rushyard/ScoreMoves.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

int main()
{
    using namespace Yard::Emotion;
    int releases=0, retained=0;
    for(int hz:{30,60,120})
    for(int move=0;move<10;++move)
    {
        Director director{};
        auto& prop=director.now.prop;
        const auto action=scoreProp(move);
        const float dt=1.f/hz, duration=Sequence::dance;
        Context c{};
        c.ball=true;
        bool loose=false;
        for(int frame=0; frame<9*hz; ++frame)
        {
            c.t=frame*dt/duration;
            // Move the hand far away once released to catch reattachment.
            const float angle=score(move,c).arm[1].lift*.01745329f;
            const Yard::V palm{loose?100.f:0.f,.52f*std::sin(angle)};
            const float z=1.55f-.52f*std::cos(angle);
            const bool observed=prop.step(action,c.t,palm,z,angle*57.3f,51,0,dt);
            assert(observed==(releaseAt(action)<=1 && c.t>=releaseAt(action)));
            if(!loose && observed)
            {
                ++releases;
                assert((prop.position-palm).length()<.001f);
                assert(std::abs(prop.height-z)<.001f);
                if(action==BallAct::Toss)assert(prop.up>3);
                if(action==BallAct::Spike)assert(prop.up<-5);
            }
            loose=observed;
            assert(prop.position.length()<20);
            assert(prop.height+.0001f>=prop.physics.surface());
        }
        if(loose)
        {
            assert(prop.hops>0 && prop.physics.rolling);
            assert(prop.velocity.length()<.01f && !prop.up);
        }
        else { ++retained; assert(prop.hops==0); }
        director.reset();
        assert(!prop.released && !prop.sampled && !prop.hops);
    }
    assert(releases>0 && retained>0);
    std::printf("%d releases, %d retained balls at 30/60/120 Hz. All released props bounced and settled.\n",releases,retained);
}
