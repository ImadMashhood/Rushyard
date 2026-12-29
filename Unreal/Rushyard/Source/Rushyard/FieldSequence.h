#pragma once

#include <cmath>
#include <initializer_list>
#include "FieldSequenceData.h"
#include "StrideData.h"

namespace FieldSequence
{
inline float limit(float x,float a,float b) { return x<a ? a : x>b ? b : x; }
inline float blend(float a,float b,float t) { return a+t*(b-a); }
inline float smooth(float x) {x=limit(x,0,1); return x*x*(3-2*x);}
inline float sq(float x) { return x*x; }
inline constexpr int RunCount=sizeof(Runs)/sizeof(Runs[0]);

// Source camera samples, one time for both legs and arms. The re-targeter
// retains the asymmetric pull-through and travel of the recovery leg.
struct Pose
{
    float v[17]{};
    float clock=0;
    void apply(StrideData::Sample& s,int leg,float phase,float weight,float burst) const
    {
        const float* a=v+5+leg*6;
        const float air=smooth((phase-.15f)/.13f)*smooth((.98f-phase)/.13f)*weight;
        // Projection can shorten the far ankle. Limit scale by the current
        // athlete's stride, and preserve the metric stance sweep under load.
        s.X=blend(s.X,limit(a[0]/418.f,s.X-.044f,s.X+.044f),air*.86f);
        s.Lift=blend(s.Lift,limit(a[1],s.Lift-16,s.Lift+16),air*.78f);
        s.Toe=blend(s.Toe,limit(a[3],s.Toe-36,s.Toe+36),air*.65f);
        s.Lean=blend(s.Lean,limit(v[0]+4*burst,6,36),weight*.64f);
        s.Shoulder=blend(s.Shoulder,limit(a[4],-88,44),weight*.83f);
        s.Elbow=blend(s.Elbow,limit(a[5],32,135),weight*.76f);
    }
};

inline Pose sample(const Track& track,int cycle,float phase)
{
    Pose p;
    p.clock=blend(track.marks[cycle],track.marks[cycle+1],phase);
    const int frame=int(p.clock);
    const float u=p.clock-float(frame);
    for(int j=0;j<17;++j)
    {
        const float a=track.poses[frame-1][j],b=track.poses[frame][j];
        const float c=track.poses[frame+1][j],d=track.poses[frame+2][j];
        p.v[j]=b+u*.5f*((c-a)+u*((2*a-5*b+4*c-d)+u*(-a+3*b-3*c+d)));
    }
    return p;
}

// Search only at a left support event. Prefer consecutive frames, but
// break the take early if a substantial change of cadence is requested.
struct Cursor
{
    int take=-1,cycle=0,previous=-1;
    int lastCycle=0;
    void choose(float period,float lean,unsigned seed)
    {
        if(take>=0 && cycle+1<Runs[take].cycles &&
            (cycle<2 || std::abs(Runs[take].period-period)<.056f))
        {
            previous=-1;
            ++cycle;
            return;
        }
        const Pose source=take>=0 ? sample(Runs[take],cycle,1) : Pose{};
        float best=1.e18f;
        int selected=0;
        for(int i=0;i<RunCount;i++)
        {
            if(i==take)continue;
            const Pose f=sample(Runs[i],0,0);
            float cost=1.5f*sq((Runs[i].period-period)/.032f)+sq((f.v[0]-lean)/12.f);
            if(take>=0)
            {
                // Match where the cleats, wrists and trunk actually ended.
                cost+=sq((f.v[0]-source.v[0])/18.f)+sq((f.v[2]-source.v[2])/20.f);
                for(int k : {5,11})
                    cost+=sq((f.v[k]-source.v[k])/35.f)+sq((f.v[k+1]-source.v[k+1])/25.f)+
                          sq((f.v[k+4]-source.v[k+4])/48.f)+sq((f.v[k+5]-source.v[k+5])/60.f);
            }
            // Deterministic athlete-specific preference, no gameplay RNG.
            const unsigned h=(seed*2347229u+unsigned(i)*71237u)*2654435761u;
            cost+=float(h>>24)*.004f;
            cost-=.08f*Runs[i].cycles;
            if(cost<best){best=cost;selected=i;}
        }
        previous=take;
        lastCycle=cycle;
        take=selected;
        cycle=0;
    }
    float period() const
    {
        const auto& t=Runs[take];
        return limit((t.marks[cycle+1]-t.marks[cycle])*(1.001f/30.f),.364f,.486f);
    }
    Pose at(float phase) const
    {
        auto out=sample(Runs[take],cycle,phase);
        if(previous>=0 && phase<.34f)
        {
            // Fade the pose difference at the splice, not the new stride's
            // velocity. Both recordings contain the same planted foot.
            const auto a=sample(Runs[previous],lastCycle,1);
            const auto b=sample(Runs[take],cycle,0);
            const float mix=1-smooth(phase/.34f);
            for(int j=0;j<17;++j)out.v[j]+=(a.v[j]-b.v[j])*mix;
        }
        return out;
    }
};

struct Action
{
    int take=-1,frame=-1;
    float weight=0;
    float v[18]{};
    template<int N>
    void load(const float (&motion)[N][18],int source,int start,float progress,float influence)
    {
        take=source;
        weight=limit(influence,0,1);
        const float cursor=(N-1)*limit(progress,0,1);
        const int a=int(cursor)<N-1 ? int(cursor) : N-2;
        frame=start+int(cursor+.5f);
        for(int i=0;i<18;++i)v[i]=blend(motion[a][i],motion[a+1][i],cursor-a);
    }
};
}
