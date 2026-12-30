#pragma once
#include "PracticeSeries.h"

namespace Yard
{
// Team IDs are stable even though the simulated offense always attacks +Y.
struct MatchRules
{
    static constexpr float QuarterLength=180;
    enum Screen {Field,Conversion,Interval,Final};
    Screen screen=Field;
    bool enabled=false,tryPlay=false,kickRun=false,safetyKick=false;
    int openingReceiver=0,other=1,period=1,scoring=-1,otLeg=0,otFirst=-1;
    int breaks[MatchSlots]{};
    MatchRules(){resetTimeouts(3);}
    float seconds=QuarterLength,runoff=0;
    bool overtime()const{return period>4;}
    int rival(int club)const{return club==openingReceiver?other:openingReceiver;}
    void start(int first,int second)
    {
        *this={};enabled=true;openingReceiver=first;other=second;
    }
    void tick(float dt)
    {
        if(!overtime() && !tryPlay && screen==Field)seconds=hi(0,seconds-dt);
    }
    bool timeout(int club)
    {
        if(!enabled || !breaks[club] || screen!=Field || tryPlay || (!overtime() && seconds<=0))return false;
        --breaks[club];runoff=0;
        return true;
    }
    static void first(PracticeSeries& series,float spot)
    {
        series.down=1;
        series.spot=limit(spot,.1f,FieldLength-.1f);
        series.target=lo(FieldLength,series.spot+PracticeSeries::Ten);
    }
    // Normal drives keep their earned field position, including after picks.
    void whistle(PracticeSeries& s,int offense,int defense,float spot,bool incomplete,bool takeaway,bool td,bool out,bool touchback=false,bool returnFumble=false)
    {
        if(s.result!=PracticeSeries::Pending)return;
        runoff=0;
        if(tryPlay)
        {
            if(td)s.points[takeaway?defense:offense]+=2;
            s.result=td?PracticeSeries::Scored:PracticeSeries::NextDown;
            s.change=false;
            return;
        }
        // Slots still face the kicking team's direction during a return.
        // Fielding a kick changes ends but isn't a defensive takeaway.
        if(!td && !incomplete && (kickRun || touchback || (takeaway?spot>=FieldLength:spot<=0)))
        {
            s.change=takeaway;
            const float yardLine=takeaway?FieldLength-spot:spot;
            if(!touchback && yardLine<=0)
            {
                s.points[takeaway?offense:defense]+=2;
                safetyKick=true;
                s.result=PracticeSeries::Safety;
                first(s,20*YardMetres);
            }
            else
            {
                first(s,yardLine);
                s.result=touchback?PracticeSeries::Touchback:
                    (returnFumble?PracticeSeries::Takeaway:PracticeSeries::Returned);
            }
            return;
        }
        s.finish(offense,defense,spot,incomplete,takeaway,td);
        if(td){scoring=takeaway?defense:offense;return;}
        if(takeaway || s.change)
        {
            first(s,FieldLength-spot);
            s.change=true;
            if(takeaway)s.result=PracticeSeries::Takeaway;
        }
        else if(!incomplete && !out && !overtime())runoff=10;
    }
    // Call only after finishing a conversion, never between a TD and its try.
    bool boundary(const PracticeSeries& s,bool possessionEnded)
    {
        if(overtime())
        {
            if(!possessionEnded)return false;
            if(!otLeg){otLeg=1;screen=Interval;}
            else if(s.points[openingReceiver]!=s.points[other])screen=Final;
            else{++period;otLeg=0;otFirst=rival(otFirst);resetTimeouts(1);screen=Interval;}
            return true;
        }
        tick(runoff);runoff=0;
        if(seconds>0)return false;
        if(period==4 && s.points[openingReceiver]!=s.points[other]){screen=Final;return true;}
        ++period;seconds=QuarterLength;screen=Interval;
        if(period==3)resetTimeouts(3);
        if(period==5){otFirst=other;resetTimeouts(1);}
        return true;
    }
    int otOffense()const{return otLeg?rival(otFirst):otFirst;}
    void resetTimeouts(int count){for(int& t:breaks)t=count;}
};
}
