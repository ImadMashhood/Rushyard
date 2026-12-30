#include "../Unreal/Rushyard/Source/Rushyard/MatchSquads.h"
#include "../Unreal/Rushyard/Source/Rushyard/MatchRules.h"
#include "../Unreal/Rushyard/Source/Rushyard/SouthUniforms.h"
#include <cassert>
#include <cstdio>
using namespace Yard;
int main()
{
    MatchSquads teams;
    for(int home=0;home<ClubCount;++home)for(int away=0;away<ClubCount;++away)
    {
        teams.reset(home,away,false);
        teams.active=true;
        const int visitor=teams.clubs[1];
        assert(visitor!=home && teams.brand(visitor)==away);
        MatchRules rules;
        rules.start(home,visitor);
        assert(rules.timeout(home) && rules.breaks[home]==2 && rules.breaks[visitor]==3);
        PracticeSeries drive;
        rules.whistle(drive,home,visitor,FieldLength,false,false,true,false);
        assert(drive.points[home]==6 && drive.points[visitor]==0);
        for(int side=0;side<2;++side)
        {
            const int club=teams.clubs[side];
            assert(South::Colors[teams.brand(club)].Jersey && South::Colors[teams.brand(club)].RoadTrim);
            for(int i=0;i<10;++i)assert(teams.player(club,i)==teams.brand(club)*10+i);
            for(auto& unit:teams.starter[side])
            {
                int used=0;
                for(int i:unit)
                {
                    assert(i>=0 && i<10 && !(used&(1<<i)));
                    used|=1<<i;
                }
            }
            assert(teams.starter[side][0][0]==Slots[teams.brand(club)][0]);
        }
    }
    printf("All %d Standard matchups, timeouts and scoring passed\n",ClubCount*ClubCount);
    for(int first=0;first<PoolCount;++first)
    {
        int club=first/10;
        teams.reset(club,(club+1)%ClubCount,false);
        teams.active=true;
        for(int id=0;id<PoolCount;++id)assert(teams.player(id/10,id%10)==id);
        teams.reset(club,(club+1)%ClubCount,true,first+1);
        for(int k=0;k<10;++k)
        {
            int choice=teams.board[(first+k*9)%40];
            while(!teams.offered(choice) || teams.owner(choice)>=0)choice=(choice+1)%PoolCount;
            assert(teams.choose(choice,PoolCount-2-2*k));
            assert(!teams.choose(choice,0));
            assert(teams.owner(choice)==0 && teams.owner(teams.pool[1][k])==1);
        }
        teams.active=true;
        for(int t=0;t<2;++t)for(int u=0;u<2;++u)
        {
            for(int k=0;k<80;++k)
            {
                int role=k%8,was=teams.starter[0][u][role];
                teams.cycle(u,role,1);
                assert(teams.starter[0][u][role]==(was+1)%10);
                int used=0;
                for(int i:teams.starter[t][u])
                {
                    assert(i>=0 && i<10 && !(used&(1<<i)));
                    used|=1<<i;
                    int id=teams.pool[t][i];
                    assert(&teams.athlete(teams.clubs[t],i)==&Players[id/10][id%10]);
                }
            }
        }
    }
    printf("All %d random pools, exclusive CPU selections and independent unit swaps passed\n",PoolCount);
}
