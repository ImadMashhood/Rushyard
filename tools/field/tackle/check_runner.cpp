// Run from the project root with g++ -std=c++20 tools/field/tackle/check_runner.cpp -o /tmp/check_runner && /tmp/check_runner
#include "../../../Unreal/Rushyard/Source/Rushyard/RunnerRead.h"
#include <cassert>

int main()
{
    using namespace Yard;
    Man rb{}, db{};
    rb.p={0,45}; rb.v={0,6}; db.p={1,50}; db.v={0,-6};
    RunnerRead read{};
    // A defender crosses to the runner's left right after the first read.
    // His old line still determines which way the runner commits.
    for (int i=0;i<RunnerRead::ReactionTicks;i++)
    {
        assert(read.step(rb,db,1,true).move==RunnerRead::Run);
        db.p.x=-1;
    }
    const auto bite=read.step(rb,db,1,true);
    assert(bite.move==RunnerRead::Spin && bite.side<0 && bite.seen==0);
    for (int i=1;i<72;i++) assert(read.step(rb,db,1,true).move==RunnerRead::Run);
    auto check=[&](int rep,bool free=true){
        RunnerRead fresh{};
        for (int i=0;i<RunnerRead::ReactionTicks;i++) fresh.step(rb,db,rep,free);
        return fresh.step(rb,db,rep,free);
    };
    assert(check(1).side>0);
    assert(check(1,false).move==RunnerRead::Run);
    db.p.x=0;
    assert(check(1).move==RunnerRead::Juke);
    assert(check(2).move==RunnerRead::Spin);
    db.p.x=3;
    assert(check(1).move==RunnerRead::Run);
    rb.p.x=17; db.p.x=16;
    assert(check(1).side<0);
    db.v.y=7;
    assert(check(1).move==RunnerRead::Run);
}
