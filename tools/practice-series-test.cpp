#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/PracticeSeries.h"
#include "../Unreal/Rushyard/Source/Rushyard/Scrimmage.h"

int main()
{
    using S=PracticeSeries;
    for(int a=0;a<4;a++)
    for(int b=0;b<4;b++)
    {
        if(a==b)continue;
        S s;
        auto dead=[&](float yards,bool miss=false,bool pick=false,bool td=false)
        {
            s.ready();
            s.finish(a,b,yards*YardMetres,miss,pick,td);
            // Further motion after the whistle must not advance the drive.
            s.finish(a,b,FieldLength,false,false,true);
        };
        dead(85,true);assert(s.down==2 && s.spot==S::Twenty);
        dead(12);dead(29.99f);assert(s.down==4 && s.target==S::Twenty+S::Ten);
        dead(30);assert(s.result==S::Converted && s.down==1);
        dead(95);assert(s.target==FieldLength && s.down==1);
        dead(99.98f);assert(s.down==2 && s.target==FieldLength);
        dead(100,false,false,true);assert(s.points[a]==6 && s.change);
        dead(0,false,true,true);assert(s.points[b]==6 && !s.change);
        dead(44,false,true);assert(s.result==S::Takeaway && s.change && s.spot==S::Twenty);
        for(int i=0;i<4;++i)dead(21);
        assert(s.change && s.result==S::OnDowns && s.down==1 && s.spot==S::Twenty);
        assert(s.points[a]==6 && s.points[b]==6);
        Drive g;configure(g,a,b);
        Scrimmage p;
        p.autoRelease=2.5f;
        g.m[0].p={0,14};
        for(int j:Scrimmage::Defense)g.m[j].p={0,32};
        g.clock=2.1f;assert(!p.readyToPass(g,true));
        g.m[11].p={0,17};g.m[11].v={0,-7};
        assert(p.readyToPass(g,true));
        g.block[11].other=4;assert(!p.readyToPass(g,true));
        g.clock=2.5f;assert(p.readyToPass(g,true));
    }
    puts("12 matchups passed downs, goal to go, takeaways, scoring, pick six, pressure and whistle checks");
}
