#include "../Unreal/Rushyard/Source/Rushyard/CpuTackle.h"
#include <cassert>

// One continuously active contact, with a worker able to keep up.
static void checkClock(int fps,bool async)
{
    constexpr float step=1.f/60;
    float debt=0;
    int ticks=0;
    for(int frame=0;frame<fps*10;++frame)
    {
        debt+=1.f/fps;
        while(debt>=step)
        {
            debt-=step;
            ++ticks;
            if(RushCpu::CanDefer(async,false,debt,step))break;
        }
        assert(debt<step);
    }
    assert(ticks>=599 && ticks<=600);
}

int main()
{
    for(int fps=15;fps<=165;++fps)
    {
        checkClock(fps,false);
        checkClock(fps,true);
    }
    assert(!RushCpu::CanDefer(false,false,0,1.f/60));
    assert(!RushCpu::CanDefer(true,true,0,1.f/60));
    assert(!RushCpu::CanDefer(true,false,1.f/60,1.f/60));
    assert(RushCpu::CanDefer(true,false,0,1.f/60));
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
