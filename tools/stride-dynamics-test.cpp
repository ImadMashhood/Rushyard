#include "../Unreal/Rushyard/Source/Rushyard/StrideDynamics.h"
#include "../Unreal/Rushyard/Source/Rushyard/FieldGaits.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace StrideDynamics;

static void close(float a,float b,float tolerance=.005f)
{
    assert(std::isfinite(a) && std::isfinite(b) && std::abs(a-b)<tolerance);
}

int main()
{
    float low=1000,high=-1000,brief=1,slow=0;
    // Exercise all athlete offsets, including the wrap between stride pairs.
    for(unsigned player=0;player<16;player++)
    for(unsigned stride=0;stride<119;stride++)
    {
        Rhythm before(stride,.999999f,player), after(stride+1,0,player);
        assert(before.To==after.From && before.From!=before.To);
        close(before.LengthScale,after.LengthScale);
        close(before.Effort,after.Effort);
        close(before.Bias,after.Bias);
        for(float side:{0.f,.5f})
        {
            auto a=before.At(side+.999999f), b=after.At(side);
            close(a.Shoulder,b.Shoulder);
            close(a.Elbow,b.Elbow);
            close(a.Lean,b.Lean);
            close(a.Toe,b.Toe);
            close(a.Lift,b.Lift);
            close(a.Reach,b.Reach);
        }
        for(int frame=0;frame<48;++frame)
        {
            float phase=frame/48.f;
            Rhythm cycle(stride,phase,player);
            assert(cycle.LengthScale>.969f && cycle.LengthScale<1.031f);
            auto sample=FieldGaits::Quick[frame];
            const auto old=sample;
            cycle.Shape(sample,phase,350,1.f);
            if(phase<=.16f || phase>=.98f)
            {
                assert(sample.X==old.X && sample.Toe==old.Toe && sample.Lift==old.Lift);
            }
            assert(std::abs(sample.X-old.X)*350<=5.001f);
            assert(sample.Lift>=0 && sample.Lift<=78);
            assert(std::abs(sample.Toe-old.Toe)<=11.001f);
            const float theta=6.2831853f*(phase+.106f);
            auto arm=Pump(cycle,sample,-1,std::cos(theta),std::sin(theta),
                          -sample.Lean,.60f,.65f,1,0,0,0,0);
            assert(arm.Elbow>=35 && arm.Elbow<=126 && arm.Spread>=5);
            assert(arm.Shoulder>=-80 && arm.Shoulder<=48);
            if(player==0 && frame==17)
            {
                low=std::min(low,arm.Shoulder);
                high=std::max(high,arm.Shoulder);
                brief=std::min(brief,cycle.LengthScale);
                slow=std::max(slow,cycle.LengthScale);
            }
        }
    }
    std::printf("Fixed phase shoulder %.1f to %.1f deg, stride scale %.3f to %.3f\n",
                low,high,brief,slow);
    assert(high-low>6 && slow-brief>.03f);
}
