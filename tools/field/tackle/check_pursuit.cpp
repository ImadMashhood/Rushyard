// Run from the project root with g++ -std=c++20 tools/field/tackle/check_pursuit.cpp -o /tmp/check_pursuit && /tmp/check_pursuit
#include "../../../Unreal/Rushyard/Source/Rushyard/Drive.h"
#include <cassert>
#include <initializer_list>

int main()
{
    for (float sign : {-1.f,1.f})
    {
        Yard::Man run{}, def{};
        run.p={0,30+20*sign};
        run.v={0,6*sign};
        def.p=run.p-Yard::V{0,1.45f*sign};
        def.v={0,7*sign};
        auto eta=[&]{return Yard::wrapTime(run,def,sign);};
        auto dive=[&]{return Yard::tackleLine(run,def,.057f,sign).length()>.9f;};
        assert(Yard::mag(eta()-.4f)<.001f && !dive());
        def.p.y-=.25f*sign;
        assert(eta()>.5f && eta()<1 && !dive());
        def.v.y=5*sign;
        assert(eta()==99 && !dive());
        def.p.y+=.35f*sign;
        assert(eta()==99 && dive());
        def.p=run.p+Yard::V{0,4*sign};
        def.v.y=-6*sign;
        assert(eta()<.25f && !dive());
        def.p.x=3.f;
        assert(eta()==99 && !dive());
        run.p.y=30+29*sign;
        def.p=run.p-Yard::V{0,1.45f*sign};
        def.v.y=7*sign;
        assert(eta()==99);
        def.p=run.p;
        assert(eta()==0 && !dive());
    }
}
