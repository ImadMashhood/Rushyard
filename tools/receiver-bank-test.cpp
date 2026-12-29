#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/PassPractice.h"
#include "../Unreal/Rushyard/Source/Rushyard/ReceiverMotion.h"
#include <cmath>

int main()
{
    using W=RushCatch::Window;
    static_assert(W::Count==24);
    PassPractice p;
    Drive game; configure(game,0,1);
    p.airborne=true;
    for(int id=0;id<W::Count;++id)
    {
        const float angle=(id/3)*.7853981634f;
        const V reach{std::sin(angle),std::cos(angle)};
        const float plant=reach.x>=0?1.f:-1.f;
        // No forced form here. Each must be selectable from real ball height
        // and available preparation time.
        p.window=W::solve({0,1},reach,W::ReviewHeight[id%3],7,.5f,plant,1);
        assert(p.receiverTrack()==id);
        assert(p.jumping()==(id%3==W::Jump));
        assert(p.striding()==(id%3==W::Stride));
        if(p.jumping())assert(W::solve({0,1},reach,2.25f,7,.15f,plant,1).variation!=W::Jump);
        // Read a fixed ballistic arrival, including rare throws directly
        // behind the runner. Do not supply a requested form or a grid ID.
        PassPractice read;
        read.setup(game,0,1);
        read.snap(game);
        read.airborne=true;
        read.phase=PassPractice::Flight;
        read.type=PassPractice::Touch;
        read.targetZ=W::ReviewHeight[id%3];
        read.launchZ=1.8f;
        const float flight=.50f;
        game.travel=read.originTime;
        game.duration=game.travel+flight;
        game.clock=.40f;
        const auto lane=read.path(game.clock+flight);
        game.aim=lane+reach*.5f;
        game.from=game.aim+reach*10.f;
        read.velocity=(game.aim-game.from)*(1.f/flight);
        read.vz=(read.targetZ-read.launchZ)/flight+.5f*PassPractice::Gravity*flight;
        read.planCatch(game);
        assert(read.grid<0 && read.receiverTrack()==id);
        assert((read.meet-game.aim).length()<.0001f);
        assert(read.jumping()? read.jump>.05f : read.jump==0);
        auto contact=RushCatch::SampleReceiver(id,0,false);
        assert(contact.pose.Weight==1 && contact.turn==1 && contact.spread==0);
        assert(RushCatch::SampleReceiver(id,.125f,true).pose.Weight==0);
        for(int k=-80;k<=80;++k)
        {
            auto s=RushCatch::SampleReceiver(id,k/120.f,false);
            assert(s.pose.Weight>=0 && s.pose.Weight<=1 && s.turn>=0 && s.turn<=1);
            for(float v:s.pose.V) assert(std::isfinite(v) && std::abs(v)<180);
            if(std::abs(k)==80) assert(!s.pose.Weight);
        }
    }
    p.intent=PassPractice::LayoutCatch;
    assert(p.receiverTrack()==-1);
    p.intent=PassPractice::AutoCatch;
    p.loose=true;
    assert(p.receiverTrack()==-1);
    printf("All %d catch slots selectable, including 8 high points\n",W::Count);
}
