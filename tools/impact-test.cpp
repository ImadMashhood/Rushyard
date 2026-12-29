// g++ -std=c++20 -O2 tools/impact-test.cpp -o /tmp/test-impact && /tmp/test-impact
#include "test-fixture.h"
#include <fstream>
#include <cmath>
#include <cstdlib>
#include <string>

static Drive contest(float speed, bool disabled=false, bool low=false, bool glance=false)
{
    Drive d{};
    d.init();
    d.disableResponse=disabled;
    d.phase=Live;
    d.carrier=3;
    d.committed=true;
    for (int i=0;i<14;++i) d.m[i].p={float(i)-7,55};
    d.m[3].p=d.ball={0,14};
    d.m[3].v={0,speed*.5f};
    d.m[8].p=d.ball+(glance?V{.86f,0}:V{0,.86f});
    d.m[8].v={0,-speed*.5f};
    if (low) d.m[8].dodge=.13f;
    d.contact(8);
    return d;
}
static void resolve(Drive &d)
{
    for (int j=0;j<90 && d.phase==Live;++j) d.step(Step,{0,1},0,Boost);
    assert(d.phase==Dead && d.hit==8);
}
int main()
{
    std::ifstream f("art/Athlete/ImpactParity.csv");
    int frames=0;
    float error=0;
    std::string row;
    while(std::getline(f,row))
    {
        const char *p=row.c_str();
        float x[6],y[8];
        for(int i=0;i<14;++i)
        {
            char *next=nullptr;
            const float v=strtof(p,&next);
            assert(next!=p && std::isfinite(v));
            p=next+1;
            if (i<6) x[i]=v;
            if (i==5) RushImpact::infer(x,y);
            if (i>=6)
            {
                assert(std::isfinite(y[i-6]));
                error=hi(error,mag(y[i-6]-v));
            }
        }
        ++frames;
    }
    printf("Impact parity %d frames, maximum error %.7f cm\n",frames,error);
    assert(frames==64*18 && error<.0001f);
    auto heavy=contest(17), light=contest(6), off=contest(17,true);
    assert(!heavy.collision.confirmed && heavy.phase==Live && heavy.response[3].padDecisions==1);
    assert(heavy.response[8].padDecisions==1 && !off.response[3].padDecisions);
    assert(light.response[3].padDecisions==0);
    auto brush=contest(24,false,false,true), legs=contest(24,false,true);
    resolve(brush); resolve(legs);
    assert(!brush.collision.confirmed && !brush.injury && !brush.response[3].padDecisions);
    assert(!legs.collision.confirmed && legs.injury==2 && !legs.response[3].padDecisions);
    auto escape=heavy;
    for(int j=0;j<9;++j) escape.step(Step,{0,1},j==3?SpinMove:0,Boost);
    assert(!escape.collision.confirmed && !escape.injury && escape.phase==Live && escape.wrap.lead==-1);
    resolve(heavy); resolve(off);
    assert(heavy.collision.dazed() && !heavy.collision.outCold() && heavy.injury==1);
    assert(heavy.collision.strain>0 && !off.collision.strain && !off.response[3].padDecisions);
    const int level=heavy.collision.awareness;
    for(int i=0;i<68;++i) heavy.step(Step,{},0,0);
    assert(heavy.collision.awareness==level && heavy.response[3].padDecisions==18);
    const int decisions=heavy.response[3].padDecisions;
    const int runner=heavy.m[3].id;
    const float carry=heavy.recentLoad[0][runner];
    heavy.advance();
    assert(heavy.recentLoad[0][runner]==carry-4 && !heavy.recentLoad[1][runner]);
    auto repeat=contest(17);
    repeat.recentLoad[0][runner]=carry-4;
    resolve(repeat);
    assert(repeat.collision.awareness<level);
    auto ko=contest(24);
    ko.down=4;
    resolve(ko);
    assert(ko.call==Turnover && ko.collision.outCold() && ko.injury==2 && !ko.canHit());
    printf("Dazed %d, KO %d, carrier AI decisions %d\n",level,ko.collision.awareness,decisions);
    ko.freeze=0;
    ko.step(Step,{},Juice|Move,0);
    assert(!ko.late && !ko.timing && ko.shots==2);
    ko.advance();
    assert(ko.side==1 && ko.out[0][3]==2 && ko.picks[0][3]==7 && !ko.collision.confirmed);
    auto depleted=contest(24);
    for(int j=7;j<10;++j) depleted.out[0][j]=2;
    resolve(depleted);
    depleted.advance();
    assert(depleted.picks[0][3]==3 && depleted.out[0][3]==0 && depleted.form[0][3]<1);
    auto score=contest(25);
    score.m[3].p.y=FieldLength+.5f;
    score.step(Step,{0,1},0,Boost);
    assert(score.call==Touchdown && !score.collision.confirmed && !score.injury);
    auto pair=contest(13);
    pair.m[9].p=pair.ball+V{.88f,0};
    pair.m[9].v={-15,0};
    pair.contact(9);
    assert(pair.wrap.help==9 && pair.response[9].padDecisions==1 && pair.collision.severity>15);
    resolve(pair);
    assert(pair.collision.confirmed);
    auto rush=contest(5);
    rush.releaseGrip(true);
    rush.m[8].p=rush.ball+V{0,1.1f};
    rush.m[8].v={0,-11};
    rush.m[3].v={0,11};
    rush.cpuPlays=1;
    rush.step(Step,{0,1},0,Boost);
    assert(rush.phase==Dead && rush.collision.confirmed && rush.response[3].padDecisions>0);
}
