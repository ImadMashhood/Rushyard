#include "../Unreal/Rushyard/Source/Rushyard/TurfRut.h"
#include <initializer_list>
#include <cassert>
#include <cstdio>
#include <cmath>

int main()
{
    using namespace Yard::Rut;
    for(bool studs:{true,false})
    {
        const float slide=compression(1,0,1,studs);
        const float plant=compression(1,0,0,studs);
        const float fall=compression(1,.95f,.5f,studs);
        assert(slide<plant && plant<fall && slide<fall*.25f);
        assert(compression(.5f,.95f,.5f,studs)<fall);
    }
    // A texel on the centre line of a full pass sees one unit of exposure.
    assert(std::abs(exposure(1,0,2)-1)<1.e-5f);
    assert(!exposure(1,1,2) && !exposure(-1,0,2) && !exposure(3,0,2));
    assert(!exposure(0,0,0) && scour(11,0,0,0,1,1,1,1,false)==11);
    assert(scour(0,1,0,2,0,0,1,1,false)==0);

    // A frame subdivision must not create a chain of overlapping pits.
    for(int count:{2,4,8,16,32})
        for(float y:{-.8f,-.55f,0.f,.55f,.8f})
        {
            float sum=0;
            int soil=0;
            const float step=4.f/count;
            const float ridge=std::abs(y)==.55f?1.f:0.f;
            for(int i=0;i<count;i++)
            {
                sum+=exposure(2-step*i,y,step);
                soil=scour(soil,2-step*i,y,step,ridge,.70f,.32f,.5f,false);
            }
            assert(std::abs(sum-exposure(2,y,4))<1.e-5f);
            assert(std::abs(soil-scour(0,2,y,4,ridge,.70f,.32f,.5f,false))<=3);
        }
    const int dry=scour(0,1,.55f,2,1,.50f,0,.5f,true);
    const int wet=scour(0,1,.55f,2,1,.50f,1,.5f,true);
    const int mid=scour(0,1,0,2,0,.50f,1,.5f,true);
    assert(wet>dry && dry>mid && mid>0);
    float peak=0;
    for(int i=0;i<=MaxSoil;++i)
    {
        assert(pressureLimit(i)>0 && pressureLimit(i)<=255);
        assert(scour(i,1,.55f,2,1,1,1,1,false)<=MaxSoil);
        peak=std::fmax(peak,(5.f*pressureLimit(i)+18.4f*i)/255);
    }
    assert(peak<18);
    assert(stamp(0,.14f,.6f,.4f,false)==0);
    int churn=0;
    for(int j=0;j<20;++j){
        int next=stamp(churn,.82f,.6f,.4f,false);
        assert(next>=churn && next<=MaxSoil); churn=next;
    }
    assert(churn>200);
    std::printf("Turf sweep, wetness, cleat channels and saturation passed. Peak %.2f mm.\n",peak);
}
