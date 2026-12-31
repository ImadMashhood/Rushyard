#include "../Unreal/Rushyard/Source/Rushyard/CpuTackle.h"
#include <cassert>

int main()
{
    float distance[16]{};
    distance[1]=6; distance[2]=12; distance[3]=10;
    // Protected players never become eligible, even above the cap.
    assert(RushCpu::AnimateMask(0,0,distance,16,4)==0);
    assert(RushCpu::AnimateMask(14,0,distance,4,4)==0);
    assert(RushCpu::AnimateMask(14,0,distance,5,4)==4);
    assert(RushCpu::AnimateMask(14,0,distance,6,4)==12);
    assert(RushCpu::AnimateMask(14,0,distance,16,4)==14);
    assert(RushCpu::AnimateMask(14,2,distance,3,4)==2);
    assert(RushCpu::AnimateMask(12,2,distance,3,4)==0);
    int clear=0;
    for(int i=0;i<3;++i)assert(RushCpu::Permit(true,false,clear,3)==(i==2));
    assert(!RushCpu::Permit(false,true,clear,3));
    for(int i=0;i<60;++i)assert(!RushCpu::Permit(true,true,clear,3));
    assert(RushCpu::Approaches(6,0,-9,0,2.5f));
    assert(!RushCpu::Approaches(6,0,9,0,2.5f));
}
