// g++ -std=c++20 -O2 tools/field-sequence-test.cpp -o /tmp/field-sequence && /tmp/field-sequence
#include "../Unreal/Rushyard/Source/Rushyard/FieldSequence.h"
#include "../Unreal/Rushyard/Source/Rushyard/CleatSchedule.h"
#include "../Unreal/Rushyard/Source/Rushyard/FieldGaits.h"
#include <algorithm>
#include <cstdio>
#include <cassert>
#include <set>

template<int N>
void checkAction(const float (&motion)[N][18], int id, int first)
{
    // Reproject exact frames and half frames. Reversals and lead changes
    // must retain the source frame associated with all eighteen channels.
    FieldSequence::Action action;
    for (int n=0;n<=2*(N-1);++n)
    {
        action.load(motion,id,first,.5f*n/(N-1),.83f);
        assert(action.take==id && action.weight==.83f);
        assert(action.frame>=first+n/2 && action.frame<=first+(n+1)/2);
        for (int j=0;j<18;++j)
        {
            const float target=.5f*(motion[n/2][j]+motion[(n+1)/2][j]);
            assert(std::abs(action.v[j]-target)<.001f);
        }
    }
    action.load(motion,id,first,1.01f,2.f);
    assert(action.frame==first+N-1 && action.weight==1.f);
    action.load(motion,id,first,-.1f,-.5f);
    assert(action.frame==first && !action.weight);
}

int main()
{
    using namespace FieldSequence;
    checkAction(Left,-2,47577);
    checkAction(Right,-3,8661);
    checkAction(Retreat,-4,55922);
    checkAction(Brake,-5,32850);
    checkAction(Plant,-6,33084);
    checkAction(Layout,-7,4217);
    checkAction(Hurdle,-8,233);
    int total=0;
    for(const auto& t : Runs)
    {
        assert(t.id<43179 && t.cycles>=3 && t.cycles<16);
        for(int c=0;c<t.cycles;c++)
        {
            ++total;
            assert(t.marks[c]>=1 && t.marks[c+1]>t.marks[c]);
            for(int n=0;n<=120;n++)
            {
                const float phase=n/120.f;
                auto p=sample(t,c,phase);
                for(float x:p.v) assert(std::isfinite(x));
                for(int j=0;j<=1;++j)
                {
                    const float u=phase+j*.5f-std::floor(phase+j*.5f);
                    auto s=FieldGaits::Quick[int(u*48)%48];
                    const auto prior=s;
                    p.apply(s,j,u,1,0);
                    if(u<=.15f || u>=.98f)
                        assert(s.X==prior.X && s.Lift==prior.Lift && s.Toe==prior.Toe);
                    assert(s.Lift>=0 && s.Lift<85 && std::isfinite(s.Elbow));
                }
            }
        }
    }
    std::set<int> selected;
    float low=1,high=0;
    int switches=0;
    for(int player=0;player<16;++player)
    {
        Cursor s;
        Pose last;
        for(int stride=0;stride<130;++stride)
        {
            int before=s.take;
            s.choose(.4f+player*.0035f,stride<4?22:11,player*11+stride);
            if(before>=0)
            {
                auto p=s.at(0.f);
                for(int k=0;k<17;k++)assert(std::abs(last.v[k]-p.v[k])<.002f);
                if(before!=s.take)++switches;
            }
            last=s.at(1.f);
            selected.insert(s.take);
            low=std::min(low,s.period());
            high=std::max(high,s.period());
        }
    }
    assert(selected.size()>=6 && switches>180);
    for(int scenario=0;scenario<10;++scenario)
    {
        const int duration[]={40,42,47};
        const int n=scenario<3?duration[scenario]:38+scenario-3;
        int stance[4]{};
        for(int i=1;i<n;++i)
        {
            float loaded=0;
            for(int foot=0;foot<2;foot++)
            {
                auto f=BreakFoot::evasion(float(i)/n,n,foot,0,scenario>=3,scenario==2);
                if (i==1) assert(f.load<.10f);
                if(f.load==1.f){++stance[f.id]; assert(!f.floor);}
                loaded+=f.load;
            }
            assert(loaded<=1.001f);
        }
        assert(stance[1]>=4 && stance[2]>=4 && stance[3]>=4);
    }
    std::printf("%d takes, %d complete strides, %zu selected, %d cross-take matches, period %.3f-%.3f s\n",
                RunCount,total,selected.size(),switches,low,high);
}
