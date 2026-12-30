#pragma once
#include "Rosters.h"
#include "Ratings.h"

namespace Yard
{
// Roster indices stay local (0..9) for wear, stats and substitutions.
// A pool ID encodes the player's original club and number on its roster.
struct MatchSquads
{
    static constexpr int Positions[2][8]={{0,1,2,6,3,4,5,14},{8,7,13,10,9,11,12,15}};
    static constexpr const char* Roles[2][8]={
        {"QUARTERBACK","WIDEOUT 1","WIDEOUT 2","SLOT","RUNNING BACK","LEFT GUARD","RIGHT GUARD","FULLBACK"},
        {"CORNER 1","CORNER 2","NICKEL","MIDDLE LB","SAFETY","NOSE TACKLE","OUTSIDE LB","DEEP SAFETY"}};
    bool active=false,draft=false;
    int clubs[2]={0,1},round=0;
    int pool[2][10]{},starter[2][2][8]{};
    int brand(int club) const {return club==MirrorClub?clubs[0]:club;}
    int team(int club) const {return club==clubs[0]?0:1;}
    int player(int club,int index) const
    {
        return active && (club==clubs[0] || club==clubs[1])?pool[team(club)][index]:club*10+index;
    }
    const Entry& athlete(int club,int index) const
    {
        const int id=player(club,index);
        return Players[id/10][id%10];
    }
    void reset(int user,int cpu,bool custom)
    {
        *this={};clubs[0]=user;clubs[1]=cpu;draft=custom;
        for(int t=0;t<2;++t)for(int i=0;i<10;++i)pool[t][i]=clubs[t]*10+i;
        if(user==cpu)clubs[1]=MirrorClub;
        if(!draft)prepare();
    }
    int owner(int id) const
    {
        for(int t=0;t<2;++t)for(int i=0;i<round;++i)if(pool[t][i]==id)return t;
        return -1;
    }
    bool choose(int id,int randomIndex)
    {
        if(!draft || round==10 || id<0 || id>=PoolCount || owner(id)>=0)return false;
        int available[PoolCount-1],count=0;
        for(int j=0;j<PoolCount;++j)if(j!=id && owner(j)<0)available[count++]=j;
        pool[0][round]=id;
        pool[1][round]=available[randomIndex%count];
        if(++round==10)prepare();
        return true;
    }
    static int grade(int id,int unit,int role)
    {
        const auto& s=Scouting[id/10][id%10];
        const auto& p=Players[id/10][id%10];
        if(unit==0)
        {
            if(role==0)return s.pass*4+s.moving;
            if(role<=3)return s.hands*3+int(100*p.pace);
            if(role==4)return s.secure*2+int(160*p.pace);
            return int(200*p.power)+s.impact;
        }
        if(role==5)return s.impact+s.tackle+int(140*p.power);
        if(role==3 || role==6)return s.tackle*2+s.cover+s.impact;
        return s.cover*3+s.hands+int(80*p.pace);
    }
    void prepare()
    {
        for(int t=0;t<2;++t)for(int unit=0;unit<2;++unit)
        {
            int used=0;
            for(int r=0;r<8;++r)
            {
                int best=-1;
                for(int i=0;i<10;++i)if(!(used&(1<<i)) &&
                    (best<0 || grade(pool[t][i],unit,r)>grade(pool[t][best],unit,r)))best=i;
                starter[t][unit][r]=best;
                used|=1<<best;
            }
        }
    }
    void assign(int unit,int role,int next)
    {
        auto& lineup=starter[0][unit];
        const int old=lineup[role];
        for(int& other:lineup)if(other==next)other=old;
        lineup[role]=next;
    }
    void cycle(int unit,int role,int delta)
    {
        assign(unit,role,(starter[0][unit][role]+delta+10)%10);
    }
};
}
