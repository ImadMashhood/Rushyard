#include "YardMode.h"
#include "GameFramework/PlayerController.h"

void AYardHUD::AdjustControl(int Delta)
{
    if(MenuRow<3)
    {
        // Swap a conflicting key rather than leaving another action unbound.
        const int Next=(ContextKeys[MenuRow]+Delta+6)%6;
        for(int I=0;I<3;++I)if(I!=MenuRow && ContextKeys[I]==Next)
            Swap(ContextKeys[I],ContextKeys[MenuRow]);
        ContextKeys[MenuRow]=Next;
    }
    else if(MenuRow==3)PadLayout=(PadLayout+Delta+3)%3;
    else if(MenuRow==4)JumpLayout=!JumpLayout;
    else if(MenuRow==5)
    {
        for(int I=0;I<3;++I)ContextKeys[I]=I;
        PadLayout=0;JumpLayout=false;
    }
    else {EnterOverlay(EOverlay::Pause,2);return;}
    CueField(TEXT("Choose"),.45f);
}

void AYardHUD::ReadContextControls(bool Second)
{
    using P=Yard::PassPractice;
    if((!GameFlow && !FootballPad()) || Practice.ended || Contest.Racing || Contest.Striking())return;
    auto Edge=[this,Second](FKey K){return Second?RoomPad(true).Press(K):Pressed(K);};
    const bool Defending=Second || ControlSeat==1;
    const bool Covering=Second?!HasPick():PlayCorner;
    const FKey Bindings[]={EKeys::F,EKeys::G,EKeys::LeftControl,EKeys::Z,EKeys::U,EKeys::MiddleMouseButton};
    const bool Modern=FootballPad();
    const bool Keyboard=Edge(Bindings[ContextKeys[0]]);
    const bool LegacyAction=!Modern && Edge(SwapPad() && !Defending?EKeys::Gamepad_FaceButton_Right:EKeys::Gamepad_LeftShoulder);
    const bool ThrowAway=Keyboard || LegacyAction || (Modern && Edge(EKeys::Gamepad_RightThumbstick));
    const bool Swat=Keyboard || LegacyAction || (Modern && Edge(EKeys::Gamepad_FaceButton_Left));
    const bool PlayBall=Edge(Bindings[ContextKeys[1]]) || Edge(EKeys::Gamepad_FaceButton_Top) || (!Modern && Edge(EKeys::Gamepad_RightTrigger));
    if(!Second)ProtectHeld=ControlSeat==0 && PassDuel() && !Backfield.fumbled && !DuelMoves[0].Kind &&
        (Holding(Bindings[ContextKeys[2]]) ||
         Holding(Modern?EKeys::Gamepad_RightShoulder:EKeys::Gamepad_LeftTrigger));
    if(Practice.phase==P::Ready)
    {
        const bool Shift=Edge(EKeys::M)||Edge(EKeys::Gamepad_DPad_Left);
        if(Covering)
        {
            if(Shift)
            {
                // Toggle press versus giving cushion without moving the user.
                for(int J:{7,8,13})if(J!=UserCorner && PracticeActive(J) && J!=ExtraBlitz)
                {
                    auto& DB=Game.m[J];
                    DB.p.y=FMath::Min(Yard::FieldLength+Yard::EndZone-1.f,
                        Game.spot+(DB.p.y>Game.spot+3.5f?1.65f:5.35f));
                    Lineup[J]=DB.p;
                }
                CueField(TEXT("Tick"),.45f);
            }
            if(Edge(EKeys::B)||Edge(EKeys::Gamepad_DPad_Right))
            {
                const int Rush=UserCorner==10 || Yard::Calls::Def[DefenseCall].rush==10 ? 13:10;
                ExtraBlitz=ExtraBlitz>=0?-1:Rush;
                CueField(ExtraBlitz<0?TEXT("Back"):TEXT("Lock"),.45f);
            }
        }
        else if(Shift && Practice.script>=0 && RunCall<0 && !Yard::Calls::relay(Practice.script))
        {
            SlotMotion=SlotMotion==0?-2.15f*FMath::Sign(Game.m[2].p.x):0;
            CueField(TEXT("Tick"),.45f);
        }
        return;
    }
    if(!Second && !PlayCorner && Practice.phase==P::Reading && ThrowAway && !Game.committed &&
        (RunCall<0 && (!Yard::Calls::relay(Practice.script)||RelayStep<0)) &&
        !Backfield.exchange && !DuelMoves[0].Kind)
    {
        Practice.discard=true;
        Practice.fire(Game);
        Practice.charging=false;
        Practice.type=P::Bullet;
        return;
    }
    if(Covering && Practice.phase==P::Flight && !HasPick() && ((Swat && (!Modern || Practice.airborne || Keyboard)) || PlayBall))
    {
        auto& Defender=CoverFor(UserCorner);
        if(Defender.active && !Defender.stopped())
        {
            Defender.playIntent=PlayBall?1:-1;
            Defender.two=PlayBall;
            if(PlayBall)AirDivePressed=false;
        }
    }
    if(Defending && (Keyboard || LegacyAction || (Modern && Edge(EKeys::Gamepad_LeftShoulder))) && Game.clock>=NextShed)
    {
        const int I=Second?UserCorner:UserSlot(),J=Game.block[I].other;
        if(J>=0 && Game.block[I].age>.06f)
        {
            // Shorten this contact once. Retain the existing release and
            // footwork so shedding cannot teleport through the blocker.
            const float Leverage=FMath::Clamp(Game.leverage(I)-Game.leverage(J),-20.f,20.f);
            const float Time=Game.block[I].duration;
            Game.block[I].duration=Game.block[J].duration=FMath::Min(Time,
                Game.block[I].age+.18f-.12f*Leverage);
            NextShed=Game.clock+.68f;
        }
    }
    if(Modern && Defending && PassDuel() && !Backfield.fumbled &&
       Edge(EKeys::Gamepad_RightShoulder) && Game.clock>StripUntil+.42f)
    {
        StripSlot=Second?UserCorner:UserSlot();
        StripUntil=Game.clock+.32f;
    }
    if(!Second && ControlSeat==0 && PassDuel() && !Backfield.fumbled && !DuelMoves[0].Kind &&
       Physical.Tick<0 && (Edge(EKeys::L)||Edge((Modern || SwapPad())?EKeys::Gamepad_LeftShoulder:EKeys::Gamepad_FaceButton_Right)) && StyleBeat<=0)CallFlourish();
}
