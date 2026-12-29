#pragma once
#include "Drive.h"
#include "Emotion.h"
#include "CelebrationBall.h"

namespace Yard::Emotion
{
// Draw without replacement inside each family. Keep history through huddles,
// swaps and conversions. This stream never consumes a gameplay dice roll.
struct Bag
{
    unsigned used=0;
    int last=-1;
    int draw(int size,unsigned seed)
    {
        const unsigned all=(1u<<size)-1;
        if(used==all) used=0;
        unsigned options=all&~used;
        if(last>=0 && size>1) options&=~(1u<<last);
        int n=0;
        for(int i=0;i<size;++i) if(options&(1u<<i)) ++n;
        int pick=int(seed%unsigned(n));
        for(int i=0;i<size;++i) if((options&(1u<<i)) && !pick--)
        { used|=1u<<i;return last=i; }
        return 0;
    }
};
struct Part
{
    int reaction=-1,role=-1,order=0,focus=-1;
    float delay=0,duration=2,energy=1,sign=1;
    float approach=0;
};
struct Sequence
{
    Part cast[MaxPlayers]{};
    CelebrationBall prop{};
    int scorer=-1,shot=-1,move=-1,count=0;
    int runner=-1,trick=-1,partner=-1;
    float runLength=1,runSign=1,age=0,start=0;
    V axis{},anchor{};
    bool locked=false;
    static constexpr float dance=3.f;
    bool team() const {return scorer>=0;}
    // Two staggered rows. The first partner stands opposite the scorer.
    V mark(int role) const
    {
        const int n=role-1;
        const int lane=n<3?n:n-3;
        const float across=n<3?(lane==0?0.f:lane==1?-1.31f:1.31f):1.32f*(lane-1.5f);
        const float deep=n<3?(lane==0?1.50f:1.15f):2.61f;
        return anchor+axis*deep+V{axis.y,-axis.x}*across;
    }
};
struct Director
{
    unsigned stream=0xb073aa91u;
    Bag shots{},solos{},pairs{},teams{},tricks[3]{},response[6]{};
    int prev[MaxPlayers]{},lastGroup=-1;
    Sequence now{};
    unsigned roll(){stream^=stream<<13;stream^=stream>>17;stream^=stream<<5;return stream;}
    float random(){return (roll()&65535u)/65536.f;}
    void reset(){now=Sequence{};}
    void assign(int i,bool win,bool key,bool big,bool support,bool defending,int focus)
    {
        auto& a=now.cast[i];
        a.focus=focus;
        a.sign=(roll()&1)?1.f:-1.f;
        a.duration=1.64f+random()*.67f;
        a.delay=(key?.025f:.15f)+random()*(key?.23f:.63f);
        a.energy=limit((big?.91f:.69f)+(key?.11f:0)+random()*.20f,.65f,1.2f);
        const float r=random();
        // 4 understated, 4 emphatic and 3 team responses per outcome.
        // Keep the existing 25 offset used by the game to recognise a loss.
        const int band=key && big && r<.68f?1:support && r<.72f?2:
                       !key && r<.56f?0:defending && r<.7f?1:int(roll()%3);
        auto& bag=response[band+(win?0:3)];
        const int offset=(win?0:25)+band*4;
        const int choices=band==2?3:4;
        a.reaction=offset+bag.draw(choices,roll());
        if(a.reaction+1==prev[i])a.reaction=offset+bag.draw(choices,roll());
        prev[i]=a.reaction+1;
    }
    void chooseRun(int i,float speed,float room,float turn,float side,int mate)
    {
        const unsigned rollType=roll()%100;
        // Keep the football tight when turning or when the lane closes.
        const int group=mag(turn)>.24f || room<3.4f?2:mate>=0 && rollType<28?1:
                        speed>5.5f && rollType<53?0:int(roll()%3);
        now.trick=3*group+tricks[group].draw(3,roll());
        now.runLength=limit(1.53f-.062f*speed+random()*.13f,1.08f,1.48f);
        now.runner=i;now.runSign=side;now.partner=mate;
    }
    void chooseScore(int partners)
    {
        auto& s=now;
        s.shot=shots.draw(5,roll());
        int group=partners>=3?2:partners>=1?1:0;
        if(group && (random()<.26f || group==lastGroup))group=group==2?1:0;
        lastGroup=group;
        s.count=group==2?partners+1:group==1?1+(partners>1 && random()>.5f?2:1):1;
        s.move=group==2?8+teams.draw(2,roll()):group==1?5+pairs.draw(3,roll()):solos.draw(5,roll());
    }
    void settle(int joined)
    {
        auto& s=now;
        if(!joined && s.move>=5) {s.move=solos.draw(5,roll());lastGroup=0;}
        else if(joined>0 && joined<3 && s.move>=8) {s.move=5+pairs.draw(3,roll());lastGroup=1;}
        s.count=1+joined;s.start=s.age;s.locked=true;
    }
};
}
