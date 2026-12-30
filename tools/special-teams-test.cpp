#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/SpecialTeams.h"
#include <cmath>

using K=SpecialTeams;
static bool near(float a,float b){return mag(a-b)<.001f;}

static K simulate(K::Kind kind,float line,float power,float aim=0,bool fair=false,unsigned seed=17,
                  bool dodge=false,int rusher=-1,bool beatenEdge=false)
{
    Drive g{};configure(g,0,1);
    K k;
    k.setup(g,kind,line*YardMetres,seed);
    assert(k.stage==K::Ready && !g.passing && g.carrier==k.kicker);
    if(k.goal())assert(near(k.distanceYards(),117-line));
    const V target=k.preview(aim,power);
    k.step(g,Step);
    assert(k.elapsed==0);
    // Isolate block physics with a rusher that already won his first step.
    if(beatenEdge)g.m[rusher].p.y=k.spot+2.6f;
    k.kick(g,aim,power,0);
    bool sealed=false;
    for(int i=0;i<1100 && k.stage!=K::Done;++i)
    {
        const int user=dodge?k.returner:rusher;
        V vector=dodge?V{1,0}:rusher>=0?(k.place-g.m[rusher].p).unit():V{};
        k.step(g,Step,user,vector,fair);
        assert(std::isfinite(g.z) && g.z>=BallMotion::Radius-.001f && std::isfinite(g.ball.length()));
        for(int j=0;j<lineupSize();++j)
        {
            assert(std::isfinite(g.m[j].p.length()) && mag(g.m[j].p.x)<=Sideline);
            if(g.block[j].other<0)continue;
            assert(g.block[g.block[j].other].other==j);sealed=true;
        }
    }
    assert(k.stage==K::Done && k.outcome!=K::Pending);
    assert((target-k.landing).length()<.001f);
    if(kind!=K::Kickoff)assert(sealed);
    if(k.outcome==K::Return || k.outcome==K::Recovered)
    {
        assert(g.carrier==k.winner && k.receiving==defense(k.winner));
        assert(g.m[k.winner].p.y>0 && g.m[k.winner].p.y<K::GoalLine);
    }
    const float time=k.elapsed;
    k.step(g,1.f);
    assert(k.elapsed==time);
    return k;
}

int main()
{
    for(bool narrow:{false,true})
    {
        selectField(narrow);
        // Sample clean catches across the random stream, away from coverage.
        for(auto kind:{K::Kickoff,K::Punt})
        {
            Drive g{};configure(g,0,1);
            g.ball=g.m[9].p={0,55};
            for(int i=0;i<lineupSize();++i)if(offense(i))g.m[i].p={0,10};
            int caught=0;
            for(unsigned j=0;j<10000;++j)
            {
                K kick; kick.kind=kind;kick.stage=K::Flight;
                kick.seed=j*2654435761u;g.z=1.3f;
                kick.receive(g);
                caught+=kick.outcome==K::Return;
            }
            assert(caught>=9480 && caught<=9520);
            std::printf("%dv%d clean %s receptions %d / 10000\n",narrow?8:7,narrow?8:7,kind==K::Kickoff?"kickoff":"punt",caught);
        }
        auto kickoff=simulate(K::Kickoff,35,.8f);
        assert(kickoff.outcome==K::Return && kickoff.winner==9 && !kickoff.bounced);
        assert(simulate(K::Kickoff,35,.8f,0,true).outcome==K::FairCatch);
        auto touch=simulate(K::Kickoff,35,1);
        assert(touch.outcome==K::Touchback && near(yards(touch.nextSpot),35));
        auto deepReturn=simulate(K::Kickoff,35,.91f);
        assert(deepReturn.outcome==K::Return && deepReturn.insideGoal);
        auto knee=simulate(K::Kickoff,35,.91f,0,true);
        assert(knee.outcome==K::Touchback && near(yards(knee.nextSpot),35));
        {
            Drive field{};configure(field,0,1);
            K live;live.setup(field,K::Kickoff,35*YardMetres);
            live.stage=K::Flight;live.velocity={0,12};live.up=-4.f;
            field.ball={0,FieldLength-.65f};field.z=.12f;
            live.track(field,1.f/60);
            assert(live.landedInZone && live.stage==K::Loose);
            field.m[live.returner].p={0,FieldLength+1};
            live.take(field,live.returner);
            assert(live.insideGoal && near(yards(live.touchSpot()),20));
        }
        for(bool bar:{false,true})
        {
            Drive field{};configure(field,0,1);
            K frame;frame.setup(field,K::FieldGoal,60*YardMetres);
            frame.stage=K::Flight;frame.velocity={0,22};frame.up=-.1f;
            field.ball={bar?0.f:K::HalfPosts,K::GoalLine-.3f};
            field.z=bar?K::Bar:5.f;
            frame.track(field,1.f/60);
            assert(frame.hitFrame && frame.velocity.y<0 && frame.outcome==K::Miss);
            const V struck=field.ball;
            frame.coast(field,.5f);
            assert((field.ball-struck).length()>2 && frame.outcome==K::Miss);
        }
        auto out=simulate(K::Kickoff,35,1,1);
        assert(out.outcome==K::Out && yards(out.nextSpot)>=39.99f);
        auto punt=simulate(K::Punt,30,.92f);
        assert(punt.outcome==K::Return && punt.elapsed>5);
        assert(simulate(K::Punt,30,.92f,0,true).outcome==K::FairCatch);
        auto deep=simulate(K::Punt,70,1);
        assert(deep.outcome==K::Touchback && near(yards(deep.nextSpot),20));
        auto down=simulate(K::Punt,30,.4f,0,false,17,true);
        assert(down.outcome==K::Downed && down.bounced);
        auto muff=simulate(K::Punt,30,.92f,0,false,2000);
        assert(muff.muffed && (muff.outcome==K::Return || muff.outcome==K::Recovered));
        assert(simulate(K::FieldGoal,65,.94f).outcome==K::Good);
        assert(simulate(K::FieldGoal,65,.94f,1).outcome==K::Miss);
        auto fielded=simulate(K::FieldGoal,65,.25f);
        assert(fielded.outcome==K::Return && fielded.winner==fielded.returner);
        auto shortKick=simulate(K::FieldGoal,65,.4f);
        assert(shortKick.outcome==K::Miss && near(yards(shortKick.nextSpot),42));
        assert(simulate(K::ExtraPoint,85,.7f).outcome==K::Good);
        auto swat=simulate(K::FieldGoal,65,.9f,0,false,17,false,10,true);
        assert(swat.blocked && (swat.outcome==K::Recovered || swat.outcome==K::Return));
        auto xp=simulate(K::ExtraPoint,85,.7f,0,false,17,false,10,true);
        assert(xp.blocked && xp.outcome==K::Miss);
        // A rusher has beaten the edge seal. Confirm the ascending punt
        // can't pass through him or end in a fair catch after the block.
        Drive g{};configure(g,1,2);
        K p;p.setup(g,K::Punt,25*YardMetres);p.kick(g,0,1,0);
        while(p.stage!=K::Flight)p.step(g,Step);
        g.detach(10,.15f);g.m[10].p=p.place+V{0,.75f};g.m[10].v={};
        p.step(g,Step);
        assert(p.blocked && p.stage==K::Loose);
        for(int i=0;i<600 && p.stage!=K::Done;++i)p.step(g,Step,-1,{},true);
        assert(p.outcome==K::Return || p.outcome==K::Recovered);
        std::printf("%dv%d kickoff, fair catch, touchback, boundary, punt, muff, roll, goal, miss, blocks and live returns passed\n",narrow?8:7,narrow?8:7);
    }
}
