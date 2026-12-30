#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/Scrimmage.h"
#include <cmath>
int main()
{
    using P=PassPractice;
    // No defender, ideal glove contact. Verify the pass and catch travel
    // with the chosen athlete, including a delayed release from the backfield.
    for(int route=0;route<P::Count;++route)for(int side:{-1,1})
    for(int target:{1,2,3})for(int delay:{0,50,110})
    {
        Drive field;configure(field,0,1);
        P routes;routes.setup(field,route,side);
        Scrimmage skill;skill.setup(field,side);skill.spread=true;
        for(int j:{2})field.m[j].p=routes.routeFor(j,0);
        routes.snap(field);
        auto advance=[&](){
            routes.step(field,Step);
            skill.routes(field,routes,Step,-1);
            for(int j:{1,2,3})assert(mag(field.m[j].p.x)<=Boundary);
        };
        for(int i=0;i<delay;++i)advance();
        routes.selectTarget(field,target);
        routes.fire(field);
        for(int i=0;i<20;++i){routes.button(field,true);advance();}
        routes.launch(field,field.m[0].p,1.82f);
        for(int i=0;i<240 && !routes.due(field);++i)advance();
        assert(routes.due(field) && field.receiver==target);
        assert((field.ball-field.m[target].p).length()<1.2f);
        routes.resolve(field,.07f,.07f,.01f);
        assert(routes.phase==P::Complete && field.carrier==target && field.ctrl==target);
    }
    puts("144 route, alignment, timing and target combinations passed");
    for(bool eight:{false,true})for(int arrival:{20,48})
    {
        selectField(eight);
        Drive game;configure(game,0,1);
        Scrimmage unit;unit.spread=true;unit.eight=eight;
        game.spot=32;game.m[0].p={0,28.6f};
        for(int j:Scrimmage::Defense)game.m[j].p={0,46};
        unit.alignLine(game);
        assert(game.m[6].p.x==0 && game.m[11].p.x<0 && game.m[12].p.x>0);
        bool both=false,help=false,blitz=false;
        for(int k=0;k<arrival+25;++k)
        {
            if(k==arrival){game.m[10].p={0,32.5f};game.m[10].v={0,-6};}
            if(k>arrival && game.block[10].other<0)game.m[10].p=game.m[10].p+game.m[10].v*Step;
            unit.pocket(game,Step,-1,0,false,true);
            unit.protectMiddle(game,Step,0,false);
            both|=game.block[4].other==11 && game.block[5].other==12;
            help|=k<arrival && game.m[6].contact>0 && game.block[6].other<0;
            blitz|=game.block[6].other==10;
        }
        printf("Front %dv%d guards %d help %d blitz %d\n",eight?8:7,eight?8:7,both,help,blitz);
        assert(both && (arrival==20 || help) && blitz);
    }
    selectField(false);
    Scrimmage play;
    play.catchBeat(.16f,false);
    assert(play.replaySpeed()==1 && !play.rare);
    play.catchBeat(.25f,true);
    assert(play.replaySpeed()==1 && !play.rare);
    for(float odds : {.164f,.2499f})
    {
        play.catchBeat(odds,true);
        assert(play.rare && play.replaySpeed()<.10f);
        float rate=play.replaySpeed();
        for(int i=0;i<110;++i)
        {
            play.highlight=hi(0,play.highlight-1.f/60);
            assert(play.replaySpeed()>=rate);
            rate=play.replaySpeed();
        }
        assert(std::abs(rate-1)<1e-5);
    }
    Skill a,b;
    a.pocket=a.secure=b.impact=75;
    assert(Scrimmage::fumbleRisk(a,b,true,false)==.025f);
    assert(Scrimmage::fumbleRisk(a,b,false,true)==.05f);
    const float hit=Scrimmage::fumbleRisk(a,b,false,false,11,0);
    assert(hit>.025f && hit<Scrimmage::fumbleRisk(a,b,false,false,11,6));
    assert(Scrimmage::fumbleRisk(a,b,false,true,11,6)==2*Scrimmage::fumbleRisk(a,b,false,false,11,6));
    a.secure=92;
    assert(Scrimmage::fumbleRisk(a,b,false,false)<.025f);
    b.impact=94;
    assert(Scrimmage::fumbleRisk(a,b,true,false)>.025f);

    Drive g;configure(g,0,1);
    P p;
    for(int side : {-1,1})
    {
        p.setup(g,P::Post,side);
        // Defense has no hidden handoff target, loose-ball chaser or pick pursuer.
        play.setup(g,side,false);
        assert(!play.hasBack);
        play.exchange=true;
        g.m[3].p=g.m[8].p;
        const auto idle=g.m[3].p;
        for(int i=0;i<60;++i) assert(!play.meshStep(g,side,Step));
        play.attack(g,p,3,Step,true);
        assert(play.pursuer(g,3)!=3 && play.seek[3]==0 && (g.m[3].p-idle).length()==0);
        play.setup(g,side);
        assert(play.hasBack && !play.exchange);
        Cornerback one,two;
        one.reset(g,1);two.reset(g,3,Scrimmage::Help);
        assert(g.m[one.slot].id!=g.m[two.slot].id && one.slot!=two.slot);
        assert(g.m[3].id!=g.m[1].id);
        play.exchange=true;
        int elapsed=0;
        while(!play.meshStep(g,side,1.f/60))assert(++elapsed<30);
        assert((g.m[3].p-g.m[0].p).length()<.93f);
        assert(play.highlight==0 && !play.rare);
        p.snap(g);p.fire(g);
        p.airborne=true;
        g.m[1].v={0,7};
        g.ball=g.m[1].p-V{0,1.7f};
        g.z=1.5f;
        p.deflect(g,{0,-.2f},1.4f,true);
        for(int i=0;i<20;++i)p.step(g,1.f/60);
        assert(g.m[1].v.y<0);
        while(g.z>P::Turf)p.step(g,1.f/60);
        p.bounce(g);
        assert(p.hops==1 && !p.loose && p.vz>0 && !p.airborne && !g.passing && p.ended && g.call==Incomplete);
        p.step(g,Step);
        assert(g.z>P::Turf && !p.due(g));
        // The dead ball still tumbles to rest.
        const auto at=g.ball;
        for(int tick=0;tick<260;++tick)p.step(g,1.f/60);
        assert(g.z==P::Turf && p.rollRate==0 && p.velocity.length()==0);
        assert(std::abs(std::remainder(p.tumble,180.f))<.25f && (g.ball-at).length()>.03f);
        p.setup(g,P::Go,side);
        p.snap(g);p.fire(g);p.airborne=true;
        g.ball={0,24};g.z=1.3f;
        p.deflect(g,{0,1.4f},1.9f,true);
        g.m[8].p={.5f,24.2f};g.m[9].p={-.4f,24.5f};
        one.result=Cornerback::Breakup;
        for(int i=0;i<13;++i)
        {
            p.step(g,1.f/60);
            one.advance(g,p,1.f/60);two.advance(g,p,1.f/60);
        }
        assert(one.playingBall() && two.playingBall() && one.two && two.two);
        g.carrier=8;
        g.m[1].p=g.m[8].p;g.m[1].down=1;
        g.m[3].p=g.m[8].p+V{.4f,0};g.m[3].v={};
        assert(play.pursuer(g,1)==3);
        p.setup(g,P::Go,side);p.snap(g);
        g.m[1].v={};g.m[1].p.x+=2;
        p.step(g,1.f/60,{},true);
        for(int frame=0;frame<22;frame++)
        {
            const auto last=g.m[1].v;
            p.step(g,1.f/60);
            assert((g.m[1].v-last).length()<.39f && g.m[1].v.length()<=8.401f);
        }
        g.m[1].down=0;
    }
    {
        Drive field{};
        configure(field,0,1);
        play.hasBack=true;
        field.carrier=8;
        field.m[8].p={0,30};field.m[8].v={0,-6};
        field.m[1].p={0,32};
        field.m[3].p={2,22};
        field.m[0].p={-7,15};
        assert(play.returnControl(field)==3);
        field.m[3].down=1;
        assert(play.returnControl(field)==0);
        field.m[1].p={0,30.7f};
        assert(play.returnControl(field)==1);
        P ball;
        ball.setup(field,P::Go,1);
        ball.snap(field);ball.fire(field);ball.airborne=true;
        field.travel=.6f;field.ball={0,20};field.z=1.6f;
        ball.velocity={0,16};ball.vz=2;
        assert(ball.carom(field,{0,-1},0,{}));
        assert(ball.velocity.y<0 && ball.loose && ball.rollRate>0);
        assert(!ball.carom(field,{0,1},0,{}));
        const float speed=ball.velocity.length();
        while(field.z>P::Turf)ball.step(field,1.f/60);
        ball.bounce(field);
        assert(ball.ended && !field.passing && ball.vz>1.f && ball.velocity.length()<speed);
    }
    // Either corner can win the pick. The other must meet an oncoming
    // receiver, hold him out of the tackle, then allow him to shed.
    for(int winner:{8,9})
    {
        Drive field{};
        configure(field,0,1);
        Scrimmage drill;
        drill.hasBack=false;
        field.carrier=winner;field.phase=Live;field.committed=true;
        const int guard=17-winner;
        field.m[winner].p={0,36};field.m[winner].v={0,-6};
        field.m[guard].p={2,33};field.m[guard].v={-2,-5};
        // Use a controlled closing speed for the upright hold test. At full speed
        // the truck resolver can legally put the escort on the ground first.
        field.m[1].p={1,29};field.m[1].v={0,3.4f};
        field.m[0].p={-7,13};
        field.m[3].p=field.m[guard].p;
        bool screened=false;
        field.m[guard].p.x+=5;
        assert(!field.screensLane(guard,1));
        field.m[guard].p.x-=5;
        int joined=-1;
        for(int i=0;i<35 && joined<0;++i)
        {
            field.m[1].p=field.m[1].p+field.m[1].v*Step;
            field.m[winner].p=field.m[winner].p+field.m[winner].v*Step;
            screened|=field.screensLane(guard,1);
            joined=drill.escortStep(field,guard,0,8,Step);
        }
        assert(screened && joined==1 && field.m[guard].contact>0 && field.m[1].contact>0);
        assert(field.block[1].other==guard && field.block[3].other<0);
        assert(drill.pursuer(field,1)==0);
        for(int i=0;i<100 && field.block[1].other>=0;++i)
            drill.escortStep(field,guard,0,8,Step);
        assert(field.block[guard].other==-1 && field.block[1].shed>0);
        field.resetContacts();
        field.m[1].p=field.m[guard].p+V{0,-.75f};
        field.m[0].down=1;
        assert(drill.escortStep(field,guard,1<<1,8,Step)==-1);
        assert(field.block[1].other==-1);
    }
    // Match returns swap groups. Spread two escorts across two threats.
    for(int direction:{-1,1})
    {
        Drive field{};
        configure(field,0,1);
        field.carrier=0;
        field.m[0].p={0,40};field.m[0].v={0,6.f*direction};
        field.m[1].p=field.m[2].p={1,40+2.f*direction};
        field.m[7].p={1,40+5.f*direction};
        field.m[8].p={-3,40+6.f*direction};
        V screen;
        int targets=(1<<7)|(1<<8);
        assert(field.returnAssignment(1,targets,direction,screen)==7);
        assert((screen.y-field.m[7].p.y)*direction<0);
        assert(field.returnAssignment(2,targets&~(1<<7),direction,screen)==8);
    }
    puts("Interception escorts, real block, shed and return lanes passed");
    puts("Rare catch timing, risk, exchange, coverage, short-ball return and bounce checks passed");
}
