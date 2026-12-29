// clang++ -std=c++20 -fsanitize=address,undefined -O1 tools/clash-test.cpp -o /tmp/clash && /tmp/clash
#include "test-fixture.h"

static Drive matchup(int side)
{
    Drive d{};
    d.init();
    d.side=side; d.set();
    d.phase=Live; d.committed=true; d.carrier=3; d.ctrl=3;
    for(int i=0;i<14;i++) d.m[i].p={float(i)-6,55};
    d.ball=d.m[3].p={0,31}; d.m[10].p={0,31+.87f*d.dir()};
    d.m[3].v={0,7.f*d.dir()}; d.m[10].v={0,-5.f*d.dir()};
    return d;
}
static Drive followup()
{
    Drive d=matchup(1);
    d.serial=3; d.down=4; d.goal=15; d.spot=33;
    d.end(Tackle,10); d.freeze=0;
    d.step(Step,{},Move,0);
    assert(d.late && d.form[1][3]==1 && !d.clash.blows);
    for (int i=0;i<43;i++) d.step(Step,{},0,0);
    assert(d.canCharge() && d.clash.blows==1 && d.form[1][3]<1);
    return d;
}
int main()
{
    Drive a=matchup(0);
    a.chargeStep(Step,ShoulderHit,3);
    for(int i=0;i<13;i++) a.chargeStep(Step,0,3);
    a.contact(10);
    assert(a.clash.truck && a.wrap.lead<0 && a.m[10].down>0 && a.record.trucks==1);
    Drive b=matchup(1);
    b.chargeStep(Step,ShoulderHit,10);
    for(int i=0;i<13;i++) b.chargeStep(Step,0,10);
    b.contact(10);
    assert(b.clash.driven && b.wrap.lead==10 && b.wrap.hitSpeed>14);
    Drive m=matchup(0);
    m.chargeStep(Step,ShoulderHit,3);
    for(int i=0;i<30;i++) m.chargeStep(Step,0,3);
    assert(m.clash.missed && m.stumble[3]>0 && m.energy<1);
    for (int side : {0,1})
    {
        Drive d=matchup(side);
        d.contact(10);
        d.chargeStep(Step,ShoulderHit,side?10:3);
        assert(side ? d.clash.driven : (d.wrap.lead<0 && d.m[10].down>0 && !d.clash.braced));
        if(side) assert(d.wrap.balance<.7f);
    }
    Drive f=followup();
    float before=f.style;
    f.step(Step,{},Rally,0);
    for (int j=0;j<100;j++) f.step(Step,{},0,Rally);
    assert(f.clash.failed && f.style==before-10 && f.injury==1 && !f.canCharge());
    Drive d=followup();
    for(int i=0;i<6;i++) {
        d.step(Step,{},Rally,0);
        for(int j=0;j<6;j++) d.step(Step,{},0,0);
    }
    assert(d.clash.kicking && !d.clash.landed && d.injury==1);
    for(int i=0;i<35;i++) d.step(Step,{},0,0);
    assert(d.clash.landed && d.clash.cut>0 && d.collision.outCold() && d.clash.blows==2);
    d.step(Step,{},Snap,0);
    assert(d.phase==Dead && d.clash.cut==0 && d.call==Turnover);
    for(int i=0;i<44;i++) d.step(Step,{},Move|Rally,0);
    assert(d.record.knockouts==1 && d.record.combos==1 && d.clash.blows==2);
    d.step(Step,{},Snap,0);
    assert(d.phase==Huddle && d.side==0 && d.out[1][3]==3 && d.picks[1][3]==7);
    // Body-region routing and treatment are tied to the injured roster slot.
    for(int zone=Drive::Brain;zone<=Drive::Shin;++zone)
    {
        Drive hit=matchup(0);
        hit.hit=10; hit.patient=3; hit.phase=Dead;
        hit.injury=zone==Drive::NeckZone || zone==Drive::Shin ? 2 : 1;
        hit.collision.confirmed=true; hit.collision.awareness=51;
        switch(zone)
        {
        case Drive::Brain: hit.collision.awareness=29;break;
        case Drive::NeckZone: hit.collision.awareness=12;hit.wrap.facing=-.6f;break;
        case Drive::Spine: hit.wrap.facing=-.6f;break;
        case Drive::Shoulder: hit.wrap.flank=.88f;break;
        case Drive::Collar: hit.wrap.flank=.63f;break;
        case Drive::Arm: case Drive::Hand:
            hit.patient=hit.carrier=0;hit.committed=false;hit.wrap.flank=zone==Drive::Hand?.6f:.2f;break;
        case Drive::Pelvis:hit.wrap.help=9;break;
        case Drive::Knee:case Drive::Shin: hit.wrap.low=true;hit.collision.confirmed=false;break;
        default:break;
        }
        hit.registerInjury();
        assert(hit.clash.zone==zone);
        const int group=hit.bodyGroup(zone), id=hit.m[hit.carrier].id;
        const float load=hit.wear[0][id][group];
        assert(load>0 && hit.wear[1][id][group]==0);
        if(hit.injury==2)
        {
            for(int j=0;j<20;j++) hit.step(Step,{},0,0);
            assert(hit.clash.cut>0);
            for(int j=0;j<53;j++) hit.step(Step,{},0,0);
            assert(!hit.clash.cut && hit.clash.scanShown && hit.phase==Dead);
        }
        hit.advance();
        assert(hit.wear[0][id][group]==load-3 && !hit.clash.cut && hit.clash.zone==-1);
    }
    Drive g=followup();
    for (int i=7;i<10;i++) g.out[1][i]=2;
    assert(!g.canCharge());
    Drive z=matchup(1);
    z.contact(10); z.wrap.stopped=true; z.end(Tackle,10);
    assert(!z.canHit() && !z.injury && z.clash.zone<0);
    puts("PASS  shoulder timing / wrap / whiff / tap edges / contact / KO / turnover / sub");
}
