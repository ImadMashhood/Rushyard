#include <cmath>
#include "../Unreal/Rushyard/Source/Rushyard/MatchRules.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>
using namespace Yard;
int main(){
for(bool wide:{true,false})for(int a=0;a<4;++a)for(int b=0;b<4;++b)if(a!=b){
    selectField(!wide);
    PracticeSeries s;MatchRules m;m.start(a,b);
    {
        MatchRules k=m;k.kickRun=true;PracticeSeries r;
        k.whistle(r,a,b,FieldLength-13,false,true,false,true);
        assert(r.change && r.result==PracticeSeries::Returned && r.spot==13 && r.down==1);
        for(float yd:{20.f,35.f}){
            r.ready();k.whistle(r,a,b,FieldLength-yd*YardMetres,false,true,false,false,true);
            assert(r.result==PracticeSeries::Touchback && fabs(yards(r.spot)-yd)<.001);
        }
        r.ready();k.whistle(r,a,b,FieldLength+1,false,true,false,false);
        assert(r.result==PracticeSeries::Safety && r.points[a]==2 && k.safetyKick);
        k.whistle(r,a,b,FieldLength+1,false,true,false,false);assert(r.points[a]==2);
        r.ready();k.whistle(r,a,b,0,false,true,true,false);assert(r.points[b]==6 && k.scoring==b);
    }
    m.whistle(s,a,b,21,false,false,false,false);
    assert(m.runoff>0 && m.timeout(a) && m.runoff==0 && m.breaks[a]==2);
    s.ready();m.whistle(s,a,b,35,false,false,false,false);
    assert(s.down==1 && !m.boundary(s,false) && m.seconds==170);
    s.ready();s.down=4;m.whistle(s,a,b,38,false,false,false,false);
    assert(s.change && s.spot==FieldLength-38);
    s.ready();m.whistle(s,b,a,14,false,true,false,false);
    assert(s.change && s.spot==FieldLength-14);
    s.ready();m.whistle(s,a,b,0,false,true,true,false);assert(s.points[b]==6 && m.scoring==b);
    m.tryPlay=true;s.ready();m.whistle(s,b,a,92,false,false,true,false);
    assert(s.points[b]==8);m.tryPlay=false;
    for(int k=1;k<=3;++k){m.screen=MatchRules::Field;m.tick(180);assert(m.boundary(s,false) && m.period==k+1);}
    assert(m.breaks[a]==3);
    m.screen=MatchRules::Field;m.tick(180);m.boundary(s,true);assert(m.screen==MatchRules::Final);
    s.points[a]=8;m.screen=MatchRules::Field;m.boundary(s,true);assert(m.overtime() && m.otOffense()==b);
    m.screen=MatchRules::Field;s.points[b]+=3;m.boundary(s,true);assert(m.otOffense()==a);
    s.points[a]+=3;m.boundary(s,true);assert(m.period==6 && m.otOffense()==a);
    m.boundary(s,true);s.points[b]+=6;m.boundary(s,true);assert(m.screen==MatchRules::Final);
}
puts("24 matchups: field position, timeouts, TD returns, conversions, half, final and repeated OT passed.");
}
