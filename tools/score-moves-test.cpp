#include "../Unreal/Rushyard/Source/Rushyard/ScoreMoves.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace Yard::Emotion;
static auto channels(const Pose& p)
{
    return std::array{p.lean,p.twist,p.roll,p.headYaw,p.headPitch,p.height,p.side,p.forward,
        p.arm[0].lift*p.arm[0].weight,p.arm[1].lift*p.arm[1].weight,
        p.arm[0].elbow*p.arm[0].weight,p.arm[1].elbow*p.arm[1].weight,
        p.arm[0].spread*p.arm[0].weight,p.arm[1].spread*p.arm[1].weight,
        p.arm[0].inward*p.arm[0].weight,p.arm[1].inward*p.arm[1].weight,
        p.leg[0].thigh,p.leg[1].thigh,p.leg[0].shin,p.leg[1].shin,
        p.leg[0].toe,p.leg[1].toe,p.leg[0].out,p.leg[1].out};
}
int main()
{
    std::set<std::string> names;
    std::set<std::vector<int>> signatures;
    int performances=0;
    for(int id=0;id<10;++id)
    {
        assert(*scoreName(id) && names.emplace(scoreName(id)).second);
        const int count=id<5?1:id<8?3:8;
        for(int role=0;role<count;++role)
        {
            ++performances;
            Context c{};
            c.count=count;c.role=role;c.ball=role==0;
            auto last=channels({});
            std::vector<int> signature;
            float movement=0;
            for(int frame=0;frame<=360;++frame)
            {
                c.t=frame/360.f;
                const auto p=score(id,c);
                assert(p.height<=0 && p.height>=-18);
                for(auto leg:p.leg)assert(std::abs(leg.toe)<=28.1f);
                for(auto leg:p.leg)assert(leg.shin<=.001f && leg.shin>=-92);
                for(auto a:p.arm)
                {
                    assert(a.weight>=0 && a.weight<=1);
                    assert(a.lift>=-34 && a.lift<=165 && a.elbow<=130 && a.elbow>=0);
                }
                auto pose=channels(p);
                for(size_t i=0;i<pose.size();++i)
                {
                    assert(std::isfinite(pose[i]));
                    if(frame==0 || frame==360)assert(pose[i]==0);
                    const float delta=std::abs(last[i]-pose[i]);
                    assert(delta<13);
                    movement+=delta;
                    if(!role && frame%18==0)signature.push_back(int(std::round(pose[i])));
                }
                last=pose;
                Context fast=c;
                fast.speed=6;
                const auto running=score(id,fast);
                assert(running.side==0 && running.height==0 && running.leg[0].thigh==0 && running.leg[1].thigh==0);
            }
            assert(movement>300);
            if(!role)assert(signatures.insert(signature).second);
        }
    }
    assert(!*scoreName(-1) && !*scoreName(10));
    std::printf("%zu distinct touchdowns, %d performances sampled at 120 Hz, stationary and running\n",signatures.size(),performances);
}
