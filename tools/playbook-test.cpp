#include "../Unreal/Rushyard/Source/Rushyard/PassPractice.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
int main()
{
    using namespace Yard;
    static_assert(Calls::size(false)==56 && Calls::size(true)==16);
    std::set<std::string> labels;
    int reps=0;
    for(auto& c:Calls::Off)assert(labels.insert(c.name).second);
    for(auto& c:Calls::Def)
    {
        assert(labels.insert(c.name).second);
        assert(c.rush==-1 || (c.rush>=7 && c.rush<14));
        assert(c.shade>=1 && c.shade<=3);
    }
    for(bool eight:{false,true})for(float spot:{.2f,18.288f,45.72f,88.f,91.4f})
    for(bool flex:{false,true})for(int i=0;i<Calls::size(false);++i)for(float side:{1.f,-1.f})
    {
        selectField(eight);
        PassPractice p;
        p.side=side;p.scrimmage=spot;p.script=i;p.splitBack=flex;
        const float align=mag(p.routeFor(3,0).x);
        assert((align>10)==(flex && Calls::canFlex(i)));
        if(Calls::ground(i))assert(align<2);
        const auto& call=Calls::Off[i];
        assert(call.first==1||call.first==2||call.first==3||(Calls::ground(i)&&call.first==0));
        for(int j:{1,2,3})
        {
            assert(p.conceptFor(j)>=0 && p.conceptFor(j)<8);
            auto prior=p.routeFor(j,0);
            for(int k=1;k<=420;++k)
            {
                auto a=p.routeFor(j,k/60.f);
                auto mirrored=p;mirrored.side=-side;
                auto b=mirrored.routeFor(j,k/60.f);
                assert(std::isfinite(a.x) && std::isfinite(a.y));
                assert(mag(a.x)<=Sideline-.70f && a.y<=FieldLength+EndZone-.65f && a.y>=-EndZone);
                assert(mag(a.x+b.x)<.001f && mag(a.y-b.y)<.001f);
                assert((a-prior).length()<.146f);
                prior=a;
            }
            ++reps;
        }
    }
    printf("72 distinct calls. %d mirrored and normal routes passed on both fields from backed-up through goal line.\n",reps);
}
