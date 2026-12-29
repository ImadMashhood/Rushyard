#include "test-fixture.h"
#include <cmath>

static void near(float a,float b){assert(std::abs(a-b)<.0002f);}

static Drive play(int side, float progress, float lateral=0)
{
    Drive g{};
    configure(g,0,1);
    g.side=side;
    g.spot=g.distance(StartSpot);
    g.goal=g.distance(StartSpot+Series);
    g.set();
    g.phase=Live;
    g.committed=true;
    g.carrier=2;
    g.ball=g.m[2].p={lateral,g.distance(progress)};
    g.step(Step,{},0,0);
    return g;
}

int main()
{
    near(yards(FieldLength),100);
    near(yards(FieldLength+2*EndZone),120);
    near(yards(Boundary*2),160.f/3);
    near(FieldCm,FieldLength*100);
    for(int side:{0,1})
    {
        assert(play(side,60,19).phase==Live);
        assert(play(side,FieldLength-.5f).phase==Live);
        for(int sign:{-1,1})
        {
            assert(play(side,16,sign*(Boundary-.5f)).phase==Live);
            assert(play(side,16,sign*(Boundary+.5f)).call==Out);
        }
        auto score=play(side,FieldLength+.1f);
        assert(score.call==Touchdown && score.score[side]==1);
        score.advance();
        near(score.distance(score.spot),StartSpot);
        near(score.distance(score.goal),StartSpot+Series);
        auto g=play(side,30*YardMetres);
        g.ball.y=g.distance(30*YardMetres);
        g.end(Tackle,7);
        near(g.gain,20);
        g.advance();
        assert(g.down==1 && g.side==side);
        near(yards(g.distance(g.spot)),30);
        near(yards(g.distance(g.goal)),45);
    }
}
