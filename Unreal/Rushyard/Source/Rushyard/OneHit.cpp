#include "YardMode.h"
#include "TackleBalance.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Components/PoseableMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "HitStick.inl"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/IInputProcessor.h"

namespace
{
enum ERepMove : uint8 { ForwardKey=1, LeftKey=2, BackKey=4, RightKey=8 };
}

// Track independent key lifetimes before viewport bindings or UI navigation
// can consume them. No key-repeat timer or per-frame focus polling.
class FDuelKeyboard final : public IInputProcessor
{
public:
    uint8 Held=0, Pressed=0, ShiftKeys=0, JukeKeys=0;
    static uint8 Modifier(FKey Key)
    {
        return Key==EKeys::LeftShift ? 1 : Key==EKeys::RightShift ? 2 : 0;
    }
    bool LostFocus=false, SpinPressed=false;

    static uint8 Direction(FKey Key)
    {
        if (Key==EKeys::W) return ForwardKey;
        if (Key==EKeys::A) return LeftKey;
        if (Key==EKeys::S) return BackKey;
        if (Key==EKeys::D) return RightKey;
        return 0;
    }
    void Activation(bool Active)
    {
        if (!Active)
        {
            Held=Pressed=ShiftKeys=JukeKeys=0;
            SpinPressed=false;
            LostFocus=true;
        }
    }
    void Tick(float,FSlateApplication&,TSharedRef<ICursor>) override {}
    bool HandleKeyDownEvent(FSlateApplication&,const FKeyEvent& Event) override
    {
        if (Event.GetKey()==EKeys::SpaceBar && !Event.IsRepeat()) SpinPressed=true;
        const uint8 Bit=Direction(Event.GetKey());
        const uint8 Shift=Modifier(Event.GetKey());
        if (Shift && !Event.IsRepeat())
        {
            ShiftKeys|=Shift;
            JukeKeys=Held;
        }
        if (Bit && !(Held&Bit) && !Event.IsRepeat())
        {
            Held|=Bit;
            Pressed|=Bit;
            if (ShiftKeys && Bit!=ForwardKey) JukeKeys=Held;
        }
        return false;
    }
    bool HandleKeyUpEvent(FSlateApplication&,const FKeyEvent& Event) override
    {
        Held &= ~Direction(Event.GetKey());
        ShiftKeys &= ~Modifier(Event.GetKey());
        return false;
    }
};

void AYardHUD::BeginDuelInput()
{
    auto& Slate=FSlateApplication::Get();
    DuelKeyboard=MakeShared<FDuelKeyboard>();
    Slate.RegisterInputPreProcessor(DuelKeyboard,EInputPreProcessorType::PreEngine);
    Slate.OnApplicationActivationStateChanged().AddSP(DuelKeyboard.ToSharedRef(),&FDuelKeyboard::Activation);
}

void AYardHUD::EndDuelInput()
{
    if (DuelKeyboard && FSlateApplication::IsInitialized())
    {
        auto& Slate=FSlateApplication::Get();
        Slate.OnApplicationActivationStateChanged().RemoveAll(DuelKeyboard.Get());
        Slate.UnregisterInputPreProcessor(DuelKeyboard);
    }
    DuelKeyboard.Reset();
}

void AYardHUD::ClearMenuInput()
{
    MovePending=MoveHeld=0;
    if(!DuelKeyboard)return;
    DuelKeyboard->Pressed=DuelKeyboard->JukeKeys=0;
    DuelKeyboard->SpinPressed=false;
}

void AYardHUD::ReadMovement()
{
    if (!DuelKeyboard) return;
    auto& Input=*DuelKeyboard;
    if (Input.LostFocus)
    {
        MovePending=0;
        Input.LostFocus=false;
    }
    if (FieldControl && !PassLab && RepCall && Input.Pressed)
        DrillTick=0;
    // A tap shorter than one simulation step still gets one movement tick.
    // HUD highlights reflect actual held keys, never buffered presses.
    MovePending|=Input.Pressed;
    Input.Pressed=0;
    static const bool TraceWindow=FParse::Param(FCommandLine::Get(),TEXT("YardWindowTest"));
    if (TraceWindow && MoveHeld!=Input.Held && FieldControl)
        UE_LOG(LogTemp,Display,TEXT("DuelDirection frame=%d mask=%u runner=%.2f,%.2f"),
            DrillTick,unsigned(Input.Held),Game.m[3].p.x,Game.m[3].p.y);
    MoveHeld=Input.Held;
    if(MatchNet.Active())
    {
        MovePending=0;
        MoveHeld=int(Holding(EKeys::W)) | (Holding(EKeys::A)<<1) | (Holding(EKeys::S)<<2) | (Holding(EKeys::D)<<3);
    }
}

void AYardHUD::ProfileContactFrame()
{
    static const bool ProfileDrill=FParse::Param(FCommandLine::Get(),TEXT("DrillTiming"));
    if(ProfileDrill && PassLab)
    {
        // Measure wall time, never the slowed or fixed simulation clock.
        static double Prior=0;
        const double Now=FPlatformTime::Seconds();
        if(Prior>0 && PassFrame>=24)
            UE_LOG(LogTemp,Display,TEXT("DrillTiming frame=%d mode=%d ms=%.3f physics=%d pending=%d debt=%.3f step=%d"),PassFrame,
                Physical.Tick>=0?2:Physical.Flying?1:0,(Now-Prior)*1000.,Physical.Tick,int(Physical.Contact.Pending),BalanceDebt*1000,DrillTick);
        Prior=Now;
    }
}

void AYardHUD::OneTick(float Dt)
{
    // A timing run may drive the exact same inputs once per simulated step.
    // This keeps the eight keeper attempts comparable at different render rates.
    static const bool StudySteps=FParse::Param(FCommandLine::Get(),TEXT("StepStudy")) &&
        FParse::Param(FCommandLine::Get(),TEXT("ContainCheck")) &&
        FParse::Param(FCommandLine::Get(),TEXT("SeriesCheck"));
    const bool TimedSteps=StudySteps && PassCheck;
    // Give the stationary breakaway check time for both actors to recover.
    const int TrialTicks=OneFrames && (InputCase==32 || InputCase==33) ? (InputCase==32?180:195) : InputCase>=8 && InputCase<20 ? 120 : (InputCase==6 || InputCase>=22) ? 460 : 360;
    // Exercise the same Slate key queue as the Linux window. No synthetic
    // movement vectors or direct writes to the player controller.
    static const bool KeyCheck=FParse::Param(FCommandLine::Get(),TEXT("YardKeyCheck"));
    if (OneCheck && KeyCheck)
    {
        auto& Slate=FSlateApplication::Get();
        auto Hold=[&](int Begin,int End,int Code)
        {
            if (TestFrame!=Begin && TestFrame!=End) return;
            bool Handled=TestFrame==Begin ? Slate.OnKeyDown(Code,Code,false) : Slate.OnKeyUp(Code,Code,false);
            UE_LOG(LogTemp,Display,TEXT("MovementTest frame=%d code=%d handled=%d"),TestFrame,Code,int(Handled));
        };
        Hold(5,7,9);
        if (!FParse::Param(FCommandLine::Get(),TEXT("YardKeyDefense"))) Hold(12,14,9);
        auto Click=[&](int Start)
        {
            if (TestFrame==Start || TestFrame==Start+2)
                PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                    EKeys::LeftMouseButton,TestFrame==Start ? IE_Pressed : IE_Released,
                    TestFrame==Start ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
        };
        if (FParse::Param(FCommandLine::Get(),TEXT("YardSpinExit")))
        {
            Hold(30,86,'w'); Hold(52,59,'d'); Hold(52,54,32);
            Hold(62,85,'a');
            Hold(110,117,'q'); Hold(126,129,32); Hold(125,146,'a');
        }
        else if (FParse::Param(FCommandLine::Get(),TEXT("YardKeyFootwork")))
        {
            // Exercise both orders of the Shift chord, including a tap
            // entirely between simulation ticks.
            auto Shift=[&](bool Press)
            {
                const FKeyEvent Event(EKeys::LeftShift,FModifierKeysState(),0,false,0,0);
                if (Press) Slate.ProcessKeyDownEvent(Event);
                else Slate.ProcessKeyUpEvent(Event);
            };
            Hold(30,36,'a');
            if (TestFrame==31) { Shift(true); Shift(false); }
            if (TestFrame==79) Shift(true);
            Hold(80,84,'s'); Hold(130,134,'d');
            if (TestFrame==140) Shift(false);
            Hold(182,191,'a'); Hold(184,186,32);
            Hold(237,246,'d'); Hold(239,241,32);
        }
        else if (FParse::Param(FCommandLine::Get(),TEXT("YardChase")))
        {
            Hold(30,150,'w'); Click(152);
        }
        else if (FParse::Param(FCommandLine::Get(),TEXT("YardKeyChord")))
        {
            Hold(25,142,'w');
            Hold(45,48,'a'); Hold(60,63,'d');
            Hold(75,99,'a'); Hold(102,126,'d');
            Hold(128,173,'s'); // W + S, then S alone
            Hold(173,198,'w'); // instant S to W reversal
            Hold(216,255,'a'); Hold(225,244,'d');
            Hold(270,295,'s'); Hold(270,295,'d');
        }
        else if (FParse::Param(FCommandLine::Get(),TEXT("YardKeyAgility")))
        {
            Hold(30,32,'q'); Hold(80,82,'x'); Hold(130,132,'e');
            Hold(190,192,'s'); Hold(190,192,'a'); Hold(165,167,'f'); Click(190);
        }
        else
        {
            Hold(30,68,'w');
            Hold(95,133,'a');
            Hold(160,198,'s');
            Hold(225,263,'d');
            Hold(290,335,'w');
            Hold(290,335,'d');
        }
        if (++TestFrame>TrialTicks) { FPlatformMisc::RequestExit(false); return; }
    }
    static const bool DefenseTest=FParse::Param(FCommandLine::Get(),TEXT("DefenseMovesCheck"));
    const bool CheckDefenseMoves=PassLab && DefenseTest;
#include "DefenseMovesCheck.inl"
    auto Key=[&](FKey K){return Pressed(K);};
    if ((OneFrames || OneCheck) && DrillTick>=TrialTicks)
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (OneFrames && TestFrame++<24) return;
    ReadMovement();
#if !UE_BUILD_SHIPPING
    // Direct InputKey events bypass the Slate held-key preprocessor in an
    // unattended process. Feed the same forward bit for the live run test.
    if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("EmotionCheck")) &&
       FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")) &&
       Practice.phase==Yard::PassPractice::Complete && !Practice.ended && Game.carrier==3) MoveHeld=ForwardKey;
#endif
    const bool SpinPressed=MatchNet.Active()?Key(EKeys::SpaceBar):DuelKeyboard->SpinPressed;
    DuelKeyboard->SpinPressed=false;
    const uint8 JukeKeys=MatchNet.Active()?0:DuelKeyboard->JukeKeys;
    DuelKeyboard->JukeKeys=0;
    const bool Click=Key(EKeys::LeftMouseButton);
    const bool Modern=FootballPad();
    const bool LiveCarry=Modern && PassDuel() && !Backfield.fumbled && !Practice.ended;
    const bool Defense=ControlSeat==1;
    const bool FreeLook=Holding(EKeys::Gamepad_LeftTrigger);
    using Flick=FieldPad::Flick;
    const auto StickMove=SkillStick.sample(AxisValue(EKeys::Gamepad_RightX),
        AxisValue(EKeys::Gamepad_RightY),LiveCarry && !FreeLook && !Contest.Racing && !RepCall);
    const bool PadDive=Modern ? (LiveCarry && Key(EKeys::Gamepad_FaceButton_Left)) ||
        (Defense && (Practice.phase==Yard::PassPractice::Reading ||
         (Practice.phase==Yard::PassPractice::Flight && !Practice.airborne)) && Key(EKeys::Gamepad_FaceButton_Left)) ||
        (Defense && StickMove==Flick::Down) : Key(EKeys::Gamepad_RightShoulder);
    const bool DivePressed=Click || PadDive;
    bool RunInput=!PassLab;
    if (PassLab)
    {
        using P=Yard::PassPractice;
        const int BeforeInput=Practice.phase;
        const bool Start=Key(EKeys::Enter) || ((BeforeInput==P::Ready || Practice.ended || BeforeInput==P::Miss) &&
            (SpinPressed || Key(EKeys::SpaceBar)));
        SpotPlay();
        if(!TimedSteps)PassInput(Start);
        if(MatchClock.kickRun && Kicks.insideGoal && (PlayCorner || MatchNet.Active()) && HasPick() && !RepCall &&
            (Key(EKeys::F) || Key(EKeys::Gamepad_FaceButton_Top)))
        {
            RepCall=Yard::Tackle;Practice.ended=true;SpotPlay();
        }
        // Do not spend the snap on a spin. The AI can begin throwing on the
        // same frame as a defender input, so keep that edge across release.
        const bool Covering=PlayCorner && BeforeInput!=P::Ready && Practice.phase==P::Flight;
        RunInput=!Practice.ended && !Backfield.exchange && (Covering ||
            (BeforeInput==Practice.phase && (Practice.phase==P::Reading ||
                (Practice.phase==P::Complete && !Practice.downOnCatch()))));
    }
    else
    {
        if (Key(FieldControl?EKeys::T:EKeys::SpaceBar)) SlowLab=!SlowLab;
        if (Key(EKeys::B) || Key(EKeys::Gamepad_FaceButton_Right) ||
            (!FieldControl && (MovePending & (ForwardKey|BackKey))))
        {
            FieldControl=!FieldControl;
            DrillTick=0;
            ControlSeat=0;
            SlowLab=false;
            if (FieldControl) Physical.Learned=Physical.ActiveLanding=true;
        }
        if (FieldControl && !Contest.Racing && (Key(EKeys::Tab) || Key(EKeys::Gamepad_LeftShoulder)))
        {
            ControlSeat=(ControlSeat+1)%3;
            RunnerAI={};
            ViewYaw=ControlSeat==1 ? 180.f : 0.f;
            SpinBuffer=0;
            DuelRequests[0]=DuelRequests[1]=FDuelMove::Idle;
            if (RepCall) DrillTick=0;
        }
        if (!FieldControl && Key(EKeys::V)) { Physical.Learned=!Physical.Learned; DrillTick=0; }
        if (!FieldControl && Key(EKeys::G))
        {
            Physical.ActiveLanding=!Physical.Learned || !Physical.ActiveLanding;
            Physical.Learned=true;
            DrillTick=0;
        }
        if (!FieldControl && Key(EKeys::One)) { OneOffset=-.25f; DrillTick=0; }
        if (!FieldControl && Key(EKeys::Two)) { OneOffset=-.50f; DrillTick=0; }
        if (Key(EKeys::R) || Key(EKeys::Gamepad_FaceButton_Top) || (!FieldControl && DrillTick>=TrialTicks)) DrillTick=0;
    }
    // Both drills map the same actions except while throwing or receiving.
    if (FieldControl)
    {
        if (Key(EKeys::C)) {JumpLayout=!JumpLayout; if(!PassCheck && !PassFilm)SavePreferences();}
        if (!PassLab || (!PickShot.active() && ((PassDuel() && (!HasPick() || Backfield.turn>=1)) ||
            (PlayCorner && !HasPick())))) UpdateDuelView(Dt);
        if (RunInput && !Contest.Racing && (!RepCall || !DrillTick))
        {
            auto& Action=DuelRequests[ControlSeat==1];
            const bool SpinEdge=SpinPressed || (PassLab && Key(EKeys::SpaceBar));
            // A held receiver button never becomes a move on the catch frame.
            const bool Carrier=LiveCarry && !Defense;
            const bool Touchback=MatchClock.kickRun && Kicks.insideGoal && (PlayCorner || MatchNet.Active()) && HasPick();
            if(Modern && LiveCarry && Physical.Tick<0 && !DuelMoves[Defense].Kind)
            {
                if(StickMove==Flick::Up && Game.clock>Game.powerUntil+.42f)
                {
                    Game.powerSlot=UserSlot();
                    Game.powerUntil=Game.clock+.32f;
                }
                if(Carrier && Key(EKeys::Gamepad_FaceButton_Bottom) && !ProtectHeld && Game.clock>=ArmReady)
                {
                    Game.shove=.42f;
                    ArmReady=Game.clock+.78f;
                }
            }
            if (DivePressed && !(PassLab && Practice.phase==Yard::PassPractice::Flight && Practice.airborne))
            {
                Action=Defense && (Click || (Modern && Key(EKeys::Gamepad_FaceButton_Left))) ? FDuelMove::HitStick : FDuelMove::Dive;
                DiveAim=Click && ControlSeat==0 ? ViewToField({0,1}) : Yard::V{};
            }
            else if ((JumpLayout ? SpinEdge : Key(EKeys::RightMouseButton)) || Key(EKeys::Gamepad_DPad_Up) ||
                     (Carrier && !Touchback && Key(EKeys::Gamepad_FaceButton_Top)))
                Action=FDuelMove::Hurdle;
            else if ((JumpLayout ? Key(EKeys::RightMouseButton) : SpinEdge) ||
                     (Modern ? Carrier && Key(EKeys::Gamepad_FaceButton_Right) :
                      (!(PlayCorner && Practice.phase==Yard::PassPractice::Flight) &&
                       Key(PassLab ? EKeys::Gamepad_FaceButton_Top : EKeys::Gamepad_FaceButton_Left))))
                Action=FDuelMove::Spin;
            else if (JukeKeys&(LeftKey|RightKey|BackKey))
            {
                if (bool(JukeKeys&LeftKey)!=bool(JukeKeys&RightKey))
                    Action=JukeKeys&LeftKey ? FDuelMove::CutLeft : FDuelMove::CutRight;
                else if (JukeKeys&BackKey) Action=FDuelMove::Retreat;
            }
            else if (Key(EKeys::Q) || Key(EKeys::Gamepad_DPad_Left) || (Carrier && StickMove==Flick::Left)) Action=FDuelMove::CutLeft;
            else if (Key(EKeys::E) || Key(EKeys::Gamepad_DPad_Right) || (Carrier && StickMove==Flick::Right)) Action=FDuelMove::CutRight;
            else if (Key(EKeys::X) || Key(EKeys::Gamepad_DPad_Down) || (Carrier && StickMove==Flick::Down)) Action=FDuelMove::Retreat;
            if (ControlSeat==2)
            {
                if (Key(EKeys::RightControl)) DuelRequests[1]=FDuelMove::Dive;
                else if (Key(EKeys::I)) DuelRequests[1]=FDuelMove::Hurdle;
                else if (Key(EKeys::J)) DuelRequests[1]=FDuelMove::CutLeft;
                else if (Key(EKeys::K)) DuelRequests[1]=FDuelMove::Retreat;
                else if (Key(EKeys::L)) DuelRequests[1]=FDuelMove::CutRight;
            }
        }
    }
    const bool FreePlay=FieldControl && !OneCheck && !OneFrames;
    if (FieldControl && DrillTick && (Key(EKeys::Enter) || Key(EKeys::Gamepad_FaceButton_Bottom)))
        RepStarted=true;
    constexpr float H=1.f/60;
    static const bool LiveRate=FParse::Param(FCommandLine::Get(),TEXT("LiveRate")) &&
        (FParse::Param(FCommandLine::Get(),TEXT("PolishCheck")) || FParse::Param(FCommandLine::Get(),TEXT("ContainCheck")));
    const float RealStep=(OneFrames || OneCheck || (PassCheck && !LiveRate) || PassFilm)?H:FMath::Min(Dt,.067f);
    if (!DrillTick) { LastBallEdge=0; BigHit={}; Contest={}; HaveContactFrame=false; }
    if(Contest.Racing && GameFlow)
    {
        const bool Held=Holding(EKeys::X) || Holding(EKeys::Gamepad_FaceButton_Left);
        const bool Fresh=!Contest.WasHeld && (Key(EKeys::X)||Key(EKeys::Gamepad_FaceButton_Left));
        Contest.WasHeld=Held;
        const bool Counted=Fresh && Contest.HoldResult<=0;
        if(MatchNet.Active())Contest.Tap(RealStep,2,Counted,RoomPad(true).Press(EKeys::X)||RoomPad(true).Press(EKeys::Gamepad_FaceButton_Left));
        else Contest.Tap(RealStep,ControlSeat,Counted,false);
        if(Counted)CueField(TEXT("Tick"),.67f,1.f+Contest.Progress[ControlSeat==1]*.38f);
        if(!Contest.Racing)
        {
            CueField(Contest.DefenderWins==(ControlSeat==1)?TEXT("Choose"):TEXT("Lock"),.75f);
            UE_LOG(LogTemp,Display,TEXT("Showdown finished taps=%d seat=%d defense=%d"),Contest.Inputs,ControlSeat,int(Contest.DefenderWins));
        }
        BalanceDebt=0;
        SpinBuffer=0;
        DuelRequests[0]=DuelRequests[1]=FDuelMove::Idle;
    }
    else if(Contest.Racing && SignatureTake<0)Contest.Resolve();
    if (BigHit.Active()) BigHit.Age+=RealStep;
    // A recovery by a defender also uses the return path. Only a won pass
    // triggers the catch shot. A Moss contest secures the ball at beat 24,
    // several ticks before it gives control back to the returner.
    auto FollowPick=[&]()
    {
        if(!PassLab || Backfield.spills>0)return;
        const bool WonHigh=Contest.Special() && Contest.Style==FDuelContest::Moss &&
            Contest.DefenderWins && Contest.Beat>=Contest.Cue();
        const int Winner=WonHigh?Contest.Actors[1]:Backfield.interceptedBy;
        if(Winner<0)return;
        // Pursuit's old simulation-time yaw interpolation remains for fumbles.
        // This orbit uses the presentation clock even when tackled immediately.
        Backfield.turn=1;
        if(PickShot.slot>=0)return;
        const auto BallAtWin=BallMesh->GetComponentLocation();
        PickShot.begin(Winner,ViewYaw,Game.m[Winner].p.x,float(BallAtWin.Z));
        ChaseTurn=0;
        Backfield.highlight=0;
        Backfield.rare=false;
        BalanceDebt*=PickShot.rate();
        UE_LOG(LogTemp,Display,TEXT("Pick orbit start slot=%d user=%d height=%.1f low=%d yaw=%.1f"),
            Winner,UserSlot(),BallAtWin.Z,int(PickShot.low),ViewYaw);
    };
    if(PickShot.slot>=0 && Backfield.interceptedBy<0 && !Contest.Special())
        PickShot.reset();
    if(PickShot.active())
    {
        PickShot.advance(RealStep);
        ViewYaw=PickShot.yaw();
        if(!PickShot.active())
            UE_LOG(LogTemp,Display,TEXT("Pick orbit finish slot=%d user=%d yaw=%.1f"),PickShot.slot,UserSlot(),ViewYaw);
    }
    FollowPick();
    const float Rate=OneCheck ? 1.f : FMath::Min(SlowLab?.33f:1.f,BigHit.Rate());
    const float CatchRate=PassLab ? FMath::Min(PickShot.rate(),Backfield.replaySpeed()) : 1.f;
    if(PassLab) Backfield.highlight=FMath::Max(0.f,Backfield.highlight-RealStep);
    if(TimedSteps)
        UE_LOG(LogTemp,Display,TEXT("PaceWall frame=%d dt=%.4f used=%.4f scale=%.5f active=%d"),
            PassFrame,Dt*1000.,RealStep*1000.,FMath::Min(CatchRate,Rate),int(Physical.Tick>=0));
    if (!Contest.Racing) BalanceDebt+=RealStep*FMath::Min(CatchRate,Rate);
    if (!DrillTick) BalanceDebt=FMath::Max(H,BalanceDebt);
    while (!Contest.Racing && BalanceDebt>=H && (FreePlay || DrillTick<TrialTicks))
    {
        BalanceDebt-=H;
        if(TimedSteps)
        {
            if(PassFrame>=8*985){PassInput(false);break;}
            PassInput(false);
        }
        if(SpecialStep(H))
        {
            FollowPick();
            MovePending=0;DuelRequests[0]=DuelRequests[1]=FDuelMove::Idle;
            LastSide=Game.side; ++DrillTick;continue;
        }
        if (PassLab && Backfield.highlight<=0 && !PickShot.active() && !BigHit.Active() && HaveContactFrame)
        {
            DrawContact(1.f);
            HaveContactFrame=false;
        }
        if(PassLab && Backfield.fumbled && !RepCall)
        {
            ChaseSpill(H);
            AnimatePlayers(H);
            SpillCheck(H);
            if(Backfield.highlight>0 || PickShot.active())CaptureContact();
            ++DrillTick;
            continue;
        }
        Game.pitchTime=FMath::Max(0.f,Game.pitchTime-H);
        if(PassLab)Game.shove=FMath::Max(0.f,Game.shove-H);
        if (PassLab && !PassDuel())
        {
            // Save the last airborne frame before the odds are known.
            if(HaveContactFrame) DrawContact(1.f);
            if(Practice.airborne && Game.passing)
            {
                // Tips and jumping defenders can intercept far before the
                // intended receiver. Keep a pre-contact pose near a glove,
                // but show no change of speed or framing until possession.
                bool Nearby=Practice.left(Game)<.12f;
                if(!Nearby && Game.z<3.8f)
                    for(int J:Yard::Scrimmage::Defense)
                        if(PracticeActive(J) && (Game.m[J].p-Game.ball).length()<2.35f){Nearby=true;break;}
                if(Nearby)CaptureContact();
            }
            if(Practice.ended)
            {
                SpotPlay();
                Practice.step(Game,H,{},true);
                RunOut(H);
            }
            else DriveRep(H);
            DuelRequests[0]=DuelRequests[1]=FDuelMove::Idle;
            MovePending=0;
            AnimatePlayers(H);
            FollowPick();
            if(Backfield.highlight>0 || PickShot.active()) CaptureContact();
            else HaveContactFrame=false;
            LastSide=Game.side;
            ++DrillTick;
            continue;
        }
        if (HaveContactFrame)
        {
            DrawContact(1.f);
            if (!BigHit.Active() && !PickShot.active() && (!PassLab || Backfield.highlight<=0)) HaveContactFrame=false;
        }
        if (!DrillTick && !PassLab)
        {
            Choice[0]=0;Choice[1]=1;
            if(Physical.Socket<0) Physical.Connect();
            ResetMatch(); Physical.ClearRecoveries(); Physical.ResetOne();
            DuelMoves[0]=DuelMoves[1]=FDuelMove{};
            UE_LOG(LogTemp,Display,TEXT("OneTrial trained=%d lane=%.3f activeLanding=%d"),int(Physical.Learned),OneOffset,int(Physical.Learned && Physical.ActiveLanding));
            Game.phase=Yard::Live;
            Game.carrier=Game.ctrl=3;
            Game.committed=true;
            Game.m[3].p={0,18};
            Game.m[3].v={0,OneSpeed};
            Game.m[10].v={-4,-3.4f};
            Game.m[10].p={4.4f+OneOffset,18+(OneSpeed+3.4f)*1.1f};
            if (FieldControl)
            {
                RepStarted=false; RepCall=DefenderReady=0; RepTime=FieldRange=0;
                RunnerAI={};
                SpinBuffer=0; ViewPitch=33;
                Game.m[3].p={0,40}; Game.m[10].p={3.8f,50};
                // Optional close-up for comparing ground responses on plain grass.
                if(OneCheck && FParse::Param(FCommandLine::Get(),TEXT("TurfStudy")))
                {
                    Game.m[3].p.y-=11.f;
                    Game.m[10].p.y-=11.f;
                }
                Game.m[3].v=Game.m[10].v={0,0};
                if (InputCase>=8) ControlSeat=2;
                else if (InputCase) ControlSeat=InputCase==2 ? 1 : InputCase>=3 && InputCase<=6 ? 2 : 0;
                ViewYaw=ControlSeat==1 ? 180.f : 0.f;
            }
            for (int I=0;I<Yard::lineupSize();++I)
                if (I!=3 && I!=10) Game.m[I].p={-15.f+I*2,52};
        }
        if(PassLab){SupportPlay(H);Pursuit(H);}
        const int RunnerSlot=Physical.Actor[0], StopperSlot=Physical.Actor[1];
        auto& Run=Game.m[RunnerSlot];
        if (FieldControl)
        {
            if(PassLab && RepCall){SpotPlay();RunOut(H);}
            else DriveRep(H);
            // Also constrain slides after a whistle, including a missed dive.
            for (int Index : {RunnerSlot,StopperSlot})
            {
                auto& P=Game.m[Index].p;
                const float Limit=Yard::Sideline+5.5f;
                P.x=FMath::Clamp(P.x,-Limit,Limit);
                const float Apron=PassLab?Yard::BackLine:0.f;
                P.y=FMath::Clamp(P.y,-Apron,Yard::FieldLength+FMath::Max(4.f,Apron));
            }
        }
        else
        {
            if (Physical.Tick<0)
                Run.v.x=1.6f*(float(!!(MoveHeld&RightKey))-float(!!(MoveHeld&LeftKey)));
            if (Physical.Tick<0 || Physical.HandingBack) Run.p=Run.p+Run.v*H;
            if (Physical.Tick<0) Game.m[10].p=Game.m[10].p+Game.m[10].v*H;
        }
        DuelRequests[0]=DuelRequests[1]=FDuelMove::Idle;
        MovePending=0;
        Game.clock+=H;
        if(!RepCall && !Contest.Racing && !DuelMoves[1].Kind && OfferRun(RunnerSlot,StopperSlot,false))break;
        if (PassLab) { Practice.since+=H; Game.after=Practice.since; }
        Game.ball=PassLab && Backfield.fumbled?Backfield.spill:Run.p;
        // Once a completed rep has settled, keep the final pose until retry.
        // Leave the recovery and the full rise visible after a tackle.
        const bool Settled=FieldControl && !PassLab && RepCall && Physical.Tick>=440;
        if (BigHit.Fired && !BigHit.Active() && Physical.Tick<0 && !DuelMoves[1].Diving() && !DuelMoves[1].Driving() &&
            (Run.p-Game.m[StopperSlot].p).length()>2.1f) BigHit={};
        if (FieldControl && Physical.Tick<0 && !BigHit.Fired)
        {
            const auto& Dive=DuelMoves[1];
            BigHit.Armed=false;
            if (Dive.PowerHit() || (Dive.Diving() && Dive.Frame>=Dive.Windup-2 && !Dive.Landed()))
                BigHit.Entry(Run,Game.m[StopperSlot]);
        }
        if(PassLab && !RepCall && Physical.Tick<0)
        {
            Backfield.entrySpeed=Run.v;
            const auto& Stop=Game.m[StopperSlot];
            Backfield.closing=FMath::Max(0.f,Yard::Drive::dot(Run.v-Stop.v,(Stop.p-Run.p).unit()));
            Backfield.velocityChange=0;
        }
        const bool WasResumed=Physical.Resumed;
        if (!Settled)
        {
            // Only this branch owns the live ball carrier. The catch, kick,
            // contest and online paths keep their existing ordering.
            static const bool AsyncEnabled=(FParse::Param(FCommandLine::Get(),TEXT("AsyncSoma")) ||
                FParse::Param(FCommandLine::Get(),TEXT("AsyncCheck"))) && !FParse::Param(FCommandLine::Get(),TEXT("SyncSoma"));
            // A cheap entry probe can finish synchronously. Only an established
            // live solver gets a pipelined step, including a third tackler.
            const bool Pipeline=Physical.CpuLocal && Physical.Tick>=0 && Game.phase==Yard::Live &&
                !Backfield.fumbled && !(PassLab && Practice.loose) &&
                !Physical.Kick && !Physical.Slam && !Physical.KickLive;
            const bool Defer=(AsyncEnabled || Pipeline) &&
                (!MatchNet.Active() || (MatchNet.Host && Pipeline && !MatchNet.Leaving)) && !Training.active() &&
                !OneFrames && !OneCheck && (!PassCheck || LiveRate || FParse::Param(FCommandLine::Get(),TEXT("AsyncCheck"))) &&
                !PassFilm && !Contest.Special() && !Game.passing && !Physical.Securing;
            const double MotionStart=TimedSteps?FPlatformTime::Seconds():0.;
            AnimatePlayers(H,Defer);
            if(TimedSteps)UE_LOG(LogTemp,Display,TEXT("PaceMotion frame=%d ms=%.4f active=%d queued=%d"),
                PassFrame,(FPlatformTime::Seconds()-MotionStart)*1000.,int(Physical.Tick>=0),int(Physical.Contact.Pending));
            if(Physical.Contact.Pending)
            {
                // A late controller must not accumulate an unbounded queue of
                // old input. Keep at most two outstanding time intervals.
                // Each actual controller request still advances exactly one tick.
                if(BalanceDebt>2*H)
                {
                    static const bool ReportDebt=FParse::Param(FCommandLine::Get(),TEXT("DrillTiming"));
                    if(ReportDebt)UE_LOG(LogTemp,Display,TEXT("PairOverrun ms=%.3f"),(BalanceDebt-2*H)*1000);
                    BalanceDebt=2*H;
                }
                DeferredDuel.Runner=RunnerSlot;
                DeferredDuel.Stopper=StopperSlot;
                DeferredDuel.WasResumed=WasResumed;
                break;
            }
        }
        FinishDuel(RunnerSlot,StopperSlot,WasResumed,Settled);
    }
    if(PickShot.active() && HaveContactFrame)
        DrawContact(FMath::Lerp(BalanceDebt/H,1.f,FMath::SmoothStep(.95f,Yard::InterceptionShot::Duration,PickShot.age)));
    else if(PassLab && Backfield.highlight>0 && HaveContactFrame)
        DrawContact(FMath::Lerp(1.f,BalanceDebt/H,FMath::SmoothStep(0.f,.35f,Backfield.highlight)));
    else if (BigHit.Active() && HaveContactFrame)
        DrawContact(FMath::Lerp(1.f,BalanceDebt/H,1.f-FMath::SmoothStep(1.18f,1.44f,BigHit.Age)));
    if (FieldControl)
    {
        RepCamera(RealStep);
        if(CheckDefenseMoves)
        {
            const int J=UserSlot();
            const auto& P=Game.m[J].p;
            const auto& Move=PassDuel() && J==Physical.Actor[1]?DuelMoves[1]:CoverMove;
            UE_LOG(LogTemp,Display,TEXT("DefenseMove frame=%d user=%d phase=%d air=%d kind=%d tick=%d pair=%d x=%.2f y=%.2f lead=%.2f ball=%.2f yaw=%.2f hip=%.2f camera=%.2f LB=%d"),
                PassFrame,J,int(Practice.phase),int(Practice.airborne),int(Move.Kind),Move.Frame,Physical.Actor[1],P.x,P.y,
                Game.m[Game.receiver].p.y-P.y,Game.ball.y-P.y,ViewYaw,Landmarks[J][14].Z,Follow->GetActorForwardVector().X,int(Linebacker));
        }
    }
    else
    {
        const FVector A=Landmarks[3][14], B=Landmarks[10][14];
        const double Span=FVector::Dist2D(A,B);
        const double Stick=Physical.Tick>=0 ? FMath::SmoothStep(140.,490.,Span) : 0.;
        FVector Aim=FMath::Lerp(A,B,.5*(1-Stick));
        Aim.Z=FMath::Clamp(A.Z*.53+40.,49.,98.);
        const double Range=FMath::Max(512.,Span*(1-Stick)*1.05+220.);
        FVector Eye=Aim+FVector(.18,-1,.235)*Range;
        Follow->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(56);
    }
    static const bool Study=FParse::Param(FCommandLine::Get(),TEXT("YardWrapStudy"));
    if (Study && OneCheck && DrillTick%6==0)
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Wrap-%d-%03d.png"),InputCase,DrillTick),false,false);
    if (OneFrames) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Single-%03d.png"),FilmIndex++),false,false);
}

void AYardHUD::FinishDuel(int RunnerSlot,int StopperSlot,bool WasResumed,bool Settled)
{
    constexpr float H=1.f/60;
    static const bool WindowCheck=FParse::Param(FCommandLine::Get(),TEXT("YardWindowTest"));
    static const bool KeyCheck=FParse::Param(FCommandLine::Get(),TEXT("YardKeyCheck"));
    auto& Run=Game.m[RunnerSlot];
    // Carry the solved hip velocity and planted-foot blend across a
    // change of primary opponent on the first frame after recovery.
    if(Training.running() && !RepCall)WatchEscape(H);
    if(PassLab && !WasResumed && Physical.Resumed && !Physical.Grounded)
        Backfield.recoverySteps=13;
    if(PassCheck && DuelMoves[0].SoloRise && Physical.Flying && Physical.Flight[0]%15==0)
        UE_LOG(LogTemp,Display,TEXT("Solo landing frame=%d hip=%.2f"),Physical.Flight[0],Physical.Result.Body[0].Hip[2]);
    if (FieldControl) ContactEvents(Settled);
    if(PassLab)
    {
        if(Run.p.y>=Game.spot)Backfield.sackEligible=false;
        SpillCheck(H);
        if(Backfield.highlight>0 || (PickShot.active() && !BigHit.Active())) CaptureContact();
    }
    if (FieldControl && !RepCall && RepStarted && !(PassLab && Backfield.fumbled))
    {
        const FVector Center=BallMesh->GetComponentLocation();
        const bool Returning=PassLab && HasPick();
        if(Backfield.pickInGoal && (!Returning || Run.p.y<Yard::FieldLength))Backfield.pickInGoal=false;
        if(MatchClock.kickRun && Kicks.insideGoal && (!Returning || Run.p.y<Yard::FieldLength))
            Kicks.insideGoal=false;
        const float Edge=BallEdge(Returning?-1:1);
        // One physics frame contains eight substeps. A post-whistle
        // bounce or reach cannot turn a short tackle into a touchdown.
        const float LiveEdge=Physical.Grounded && LastBallEdge>0 ?
            FMath::Lerp(LastBallEdge,Edge,Physical.DownFraction) : Edge;
        LastBallEdge=Edge;
        if (Contest.SlamWon())
        {
            // This counter consumes the down when the defender hits the turf.
            if (Contest.Stunned() && (Physical.DefenderDown || Contest.Beat>FDuelContest::Release+45))
                RepCall=Yard::Tackle;
        }
        else if (FMath::Abs(Run.p.x)>=Yard::Sideline ||
            (Returning?Run.p.y>=Yard::FieldLength+(PassLab?Yard::BackLine:0.f):Run.p.y<=(PassLab?-Yard::BackLine:0.f)))
            RepCall=Yard::Out;
        else if (LiveEdge>=Yard::FieldCm && FMath::Abs(Center.Y)<=Yard::Sideline*100) RepCall=Yard::Touchdown;
        else if (Physical.Grounded || (GameFlow && Physical.Tick>0 && Physical.Stopped) || (PassLab && Practice.downOnCatch() && Practice.since>=.40f))
            RepCall=Yard::Tackle;
        else if (DuelMoves[0].Landed() && (Physical.Tick<0 || Physical.Resumed)) RepCall=Yard::Tackle;
        else if (Physical.Tick>=480 && !Physical.Resumed) RepCall=Yard::Timeout;
        // Two-pad collision fallback only for a disconnected solver.
        if (PassLab && !RepCall && Physical.Socket<0 && Game.block[StopperSlot].other<0 && !DuelMoves[0].Hurdling() &&
            Game.m[StopperSlot].down<=0 && !DuelMoves[1].Landed() &&
            (Run.p-Game.m[StopperSlot].p).length()<.65f)
        {
            auto& T=Physical.Trace;
            if(T.Carrier!=RunnerSlot){T.Carrier=RunnerSlot;T.FirstY=Run.p.y;}
            ++T.Contacts;
            if(DuelMoves[1].Diving())++T.DiveHits;
            const bool Evading=DuelMoves[0].Kind && !DuelMoves[0].Diving();
            if(Yard::shedOffline(Game,RunnerSlot,StopperSlot,DuelMoves[1].Diving() || DuelMoves[1].Driving(),Evading))
            {
                ++T.Breaks;
                Physical.Releases[StopperSlot]={RunnerSlot,Game.clock+.36f};
                DuelMoves[1]={};
                Backfield.recoverySteps=13;
            }
            else
            {
                Run.down=Game.m[StopperSlot].down=1;
                T.Active=true;
                RepCall=Yard::Tackle;
            }
        }
        if (PassLab && RepCall)
        {
            Practice.ended=true;
            SpotPlay();
            UE_LOG(LogTemp,Display,TEXT("Receiver whistle call=%d grounded=%d tick=%d at=%.2f"),
                RepCall,int(Physical.Grounded),Physical.Tick,Practice.since);
        }
        if (RepCall && (OneCheck || OneFrames))
            UE_LOG(LogTemp,Display,TEXT("GoalPlane frame=%d live=%.2f hip=%.2f"),DrillTick,LiveEdge,Run.p.y*100);
        if (RepCall)
            UE_LOG(LogTemp,Display,TEXT("DuelResult result=%d seat=%d time=%.2f"),RepCall,ControlSeat,RepTime);
    }
    if (FieldControl && (OneCheck || OneFrames) && DrillTick%30==0)
        UE_LOG(LogTemp,Display,TEXT("DuelState frame=%d seat=%d run=%.2f,%.2f def=%.2f,%.2f result=%d"),
            DrillTick,ControlSeat,Run.p.x,Run.p.y,Game.m[10].p.x,Game.m[10].p.y,RepCall);
    if (FieldControl && ((OneCheck && (KeyCheck || InputCase>=22)) || WindowCheck))
        UE_LOG(LogTemp,Display,TEXT("DuelTrace frame=%d keys=%d v=%.3f,%.3f p=%.3f,%.3f hit=%d recovery=%d blend=%d resumed=%d"),
            DrillTick,int(MoveHeld),Run.v.x,Run.v.y,Run.p.x,Run.p.y,Physical.Tick,int(Physical.Recovering),int(Physical.HandingBack),int(Physical.Resumed));
    LastSide=Game.side;
    if (OneCheck || OneFrames)
        UE_LOG(LogTemp,Display,TEXT("OnePose frame=%d tick=%d x=%.2f y=%.2f z=%.2f head=%.2f x2=%.2f y2=%.2f z2=%.2f"),
            DrillTick,Physical.Tick,Landmarks[3][14].X,Landmarks[3][14].Y,Landmarks[3][14].Z,Crown[3].Z,
            Landmarks[10][14].X,Landmarks[10][14].Y,Landmarks[10][14].Z);
    ++DrillTick;
}

void AYardHUD::DriveRep(float H)
{
    const bool Route=PassLab && !PassDuel();
    const int RunnerSlot=Route?0:Physical.Actor[0], StopperSlot=Route?Game.receiver:Physical.Actor[1];
    auto& RB=Game.m[RunnerSlot];
    auto& DB=Game.m[StopperSlot];
    if (!Route && StrikeStep()) return;
    if (RepCall)
    {
        RB.v=DB.v={0,0};
        Physical.Intent={};
        if (Physical.Tick<0 || Physical.Resumed)
        {
            // Finish the slide and get-up, even after a score or a miss.
            for (int N=0;N<2;++N)
                if (DuelMoves[N].Kind) DuelMoves[N].Advance(N ? DB : RB,H);
        }
        return;
    }
    auto PadInput=[&](FKey X,FKey Y)
    {
        Yard::V Pad{AxisValue(X),AxisValue(Y)};
        Yard::V V=Pad.length()>.19f ? Pad : Yard::V{};
        return V.length()>1 ? V.unit() : V;
    };
    const uint8 Keys=MoveHeld|MovePending;
    const Yard::V Keyboard{float(!!(Keys&RightKey)-!!(Keys&LeftKey)),
                           float(!!(Keys&ForwardKey)-!!(Keys&BackKey))};
    Yard::V Main=Keys ? Keyboard.unit() :
        PadInput(EKeys::Gamepad_LeftX,EKeys::Gamepad_LeftY);
    const bool Modern=FootballPad();
    const bool UserDefense=ControlSeat==1;
    const bool Wrap=Modern && UserDefense && !Route && Holding(EKeys::Gamepad_FaceButton_Bottom);
    if(Modern && !Keys && Main.length()>.01f && (Practice.phase==Yard::PassPractice::Reading || !Route || UserDefense))
    {
        const bool Sprint=Holding(EKeys::Gamepad_RightTrigger);
        const bool Precision=Holding(EKeys::Gamepad_LeftTrigger);
        Main=Main*FieldPad::pace(Sprint,Precision,Route && !UserDefense);
    }
    const Yard::V Screen=Main;
    Main=ViewToField(Screen);
    if(Screen.y<0 && !UserDefense && !HasPick() && ControlSeat!=2 && FieldView()!=FieldViews::Broadcast) Main=Main*(1.f+.45f*Screen.y);
    if(Modern && !Route && !Backfield.fumbled && Physical.Tick<0)
    {
        const auto Slot=UserSlot();
        const auto Gap=RB.p-Game.m[Slot].p;
        const bool Power=Slot==Game.powerSlot && Game.powerUntil>Game.clock;
        const bool Assist=UserDefense && Holding(EKeys::Gamepad_LeftShoulder)
            && Game.block[Slot].other<0;
        if(UserDefense && (Power || Assist || (Wrap && Gap.length()<2.15f)))
        {
            // Steer into a normal physical wrap or commit to an up-stick hit.
            const auto Aim=(Gap+RB.v*.085f).unit();
            const float Pace=Holding(EKeys::Gamepad_RightTrigger)?1.f:.83f;
            // Throttling to a planted wrap pace lets a fleeing carrier
            // outrun the defender's arms. Keep sprint speed in pursuit.
            const bool Trailing=Wrap && Yard::Drive::dot(RB.v,Gap.unit())>2.5f;
            const float Approach=Trailing?1.f:Wrap?.78f:Pace;
            Main=Power ? Aim : (Main*.28f+Aim*.72f).unit()*Approach;
        }
        else if(!UserDefense && Power && Main.length()>.2f)Main=Main.unit();
    }
    auto Steer=[&](Yard::Man& M,Yard::V Stick,float Speed,bool Digital)
    {
        const Yard::V Target=Stick*Speed;
        if (!Digital)
        {
            const Yard::V Delta=Target-M.v;
            M.v=M.v+Delta.unit()*FMath::Min(Delta.length(),H*22.f);
            return;
        }
        // Resolve both axes on the same tick. A short A/D tap builds a
        // small lateral component and drops it promptly on release. A
        // reversal MUST reach zero before starting in the opposite direction.
        const bool Starting=M.v.length()<.05f;
        auto Axis=[&](float V,float To)
        {
            const bool Brake=To==0 || V*To<0;
            const float Goal=Brake ? 0.f : To;
            const float Rate=Brake ? 56.f : Starting ? 32.f : 46.f;
            return V+FMath::Clamp(Goal-V,-Rate*H,Rate*H);
        };
        M.v={Axis(M.v.x,Target.x),Axis(M.v.y,Target.y)};
        if (M.v.length()>Speed) M.v=M.v.unit()*Speed;
    };
    auto Move=[&](Yard::Man& M,Yard::V Stick,float Speed,bool Digital)
    {
        auto& Action=DuelMoves[!Route && &M==&DB];
        if (Action.Kind && (!Route || &M==&Game.m[Game.carrier])) { Action.Advance(M,H,Stick); return; }
        Steer(M,Stick,Speed,Digital);
        M.p=M.p+M.v*H;
    };
    auto StartMoves=[&](Yard::V SecondStick)
    {
        if (!Route && Physical.Resumed && DuelRequests[0]==FDuelMove::Dive && !DuelMoves[0].Kind)
        {
            // A second launch must still sweep against the opponent on the ground.
            const auto Last=Physical.Result.Body[1];
            Physical.ResetOne(RunnerSlot,StopperSlot,true);
            if(Last.Hip[2]<.82f)
            {
                Physical.Prone=Last;
                Physical.ProneFrames=56;
                Physical.Samples[StopperSlot].Last=Physical.Samples[StopperSlot].Older=Last;
            }
            DefenderReady=0;
        }
        const int RunnerIndex=PassLab ? Game.carrier : 3;
        auto& Carrier=Game.m[RunnerIndex];
        SpinBuffer=FMath::Max(0.f,SpinBuffer-H);
        if (DuelRequests[0]==FDuelMove::Spin)
        {
            // A spin asked for in contact can follow the hips out of the hit.
            // A held grip or a downed knee always wins. Never force the solver.
            SpinStick=Main;
            SpinDirection=FMath::Abs(Screen.x)>.15f ? FMath::Sign(Screen.x) :
                FMath::Abs(Physical.TurnRate)>45.f ? FMath::Sign(Physical.TurnRate) :
                Route ? 1.f : ((DB.p.x-RB.p.x)*ViewToField({1,0}).x+(DB.p.y-RB.p.y)*ViewToField({1,0}).y>=0 ? -1.f : 1.f);
            if (Physical.Tick>=0 && !Physical.Resumed) SpinBuffer=.9f;
            // Once the sidestep has pushed off, Space can chain directly into
            // a spin. A dive, planted tackle or another spin stays committed.
            auto& Current=DuelMoves[0];
            if (Current.Kind && Current.Kind<=FDuelMove::CutRight &&
                (Physical.Tick<0 || Physical.Resumed))
            {
                if (Current.Cut()>=.38f) Current={};
                else SpinBuffer=.24f;
            }
        }
        if (SpinBuffer>0 && (Physical.Resumed || Physical.Tick<0) && !DuelRequests[0])
        {
            auto& Current=DuelMoves[0];
            if (Current.Kind && Current.Kind<=FDuelMove::CutRight && Current.Cut()>=.38f)
                Current={};
            if (!Current.Kind) DuelRequests[0]=FDuelMove::Spin;
        }
        // A button edge just after first contact should tighten the live
        // wrap. Restarting the dive here would discard both physical poses.
        if(!Route && (ControlSeat==1 || MatchNet.Active()) && DuelRequests[1]==FDuelMove::HitStick &&
           Physical.Tick>=0 && Physical.Tick<12 && !Physical.Grounded &&
           !Physical.Resumed && !Physical.DefenderDown)
            Physical.DriveHit=true;
        for (int N=0; N<(Route?1:2); ++N)
        {
            if (DuelRequests[N] && !(N && (DB.down>0 || Game.block[StopperSlot].other>=0 || Contest.Stunned())) &&
                (!DuelMoves[N].Kind || ((DuelRequests[N]==FDuelMove::Dive || DuelRequests[N]==FDuelMove::HitStick) && DuelMoves[N].Chain())) && (Physical.Tick<0 || (!N && Physical.Resumed)))
            {
                auto& M=DuelMoves[N];
                Yard::V Stick=N && (ControlSeat==2 || MatchNet.Active()) ? SecondStick : Main;
                if (DuelRequests[N]==FDuelMove::Dive)
                {
                    if (!(N && ControlSeat==2) && DiveAim.length()>.5f) Stick=DiveAim;
                    if (Stick.length()<.2f) Stick=N && ControlSeat==2 ? Yard::V{0,-1} : ViewToField({0,1});
                }
                if (!N && DuelRequests[N]==FDuelMove::Spin) Stick=SpinStick;
                if (!N) SpinBuffer=0;
                const float Side=DuelRequests[N]==FDuelMove::Hurdle ?
                    (Movers[N?StopperSlot:RunnerIndex].Step<.5f ? 1.f : -1.f) : N ? (Screen.x<-.15f ? -1.f : 1.f) : SpinDirection;
                if(N && DuelRequests[N]==FDuelMove::HitStick)
                    M.BeginHit(DB,Carrier,Stick,FieldHeading(),Movers[StopperSlot].Yaw,Game.leverage(StopperSlot));
                else M.Begin(DuelRequests[N],Stick,N ? DB.v : Carrier.v,FieldHeading(),Movers[N?StopperSlot:RunnerIndex].Yaw,Side,
                    PassLab?Game.ability(N?StopperSlot:RunnerIndex).agility:95);
                if (PassCheck) UE_LOG(LogTemp,Display,TEXT("Pass move player=%d action=%d"),RunnerIndex,int(M.Kind));
                if (!N && M.Diving())
                {
                    M.SoloRise=PassLab && Physical.Socket>=0;
                    if (Route) M.Stretch=true;
                    else M.ReadLane(RB,DB);
                    if (OneCheck || OneFrames) UE_LOG(LogTemp,Display,TEXT("CarrierDive stretch=%d"),int(M.Stretch));
                }
                RepStarted=true;
                static const bool WindowMoves=FParse::Param(FCommandLine::Get(),TEXT("YardWindowTest"));
                if (OneCheck || OneFrames || WindowMoves)
                    UE_LOG(LogTemp,Display,TEXT("DuelMove actor=%d kind=%d axis=%.3f,%.3f plant=%d side=%.0f frame=%d yaw=%.1f"),N,int(M.Kind),M.Axis.x,M.Axis.y,M.Windup,M.SideSign,DrillTick,ViewYaw);
            }
        }
    };
    // During a route the two duel slots belong to the QB and receiver.
    // Keep the selected DB's move with them until they become the tackler.
    auto MoveCover=[&](int Slot,Yard::V Stick)
    {
        auto& Player=Game.m[Slot];
        const auto Request=DuelRequests[1];
        DuelRequests[1]=FDuelMove::Idle;
        if (Practice.phase==Yard::PassPractice::Ready || Player.down>0 || Game.block[Slot].other>=0 || (Physical.Tick>=0 && Physical.Actor[1]==Slot))
        {
            CoverMove={};
            return false;
        }
        if (Request && !Practice.ended && (!CoverMove.Kind || ((Request==FDuelMove::Dive || Request==FDuelMove::HitStick) && CoverMove.Chain())))
        {
            const float Side=Request==FDuelMove::Hurdle ? (Movers[Slot].Step<.5f?1.f:-1.f) :
                Screen.x<-.15f ? -1.f : 1.f;
            if(Request==FDuelMove::Dive && PlayCorner && !Practice.airborne && !PassDuel())
            {
                const auto ToQB=Game.m[0].p+Game.m[0].v*.14f-Player.p;
                if(Stick.length()<.2f || (ToQB.length()<4.5f && Yard::Drive::dot(Stick.unit(),ToQB.unit())>.6f))
                    Stick=ToQB.unit();
            }
            if(Request==FDuelMove::HitStick)
                CoverMove.BeginHit(Player,Game.m[PassDuel()?Game.carrier:0],Stick,FieldHeading(),Movers[Slot].Yaw,Game.leverage(Slot));
            else CoverMove.Begin(Request,Stick,Player.v,FieldHeading(),Movers[Slot].Yaw,Side);
        }
        if(CoverMove.Kind) CoverMove.Advance(Player,H,Stick);
        else
        {
            if(Practice.ended || Practice.phase==Yard::PassPractice::Miss)return false;
            const float Speed=Yard::defense(Slot)?CoverFor(Slot).speedFor(Game):Slot==0?6.7f:7.95f;
            Steer(Player,Stick,Speed,Keys || Stick.length()==0);
            Player.p=Player.p+Player.v*H;
        }
        Player.p.x=FMath::Clamp(Player.p.x,-Yard::Sideline,Yard::Sideline);
        Player.p.y=FMath::Clamp(Player.p.y,-Yard::BackLine,Yard::FieldLength+Yard::BackLine);
        return true;
    };
    if (Route)
    {
        using P=Yard::PassPractice;
        const auto Before=Practice.phase;
        const Yard::V Manual=Main;
        const Yard::V Secondary=MatchNet.Active()?RoomStick(true):Manual;
        // Selecting a teammate during flight must not steer the original
        // target too. Integrate only one stride for the alternate receiver.
        const bool Alternate=!PlayCorner && Before==P::Flight && Practice.airborne &&
            AirSelection>=0 && AirSelection!=Game.receiver;
        const int Backup=Alternate?AirSelection:0;
        const auto PreviousPoint=Game.m[Backup].p;
        const auto PreviousPace=Game.m[Backup].v;
        if(Alternate)Main={};
        if(Before==P::Ready && GameFlow && !PlayCorner && SlotMotion!=Practice.motionOffset)
        {
            // Advance the preview and alignment together, so snapping in the
            // middle of the motion preserves the actual launch position.
            const float MoveX=FMath::Clamp(SlotMotion-Practice.motionOffset,-5.2f*H,5.2f*H);
            Practice.motionOffset+=MoveX;
            Game.m[2].p=Practice.routeFor(2,0);
            Game.m[2].v={SlotMotion==Practice.motionOffset?0.f:MoveX/H,0};
            RoutePaint();
        }
        if(Before==P::Ready && GameFlow && (PlayCorner || MatchNet.Active()))
        {
            AlignDefender(Secondary,H);
            return;
        }
        if(PlayCorner || Backfield.exchange) Main={};
        if (!Practice.ended && (Before==P::Reading || (Before==P::Complete && !Practice.downOnCatch())))
            StartMoves({});
        auto& MoveNow=DuelMoves[0];
        const bool Pocket=Before==P::Reading || (Before==P::Flight && !Practice.airborne);
        if (Practice.ended && MoveNow.Diving())
        {
            MoveNow.Advance(Game.m[Game.carrier],H);
            Game.m[Game.carrier].v={};
        }
        else if (!Practice.ended && Pocket)
        {
            // Take two retreat steps, then set the feet to read the coverage.
            if(Practice.script>=0 && Yard::Calls::Off[Practice.script].action==Yard::Calls::Flicker && RelayStep==1)
                Move(RB,{0,1},4.9f,false);
            else if(Practice.script>=0 && !PlayCorner && Main.length()<.05f && Before==P::Reading && Game.clock<1.22f &&
                (Yard::Calls::Off[Practice.script].action==Yard::Calls::Boot || Yard::Calls::Off[Practice.script].action==Yard::Calls::Roll ||
                 Yard::Calls::Off[Practice.script].action==Yard::Calls::Fake))
            {
                const auto Action=Yard::Calls::Off[Practice.script].action;
                const float X=Action==Yard::Calls::Roll?1.f:Game.clock<.32f?-.68f:Action==Yard::Calls::Boot?1.f:0.f;
                Move(RB,Yard::V{X*Practice.side,Game.clock<.35f?-.55f:0.f},4.25f,false);
            }
            else if(PlayCorner && DrivePractice() && Before==P::Reading && RB.p.y>.65f && Game.clock<.85f)
                Move(RB,{0,-1},2.65f,false);
            else Move(RB,Main,Yard::Scrimmage::carrySpeed(6.6f),Keys || Main.length()==0);
            if (Before==P::Reading && (RB.p.y>Game.spot || MoveNow.Diving())) Game.committed=true;
        }
        else if (!Practice.ended && !Practice.loose) Steer(RB,{},6.6f,true);
        auto Bounds=[](Yard::Man& Body)
        {
            const auto Was=Body.p;
            Body.p.x=FMath::Clamp(Body.p.x,-Yard::Sideline,Yard::Sideline);
            Body.p.y=FMath::Clamp(Body.p.y,-Yard::EndZone+.35f,Yard::FieldLength+Yard::EndZone-.35f);
            if (Was.x!=Body.p.x) Body.v.x=0;
            if (Was.y!=Body.p.y) Body.v.y=0;
            return Was.x!=Body.p.x || Was.y!=Body.p.y;
        };
        const auto Entry=RB.v;
        const bool Outside=Bounds(RB);
        if(Before==P::Reading && !Practice.ended && !Outside)
        {
            if(MeshPlay(H))return;
            const bool Handed=Backfield.meshStep(Game,Practice.side,H);
            if(Handed || Game.committed)
            {
                LiveRun(Handed?Yard::Scrimmage::Back:0);
                return;
            }
        }
        if (Before==P::Reading && (MoveNow.Landed() || Outside))
        {
            Practice.ended=true;
            if(Outside){RepCall=Yard::Out;RB.v=Entry;}
            else RB.v={};
        }
        if (Before==P::Complete && !Practice.ended)
        {
            // Keep the same view orientation and the same two-axis steering
            // as running practice. Give a securing catch time to gather.
            const float Age=Practice.since;
            const bool Dive=Practice.downOnCatch();
            const float Gather=Practice.jumping()?FMath::Sqrt(2.f*Practice.jump/9.81f):0.f;
            if (MoveNow.Kind) Move(DB,Main,Yard::Scrimmage::carrySpeed(7.95f),Keys || Main.length()==0);
            else if (Dive || Age<Gather)
            {
                if (!Dive && Main.length()>.05f)
                {
                    const float Control=FMath::Lerp(.32f,1.f,Age/Gather);
                    const Yard::V Change=Main*Yard::Scrimmage::carrySpeed(7.95f)-DB.v;
                    DB.v=DB.v+Change.unit()*FMath::Min(Change.length(),H*26*Control);
                }
                else DB.v=DB.v*FMath::Exp(-H*(Dive?5.f:1.35f));
                DB.p=DB.p+DB.v*H;
            }
            else if (Main.length()<.05f && Age<(Practice.striding()?.52f:.14f))
                DB.p=DB.p+DB.v*H;
            else Move(DB,Main,Yard::Scrimmage::carrySpeed(7.95f),Keys || Main.length()==0);
            if (FMath::Abs(DB.p.x)>=Yard::Sideline || DB.p.y<=-Yard::BackLine || DB.p.y>=Yard::FieldLength || MoveNow.Landed() ||
                (Dive && Age>.40f))
            {
                DB.p.x=FMath::Clamp(DB.p.x,-Yard::Sideline,Yard::Sideline);
                DB.p.y=FMath::Clamp(DB.p.y,-Yard::BackLine,Yard::FieldLength+Yard::BackLine);
                if(FMath::Abs(DB.p.x)>=Yard::Sideline)RepCall=Yard::Out;
                else if(DB.p.y<Yard::FieldLength)DB.v={};
                else RepCall=Yard::Touchdown;
                Practice.ended=true;
            }
        }
        Bounds(DB);
        if (Practice.ended && Before==P::Reading) { Game.ball=RB.p; return; }
        if (PassImpact() && !Physical.Resumed && (Before==P::Reading || Before==P::Flight))
        {
            const auto Desire=((Practice.chasing?Practice.meet:Practice.path(Game.clock+.17f))-Game.m[Game.receiver].p).unit()*7.95f;
            const auto Delta=Desire-Physical.Intent;
            Physical.Intent=Physical.Intent+Delta.unit()*FMath::Min(Delta.length(),14.f*H);
        }
        if(Before==P::Flight && Practice.airborne && Practice.grid<0 &&
            !PassImpact() && Practice.intent==P::AutoCatch && !Practice.loose && Practice.left(Game)>.09f &&
            Practice.left(Game)<.29f && Practice.heightAt(Practice.catchTime)<.91f &&
            (Practice.meet-DB.p).length()<2.65f)
            Practice.choose(Game,P::LayoutCatch);
        if(Backfield.recoverySteps>0)--Backfield.recoverySteps;
        // The first wideout used to run a route while the old slot took the
        // pitch. Reserve him from the snap so the route solver cannot steer
        // him away from the QB or undo the mesh on the same tick.
        const bool Relay=Yard::Calls::relay(Practice.script) && RelayStep>=0;
        const auto ExchangeAction=Relay?Yard::Calls::Off[Practice.script].action:Yard::Calls::Drop;
        const bool WideMesh=Relay && ExchangeAction!=Yard::Calls::HalfPass && ExchangeAction!=Yard::Calls::Flicker;
        const int MeshRunner=!Relay?-1:!WideMesh?3:RelayStep==2?2:1;
        Practice.step(Game,H,Main,(PassImpact() && !Physical.Resumed) ||
            (Before==P::Reading && WideMesh && Game.receiver==1));
        if(Game.passing && Practice.airborne && Practice.loose)
        {
            for(int J : Yard::Scrimmage::Offense)if(PracticeActive(J))
                Backfield.attack(Game,Practice,J,H,J!=Game.receiver && !(Physical.Tick>=0 && Physical.Actor[0]==J));
        }
        else if(PassImpact() && Physical.Resumed)
        {
            // The receiver has regained a stride. Release the pair so the
            // corner can chase the throw again without waiting for the snap.
            const int Old=Physical.Actor[1];
            if(Physical.DefenderDown && Physical.Result.Body[1].Hip[2]<.66f)
            {
                Physical.Detach(Old);
                Game.m[Old].down=.55f;
            }
            Physical.ResetOne(Game.receiver,Backfield.nearest(Game,Game.receiver,DeepCorner.active),true);
            Backfield.recoverySteps=13;
        }
        Backfield.routes(Game,Practice,H,Physical.Tick>=0?Physical.Actor[0]:-1,MeshRunner);
        int Protected=0;
        if(Backfield.spread && Coverage.active && Before!=P::Ready)
        {
            for(int J : Yard::Scrimmage::PlayersOnField)
                if(Physical.Recovery[J].Active() || (Physical.Tick>=0 && (J==Physical.Actor[1] || J==Physical.Actor[0])))
                    Protected|=1<<J;
            if(Practice.loose)for(int J:{4,5,6,Yard::CenterSlot})Game.detach(J,.12f);
            else if(Before==P::Reading || Before==P::Flight)
            {
                if((PlayCorner || MatchNet.Active()) && (CoverMove.AirTick()>0 || CoverMove.Driving() || DuelRequests[1]==FDuelMove::HitStick || DuelRequests[1]==FDuelMove::Dive ||
                    DuelRequests[1]==FDuelMove::Hurdle) && Game.block[UserCorner].other<0)
                    Protected|=1<<UserCorner;
                if(GameFlow && Before==P::Reading && !Practice.ended && !Game.committed &&
                   !Backfield.exchange && !Backfield.fumbled && RunCall<0 && Game.carrier==0)
                {
                    const int Fallen=Backfield.tripProtection(Game,Protected,[](int Count){return FMath::RandRange(0,Count-1);});
                    if(Fallen>=0)
                    {
                        Protected|=1<<Fallen;
                        Physical.Detach(Fallen,51);
                    }
                }
                // After release, a free nose plays the ball through Cover.advance.
                // Do not also move him a second time in the pocket.
                Backfield.pocket(Game,H,Practice.airborne?11:(PlayCorner || MatchNet.Active())?UserCorner:-1,Protected,Practice.airborne,PlayCorner && DrivePractice() && !GameFlow);
                Backfield.protectMiddle(Game,H,Protected,Practice.airborne);
            }
        }
        for(int Index:Yard::Scrimmage::Defense)
        {
            auto* Cover=&CoverFor(Index);
            if(!Cover->active)continue;
            const bool Selected=(PlayCorner || MatchNet.Active()) && Cover->active && Cover->slot==UserCorner;
            const bool Assist=Selected && Practice.airborne && Cover->playIntent>0 && !CoverMove.Kind &&
                Secondary.length()<.18f && Game.block[Index].other<0;
            const bool Moving=Selected && !Assist && MoveCover(UserCorner,Secondary);
            if(Physical.Tick>=0 && Physical.Actor[1]==Cover->slot) continue;
            // A DB who actually charges into the box gives up his coverage
            // cushion. Observe the rush from movement, including manual rushes.
            const auto& Stop=Game.m[Index];
            if(GameFlow && Before==P::Reading && !Yard::Scrimmage::line(Index) &&
               Stop.p.y<Game.spot+1.f && Stop.v.y<-3.f && FMath::Abs(Stop.p.x-Game.m[0].p.x)<5.5f)
                SawRush=true;
            if(!Selected && Before==P::Reading && SchemeStep(Index,H))continue;
            // A committed rusher has to brake before turning upfield.
            // Preserve user control when switching onto that player.
            if(GameFlow && !Selected && Before==P::Flight && !Practice.loose &&
               (Yard::Calls::Def[DefenseCall].rush==Index || Index==ExtraBlitz || (DefenseCall==15 && Index==10)) &&
               !Physical.Recovery[Index].Active() && Stop.down<=0 && Stop.v.y<-2.f && Stop.p.y<Game.spot+1.f && Game.block[Index].other<0 &&
               Game.travel<Yard::PassPractice::Release+.18f)
            {
                auto& Rusher=Game.m[Index];
                Rusher.v=Rusher.v*FMath::Max(0.f,1.f-4.f*H);
                Rusher.p=Rusher.p+Rusher.v*H;
                continue;
            }
            if(Cover->active && Game.m[Cover->slot].down>0)
            {
                auto& Fallen=Game.m[Cover->slot];
                Fallen.down=FMath::Max(0.f,Fallen.down-H); Fallen.v={}; continue;
            }
            if(Backfield.spread && ((Yard::Scrimmage::line(Index) && !Practice.airborne) || Game.block[Index].other>=0) && !Practice.loose)
            {
                Cover->face=(Game.m[0].p-Game.m[Index].p).unit();
                continue;
            }
            Cover->advance(Game,Practice,H,Selected && !Assist?&Secondary:nullptr,Moving);
        }
        if(Backfield.spread && Pocket && !Practice.airborne && Coverage.active && !Practice.ended)
        {
            // Transfer a free rusher to the same live tackle path as a
            // scramble. A passer outside the pocket can still throw until
            // an unblocked defender arrives or the QB crosses the line.
            int FreeRusher=-1;
            float BestGap=1.85f;
            for(int J:Yard::Scrimmage::Defense)
            {
                if(!PracticeActive(J) || Game.block[J].other>=0 || Game.m[J].down>0 ||
                   (Physical.Recovery[J].Active() && !((PlayCorner || MatchNet.Active()) && J==UserCorner && CoverMove.AirTick()>0 &&
                    !Physical.Recovery[J].Ground && !Physical.Recovery[J].Released)) ||
                   ((PlayCorner || MatchNet.Active()) && J==UserCorner && CoverMove.Landed()))continue;
                const float Gap=(Game.m[J].p-Game.m[0].p).length();
                // Once the throwing arm is moving, require actual pad reach.
                // A near miss must leave the release intact.
                const bool Dive=(PlayCorner || MatchNet.Active()) && J==UserCorner && CoverMove.Diving() && CoverMove.AirTick()>0 &&
                    Yard::Drive::dot(CoverMove.Axis,(Game.m[0].p-Game.m[J].p).unit())>.52f;
                const float Reach=Dive?1.65f:Before==P::Reading?1.14f:.78f;
                if(Gap<BestGap && Gap<Reach)
                {
                    FreeRusher=J;BestGap=Gap;
                }
            }
            if(FreeRusher>=0)LiveRun(0,false,FreeRusher);
        }
        if(Alternate && Game.passing && Manual.length()>.01f && !AirMoves[Backup].Diving() &&
           !Physical.Recovery[Backup].Active() && Game.block[Backup].other<0 && Game.m[Backup].down<=0 &&
           !(Physical.Tick>=0 && (Backup==Physical.Actor[0] || Backup==Physical.Actor[1])))
        {
            auto& AlternatePlayer=Game.m[Backup];
            AlternatePlayer.p=PreviousPoint;AlternatePlayer.v=PreviousPace;
            Steer(AlternatePlayer,Manual,Backup==0?6.7f:7.95f,Keys!=0);
            AlternatePlayer.p=AlternatePlayer.p+AlternatePlayer.v*H;
            Bounds(AlternatePlayer);
        }
        StepAirDives(H);
        Game.ctrl=UserSlot();
        return;
    }
    auto Held=[&](FKey K){return Holding(K);};
    const bool Left=Held(EKeys::Left),Right=Held(EKeys::Right),UpArrow=Held(EKeys::Up),Down=Held(EKeys::Down);
    const bool Arrows=Left || Right || UpArrow || Down;
    Yard::V Second=Arrows ? Yard::V{float(Right-Left),float(UpArrow-Down)}.unit() :
        PadInput(EKeys::Gamepad_RightX,EKeys::Gamepad_RightY);
    if (InputCase>=41 && InputCase<=44)
    {
        if (!DrillTick)
        {
            RB.p.y=InputCase==41 ? Yard::FieldLength-4.05f : InputCase==42 ? Yard::FieldLength-4.9f : 40.f;
            DB.p={InputCase==43 ? 0.f : 6.f,44.f};
            if (InputCase==44) { DB.p={3.8f,50}; ControlSeat=0; }
        }
        Main=InputCase==44 ? Yard::V{0,1} : Yard::V{};
        Second={};
        if (DrillTick==13 && InputCase!=44) DuelRequests[0]=FDuelMove::Dive;
        if (DrillTick==34 && InputCase==44) DuelRequests[0]=FDuelMove::Hurdle;
    }
    else if (InputCase>=31 && InputCase<=40)
    {
        if (!DrillTick)
        {
            DB.p.x=InputCase==37 ? 6.f : 0.f;
            if (InputCase==35 && FParse::Param(FCommandLine::Get(),TEXT("PoseBench"))) DB.p.x=-1.22f;
        }
        Main=DrillTick>=8 ? Yard::V{0,1} : Yard::V{};
        Second=Main*(-1.f);
        if ((InputCase==31 || InputCase==36 || InputCase==37) && DrillTick==26)
            DuelRequests[1]=FDuelMove::Hurdle;
        if (InputCase==38 && DrillTick==27) DuelRequests[0]=FDuelMove::Hurdle;
        if (InputCase==39 && DrillTick==37) DuelRequests[0]=FDuelMove::Dive;
        if (InputCase==40) { Main={}; Second=DrillTick>=8 ? Yard::V{0,-.5f} : Yard::V{}; }
        if (InputCase!=34 && InputCase!=36 && InputCase!=40 && DrillTick==37) DuelRequests[1]=FDuelMove::Dive;
        if (InputCase==35 && DrillTick==42) DuelRequests[0]=FDuelMove::CutLeft;
    }
    else if (InputCase==29 || InputCase==30)
    {
        if (!DrillTick) DB.p.x=InputCase==30 ? 0.f : 6.f;
        Main=DrillTick>=8 ? Yard::V{0,1} : Yard::V{};
        Second=InputCase==30 && DrillTick>=8 ? Yard::V{0,-1} : Yard::V{};
        int JumpTick=31;
        FParse::Value(FCommandLine::Get(),TEXT("JumpTick="),JumpTick);
        if (DrillTick==JumpTick) DuelRequests[0]=FDuelMove::Hurdle;
        if (InputCase==30 && DrillTick==37) DuelRequests[1]=FDuelMove::Dive;
    }
    else if (InputCase>=22)
    {
        // Release the keys during a juke into a glancing hit. A stationary
        // defender and adjustable lane make the handback reproducible.
        float Lane=0;
        int When=83;
        FParse::Value(FCommandLine::Get(),TEXT("CutLane="),Lane);
        FParse::Value(FCommandLine::Get(),TEXT("CutTick="),When);
        if (!DrillTick)
        {
            if (FParse::Param(FCommandLine::Get(),TEXT("CutEdge"))) RB.p.x=-16.5f;
            DB.p.x=RB.p.x+Lane;
        }
        Main=DrillTick>12 && DrillTick<When ? Yard::V{0,1} : Yard::V{};
        Second={};
        if (DrillTick==When) DuelRequests[0]=FDuelMove::EKind(1+(InputCase-22)%3);
        if (InputCase>=25 && Physical.Recovering) Main={0,1};
        if (InputCase==28 && Physical.ClearTicks==12) DuelRequests[0]=FDuelMove::Spin;
    }
    else if (InputCase>=8)
    {
        // Isolated move checks, plus an approach into a live defender.
        const int Index=InputCase-8;
        Main=Second={};
        if (Index>=3 && Index<11)
            Main={FMath::Sin((Index-3)*PI/4),FMath::Cos((Index-3)*PI/4)};
        if (DrillTick==13 && Index<=11)
            DuelRequests[Index==11]=Index<3 ? FDuelMove::EKind(Index+1) : FDuelMove::Dive;
        if (DrillTick!=13) Main={};
        if (Index>=12)
        {
            if (Index==13 && DrillTick==0) DB.p.x=.18f;
            Main={0,1}; Second=Index==13 ? Yard::V{0,-1} : Yard::V{-.36f,-.93f};
            if (DrillTick==(Index==13?27:38)) DuelRequests[1]=FDuelMove::Dive;
        }
    }
    else if (InputCase && DrillTick>12)
    {
        Main=InputCase==2 ? Yard::V{-.35f,-.93f} : Yard::V{0,1};
        if (InputCase==2 && (OneCheck || OneFrames))
        {
            float Lane;
            if (FParse::Value(FCommandLine::Get(),TEXT("RunnerLane="),Lane))
            {
                if (DrillTick==13) DB.p.x=Lane;
                Main={0,-1};
                int DiveTick=-1;
                FParse::Value(FCommandLine::Get(),TEXT("RunnerDive="),DiveTick);
                if (DrillTick==DiveTick) DuelRequests[1]=FDuelMove::Dive;
            }
        }
        if (InputCase==3) Second={.65f,0};
        if (InputCase==4) Main={1,0};
        if (InputCase==5) Main=DrillTick<55 ? Yard::V{-.7f,.7f} : Yard::V{0,1};
        if (InputCase==6)
        {
            // Shoulder brush. Wider lanes pass cleanly with natural arm swing.
            Main={0,0}; Second=DrillTick<150 ? Yard::V{-.39f,-.9f} : Yard::V{1,0};
        }
        if (InputCase==7) Main=DrillTick<46 ? Yard::V{0,1} : Yard::V{.707f,.707f};
    }
    if(MatchNet.Active())
    {
        Second=RoomStick(true);
        const auto Distance=RB.p-Game.m[UserCorner].p;
        const auto& DefensePad=RoomPad(true);
        const bool CloseWrap=DefensePad.Down(EKeys::Gamepad_FaceButton_Bottom) && Distance.length()<2.15f;
        const bool Pursue=DefensePad.Down(EKeys::Gamepad_LeftShoulder) && Game.block[UserCorner].other<0;
        const bool HardHit=Game.powerSlot==UserCorner && Game.powerUntil>Game.clock;
        if((HardHit || Pursue || CloseWrap) && !Backfield.fumbled && Physical.Tick<0)
        {
            const auto Aim=(Distance+RB.v*.085f).unit();
            const bool Trailing=CloseWrap && Yard::Drive::dot(RB.v,Distance.unit())>2.5f;
            const float Pace=Trailing?1.f:CloseWrap?.78f:DefensePad.Down(EKeys::Gamepad_RightTrigger)?1.f:.83f;
            Second=HardHit?Aim:(Second*.28f+Aim*.72f).unit()*Pace;
        }
    }
    const bool OffBall=PassLab && (ControlSeat==1 || MatchNet.Active()) && CoverSlot()!=StopperSlot;
    if(PassLab && (ControlSeat==1 || MatchNet.Active()) && !OffBall && CoverMove.Kind)
    {
        if(Physical.Tick<0 && !DB.down) DuelMoves[1]=CoverMove;
        CoverMove={};
    }
    if(OffBall) MoveCover(CoverSlot(),MatchNet.Active()?Second:Main);
    StartMoves(Second);
    RepStarted|=Main.length()>.01f || (ControlSeat==2 && Second.length()>.01f);
    if (!RepStarted) return;
    RepTime+=H;
    Yard::V Runner=Main, Defender=ControlSeat==1 ? Main : Second;
    const auto Gap=DB.p-RB.p;
    if (((ControlSeat==0 && !MatchNet.Active()) || OffBall) && !DB.down && Game.block[StopperSlot].other<0 && (!PassLab || Coverage.active))
    {
        // Pursue a short lead point, closing directly once in reach.
        float Lead=FMath::Clamp((Gap.length()-1.2f)/13.f,0.f,.48f);
        if (DuelMoves[0].Hurdling() && DuelMoves[0].Frame>=7)
            Lead=FMath::Clamp((Gap.length()-.46f)/12.f,0.f,.40f);
        const bool ReadLane=PassLab && Backfield.spread && Gap.length()>2.6f && !DuelMoves[0].Hurdling();
        const auto ChasePoint=ReadLane ? Yard::Scrimmage::cutoff(RB,DB,HasPick()?7.95f:CoverFor(StopperSlot).speedFor(Game)+.32f,HasPick()?-1:1,!HasPick() && (StopperSlot==9 || StopperSlot==Yard::DeepSlot)) : RB.p+RB.v*Lead;
        Defender=(ChasePoint-DB.p).unit();
        // A tackle is a commitment to one intercept point. Project the
        // plant and early flight, then leave the runner free to beat it.
        auto& Pursuit=DuelMoves[1];
        if (Physical.Tick<0 && !Contest.Stunned() && Pursuit.Hurdling() && Pursuit.Frame==12 &&
            Gap.length()<5.5f && Gap.length()>2.f)
            Pursuit.Begin(FDuelMove::Dive,Defender,DB.v,180,Movers[StopperSlot].Yaw);
        bool Screened=false;
        if(PassLab)for(int J : Yard::Scrimmage::PlayersOnField)
            if(PracticeActive(J) && (Yard::offense(J))==(Yard::offense(RunnerSlot)) && Game.screensLane(J,StopperSlot))Screened=true;
        if (!Screened && Physical.Tick<0 && !Physical.ProneFrames && !Contest.Stunned() && !Pursuit.Kind)
        {
            auto Aim=Yard::tackleLine(RB,DB,.057f,PassLab && HasPick()?-1:1);
            if(PassLab && HasPick() && !Aim.length() && Gap.length()>1.15f && Gap.length()<3.5f)
            {
                // On a return, plant for the projected crossing, including
                // the brief interval while the user's view turns around.
                const auto Target=RB.p+RB.v*.23f-DB.p-DB.v*.055f;
                if(Target.length()<2.3f && Yard::Drive::dot(DB.v,Target.unit())>1.f)
                    Aim=Target.unit();
            }
            // Occasional AI jump attack, committed before the runner can cut.
            if (!DuelMoves[0].Hurdling() && !OneCheck && !OneFrames && !Contest.ChoseAttack && Gap.length()>=5.65f && Gap.length()<6.25f &&
                RB.v.length()>4 && DB.v.length()>4)
            {
                Contest.ChoseAttack=true;
                const int Play=FMath::RandRange(1,10);
                if (Play<=3) Pursuit.Begin(Play==1 ? FDuelMove::Hurdle : FDuelMove::Dive,Defender,DB.v,180,Movers[StopperSlot].Yaw);
            }
            else if (Aim.length()>.9f && !DuelMoves[0].Hurdling())
            {
                auto& Tackle=DuelMoves[1];
                Tackle.Begin(FDuelMove::Dive,Aim,DB.v,180,Movers[StopperSlot].Yaw);
                if(PassLab && HasPick()) UE_LOG(LogTemp,Display,TEXT("Interception dive actor=%d distance=%.2f"),StopperSlot,Gap.length());
                if (OneCheck || OneFrames)
                    UE_LOG(LogTemp,Display,TEXT("DuelCommit frame=%d distance=%.2f axis=%.3f,%.3f plant=%d"),
                        DrillTick,Gap.length(),Tackle.Axis.x,Tackle.Axis.y,Tackle.Windup);
            }
        }
    }
    if (ControlSeat==1)
    {
        // The runner attacks upfield, independent of the defender's camera.
        Runner=Yard::V{FMath::Clamp(-RB.p.x*.055f,-.35f,.35f),PassLab && HasPick()?-1.f:1.f}.unit();
        if(GameFlow && MatchClock.kickRun && HasPick() && Kicks.kind==Yard::SpecialTeams::Kickoff)
            Runner=Backfield.readReturn(Game);
        else if(GameFlow && RunCall>=0 && Practice.script>=0 && Practice.since<.65f && !HasPick())
            Runner=(Yard::V{Yard::Calls::lane(Practice.script)*Practice.side,Game.spot+1.5f}-RB.p).unit();
        if(Training.kind==Yard::TrainingSet::Stop)
            Runner=Yard::V{.43f*FMath::Sin(.8f*Training.rep+1.65f*RepTime)-RB.p.x*.055f,1.f}.unit();
        if(GameFlow && PlayCorner && RunnerSlot==0 && EscapeLane.y>RB.p.y+.5f && !HasPick())
            Runner=(EscapeLane-RB.p).unit();
        if (!RunnerAI.tick) ++DefenseReps;
        const auto Read=RunnerAI.step(RB,DB,DefenseReps,!DuelMoves[0].Kind && Physical.Tick<0,DuelMoves[1].AirTick()>0);
        if (Read.move!=Yard::RunnerRead::Run && !(PassLab && HasPick()))
        {
            const auto Kind=Read.move==Yard::RunnerRead::Hurdle ? FDuelMove::Hurdle : Read.move==Yard::RunnerRead::Spin ? FDuelMove::Spin :
                Read.side<0 ? FDuelMove::CutLeft : FDuelMove::CutRight;
            DuelMoves[0].Begin(Kind,Runner,RB.v,0,Movers[RunnerSlot].Yaw,Read.side,PassLab?Game.ability(RunnerSlot).agility:95);
            if (OneCheck || OneFrames)
                UE_LOG(LogTemp,Display,TEXT("RunnerMove frame=%d kind=%d side=%.0f seen=%d now=%d"),
                    DrillTick,int(Kind),Read.side,Read.seen,RunnerAI.tick-1);
        }
    }
    // Let a defender re-enter the chase after recovering. Keep tracking
    // through the balance window and the pose blend.
    if (Physical.Resumed && !Contest.Stunned())
    {
        const FVector Up=Crown[StopperSlot]-Landmarks[StopperSlot][14];
        const bool Balanced=Physical.Result.Body[1].Hip[2]>.83f && Up.Z>54 && Up.Size2D()<35;
        DefenderReady=Balanced ? DefenderReady+1 : 0;
        if (OneCheck && DrillTick%30==0)
            UE_LOG(LogTemp,Display,TEXT("DuelBalance ticks=%d up=%.1f lean=%.1f"),DefenderReady,Up.Z,Up.Size2D());
        DB.v={0,0};
        if (DefenderReady>=FPhysicalPair::PlayBalance+FPhysicalPair::PlayBlend || Physical.Tick>=600)
        {
            UE_LOG(LogTemp,Display,TEXT("DuelRejoin stable=%d"),DefenderReady);
            Physical.ProtectExit(Game.clock);
            Physical.ResetOne(RunnerSlot,StopperSlot);
            if (!BigHit.Active()) BigHit={};
            DefenderReady=0;
        }
    }
    if(Practice.script>=0 && RunCall>=0 && ControlSeat==0 && Runner.length()<.05f && Practice.since<.5f &&
       Physical.Tick<0 && !HasPick() && !Backfield.fumbled && Backfield.spills==0)
    {
        const float Lane=Yard::Calls::lane(Practice.script)*Practice.side;
        Runner=(Yard::V{Lane,Game.spot+.9f}-RB.p).unit();
        if(RunCall==5 && Practice.since<.14f)Runner=Yard::V{Practice.side,.5f}.unit();
    }
    const bool KeyRunner=ControlSeat!=1 && (Keys || Runner.length()==0);
    const bool KeyDefender=ControlSeat!=0 && ((ControlSeat==1 ? Keys!=0 : Arrows) || Defender.length()==0);
    if(GameFlow || Modern)
    {
        const bool Guarding=ProtectHeld && ControlSeat==0 && !DuelMoves[0].Kind && !RepCall && !Backfield.fumbled;
        if(StyleBeat>0 && (Guarding || !CanFlourish(Runner)))StyleBeat=0;
        StyleBeat=FMath::Max(0.f,StyleBeat-H);
        BallCover=FMath::FInterpConstantTo(BallCover,Guarding?1.f:0.f,H,6.5f);
    }
    const float RunSpeed=PassLab?Yard::Scrimmage::carrySpeed(RunnerSlot==0?6.65f:7.95f)*(1-.14f*BallCover-(StyleBeat>0?.1f:0.f)):6.6f;
    if (Physical.Tick<0 || Physical.Resumed)
    {
        // Carry route momentum through the gather, yielding immediately to input.
        if(PassLab && (Backfield.recoverySteps>0 || (Physical.Resumed &&
            Game.clock<Physical.Releases[StopperSlot].Until)) && !DuelMoves[0].Kind)
        {
            const auto Delta=Runner*RunSpeed-RB.v;
            RB.v=RB.v+Delta.unit()*FMath::Min(Delta.length(),H*16.f);
            RB.p=RB.p+RB.v*H;
        }
        else if (PassLab && !DuelMoves[0].Kind && Runner.length()<.05f &&
            Practice.since<(Practice.striding()?.52f:.14f))
            RB.p=RB.p+RB.v*H;
        else Move(RB,Runner,RunSpeed,KeyRunner);
    }
    else
    {
        // The motor receives a direction and a gradually rising pace limit.
        // The live runner's velocity stays measured from the physical hips.
        const float Age=Physical.Recovering ? Game.clock-Physical.ReleaseClock : 0.f;
        // Keep the initial stumble, then ease the speed cap up from the
        // measured hip pace. A light brush need not slow a sprint to a walk.
        const float Brace=FMath::Clamp(RB.v.length()*.73f,2.6f,RunSpeed*.77f);
        const float Limit=FMath::Lerp(Brace,RunSpeed,FMath::SmoothStep(0.f,.84f,Age));
        const auto Delta=Runner*Limit-Physical.Intent;
        const float Rate=Runner.length()<.05f ? 24.f : 14.f;
        Physical.Intent=Physical.Intent+Delta.unit()*FMath::Min(Delta.length(),H*Rate);
    }
    if (Physical.Tick<0 && !DB.down && Game.block[StopperSlot].other<0 && !Physical.ProneFrames && (!PassLab || Coverage.active))
        Move(DB,Defender,PassLab?(HasPick() ? (StopperSlot==0?6.7f:7.95f) :
            CoverFor(StopperSlot).speedFor(Game)+.32f):6.85f,KeyDefender);
    if (DuelMoves[0].Kind && !DuelMoves[0].Diving() && Physical.Tick<0)
    {
        if (DuelMoves[0].Frame==1) Contest.DodgeRolled=false;
        Contest.LastCut=DrillTick;
    }
    auto& Rush=DuelMoves[1];
    if (Rush.Diving() && Rush.Frame==1) Rush.Speed*=1.f+.48f*(Game.ability(StopperSlot).driveHit()-1.f);
    if (Physical.Tick<0 && Rush.Diving() && Rush.Frame==Rush.Windup)
    {
        Rush.Threat=FDuelContest::Intercept(Rush,RB,DB);
        const bool Script=OneCheck || OneFrames;
        if(!Script && OfferRun(RunnerSlot,StopperSlot,true))return;
        const bool Race=Script && Rush.Threat && Contest.Beat<0 && !BigHit.Active() &&
            (InputCase==32 || InputCase==33);
        UE_LOG(LogTemp,Display,TEXT("DiveLaunch speed=%.2f boost=%d eligible=%d race=%d"),Rush.Speed,int(Rush.Boosted),int(Rush.Threat),int(Race));
        if (Race)
        {
            Contest.StartRace(Game,RunnerSlot,StopperSlot);
            DuelMoves[0]=DuelMoves[1]=FDuelMove{};
            BalanceDebt=0;
        }
    }
}

Yard::V AYardHUD::ViewToField(Yard::V Stick) const
{
    const float Heading=FieldHeading();
    if (Heading==0) return Stick;
    if (FMath::Abs(Heading)==180) return Stick*(-1.f);
    const float Rad=FMath::DegreesToRadians(Heading);
    const float S=FMath::Sin(Rad), C=FMath::Cos(Rad);
    return {Stick.x*C+Stick.y*S,Stick.y*C-Stick.x*S};
}

void AYardHUD::UpdateDuelView(float Dt)
{
    Aiming=false;
    if(MatchNet.Active())return;
    if ((!DrillTick && !PlayCorner) || (!KickActive && ControlSeat==2)) return;
    const float Step=OneCheck || OneFrames ? 1.f/60 : FMath::Min(.067f,Dt);
    float X=0,Y=0;
    PlayerOwner->GetInputMouseDelta(X,Y);
    auto Stick=[&](FKey Key){
        if(FootballPad() && !KickActive && PassDuel() && !Backfield.fumbled &&
           !Holding(EKeys::Gamepad_LeftTrigger))return 0.f;
        const float Value=AxisValue(Key);
        return FMath::Abs(Value)>.19f ? Value : 0.f;
    };
    const float YawDelta=X*2.5f+Stick(EKeys::Gamepad_RightX)*235.f*Step;
    ViewYaw=FRotator::NormalizeAxis(ViewYaw+YawDelta);
    ViewPitch=FMath::Clamp(ViewPitch-Y*2.f-Stick(EKeys::Gamepad_RightY)*100.f*Step,9.f,77.f);
    Aiming=FMath::Abs(YawDelta)>.04f || FMath::Abs(Y)>.02f;
}

#include "FieldCamera.inl"

void AYardHUD::RepCamera(float Dt)
{
    const bool Passing=PassLab && !PassDuel();
    const FVector Run=Landmarks[Passing?0:Physical.Actor[0]][14], Stop=Landmarks[Passing?Game.receiver:Physical.Actor[1]][14];
    const FVector Gap=Stop-Run;
    const float Spread=FMath::Min(3200.f,float(Gap.Size2D()));
    const bool Defense=ControlSeat==1;
    // During a contested catch the DB wins possession before the return
    // state is set. Do not let the route-tracking camera fight the orbit.
    const bool CoverView=PassLab && !GameFlow && FieldDefense() && (MatchClock.kickRun || !HasPick()) && !(Contest.Special() && PickShot.slot>=0);
    if(CoverView && Practice.phase!=Yard::PassPractice::Ready)
    {
        // The ball and receiver can pass behind the user without rotating
        // the controls. SelectNearest starts a single, interruptible pan.
        if(Aiming) ChaseTurn=0;
        if(ChaseTurn>0)
        {
            ChaseTurn=FMath::Max(0.f,ChaseTurn-Dt);
            const float TargetYaw=ChaseYaw;
            ViewYaw=ReturnYaw+FMath::FindDeltaAngleDegrees(ReturnYaw,TargetYaw)*FMath::SmoothStep(0.f,.40f,.40f-ChaseTurn);
            if(ChaseTurn==0) ViewYaw=TargetYaw;
        }
    }
    const auto Direction=ViewToField({0,1});
    const FVector Forward(Direction.y,Direction.x,0);
    const float Facing=Direction.y;
    const FVector ViewCenter=PassLab ? Landmarks[GameFlow?Game.carrier:UserSlot()][14] : Defense ? Stop : Run;
    const FVector Other=Defense ? Run : Stop;
    float Pitch=FMath::DegreesToRadians(ViewPitch);
    // Camera-relative steering and dive aim share the same heading.
    const float Track=PassLab && Practice.airborne ? FMath::SmoothStep(Yard::PassPractice::Release,Practice.catchTime,Game.travel) : 0.f;
    // The physical tackle pair can be a long way from the user-controlled safety.
    FVector ToReceiver=(Passing?Stop:Run)-ViewCenter;
    if(CoverView && Game.passing && Practice.airborne && Game.ball.y>Game.m[Game.receiver].p.y)
    {
        const FVector ToBall(Game.ball.y*100-ViewCenter.X,Game.ball.x*100-ViewCenter.Y,0);
        ToReceiver=FMath::Lerp(ToReceiver,ToBall,.5);
    }
    const bool Wide=Passing && Backfield.spread && Practice.phase<=Yard::PassPractice::Flight;
    const FVector PocketFocus=Run+FVector(395,0,0);
    const FVector PassFocus=Wide?FMath::Lerp(PocketFocus,Stop,double(Track)):Run+(Stop-Run)*(.21+.79*Track);
    // Keep the selected defender visible even when playing a wide corner.
    const FVector DefensiveHub=ViewCenter+Forward*160.;
    const bool SetDefense=CoverView && Wide && Practice.phase==Yard::PassPractice::Ready;
    FVector Focus=SetDefense?DefensiveHub:CoverView ? ViewCenter+ToReceiver.GetClampedToMaxSize(920)*.28 :
        Passing ? PassFocus : ControlSeat==2 ? Run+Gap*.40 :
        ViewCenter+(Other-ViewCenter).GetClampedToMaxSize(460)*.27;
    const float CoverageRange=FMath::Min(2850.f,935.f+.59f*float(ToReceiver.Size2D())+.22f*float(FMath::Abs(ToReceiver.X)));
    float Range=SetDefense?1100.f:CoverView ? .5f*(Wide?FMath::Max(CoverageRange,1930.f-850.f*Track):CoverageRange) : PassLab ? (Passing?FMath::Lerp(Wide?1820.f+.30f*Spread:1210.f+.38f*Spread,925.f,Track):935.f) : ControlSeat==2 ? FMath::Max(735.f+.46f*Spread,.92f*Spread+240.f) :
        760.f+FMath::Min(380.f,Spread*.35f);
    float BaseFov=70;
    if(FieldView()!=FieldViews::Classic)FrameField(Dt,Forward,Focus,Range,Pitch,BaseFov);
    if(PassLab && !KickActive && (Practice.ended || Practice.phase==Yard::PassPractice::Miss) &&
       FieldView()!=FieldViews::All22 && FieldView()!=FieldViews::Broadcast)
    {
        // Retain the end of the play through the whistle, even though control
        // has already reverted to the next snap's quarterback.
        const bool Miss=Practice.phase==Yard::PassPractice::Miss && !HasPick();
        const auto Spot=Backfield.fumbled?Backfield.spill:Game.m[Game.carrier].p;
        Focus=FVector(Spot.y*100,Spot.x*100,94);
        if(Miss)
        {
            const auto Target=Game.m[Game.receiver].p;
            const auto Delta=Game.ball-Target;
            const auto End=Target+Delta.unit()*FMath::Min(2.2f,.55f*Delta.length());
            Focus=FVector(End.y*100,End.x*100,76);
        }
        Range=FieldView()==FieldViews::Wide?1620.f:FieldView()==FieldViews::Zoom?895.f:1140.f;
    }
    ViewNotice=FMath::Max(0.f,ViewNotice-Dt);
    const float Alpha=FieldRange<=0?1.f:1.f-FMath::Exp(-9.f*FMath::Clamp(Dt,.001f,.08f));
    FieldRange=FMath::Lerp(FieldRange,Range,Alpha);
    Tracked=FMath::Lerp(Tracked,Focus,Alpha);
    Tracked.Z=FMath::Clamp(Tracked.Z,65.,105.);
    const float Boom=FieldRange*FMath::Cos(Pitch);
    const FVector Eye=Tracked-Forward*Boom+
        FVector(0,0,FMath::Sqrt(FMath::Max(0.f,FieldRange*FieldRange-Boom*Boom)));
    const FVector Aim=FieldView()==FieldViews::Classic?Tracked+Forward*(90*FMath::Cos(Pitch)):Tracked;
    static const bool CheckMouse=FParse::Param(FCommandLine::Get(),TEXT("YardWindowTest"));
    if (CheckMouse && Aiming)
        UE_LOG(LogTemp,Display,TEXT("ViewOrbit yaw=%.2f pitch=%.2f"),ViewYaw,ViewPitch);
    if (OneCheck && DrillTick%30==1)
        UE_LOG(LogTemp,Display,TEXT("DuelView seat=%d facing=%.0f eye=%.1f def=%.1f keys=%d"),ControlSeat,Facing,Eye.X,Stop.X,int(MoveHeld));
    // Orbit on the near side so the carrier and tackler stay in frame.
    const float Weight=BigHit.Blend();
    const bool Paired=BigHit.Event==FHitStick::DropKick || BigHit.Event==FHitStick::Counter;
    const float Sweep=BigHit.Pan*((Paired?70:39)+(Paired?26:48)*FMath::SmoothStep(0.f,1.26f,BigHit.Age));
    const auto ShotForward=Forward.RotateAngleAxis(Sweep,FVector::UpVector);
    const bool Detail=BigHit.Event==FHitStick::Hyperextension;
    const FVector Center=Detail ? Landmarks[BigHit.JointActor][BigHit.JointIndex] : (Run+Stop)*.5+FVector(0,0,19);
    const FVector CloseEye=Center-ShotForward*(Detail?235.f:FMath::Clamp(375.f+Spread*.3f,397.f,640.f))+FVector(0,0,119);
    const float Rare=PassLab ? FMath::SmoothStep(0.f,.68f,Backfield.highlight)*
        FMath::SmoothStep(0.f,.39f,1.8f-Backfield.highlight) : 0.f;
    const auto CatchTarget=Rare>0 ? FMath::Lerp(Run,BallMesh->GetComponentLocation(),Backfield.fumbled?.92:.60) : Aim;
    const float Arc=Backfield.crowded?FMath::Lerp(-62.f,64.f,1.f-Backfield.highlight/1.8f):0.f;
    const auto CatchEye=CatchTarget-Forward.RotateAngleAxis(Arc,FVector::UpVector)*(Backfield.crowded?495.f:372.f)+FVector(0,0,134);
    const FVector Lens=FMath::Lerp(FMath::Lerp(Eye,CloseEye,Weight),CatchEye,Rare);
    const FVector Target=FMath::Lerp(FMath::Lerp(Aim,Center,Weight),CatchTarget,Rare);
    FVector ViewEye=Lens,ViewAim=Target;
    if(!Contest.Racing)SignatureCamera(ViewEye,ViewAim);
    if(PickShot.active())
    {
        // Use the rendered glove/ball, including DrawContact's substep. The
        // return carrier can be on the turf during a diving interception.
        const float InShot=PickShot.blend();
        const auto Mid=Landmarks[PickShot.slot][14];
        const auto Glove=BallMesh->GetComponentLocation();
        const auto CenterOfCatch=Mid+(Glove-Mid).GetClampedToMaxSize(150.)*PickShot.gloveWeight();
        const FVector PickForward=FRotator(0,ViewYaw,0).Vector();
        FVector ShotOffset=-PickForward*PickShot.distance()+FVector(0,0,PickShot.lift());
        // Raise the lens over a shoulder closing across the line of sight.
        double Lift=0;
        for(int J=0;J<Yard::lineupSize();++J)
        {
            if(J==PickShot.slot || !PracticeActive(J))continue;
            auto ToHelmet=Crown[J]-CenterOfCatch;
            const double Along=-(ToHelmet|PickForward)/PickShot.distance();
            if(Along<=0 || Along>=1.13)continue;
            const double Offset=(ToHelmet-ShotOffset*Along).Size2D();
            const double Obstruction=(1-FMath::SmoothStep(33.,94.,Offset))*FMath::SmoothStep(.05,.28,Along);
            Lift=FMath::Max(Lift,Obstruction*(ToHelmet.Z+36.-ShotOffset.Z*Along)/FMath::Max(.27,Along));
        }
        ShotOffset.Z+=FMath::Min(122.,Lift);
        // Blend radius and angle independently to avoid cutting through
        // the target when leaving the flight or entering a hit-stick shot.
        const auto From=ViewEye-ViewAim;
        const auto TurnToCatch=FQuat::FindBetweenNormals(From.GetSafeNormal(),ShotOffset.GetSafeNormal());
        const auto Turn=FQuat::Slerp(FQuat::Identity,TurnToCatch,InShot);
        ViewAim=FMath::Lerp(ViewAim,CenterOfCatch,InShot);
        ViewEye=ViewAim+Turn.RotateVector(From.GetSafeNormal())*FMath::Lerp(From.Size(),ShotOffset.Size(),InShot);
    }
    static const bool MaskCam=FParse::Param(FCommandLine::Get(),TEXT("MaskCheck"));
    if(PassFilm && MaskCam && SignatureTake==9 && Contest.Beat>=0)
    {
        const FVector Line(Contest.Line.y,Contest.Line.x,0);
        ViewAim=Crown[Contest.Actors[0]]+Line*18;
        ViewEye=ViewAim+Line.RotateAngleAxis(34,FVector::UpVector)*194+FVector(0,0,41);
    }
    if(SeriesCheck && FParse::Param(FCommandLine::Get(),TEXT("GaitReel")) && PassFrame>0 && PassFrame<=420)
    {
        const bool Profile=PassFrame<=210;
        const auto A=Game.m[Profile?1:3].p;
        ViewAim={A.y*100+44,A.x*100,97};
        ViewEye=ViewAim+(Profile?FVector(-85,410,49):FVector(-420,-265,117));
    }
    float FieldFov=FMath::Lerp(FMath::Lerp(BaseFov,58.f,Weight),58.f,PickShot.blend());
    if(Contest.Racing)
    {
        SignatureCamera(ViewEye,ViewAim);
        FieldFov=62;
    }
    else if(Personality.now.team())ScoreCamera(ViewEye,ViewAim,FieldFov,Dt);
    Follow->SetActorLocationAndRotation(ViewEye,(ViewAim-ViewEye).Rotation());
    Follow->GetCameraComponent()->SetFieldOfView(FieldFov);
#if !UE_BUILD_SHIPPING
    if(PassCheck && PickShot.active() && FParse::Param(FCommandLine::Get(),TEXT("PickShotCheck")) &&
        FParse::Param(FCommandLine::Get(),TEXT("unattended")))
    {
        const int ShotFrame=FMath::RoundToInt(PickShot.age*60.f);
        if(ShotFrame==11 || ShotFrame==24 || ShotFrame==41 || ShotFrame==61)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Pick-%d-%d.png"),PassFrame/218,ShotFrame),true,false);
    }
#endif
    static const bool TurfStudy=FParse::Param(FCommandLine::Get(),TEXT("TurfStudy"));
    if(TurfStudy && OneCheck && !PassLab)
    {
        // Stay on the point of contact as the tackler gets up. No gameplay camera changes.
        const FVector Spot(3500,-99,33);
        const FVector Look=FMath::Lerp(Run,Spot,FMath::SmoothStep(48.,84.,double(DrillTick)));
        const FVector DetailEye=Look+FVector(-246,264,276);
        Follow->SetActorLocationAndRotation(DetailEye,(Look-DetailEye).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(51);
    }
    // Alternate takes in the capture-only reel use a sideline camera.
    static const bool AllGrabs=FParse::Param(FCommandLine::Get(),TEXT("AllGrabs"));
    if (PassCheck && AllGrabs && Practice.receiverTrack()>=0 && PassFrame<=340*RushCatch::Window::Count)
    {
        const float Age=Game.passing?-Practice.left(Game):Practice.since;
        const int Take=(PassFrame-1)/340;
        const auto FacingDir=Practice.approach;
        const float ReviewAngle=Practice.side*(Practice.landsDown()?(Take%2?-68.f:63.f):Take%3==0?-26.f:Take%3==1?29.f:-38.f)+Age*18.f;
        const FVector Back=FVector(FacingDir.y,FacingDir.x,0).RotateAngleAxis(ReviewAngle,FVector::UpVector);
        const float Drop=Practice.landsDown()?FMath::SmoothStep(.03f,.46f,Age):0.f;
        const FVector Look(Game.m[Game.receiver].p.y*100,Game.m[Game.receiver].p.x*100,123-58*Drop);
        const FVector EyePoint=Look+Back*627+FVector(0,0,Take%4==0?8:Take%4==1?104:54);
        Follow->SetActorLocationAndRotation(EyePoint,(Look-EyePoint).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(54);
        if (Age>=-.66f && Age<=.799f)
            FScreenshotRequest::RequestScreenshot(false);
        if (!Game.passing && Practice.since==0)
            UE_LOG(LogTemp,Display,TEXT("CatchReview clip=%d frame=%d result=%d"),Practice.receiverTrack(),PassFrame-1,Practice.phase);
    }
    static const bool CatchReel=FParse::Param(FCommandLine::Get(),TEXT("CatchReel"));
    static const bool CoverReview=FParse::Param(FCommandLine::Get(),TEXT("CoverageReel"));
    if (PassFilm && CoverReview && PassFrame>340)
    {
        const FVector WR=Landmarks[1][14], CB=Landmarks[Yard::Cornerback::Slot][14];
        const FVector Middle=WR+(CB-WR).GetClampedToMaxSize(280.)*.48;
        const FVector DetailAim(Middle.X,Middle.Y,118);
        const float Angle=(PassFrame-1)/340==2 ? 1.f : -1.f;
        const FVector CameraPos=DetailAim+FVector(-248,Angle*610,115);
        Follow->SetActorLocationAndRotation(CameraPos,(DetailAim-CameraPos).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(56);
    }
    else if (PassFilm && CatchReel && FParse::Param(FCommandLine::Get(),TEXT("MotionCloseup")))
    {
        // Fixed camera per take for repeatable side-by-side renders.
        const bool Thrower=((PassFrame-1)/340)%2==0;
        const auto At=Game.m[Thrower?0:Game.receiver].p;
        const FVector ReviewFocus(At.y*100+(Thrower?15:0),At.x*100,Thrower?128:117);
        const FVector CameraPos=ReviewFocus+(Thrower?FVector(110,385,38):FVector(368,-214,50));
        Follow->SetActorLocationAndRotation(CameraPos,(ReviewFocus-CameraPos).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(57);
    }
    else if (PassFilm && CatchReel && ((PassFrame-1)/340)%2)
    {
        const FVector Receiver(Game.m[Game.receiver].p.y*100,Game.m[Game.receiver].p.x*100,115);
        const FVector CameraPos=Receiver+FVector(-277,-503,95);
        const FVector CenterOfPlay=Receiver+FVector(-30,0,0);
        Follow->SetActorLocationAndRotation(CameraPos,(CenterOfPlay-CameraPos).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(50);
    }
}

void AYardHUD::ContactEvents(bool Settled)
{
    const int RB=Physical.Actor[0], DB=Physical.Actor[1];
    auto& Run=Game.m[RB];
    if (Contest.Style==FDuelContest::Classic && Contest.Striking() && Contest.DefenderWins && Contest.Beat>=10)
    {
        const FVector Face=Crown[RB]+FVector(Contest.Line.y,Contest.Line.x,0)*16+FVector(0,0,-3);
        double Gap=0;
        for(int K=0;K<2;++K)
            Gap=FMath::Max(Gap,FVector::Distance((Landmarks[DB][16+K]+Landmarks[DB][18+K])*.5,Face));
        if ((Gap<=8.0) || Contest.Beat==FDuelContest::Impact)
        {
            Contest.Beat=FDuelContest::Impact+1;
            Run.v=Contest.Line*(-10.5f);
            Game.m[DB].v=Contest.Line*(-3.4f);
            Physical.Kick=true;
            AnimatePlayers(0.f);
            UE_LOG(LogTemp,Display,TEXT("KickContact frame=%d gap=%.2f tick=%d blend=%.2f/%.2f"),
                DrillTick,Gap,Physical.Tick,Physical.Weight,Physical.OtherWeight);
        }
    }
    if (Contest.SlamWon() && Contest.Beat==FDuelContest::Release)
    {
        StrikeStep();
        AnimatePlayers(0.f);
        UE_LOG(LogTemp,Display,TEXT("SlamContact frame=%d tick=%d blend=%.2f/%.2f"),DrillTick,Physical.Tick,Physical.Weight,Physical.OtherWeight);
    }
    if (OneHit && Physical.InjuredMask && !Game.injury)
    {
        Game.patient=(Physical.InjuredMask&2) ? DB : RB;
        Game.injury=2;
        UE_LOG(LogTemp,Display,TEXT("DuelInjury actor=%d frame=%d"),Game.patient,DrillTick);
    }
    if (Physical.Event && !Settled)
    {
        // The worker sends a surveyed impact or a joint identifier.
        const int Code=Physical.Event;
        if (Code>=100)
        {
            BigHit.JointActor=Code>=200?DB:RB; BigHit.JointIndex=Code%100;
        }
        const auto Kind=Code>=100 ? FHitStick::Hyperextension : FHitStick::EHighlight(Code);
        if (BigHit.Fire(Kind)) UE_LOG(LogTemp,Display,TEXT("Impact camera %s frame=%d"),BigHit.Label(),DrillTick);
    }
    const auto& Attempt=DuelMoves[1];
    if(PassLab && !RepCall && PassDuel() && Attempt.Diving() && Attempt.AirTick()==1)
        ++Physical.Trace.Dives;
    if (!RepCall && !Contest.DodgeRolled && DrillTick-Contest.LastCut<=38)
    {
        const auto Gap=Run.p-Game.m[DB].p;
        const bool Clean=Physical.Tick<0 && Attempt.Diving() && Attempt.Threat &&
            Attempt.Frame==Attempt.Windup+29 && Gap.length()>1.6f &&
            Gap.x*Attempt.Axis.x+Gap.y*Attempt.Axis.y<-.4f;
        if (Clean || Physical.HandEscape)
        {
            Contest.DodgeRolled=true;
            int Roll=FMath::RandRange(1,5);
            if (OneCheck) FParse::Value(FCommandLine::Get(),TEXT("DodgeRoll="),Roll);
            const bool Show=Roll==1 && BigHit.Fire(FHitStick::Cooked);
            UE_LOG(LogTemp,Display,TEXT("DodgeRoll frame=%d hand=%d roll=%d show=%d"),
                DrillTick,int(Physical.HandEscape),Roll,int(Show));
        }
    }
    if (BigHit.Observe(Physical.Tick,Physical.Result.Body[0].Center()))
    {
        Physical.HeavyMask|=1;
        UE_LOG(LogTemp,Display,TEXT("HitStick trigger frame=%d tick=%d speed=%.2f closing=%.2f"),
            DrillTick,Physical.Tick,BigHit.Speed,BigHit.Closing);
    }
    if (BigHit.Active() && !OneCheck && (!PassLab || Backfield.highlight<=0)) CaptureContact();
}

bool AYardHUD::StrikeStep()
{
    auto& RB=Game.m[Physical.Actor[0]];
    auto& DB=Game.m[Physical.Actor[1]];
    if(Contest.Style!=FDuelContest::Classic)return false;
    if (Contest.Striking() && Contest.Beat<Contest.ContactBeat())
    {
        Contest.Strike(RB,DB);
        // Begin the orbit just before contact so the strike reads in profile.
        if (Contest.Beat==Contest.ContactBeat()-6)
            BigHit.Fire(Contest.DefenderWins ? FHitStick::DropKick : FHitStick::Counter);
        return true;
    }
    if (Contest.Beat>=Contest.ContactBeat())
    {
        ++Contest.Beat;
        if (!Contest.DefenderWins && Contest.Beat==FDuelContest::Release+1)
        {
            RB.v=Contest.Line*3.f; DB.v=Contest.Line*4.7f;
            Physical.Slam=true;
            UE_LOG(LogTemp,Display,TEXT("Spinebuster release frame=%d height=%.1f"),DrillTick,Landmarks[Physical.Actor[1]][14].Z);
            return true;
        }
        if (Contest.Stunned()) { RB.v={}; Physical.Intent={}; return true; }
    }
    return false;
}

float AYardHUD::BallEdge(int Direction) const
{
    // The ball's support point along the field axis, including
    // rotation and scale. Only inspect vertices near the plane.
    const auto& BallTransform=BallMesh->GetComponentTransform();
    const FVector Center=BallTransform.GetLocation();
    float Edge=Direction>0 ? Center.X : Yard::FieldCm-Center.X;
    const float Origin=Edge;
    if (Edge>Yard::FieldCm-150)
    {
        const auto Projection=BallTransform.GetRotation().UnrotateVector(FVector::ForwardVector)*BallTransform.GetScale3D();
        for (int J=0;J<BallMesh->GetNumSections();++J)
            if (const auto* Section=BallMesh->GetProcMeshSection(J))
                for (const auto& Vertex:Section->ProcVertexBuffer)
                    Edge=FMath::Max(Edge,float(Origin+Direction*(Projection|Vertex.Position)));
    }
    return Edge;
}


void AYardHUD::RunOut(float Dt)
{
    auto& B=Backfield;
    B.afterWhistle+=Dt;
    if(B.fumbled && RepCall==Yard::Out)B.looseStep(Game,Dt);
    if(Personality.now.team())AdvanceParty(Dt);
    const bool Score=RepCall==Yard::Touchdown;
    const int Carrier=Game.carrier;
    const auto Spot=Game.m[Carrier].p;
    if(B.afterWhistle<=Dt)
    {
        const auto& T=Physical.Trace;
        const int Misses=FMath::Max(0,T.Dives-T.DiveHits);
        const bool Stop= (RepCall==Yard::Tackle || RepCall==Yard::Sack) && T.Active && T.Carrier==Carrier &&
                        (Physical.Grounded || Physical.Socket<0);
        const float After=T.Carrier==Carrier?Yard::yards(Spot.y-T.FirstY)*(HasPick()?-1.f:1.f):0.f;
        UE_LOG(LogTemp,Display,TEXT("Tackle report attempts=%d contacts=%d missedDives=%d broken=%d solo=%d assisted=%d yardsAfterContact=%.2f"),
            T.Contacts+Misses,T.Contacts,Misses,T.Breaks,int(Stop && !T.Help),int(Stop && T.Help),After);
    }
    Physical.Intent={};
    for(int I:Yard::Scrimmage::PlayersOnField)
    {
        if(!PracticeActive(I))continue;
        auto& M=Game.m[I];
        Game.detach(I,.2f);
        M.contact=FMath::Max(0.f,M.contact-Dt);
        M.down=FMath::Max(0.f,M.down-Dt);
        if(M.down>0 || Physical.Recovery[I].Active() || (Physical.Tick>=0 &&
           (I==Physical.Actor[1] || I==Physical.Helper || (I==Physical.Actor[0] && !Physical.Resumed))))continue;
        const int DuelRole=I==Physical.Actor[0]?0:I==Physical.Actor[1]?1:-1;
        if(DuelRole>=0 && DuelMoves[DuelRole].Kind){DuelMoves[DuelRole].Advance(M,Dt);continue;}
        if(Personality.now.team() && JoinParty(I,Dt))continue;
        const auto Gap=Spot-M.p;
        const bool FollowPlay= (RepCall==Yard::Tackle || RepCall==Yard::Sack) && (Yard::offense(I))!=(Yard::offense(Carrier)) && Gap.length()<4.8f &&
            B.afterWhistle<.43f && Yard::Drive::dot(M.v,Gap.unit())>.65f;
        if(Score && Yard::offense(I)!=Yard::offense(Carrier) && B.afterWhistle>.18f)
        {
            const float Side=M.p.x>Spot.x?1.f:-1.f;
            const float Back=Yard::offense(Carrier)?-1.f:1.f;
            B.approach(M,M.p+Yard::V{Side*(Gap.length()<5?2.2f:.58f),Back*2.4f},1.65f+.14f*(I%4),9.f,Dt);
        }
        else if(FollowPlay)
        {
            const float Pace=FMath::Min(M.v.length(),FMath::Max(0.f,Gap.length()-.81f)*2.6f);
            B.approach(M,Spot-Gap.unit()*.81f,Pace,16.f,Dt);
        }
        else
        {
            // Brake through a few short steps and settle into a walk.
            const float Decel=RepCall==Yard::Out?10.5f:Score && I==Carrier?5.3f:M.v.length()>2.15f?8.1f:3.35f;
            if(Score && I==Carrier && I==UserSlot() && B.afterWhistle<1.4f)
            {
                Yard::V Input{float(!!(MoveHeld&RightKey))-float(!!(MoveHeld&LeftKey)),
                                    float(!!(MoveHeld&ForwardKey))-float(!!(MoveHeld&BackKey))};
                if(!MoveHeld && PlayerOwner) Input={AxisValue(EKeys::Gamepad_LeftX),
                    AxisValue(EKeys::Gamepad_LeftY)};
                const auto Delta=ViewToField(Input.unit())*4.8f-M.v;
                if(Input.length()>.1f)M.v=M.v+Delta.unit()*FMath::Min(Delta.length(),Dt*13.f);
                else M.v=M.v.unit()*FMath::Max(0.f,M.v.length()-Decel*Dt);
            }
            else M.v=M.v.unit()*FMath::Max(0.f,M.v.length()-Decel*Dt);
            M.p=M.p+M.v*Dt;
        }
        const float Edge=Yard::EndZone-.65f;
        const float Y=FMath::Clamp(M.p.y,-Edge,Yard::FieldLength+Edge);
        if(Y!=M.p.y)M.v.y=0;
        M.p.y=Y;
    }
    if(PassCheck && B.afterWhistle>1.2f && B.afterWhistle<=1.2f+Dt)
        UE_LOG(LogTemp,Display,TEXT("Runout call=%d y=%.2f contacts=%d friendly=%d pile=%d"),
            RepCall,Game.m[Carrier].p.y,B.impacts,B.friendly,B.pile);
}
