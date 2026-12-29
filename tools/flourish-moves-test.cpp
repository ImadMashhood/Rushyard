#include "../Unreal/Rushyard/Source/Rushyard/FlourishMoves.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <set>
#include <string>

using namespace Yard::Emotion;

// Compare the weighted contribution to locomotion. A zero-weight arm may
// already point to its next target, but must have no visible contribution.
static std::array<float,23> channels(const Pose& p)
{
    std::array<float,23> result{};
    int n=0;
    for(auto a:p.arm)
        for(float v:{a.lift,a.spread,a.elbow,a.inward,1.f}) result[n++]=v*a.weight;
    for(auto leg:p.leg)
        for(float v:{leg.thigh,leg.shin,leg.toe,leg.out}) result[n++]=v;
    for(float v:{p.lean,p.roll,p.twist,p.headPitch,p.headYaw}) result[n++]=v;
    return result;
}

static float delta(const Pose& a,const Pose& b)
{
    const auto x=channels(a),y=channels(b);
    float d=0;
    for(unsigned i=0;i<x.size();++i) d=std::fmax(d,std::abs(x[i]-y[i]));
    return d;
}

int main()
{
    std::set<std::string> names;
    Context c;
    c.speed=7; c.energy=1.2f; c.ball=true; c.count=2; c.look=-43;
    c.t=.5f;
    for(int invalid:{-1,9,999})
    {
        assert(!*flourishName(invalid));
        assert(delta(flourish(invalid,c),{})==0);
    }
    for(int id=0;id<9;++id)
    {
        assert(*flourishName(id) && names.insert(flourishName(id)).second);
        c.t=.5f;
        c.stride=.42f;
        c.sign=1;
        c.turn=0;
        const auto mid=flourish(id,c);
        for(int prev=0;prev<id;++prev)
            assert(delta(mid,flourish(prev,c))>.1f);
        auto alt=c;
        alt.stride+=1;
        assert(delta(mid,flourish(id,alt))<.001f);
        alt.stride=.75f;
        assert(delta(mid,flourish(id,alt))>.25f);
        alt=c;
        alt.speed=2;
        assert(delta(mid,flourish(id,alt))>.25f);
        alt=c;
        alt.energy=.65f;
        assert(delta(mid,flourish(id,alt))>.25f);
        for(float direction:{-1.f,1.f})
        {
            c.sign=direction;
            c.turn=.45f*direction;
            Pose last{};
            float lift[2]{};
            for(int i=0;i<=240;++i)
            {
                c.t=i/240.f;
                c.stride=.81f+3.22f*c.t;
                const auto p=flourish(id,c);
                assert(delta(last,p)<9.f);
                if(i==0 || i==240) assert(delta(p,{})==0);
                last=p;
                assert(p.height<=0 && p.height>=-5 && std::abs(p.forward)<5 && std::abs(p.side)<6);
                for(float v:channels(p)) assert(std::isfinite(v));
                assert(std::abs(p.headYaw)<=65 && std::abs(p.roll)<19 && std::abs(p.twist)<29);
                if(i==120) assert(p.arm[id<3?1:0].weight>.5f);
                if(id>=3) assert(p.arm[1].weight==0);
                for(int k=0;k<2;++k)
                {
                    const auto a=p.arm[k];
                    assert(a.weight>=0 && a.weight<=1 && a.elbow>=0 && a.elbow<=133);
                    assert(a.lift<=168 && a.lift>=-60 && a.spread>=0 && a.spread<82);
                    const float f=c.stride+.5f*k;
                    const float phase=f-std::floor(f);
                    const auto l=p.leg[k];
                    if(phase<=.30f || phase>=.90f)
                        assert(!l.thigh && !l.shin && !l.toe && !l.out);
                    lift[k]+=l.thigh;
                }
            }
            assert(lift[0]+lift[1]>0);
        }
    }
    std::puts("All 9 flourishes passed gesture, stride, tuck and plant checks.");
}
