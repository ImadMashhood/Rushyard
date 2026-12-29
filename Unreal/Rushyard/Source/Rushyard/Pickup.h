#pragma once
#include "Ratings.h"
#include "Rosters.h"
namespace Yard {
struct Pickup
{
    int round=0, cursor=Slots[0][0], squad[2][10]{};
    bool open=false, playing=false;
    static bool quarterback(int id) {return id%10==Slots[id/10][0];}
    int owner(int id) const
    {
        for (int t=0;t<2;++t) for (int i=0;i<round;++i)
            if (squad[t][i]==id) return t;
        return -1;
    }
    bool available(int id) const
    {
        return round<10 && id>=0 && id<40 && owner(id)<0 && (round>=7 || quarterback(id)==(round==0));
    }
    int value(int id) const
    {
        const auto& s=Scouting[id/10][id%10];
        const auto& p=Players[id/10][id%10];
        if (!round) return s.pass*4+s.secure;
        if (round<=2) return 3*s.hands+s.cover+int(110*p.pace);
        if (round==3) return 3*s.secure+int(130*p.pace)+s.hands;
        if (round<=5) return int(230*p.power)+s.tackle;
        if (round==6) return 3*s.cover+s.hands+s.tackle;
        return s.hands+s.tackle+s.secure+s.cover;
    }
    int best(int skip=-1) const
    {
        int pick=-1;
        for (int id=0;id<40;++id)
            if (id!=skip && available(id) && (pick<0 || value(id)>value(pick))) pick=id;
        return pick;
    }
    void choose()
    {
        if (!available(cursor)) return;
        squad[0][round]=cursor;
        squad[1][round]=best(cursor);
        ++round;
        if (round<10) cursor=best();
    }
};
}
