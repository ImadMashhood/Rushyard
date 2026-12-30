#include "../Unreal/Rushyard/Source/Rushyard/DraftFlow.h"
#include "../Unreal/Rushyard/Source/Rushyard/MatchSquads.h"
#include <cassert>
#include <cstdio>
using namespace Yard;
int main()
{
    int drafts=0;
    for(int first=0;first<2;++first)
    for(int home=0;home<ClubCount;++home)
    for(int away=0;away<ClubCount;++away)
    {
        MatchSquads host,guest;
        const unsigned seed=1+away+ClubCount*(home+ClubCount*first);
        host.reset(home,away,true,seed);
        int count=0;
        for(int id=0;id<PoolCount;++id)
        {
            if(host.offered(id))++count;
            else assert(!host.draftPlayer(0,id));
        }
        assert(count==40);
        for(int group=0;group<MatchSquads::Groups;++group)
        {
            int available=0;
            for(int id=0;id<PoolCount;++id)available+=MatchSquads::groupOf(id)==group;
            assert(available>MatchSquads::depth(group));
            for(int i=MatchSquads::Offset[group];i<MatchSquads::Offset[group+1];++i)
                assert(MatchSquads::groupOf(host.board[i])==group);
        }
        DraftFlow flow;
        flow.begin(first,seed);
        assert(flow.Phase==DraftFlow::Coin);
        flow.advance(2);
        for(int i=0;i<20;++i)
        {
            assert(flow.round()==1+i/2);
            if(i%2==0)
            {
                assert(flow.Phase==DraftFlow::Round);
                flow.advance(.86f);
            }
            const int seat=first^(i%2);
            assert(flow.Phase==DraftFlow::Picking && flow.turn()==seat);
            int id=host.draftCpu(seat);
            assert(host.draftPlayer(seat,id));
            assert(!host.draftPlayer(1-seat,id));
            flow.picked(id);
            assert(flow.Phase==DraftFlow::Reveal && flow.picker()==seat && flow.Last==id);
            assert(flow.round()==1+i/2);
            assert(guest.loadDraft(home,away,first,flow.Count,host.pool,flow.Seed));
            for(int t=0;t<2;++t)
            {
                for(int j=0;j<40;++j)assert(host.board[j]==guest.board[j]);
                assert(guest.picks[t]==host.picks[t]);
                for(int j=0;j<host.picks[t];++j)
                    assert(guest.pool[t][j]==host.pool[t][j]);
            }
            flow.advance(1.21f);
        }
        assert(flow.Phase==DraftFlow::Lineups && host.round==10);
        assert(!host.draftPlayer(0,0));
        for(int t=0;t<2;++t)
        {
            assert(host.applyLineup(t,guest.starter[t]));
            for(auto& unit:guest.starter[t])for(int player:unit)
                assert(host.owner(guest.pool[t][player])==t);
        }
        assert(!guest.loadDraft(home,away,first,21,host.pool,flow.Seed));
        host.pool[1][0]=host.pool[0][0];
        assert(!guest.loadDraft(home,away,first,20,host.pool,flow.Seed));
        ++drafts;
    }
    printf("Passed %d drafts, %d roster snapshots, both coin outcomes\n",drafts,drafts*20);
}
