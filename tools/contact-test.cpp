// g++ -O2 -std=c++20 tools/contact-test.cpp -o /tmp/test-contact && /tmp/test-contact
#include "test-fixture.h"
#include <cmath>
#include <random>

static Drive collision(V direction = {0,1}, V attack = {0,-8})
{
    Drive d{};
    d.init();
    d.carrier = 3;
    d.phase = Live;
    d.serial = 1;
    d.committed = true;
    for (int i=0;i<14;i++) d.m[i].p = {float(i)-7.f,55};
    d.m[3].p = d.ball = V{0,13};
    d.m[3].v = {0,9};
    d.m[8].p = d.ball + direction*.85f;
    d.m[8].v = attack;
    return d;
}

int main()
{
    // A direct wrap stays live before the driver loses balance.
    Drive d = collision();
    d.contact(8);
    assert(d.engaged(3) && d.engaged(8) && d.phase == Live && d.wrap.hitSpeed == 17);
    assert(d.wrap.velocity.y == .5f && !d.m[3].down);
    int steps=0;
    for (; d.phase == Live && steps < 80; ++steps)
    {
        const float before = d.wrap.balance;
        d.step(Step,{0,1},0,Boost);
        assert(d.wrap.balance < before && (d.m[8].p-d.m[3].p).length() < .83f);
    }
    assert(d.hit == 8 && d.phase == Dead && d.m[3].down && d.impact == 17 && steps>=12);
    d.advance();
    assert(d.wrap.lead == -1 && !d.engaged(8));
    // A second defender is allowed only if he can reach another side.
    d = collision();
    d.contact(8);
    d.m[9].p = d.ball + V{.11f,.91f}; d.contact(9);
    assert(d.wrap.help==-1);
    d.m[9].p = d.ball + V{-.79f,0}; d.contact(9);
    assert(d.wrap.help==9 && d.engaged(9));
    int paired=0;
    for (;d.phase==Live && paired<80; ++paired) d.step(Step,{0,1},paired==3?SpinMove:0,Boost);
    assert(paired<steps && d.m[9].down>0 && d.hit==8);
    // Slip, press or turn away while the defender only has one hold.
    for(int move:{Move,SpinMove,ShoveMove})
    {
        d=collision({1,0},{-6,1});
        d.contact(8);
        assert(d.wrap.flank>.99f);
        for (int i=0;i<10;i++) d.step(Step,{1,0},i==3?move:0,0);
        assert(d.phase==Live && d.wrap.lead==-1 && d.m[8].down>0 && d.stumble[3]>0);
    }
    d=collision({0,-1},{0,10});
    d.contact(8);
    assert(d.wrap.facing<-.98f && d.wrap.velocity.y>8);
    d=collision({0,1},{0,0});
    d.m[3].v={}; d.contact(8);
    for(int t=0;t<70 && d.phase==Live;t++) d.step(Step,{},0,0);
    assert(d.wrap.stopped && d.phase==Dead && !d.canHit() && !d.m[3].down);
    // A high hurdle can clear a low dive.
    d=collision();
    d.m[8].dodge=.19f;
    d.hurdle=.32f;
    d.contact(8);
    assert(d.wrap.lead<0 && d.m[8].down>0);
    // A QB can throw in the early single wrap, a late release is a sack.
    for (bool early : {true,false})
    {
        d = collision();
        d.m[0].p=d.ball=d.m[3].p; d.m[3].p={-7,14};
        d.spot=16;
        d.carrier=0;
        d.committed=false;
        d.contact(8);
        if (!early) d.wrap.balance=.09f;
        d.throwTo(1,false);
        assert(early==d.pressuredRelease && early==d.passing && (d.wrap.lead==-1)==early);
        if (!early)
        {
            for (int t=0; t<40 && d.phase==Live; t++) d.step(Step,{},0,0);
            assert(d.call==Sack && d.hit==8);
        }
    }
    // A blocker and rusher share exactly one pairing until the shed.
    d=collision();
    d.m[5].p={0,20};d.m[11].p={0,20.83f};
    d.punch(5,11);d.punch(5,12);
    assert(d.block[5].other==11 && d.block[11].other==5 && d.block[12].other==-1);
    d.resolveBlocks(Step);
    assert(d.m[11].contact>0 && d.m[5].contact>0);
    for(int i=0;i<100;i++)d.resolveBlocks(Step);
    d.punch(5,11);
    assert(d.block[11].other==-1 && d.block[5].shed>0);
    // Stress randomized approaches. Check index ownership and intact
    // positions on live steps, including a helper approaching late.
    int samples=0,duos=0,escape=0;
    float worst=0;
    std::mt19937 seed(13060);
    for(int i=0;i<2000;i++)
    {
        const float angle = float(seed()%360)*.0174532925f;
        V heading{std::cos(angle),std::sin(angle)};
        d=collision(heading,heading*(-float(seed()%13)));
        d.force[0][3]=.8f+.005f*(seed()%100);
        d.force[1][1]=.8f+.005f*(seed()%100);
        if (i%4==0) d.m[8].dodge=.25f;
        d.contact(8);
        for(int frame=0;frame<75 && d.phase==Live && d.wrap.lead>=7;++frame)
        {
            if(i%3==0 && frame==6)
                d.m[9].p = d.m[3].p - d.wrap.normal*.81f;
            d.step(Step,{0,1},frame==5 && i%5==0 ? SpinMove : 0,Boost);
            for(int j=0;j<14;j++)
            {
                const int k=d.block[j].other;
                if (k>=0) assert(d.block[k].other==j && !d.engaged(j));
                assert(std::isfinite(d.m[j].p.x) && std::isfinite(d.m[j].p.y));
            }
            if (d.engaged(8) && d.wrap.age>.12f)
            {
                worst=hi(worst,(d.m[8].p-d.m[3].p).length());
                samples++;
            }
        }
        if(d.wrap.help>=7)duos++;
        if(d.wrap.lead<0)escape++;
        assert(d.phase==Dead || d.wrap.lead<0);
    }
    assert(worst<1.06f && duos>0 && escape>0);
    printf("Direct %d ticks, helper %d ticks. 2000 approaches, %d assists, %d escapes, %d sustained samples. Max pair distance %.3f yards.\n",steps,paired,duos,escape,samples,worst);
}
