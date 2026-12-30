#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/FieldPad.h"
#include "../Unreal/Rushyard/Source/Rushyard/PassPractice.h"
#include "../Unreal/Rushyard/Source/Rushyard/TackleBalance.h"

int main()
{
    using namespace FieldPad;
    Stick stick;
    // No flick on loading the field with a held stick, or on exiting camera mode.
    assert(stick.sample(1,0,true)==Flick::None);
    assert(stick.sample(.1f,.16f,true)==Flick::None);
    assert(stick.sample(-.83f,0,false)==Flick::None);
    assert(stick.sample(-1,0,true)==Flick::None);
    for(Flick f:{Flick::Left,Flick::Right,Flick::Up,Flick::Down})
    {
        assert(stick.sample(0,0,true)==Flick::None);
        float x=(f==Flick::Left?-1.f:f==Flick::Right?1.f:.2f);
        float y=(f==Flick::Up?1.f:f==Flick::Down?-1.f:.2f);
        assert(stick.sample(x,y,true)==f);
        assert(stick.sample(x,y,true)==Flick::None);
        assert(stick.sample(y,x,true)==Flick::None);
    }
    assert(pace(true,false,true)==1 && pace(true,false,false)==1);
    assert(pace(false,false,false)<1 && pace(false,true,false)<pace(false,false,false));
    for(int i=0;i<3;++i)for(int j=0;j<i;++j)assert(Target[i]!=Target[j] && Slot[i]!=Slot[j]);
    assert(Slot[2]==3 && Slot[3]==3 && Target[2]!=Target[3]);
    using W=RushCatch::Window;
    using P=PassPractice;
    for(bool narrow:{false,true})for(int form:{W::Gather,W::Stride,W::Jump})
    {
        selectField(narrow);
        Drive game; configure(game,0,1);
        P practice; practice.setup(game,P::Go,1);
        practice.snap(game);practice.fire(game);
        practice.requestCatch(game,form);
        assert(practice.requestedForm<0);
        game.travel=P::Release;
        practice.highPass=true;
        practice.launch(game,game.m[0].p,1.8f);
        assert(practice.targetZ>1.85f);
        const auto target=game.aim;
        practice.requestCatch(game,form);
        assert(practice.window.variation==form && (target-game.aim).length()==0);
        practice.setup(game,P::Go,1);
        assert(practice.requestedForm<0 && !practice.highPass);
        game.carrier=3;
        float base=tackleMatchup(game,3,9);
        game.shove=.2f;
        assert(tackleMatchup(game,3,9)>base);
        game.shove=0;game.powerSlot=9;game.powerUntil=game.clock+.3f;
        assert(tackleMatchup(game,3,9)<base && tackleMatchup(game,3,8)!=tackleMatchup(game,3,9));
        game.clock+=.4f;
        assert(tackleMatchup(game,3,9)==base);
    }
    puts("Football pad tests passed for stick, pace, targets, catch forms and leverage.");
}
