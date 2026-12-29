#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/MatchPilot.h"
#include <cmath>
#include "../Unreal/Rushyard/Source/Rushyard/Pickup.h"
static void scenarios()
{
    // Injured defenders belong to the opposite roster, even on fourth down.
    for(int side=0;side<2;++side) for(int actor : {2,7,10,13})
    {
        Drive rep; configure(rep,0,1); rep.arcade=true;
        rep.side=side; rep.spot=30; rep.goal=side?15:45; rep.down=4; rep.set();
        rep.phase=Live; rep.committed=true; rep.carrier=2; rep.m[2].p={0,30};
        const int team=actor>=7 ? 1-side : side;
        const int sub=rep.reserve(team), hurt=rep.m[actor].id;
        const int original=rep.picks[1-team][actor%7];
        rep.physicalDown(actor>=7?actor:7,actor,Drive::Spine);
        assert(rep.phase==Dead && rep.call==Turnover && rep.injuryTeam()==team);
        rep.advance();
        assert(rep.down==1 && rep.side!=side && rep.picks[team][actor%7]==sub);
        assert(rep.out[team][hurt] && rep.picks[1-team][actor%7]==original);
    }
    Pickup draft;
    assert(!draft.available(0));
    for(int i=0;i<10;i++)
    {
        assert(draft.available(draft.cursor));
        draft.choose();
        for (int t=0;t<2;++t)
            assert(draft.owner(draft.squad[t][i])==t);
    }
    Drive g; configure(g,0,1); g.arcade=true;
    assert(Drive::perTap(98)>Drive::perTap(50));
    g.step(Step,{},Audible,0);
    assert(g.hot);
    g.side=1;g.down=4;g.spot=39;g.goal=24;g.set();g.phase=Live;
    g.passing=true;g.receiver=1;g.ctrl=1;g.airChoice=Swat;
    g.ball=g.m[8].p=g.m[1].p={2,35};
    g.contestPass();
    assert(!g.passing && g.call==Turnover && g.gain==0 && g.totals[0].swats==1);
    g.advance();
    assert(g.side==0 && g.down==1 && g.spot==39);
    g.phase=Live;g.receiver=1;g.passing=true;
    g.ball=g.m[8].p=g.m[1].p={-2,47};
    g.contestPass();
    assert(g.duel.kind==Drive::HighBall);
    for(int i=0;i<42;++i) g.step(Step,{},i==0?Rally:0,Rally);
    assert(g.duel.taps[0]==1 && g.clock==0);
    while(g.duel.active()) g.step(Step,{},0,0);
    assert(g.side==1 && g.returned && g.carrier==1 && g.totals[1].interceptions==1);
    g.end(Tackle,8);
    g.advance();
    assert(g.side==1 && g.down==1 && g.spot==47);
    g.phase=Live;
    g.ctrl=1; g.m[8].p=g.m[1].p+V{0,-1};
    g.bumpRoute();
    assert(g.signal==Drive::Jammed && g.m[1].contact>0);
    g.set();g.phase=Live;g.committed=true;g.carrier=3;g.wrap.lead=10;
    g.race(Drive::Loose,3,10);
    for(int i=0;g.duel.active() && i<120;i++) g.step(Step,{},i%6?0:Rally,0);
    assert(!g.side && g.returned && g.carrier==3);
    g.set();g.phase=Live;g.committed=true;
    g.ball=g.m[0].p={0,15};
    for(int i=1;i<=6;++i) g.m[i].p={0,16};
    g.pitch();
    assert(g.carrier==0 && g.signal==Drive::NoOutlet);
    g.m[3].p.y=14;
    g.pitch();
    assert(g.carrier==3 && g.signal==Drive::Pitched);
    g.set();g.style=100;g.cpuPlays=2;
    g.step(Step,{},Power|Snap,0);
    assert(!g.plays && !g.cpuPlays && g.signal==Drive::Cancelled);
}
int main()
{
    scenarios();
    int games=0,home=0,snaps=0,picks=0,swats=0,duels[4]{},lats=0,turn=0,wins=0;
    for(int a=0;a<4;a++) for(int b=0;b<4;b++) if(a!=b)
    for(int seed=0;seed<10;++seed)
    {
        Drive g; configure(g,a,b); g.arcade=true;
        for(int f=0;f<170000 && g.phase!=Final;++f)
        {
            int prev=g.duel.kind;
            playTick(g,seed);
            if (!prev && g.duel.active()) ++duels[g.duel.kind];
            assert(g.down>0 && g.down<=4 && g.ctrl>=0 && g.ctrl<7 && g.carrier>=0 && g.carrier<7);
            assert(std::isfinite(g.ball.x) && std::isfinite(g.ball.y));
            for (int i=0;i<14;++i) assert(g.m[i].id==g.picks[i<7?g.side:1-g.side][i%7]);
        }
        assert(g.phase==Final && (g.score[0]==7)!=(g.score[1]==7));
        if (seed==0) printf("%d vs %d  %d-%d (%d snaps)\n",a,b,g.score[0],g.score[1],g.serial);
        ++games; home+=g.score[0]==7;snaps+=g.serial;
        for(auto t:g.totals){
            picks+=t.interceptions; swats+=t.swats; lats+=t.pitches; turn+=t.takeaways; wins+=t.wins;
            assert(t.completions<=t.attempts);
        }
    }
    printf("%d games, %d home wins, %d snaps, %d catches contested, %d wraps, %d loose, %d picks, %d swats, %d laterals, %d takeaways\n",
           games,home,snaps,duels[1],duels[2],duels[3],picks,swats,lats,turn);
    assert(wins==duels[1]+duels[2]+duels[3] && picks && swats && lats && duels[1] && duels[2] && duels[3]);
}
