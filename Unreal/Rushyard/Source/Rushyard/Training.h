#pragma once
#include "Drive.h"

namespace Yard
{
struct TrainingSet
{
    enum Kind { Off, Run, Stop, Pass } kind=Off;
    enum Stage { Countdown, LiveRep, Between, Results } stage=Countdown;
    enum Event { None, Escape, Broken, Score, StopMade, Completion, Tight, Missed, Picked, Sack } last=None;
    static constexpr int Attempts=10;
    int rep=0,points=0,awards=0,successes=0,added=0,prior=0;
    float time=0,flash=0;
    V zone[16]{};
    float threat[16]{};
    bool paid[16]{},contact[16]{};
    bool active() const {return kind!=Off;}
    bool running() const {return kind==Run || kind==Stop;}
    void begin()
    {
        ++rep;prior=points;flash=0;last=None;
        stage=running()?Countdown:LiveRep;
        time=running()?3.f:0.f;
        for(int j=0;j<16;++j){paid[j]=contact[j]=false;threat[j]=0;}
    }
    void award(Event e,int value)
    {
        last=e;added=value;points+=value;flash=1.1f;
    }
    // A nearby committed attempt must be beaten. Button presses alone
    // cannot score, and switching opponents cannot pay twice.
    void evade(int id,V delta,float gap,bool committed,bool wrapped,bool released,float dt)
    {
        if(kind!=Run || stage!=LiveRep || paid[id])return;
        if((committed && gap<2.15f) || wrapped)threat[id]=1.15f;
        contact[id]|=wrapped;
        if(released || (threat[id]>0 && !wrapped && gap>1.1f && delta.y<-.65f))
        {
            paid[id]=true;++awards;
            const bool broke=released || contact[id];
            award(broke?Broken:Escape,broke?150:100);
        }
        threat[id]=hi(0,threat[id]-dt);
    }
    void finish(bool won,bool covered=false,Event failure=Missed)
    {
        if(stage!=LiveRep)return;
        if(won)
        {
            ++successes;
            if(kind==Pass){awards+=covered;award(covered?Tight:Completion,covered?250:100);}
            else if(kind==Stop)award(StopMade,200);
            else award(Score,300);
        }
        else if(points==prior)award(failure,0);
        stage=Between;time=1.45f;
    }
};
}
