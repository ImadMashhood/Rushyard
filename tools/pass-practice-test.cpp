#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/PassPractice.h"
int main()
{
    Drive g; configure(g,0,1);
    PassPractice p;
    using P=PassPractice;
    assert(P::select(.11f)==P::Lob && P::select(.15f)==P::Touch && P::select(.3f)==P::Bullet);
    for (const auto& club:Scouting) for (const auto& skill:club)
    {
        for (float gap:{.03f,.12f,.19f})
        {
            const auto chance=[&](P::Intent i){ return P::secureChance(i,skill.hands,gap); };
            assert(chance(P::AutoCatch)>chance(P::LayoutCatch));
        }
    }
    int previous=-1;
    for (int cycle=0;cycle<20;++cycle)
    {
        int seen=0;
        for (int j=0;j<8;++j)
        {
            p.next(g,cycle*17+j*31,j%2?1:-1);
            assert(previous!=p.pattern && !(seen&(1<<p.pattern)));
            seen|=1<<p.pattern;
            previous=p.pattern;
        }
        assert(seen==255);
    }
    for(int sign : {-1,1}) for(int route=0;route<8;++route)
    {
        for(V pocket : {V{0,10.6f}, V{-17,1}, V{17,13.4f}})
        for(int kind=0;kind<3;++kind)
        for(auto choice : {P::AutoCatch,P::LayoutCatch})
        for(int tick : {0,1,30,57,85,108,165,233,360})
        {
            p.setup(g,route,sign);
            assert(g.carrier==0 && g.clock==0 && !g.passing && p.phase==PassPractice::Ready);
            g.m[0].p=pocket;
            p.snap(g);
            for(int i=0;i<tick;++i)
            {
                p.step(g,Step);
                assert(mag(g.m[1].p.x)<Boundary && g.m[1].p.y<=FieldLength);
                assert(g.m[1].v.length()<9.1f);
            }
            assert(p.phase==PassPractice::Reading);
            assert((g.m[0].p-pocket).length()==0);
            const auto throws=p.attempts;
            p.fire(g);
            p.fire(g);
            assert(p.attempts==throws+1);
            for(int i=0;i<20;++i)
            {
                p.button(g,i<(kind==0?3:kind==1?12:27));
                p.step(g,Step);
            }
            assert(int(p.type)==kind);
            p.launch(g,pocket,1.82f);
            const float duration=g.duration;
            const auto dest=g.aim;
            p.choose(g,choice);
            assert(g.duration==duration && (g.aim-dest).length()<.0001f);
            assert(p.downOnCatch()==(choice==P::LayoutCatch));
            if(choice==P::AutoCatch)assert(p.receiverTrack()>=0 && p.receiverTrack()<24);
            else assert(p.receiverTrack()==-1);
            for(int i=0;!p.due(g) && i<240;++i)
            {
                p.step(g,Step,{.35f,0});
                assert((g.ball-(pocket+p.velocity*(g.travel-P::Release))).length()<.0001f);
                const float t=g.travel-P::Release;
                assert(mag(g.z-(1.82f+p.vz*t-4.905f*t*t))<.0001f);
            }
            assert(p.due(g) && g.passing && g.carrier==0);
            assert((g.ball-p.meet).length()<.002f);
            // Both sides can make a clean single-glove catch. Grazing one
            // glove does not count without support from the second hand.
            for(const auto gap : {V{.095f,.40f},V{.4f,.095f},V{.12f,.15f}})
            {
                auto copy=p;auto game=g;
                copy.resolve(game,gap.x,gap.y,.5f);
                assert(copy.phase==P::Complete);
            }
            for(const auto gap : {V{.14f,.14f},V{.115f,.17f},V{.17f,.115f},V{.212f,.39f}})
            {
                auto copy=p;auto game=g;
                copy.resolve(game,gap.x,gap.y,0.f);
                assert(copy.phase==P::Miss && copy.chance==0 && !copy.dropped);
            }
            if(p.jump>0)assert(p.jumping() && p.heightAt(p.catchTime)>1.86f && p.preparation>.21f);
            // Supply measured-contact and missed-contact cases independently.
            if (tick==1)
            {
                p.resolve(g,.60f,.72f,.5f);
                assert(p.phase==P::Miss && g.call==Incomplete);
                for(int k=0;k<180;++k) p.step(g,Step);
                assert(g.z<=.111f);
                continue;
            }
            auto drop=p;
            auto loose=g;
            drop.resolve(loose,.09f,.12f,.99999f);
            assert(drop.phase==P::Miss && drop.dropped && loose.call==Incomplete);
            for(int j=0;j<80;++j) drop.step(loose,Step);
            assert(loose.z<=.111f);
            p.resolve(g,.09f,.12f,.5f);
            assert(p.downOnCatch()==(choice==P::LayoutCatch));
            assert(p.phase==P::Complete && g.carrier==1 && g.ctrl==1);
            p.step(g,Step);
            assert((g.ball-g.m[1].p).length()<.001f);
        }
    }
    printf("Passed all route and alignment checks, %d completions from %d scripted attempts\n",p.catches,p.attempts);
}
