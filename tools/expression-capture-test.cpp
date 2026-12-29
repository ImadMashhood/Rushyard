#include "../Unreal/Rushyard/Source/Rushyard/ExpressionCapture.h"
#include "../Unreal/Rushyard/Source/Rushyard/FlourishMoves.h"
#include "../Unreal/Rushyard/Source/Rushyard/ReactionMoves.h"
#include "../Unreal/Rushyard/Source/Rushyard/ScoreMoves.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <vector>

using namespace Yard::Emotion;
using namespace Yard::Emotion::Capture;

static Pose cue(Family kind,int id,const Context& c)
{
    if(kind==Family::Run)return flourish(id,c);
    if(kind==Family::Reaction)return reaction(id,c);
    return score(id,c);
}
int main()
{
    static_assert(sizeof(Takes)/sizeof(Takes[0])==41);
    int steps=0,roles=0,duets=0;
    float highStep=0,highArm=0,maxDistance=0;
    std::set<std::vector<int>> signature;
    for(int i=0;i<41;++i)
    {
        const auto kind=i<9?Family::Run:i<31?Family::Reaction:Family::Score;
        const int id=i<9?i:i<20?i-9:i<31?i-20+25:i-31;
        const int count=i<36?1:i<39?3:8;
        const int duration=i<9?87:i<31?132:180;
        const auto& pair=Takes[i];
        if(pair[0].first!=pair[1].first)++duets;
        for(auto& d:pair)
            assert(d.count>=20 && d.first+d.count<=int(sizeof(Data)/sizeof(Data[0])));
        for(int role=0;role<count;role++)
        {
            ++roles;
            Context c;
            c.ball=!role && kind!=Family::Reaction;
            c.speed=kind==Family::Run?6.55f:0.f;
            c.count=count;
            c.role=role;
            Pose prev{};
            Steps last{};
            std::vector<int> mark;
            float height=0,delta=0;
            for(int j=0;j<=duration;++j)
            {
                c.t=float(j)/duration;
                c.stride=j/29.f;
                auto p=cue(kind,id,c);
                const auto base=p;
                Steps foot{};
                if(kind==Family::Reaction)foot=perform(p,kind,id,c);
                else if(kind==Family::Score)p=score(id,c,&foot);
                assert(foot.weight==(j && j<duration && kind!=Family::Run?1.f:0.f));
                const float e=easeTrack(c.t/.09f)*easeTrack((1-c.t)/.11f);
                assert(std::isfinite(p.height) && p.height<=0 && p.height>=-20);
                assert(std::isfinite(p.side) && std::abs(p.side)<26 && std::abs(p.forward)<21);
                delta+=std::abs(base.lean-p.lean)+std::abs(p.twist-base.twist);
                if(kind==Family::Run && id>=3)
                    assert(p.arm[1].lift==base.arm[1].lift && p.arm[1].weight==0);
                for(int k=0;k<2;k++)
                {
                    const auto& a=p.arm[k];
                    const auto& b=prev.arm[k];
                    const auto& f=foot.shoe[k];
                    assert(std::isfinite(a.lift) && a.lift>=-60 && a.lift<=170 && a.spread>=0);
                    assert(std::isfinite(f.clearance) && f.clearance>=0 && f.clearance<44);
                    const float lift=a.lift*a.weight*e;
                    const float diff=std::abs(lift-b.lift);
                    if(diff>highArm)highArm=diff;
                    assert(diff<16);
                    height=std::fmax(height,f.clearance);
                    const float dx=e*f.forward-last.shoe[k].forward;
                    const float dy=e*f.side-last.shoe[k].side;
                    const float dist=std::hypot(dx,dy);
                    highStep=std::fmax(highStep,dist);
                    assert(dist<9.f);
                    maxDistance=std::fmax(maxDistance,std::abs(p.side*e));
                    prev.arm[k].lift=lift;
                    last.shoe[k].forward=e*f.forward;
                    last.shoe[k].side=e*f.side;
                }
                if(j%5==0)
                {
                    mark.push_back(int(std::round(p.side*10)));
                    mark.push_back(int(std::round(p.height*10)));
                    mark.push_back(int(std::round(p.lean*10)));
                }
                if(!j || j==duration)assert(!p.height && !p.side && !p.forward);
                if(kind!=Family::Run)
                {
                    Context fast=c;
                    fast.speed=5;
                    auto jog=cue(kind,id,fast);
                    Steps shoe{};
                    if(kind==Family::Score)jog=score(id,fast,&shoe);
                    else shoe=perform(jog,kind,id,fast);
                    assert(shoe.weight==0 && jog.height==0 && jog.side==0);
                }
            }
            if(kind==Family::Reaction)assert(delta>10);
            if(!role)
            {
                assert(signature.emplace(mark).second);
                if(height>1)++steps;
            }
        }
    }
    assert(steps==32 && duets==5);
    std::printf("%d performances, %zu distinct leads, %d paired capture windows, %d/32 stationary leads lift a foot >1cm. Maximum lateral shift %.1f cm, adjacent step %.1f cm, weighted arm lift %.1f degrees.\n",roles,signature.size(),duets,steps,maxDistance,highStep,highArm);
}
