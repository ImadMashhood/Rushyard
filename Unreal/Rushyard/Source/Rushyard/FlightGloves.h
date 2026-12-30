#pragma once
#include <cmath>
#include "Cornerback.h"
#include "AirDivePlan.h"

namespace Yard
{
// All four gloves share the same ball clock. The first entry into a palm
// wins the opportunity, even if the other actor is rendered first.
struct FlightGloves
{
    struct Gap { V xy; float z;
        float dot(Gap b) const { return xy.x*b.xy.x+xy.y*b.xy.y+z*b.z; }
        Gap operator-(Gap b) const {return {xy-b.xy,z-b.z};}
        Gap operator+(Gap b) const {return {xy+b.xy,z+b.z};}
        Gap operator*(float t) const {return {xy*t,z*t};}
        float distance() const {return std::sqrt(dot(*this));}
    };
    struct AirSweep
    {
        AirDivePlan plan{};
        Gap previous[2]{};
        bool sampled=false, touched=false;
    } diver[MaxPlayers]{};
    struct Touch
    {
        int player=-1,hand=-1;
        float time=2,probability=0;
        bool pocket=false;
    };
    // Order simultaneous dives by first real glove entry. A second hand
    // needs to be near the ball on the very same tick to count as a trap.
    void sweepDive(int j, Gap a, Gap b, const Skill& player,Touch& earliest)
    {
        auto& d=diver[j];
        const Gap current[]={a,b};
        if(d.sampled && !d.touched)
        {
            for(int k=0;k<2;++k)
            {
                float t=intersect(d.previous[k],current[k]);
                if(t>1 || t>end || t>=earliest.time) continue;
                // A lateral pass enters one palm a few milliseconds before
                // reaching the other. Require overlapping contact intervals,
                // rather than testing the far glove at first entry only.
                const float other=intersect(d.previous[k^1],current[k^1]);
                const float together=hi(t,other);
                const bool pocket=together<=end && together<=1 &&
                    (d.previous[k]*(1-together)+current[k]*together).distance()<=Radius+.0001f &&
                    (d.previous[k^1]*(1-together)+current[k^1]*together).distance()<=Radius+.0001f;
                const float secure=PassPractice::secureChance(PassPractice::LayoutCatch,player.hands);
                const float grabOdds=limit(secure-(pocket?0.f:.41f)+.002f*(player.secure-75)
                    -.26f*(1-d.plan.quality),.025f,.94f);
                earliest={j,k,t,grabOdds,pocket};
            }
        }
        d.previous[0]=a;d.previous[1]=b;d.sampled=true;
    }
    Gap last[4]{}, now[4]{};
    bool sampled=false;
    float oldHeight=0, end=1, oldSurface=PassPractice::Turf;
    int blocked=0, winner=-1;
    float chance=0;
    int attempted=-1;
    bool both=false;
    static float odds(const Skill& player,bool trap)
    {
        // Falling grabs only. A neutral 75/75 player starts at ten percent.
        constexpr float Base=.10f;
        return limit(Base+.0025f*(player.hands-75)+.001f*(player.secure-75)+(trap?.03f:0.f),.01f,.24f);
    }
    static constexpr float Radius=.125f;
    void sample(const Drive& game,const V (&hands)[4],const float (&z)[4], float surface=PassPractice::Turf)
    {
        end=1;
        if(game.z<=surface)
            end=sampled && oldHeight>oldSurface ?
                limit((oldHeight-oldSurface)/(oldHeight-oldSurface+surface-game.z)-.0001f,0,1):-1;
        oldSurface=surface;
        for(int j=0;j<4;++j)
        {
            last[j]=now[j];
            now[j]={game.ball-hands[j],game.z-z[j]};
            if(!sampled) last[j]=now[j];
        }
        oldHeight=game.z;sampled=true;
        // A ball pinned across both hands is a single contact. A genuinely
        // separate rebound can create another opportunity.
        for(int k=0;k<2;++k)
            if(lo(last[k*2].distance(),last[k*2+1].distance())>.26f)
                blocked&=~(1<<k);
    }
    float entry(int j) const {return intersect(last[j],now[j]);}
    static float intersect(Gap a,Gap b1)
    {
        const Gap v=b1-a;
        const float c=a.dot(a)-Radius*Radius;
        if(c<=0)return 0;
        const float b=a.dot(v), q=v.dot(v), det=b*b-q*c;
        if(b>=0 || q<.0000001f || det<0)return 2;
        return (-b-std::sqrt(det))/q;
    }
    int first(int falling) const
    {
        int glove=-1;float earliest=2;
        for(int j=0;j<4;++j)
        {
            if(!((falling & ~blocked)&(1<<(j/2))))continue;
            const float t=entry(j);
            if(t<=end && t<earliest){earliest=t;glove=j;}
        }
        return glove;
    }
    bool roll(int glove,const Skill& player,float value,float grip=1.f)
    {
        if(glove<0 || (blocked & (1<<(glove/2))))return false;
        blocked|=1<<(glove/2);
        attempted=glove;
        const float t=entry(glove);
        both=(last[glove^1]*(1-t)+now[glove^1]*t).distance()<=.165f;
        chance=odds(player,both)*grip;
        if(value>=chance)return false;
        winner=glove;
        return true;
    }
    bool contest(Drive& g,PassPractice& p,Cornerback& c,int glove,float value)
    {
        if(!g.passing || !p.airborne || glove<0 || (blocked&(1<<(glove/2))) || entry(glove)>end) return false;
        const bool receiver=glove<2;
        if(!roll(glove,g.ability(receiver?g.receiver:c.slot),value,p.gripChance(1.f)))
        {
            if(g.z>p.surface()) p.deflect(g,p.velocity*.23f,-.4f,!receiver);
            return false;
        }
        p.catchTime=g.travel;
        g.z=hi(g.z,p.surface());
        if(receiver)
        {
            c.result=Cornerback::Open;
            p.secure(g);
        }
        else c.pick(g,p);
        return true;
    }
    // The catch pose can meet a bullet between frames. Measure a single
    // instant, including on a one-handed attempt, and never sample beyond
    // the first turf impact or through a discontinuous animation reset.
    bool gather(int lead,float& a,float& b) const
    {
        if(end<0 || (blocked&1))return false;
        const int primary=lead>0?1:0;
        const Gap mid=lead?last[primary]:(last[0]+last[1])*.5f;
        const Gap v=(lead?now[primary]:(now[0]+now[1])*.5f)-mid;
        if(v.dot(v)>1.f)return false;
        const float t=limit(-mid.dot(v)/hi(.000001f,v.dot(v)),0,end);
        for(float u : {end,t})
        {
            const float left=(last[0]*(1-u)+now[0]*u).distance();
            const float right=(last[1]*(1-u)+now[1]*u).distance();
            if(lead ? (primary?right:left)<=.135f : lo(left,right)<=.135f && hi(left,right)<=.165f)
            {
                a=left;b=right;
                return true;
            }
        }
        return false;
    }
    // An isolated glove must get closer than a two-glove trap. During
    // a sweep, test both palms at the same instant for each candidate.
    bool receive(float& a,float& b) const
    {
        if(gather(0,a,b))return true;
        for(int side : {-1,1})
        {
            float left,right;
            if(gather(side,left,right) && lo(left,right)<=.105f)
            {
                a=left;b=right;
                return true;
            }
        }
        return false;
    }
    bool dive(float& a,float& b) const {return gather(0,a,b);}
};
}
