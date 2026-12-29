#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/ReceiverMotion.h"
#include "../Unreal/Rushyard/Source/Rushyard/PassPractice.h"
#include <cmath>
#include <set>

int main()
{
    using namespace RushFilm;
    assert(at(-1,0).weight==0 && at(TakeCount,0).weight==0);
    assert(receive(-1,0).weight==0 && receive(SlotCount,0).weight==0);
    std::set<int> captures;
    for(int take=0; take<TakeCount;++take)
    {
        const auto contact=at(take,0);
        const auto other=at(take,0,true);
        assert(contact.weight==1 && contact.take==take);
        assert(std::abs(contact.limb[0].wrist-Measurements[take][18][4]*.01f)<1.e-5f);
        assert(other.limb[0].knee==contact.limb[1].knee && other.bank==-contact.bank);
        float swing=0;
        for(int f=-60;f<=60;++f)
        {
            auto v=at(take,f/60.f);
            assert(v.weight>=0 && v.weight<=1);
            if(!v.weight)continue;
            assert(v.take==take);
            for(const auto& arm:v.limb)
            {
                assert(std::isfinite(arm.wrist) && std::abs(arm.wrist)<=75);
                assert(arm.armQuality>=0 && arm.armQuality<=1);
                assert(arm.legQuality>=0 && arm.legQuality<=1);
                if(take==9)assert(arm.armQuality==0 && arm.legQuality==0);
                if(f>=-3 && f<=2)
                    assert(handAdjustment(arm,f/60.f,22.f,1.f)==0);
            }
            swing+=std::abs(v.limb[1].wrist-contact.limb[1].wrist);
        }
        assert(swing>40);
    }
    for(int i=0;i<SlotCount;++i)
    {
        auto s=RushCatch::SampleReceiver(i,0,false);
        captures.insert(s.film.take);
        assert(s.film.take==Choice[i] && s.film.weight==1.f);
        assert(s.spread==0.f && s.turn==1.f);
        assert(RushCatch::SampleReceiver(i,.20f,true).pose.Weight==0.f);
    }
    static_assert(SlotCount==RushCatch::Window::Count);
    assert(captures.size()>=6);
    for(int t:captures) assert(t>=0 && t<TakeCount && !(t>=6 && t<10));
    for(int form=0;form<3;++form)
    {
        Drive g;configure(g,0,1);
        PassPractice p;
        p.setup(g,PassPractice::Go,1);
        p.airborne=true;p.window.variation=form;
        g.m[g.receiver].v={0,7};
        p.secure(g);
        assert(!p.downOnCatch() && g.carrier==g.receiver);
        const float v=g.m[g.receiver].v.y;
        assert(form==1 ? v==7 : v>0 && v<7);
    }
    printf("Checked %d measured takes across %d catch slots and four releases\n",TakeCount,SlotCount);
}
