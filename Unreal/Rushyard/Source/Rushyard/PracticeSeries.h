#pragma once
#include "Drive.h"
#include "Rosters.h"

namespace Yard
{
// A drive belongs to a club, even when the teams swap field slots.
// All practice routes face +Y. Commit the result once at the whistle,
// leaving the old on-field lineup intact until the next reset.
struct PracticeSeries
{
    static constexpr float Twenty=20*YardMetres, Ten=10*YardMetres;
    int points[MatchSlots]{}, down=1, home=-1;
    float spot=Twenty, target=Twenty+Ten;
    enum Outcome { Pending, NextDown, Converted, OnDowns, Takeaway, Scored, Returned, Touchback, Safety } result=Pending;
    bool change=false;
    void finish(int offense,int defense,float ball,bool incomplete,bool takeaway,bool touchdown)
    {
        if(result!=Pending)return;
        if(touchdown || takeaway)
        {
            if(touchdown)points[takeaway?defense:offense]+=6;
            result=touchdown?Scored:Takeaway;
            // On a return TD the original offense receives again.
            change=!touchdown || !takeaway;
        }
        else
        {
            if(!incomplete)spot=limit(ball,.1f,FieldLength-.01f);
            if(spot+.0001f>=target && target<FieldLength)
            {
                down=1; target=lo(FieldLength,spot+Ten);result=Converted;return;
            }
            if(down<4){++down;result=NextDown;return;}
            change=true; result=OnDowns;
        }
        down=1;spot=Twenty;target=Twenty+Ten;
    }
    void ready(){change=false;result=Pending;}
};
}
