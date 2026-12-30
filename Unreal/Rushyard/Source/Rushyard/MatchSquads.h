#pragma once
#include "Rosters.h"
#include "Ratings.h"
#include "PortraitUV.h"

namespace Yard
{
// Roster indices stay local (0..9) for wear, stats and substitutions.
// A pool ID encodes the player's original club and number on its roster.
struct MatchSquads
{
    static constexpr int Positions[2][8]={{0,1,2,6,3,4,5,14},{8,7,13,10,9,11,12,15}};
    static constexpr const char* Roles[2][8]={
        {"QUARTERBACK","WIDEOUT 1","WIDEOUT 2","CENTER","RUNNING BACK","LEFT GUARD","RIGHT GUARD","FULLBACK"},
        {"CORNER 1","CORNER 2","OUTSIDE LB","MIDDLE LB","SAFETY","LEFT DT","RIGHT DT","DEEP SAFETY"}};
    bool active=false,draft=false;
    int clubs[2]={0,1},round=0;
    int pool[2][10]{},starter[2][2][8]{};
    int picks[2]{};
    static constexpr int BoardSize=40;
    int board[BoardSize]{};
    bool offered(int id) const
    {
        for(int candidate:board)if(candidate==id)return true;
        return false;
    }
    // Each tab has enough depth for both teams. Shuffle without replacement
    // inside each group using the host seed, independent of platform RNG.
    static constexpr int Groups=8;
    static constexpr int Offset[Groups+1]={0,4,8,14,17,24,30,34,BoardSize};
    static constexpr const char* GroupNames[Groups]={"QB","RB","WR","TE","OL","DL","LB","DB"};
    static constexpr int depth(int group){return Offset[group+1]-Offset[group];}
    static constexpr int groupOf(int id)
    {
        const char* p=NativePosition[id];
        if(p[0]=='Q')return 0;
        if(p[0]=='R' && p[1]=='B')return 1;
        if(p[0]=='W')return 2;
        if(p[0]=='T')return 3;
        if(p[0]=='D' || p[0]=='E')return 5;
        if(p[0]=='M' || p[0]=='O')return 6;
        if(p[0]=='F' || p[0]=='S' || (p[0]=='C' && p[1]=='B'))return 7;
        return 4;
    }
    void deal(unsigned seed)
    {
        static_assert(sizeof(unsigned)==4 && PoolCount>=BoardSize);
        int ids[Groups][PoolCount],count[Groups]{};
        for(int i=0;i<PoolCount;++i)
        {
            const int g=groupOf(i);
            ids[g][count[g]++]=i;
        }
        for(int g=0;g<Groups;++g)
        {
            for(int i=0;i<depth(g);++i)
            {
                seed=seed*1664525u+1013904223u;
                const int j=int((static_cast<unsigned long long>(seed)*count[g])>>32);
                board[Offset[g]+i]=ids[g][j];
                ids[g][j]=ids[g][--count[g]];
            }
        }
    }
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
    void reset(int user,int cpu,bool custom,unsigned seed=0)
    {
        *this={};clubs[0]=user;clubs[1]=cpu;draft=custom;
        for(int t=0;t<2;++t)for(int i=0;i<10;++i)pool[t][i]=clubs[t]*10+i;
        if(user==cpu)clubs[1]=MirrorClub;
        if(draft)deal(seed);else prepare();
    }
    int owner(int id) const
    {
        if(!draft)return -1;
        for(int t=0;t<2;++t)for(int i=0;i<picks[t];++i)if(pool[t][i]==id)return t;
        return -1;
    }
    bool draftPlayer(int Seat,int Id)
    {
        if(!draft || Seat<0 || Seat>1 || picks[Seat]==10 || Id<0 || Id>=PoolCount || !offered(Id) || owner(Id)>=0)return false;
        pool[Seat][picks[Seat]++]=Id;
        round=picks[0]<picks[1]?picks[0]:picks[1];
        if(round==10)prepare();
        return true;
    }
    int draftCpu(int Seat) const
    {
        constexpr int RolesToFill[10]={0,1,4,5,2,3,6,3,5,6};
        constexpr int Units[10]={0,0,0,1,0,0,1,1,0,0};
        const int Pick=picks[Seat];
        int Best=-1;
        if(Pick>=10)return -1;
        for(int Id:board)
            if(owner(Id)<0 && (Best<0 || grade(Id,Units[Pick],RolesToFill[Pick])>grade(Best,Units[Pick],RolesToFill[Pick])))
                Best=Id;
        return Best;
    }
    bool loadDraft(int Home,int Away,int First,int Count,const int (&Pool)[2][10],unsigned seed=0)
    {
        reset(Home,Away,true,seed);
        if(First<0 || First>1 || Count<0 || Count>20)return false;
        for(int I=0;I<Count;++I)
        {
            const int Seat=First^(I&1);
            if(!draftPlayer(Seat,Pool[Seat][I/2]))return false;
        }
        return true;
    }
    bool choose(int id,int randomIndex)
    {
        if(!draft || round==10 || id<0 || id>=PoolCount || !offered(id) || owner(id)>=0)return false;
        int available[BoardSize-1],count=0;
        for(int j:board)if(j!=id && owner(j)<0)available[count++]=j;
        return draftPlayer(0,id) && draftPlayer(1,available[randomIndex%count]);
    }
    static int grade(int id,int unit,int role)
    {
        const auto& s=Scouting[id/10][id%10];
        const auto& p=Players[id/10][id%10];
        if(unit==0)
        {
            if(role==0)return s.pass*4+s.moving;
            if(role<=2)return s.hands*3+int(100*p.pace);
            if(role==4)return s.secure*2+int(160*p.pace);
            return int(200*p.power)+s.impact;
        }
        if(role==5 || role==6)return s.impact+s.tackle+int(140*p.power);
        if(role==3 || role==2)return s.tackle*2+s.cover+s.impact;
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
    bool applyLineup(int team,const int (&lineup)[2][8])
    {
        if(team<0 || team>1)return false;
        for(const auto& unit:lineup)
        {
            int used=0;
            for(int player:unit)
            {
                if(player<0 || player>=10 || (used&(1<<player)))return false;
                used|=1<<player;
            }
        }
        for(int unit=0;unit<2;++unit)for(int role=0;role<8;++role)
            starter[team][unit][role]=lineup[unit][role];
        return true;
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
