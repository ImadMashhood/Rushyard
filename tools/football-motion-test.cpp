#include <initializer_list>
#include "../Unreal/Rushyard/Source/Rushyard/Scrimmage.h"
#include "../Unreal/Rushyard/Source/Rushyard/FlightGloves.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace Yard;
constexpr float step=1.f/60;

void settle(const char* name,V start,float height,float up,float pitch,float endOverEnd,float axial)
{
    V position{},velocity=start;
    BallMotion ball;
    ball.tumble=pitch;
    ball.rollRate=endOverEnd;
    ball.spinRate=axial;
    int count=0;
    for(int tick=0;tick<720;++tick)
    {
        ball.integrateBall(position,height,velocity,up,count,step);
        assert(std::isfinite(height) && height>=ball.surface()-.0001f);
        assert(std::isfinite(velocity.length()) && std::isfinite(ball.yaw) && std::isfinite(ball.spiral));
    }
    assert(count>=1 && count<=10 && height==BallMotion::Radius && ball.rolling);
    assert(velocity.length()==0 && up==0 && ball.rollRate==0 && ball.spinRate==0 && ball.yawRate==0);
    const V where=position;
    const float stop=ball.tumble+ball.spiral+ball.yaw;
    ball.integrateBall(position,height,velocity,up,count,1.f);
    assert((position-where).length()==0 && stop==ball.tumble+ball.spiral+ball.yaw);
    std::printf("%s: %d turf impacts, settled at %.2f / %.2f m\n",name,count,where.x,where.y);
}
void impacts()
{
    // Repeat the same contact with different orientation and spin.
    V noseVelocity{},broadVelocity{};
    for(int angle=-90;angle<=90;angle+=10)
    for(float speed:{1.f,8.f,20.f,28.f})
    for(float fall:{1.f,5.f,12.f,19.f})
    for(float spin:{-2160.f,0.f,2160.f})
    {
        BallMotion ball;
        ball.tumble=angle;
        ball.spinRate=spin;
        ball.spiral=80;
        V v{0,speed};
        int count=0;
        float up=-fall;
        ball.impact(v,up,count);
        assert(count==1 && up>=0);
        assert(Drive::dot(v,v)+up*up<speed*speed+fall*fall);
        if(speed==8 && fall==5 && spin==0)
        {
            if(angle==0)broadVelocity=v;
            if(angle==90)noseVelocity=v;
        }
        if(angle==0 && spin!=0)assert(v.x*spin>0);
    }
    assert(noseVelocity.y<broadVelocity.y && mag(noseVelocity.x)>.1f && broadVelocity.x==0.f);
}
void liveRules()
{
    Drive g;g.init();
    PassPractice p;
    p.setup(g,PassPractice::Slant,1);
    p.snap(g);p.fire(g);
    g.travel=PassPractice::Release;
    p.launch(g,{0,20},1.7f);
    assert(g.passing && p.airborne && !p.ended);
    p.deflect(g,{2,5},2,true);
    for(int i=0;i<100 && g.z>p.surface();i++) p.step(g,step);
    assert(g.z<=p.surface() && p.tipped && g.passing);
    p.bounce(g);
    assert(p.hops==1 && p.ended && g.call==Incomplete && !g.passing && !p.airborne);
    auto spot=g.ball;
    p.bounce(g);
    assert(p.hops==1);
    for(int i=0;i<360;++i)
    {
        p.step(g,step);
        assert(!p.due(g) && p.ended && !g.passing && g.call==Incomplete);
    }
    assert((g.ball-spot).length()>.2f && g.z==BallMotion::Radius && p.rolling);
    // A crossing after the pointed end contacts the turf is too late.
    FlightGloves gloves;
    V hands[4]={{0,.18f},{3,3},{3,3},{3,3}};
    float z[4]={.14f,1,1,1};
    g.z=.21f;g.ball={0,-.4f};
    gloves.sample(g,hands,z,BallMotion::Nose);
    g.z=.09f;g.ball={0,.4f};
    gloves.sample(g,hands,z,BallMotion::Nose);
    assert(gloves.first(1)==-1);
    Scrimmage scramble;
    scramble.drop({1,20},1.2f,{2,7},-1);
    for(int i=0;i<360;++i)
    {
        scramble.looseStep(g,step);
        assert(scramble.fumbled && scramble.recovered<0 && g.z>=scramble.looseBall.surface()-.0001f);
    }
    assert(scramble.hops>=1 && scramble.looseBall.rolling && scramble.height==BallMotion::Radius);
    assert(scramble.velocity.length()==0 && scramble.looseBall.spinRate==0);
}
int main()
{
    impacts();
    settle("forward pass",{0,24},1.6f,3,12,0,2100);
    settle("deflection",{3,5},1.2f,1,40,550,-620);
    settle("fumble",{2,4},1.4f,2.35f,-35,470,180);
    // Kick cases exercise flight/impact only. Kick eligibility is separate.
    settle("punt",{1,17},1.f,18,-10,240,1800);
    settle("kickoff",{0,23},.18f,15,80,-890,130);
    for(bool narrow:{false,true}) {selectField(narrow);liveRules();}
    std::puts("Impact orientation, spin, first turf cutoff, fumble and rest passed in 7v7 and 8v8");
}
