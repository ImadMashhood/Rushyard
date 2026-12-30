#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("SwitchCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int F=0,Errors=0;
    ++F;
    auto Tap=[&](FKey K,int At,int Duration=1)
    {
        if(F==At || F==At+Duration)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,
            FInputDeviceId::CreateFromInternalId(0),K,F==At?IE_Pressed:IE_Released,F==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto CheckSlot=[&](int Expected,const TCHAR* Test)
    {
        const bool Ok=UserSlot()==Expected && Game.ctrl==Expected;
        if(!Ok)++Errors;
        UE_LOG(LogTemp,Display,TEXT("SwitchCheck %s %s expected=%d selected=%d ctrl=%d"),
            Ok?TEXT("PASS"):TEXT("FAIL"),Test,Expected,UserSlot(),Game.ctrl);
    };
    auto ResetSide=[&](bool Def)
    {
        CallingPlay=false;BreakTime=0;SetMenu(false);
        PlayCorner=Def;Downs={};UserCorner=9;Linebacker=false;CoverageMode=1;
        Practice.pattern=Yard::PassPractice::Go;Practice.side=1;
        PassReset(true);
    };
    if(F==12)
    {
        ResetSide(true);
        Game.m[7].p={0,Game.spot+.62f};
        Game.m[8].p={0,Game.spot+.41f};Game.m[8].down=2;
    }
    if(F==13 || F==14)
        PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            EKeys::Gamepad_RightX,IE_Axis,F==13?.85f:0.f,true,FPlatformTime::Cycles64()));
    Tap(EKeys::Tab,13);
    if(F==17)
    {
        CheckSlot(7,TEXT("presnap skip down"));
        if(FMath::Abs(ViewYaw)>=179)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("SwitchCheck FAIL pre-snap defense free camera"));
        }
        Game.m[13].p={-.35f,Game.spot+.5f};
    }
    Tap(EKeys::Gamepad_FaceButton_Right,18);
    if(F==22)CheckSlot(13,TEXT("pad nearest"));
    if(F==26)
    {
        ResetSide(true);Practice.snap(Game);Practice.fire(Game);
        Game.travel=Yard::PassPractice::Release;
        Practice.launch(Game,Game.m[0].p,1.8f);
        for(int J:Yard::Scrimmage::Defense)Game.m[J].p={float(J)-10,Game.spot+18.f};
        Game.m[8].p=Practice.meet;
        Game.m[7].p=Game.m[Game.receiver].p+Yard::V{.65f,0};
    }
    Tap(EKeys::Tab,27);
    if(F==30)CheckSlot(7,TEXT("closest to intended receiver"));
    Tap(EKeys::Gamepad_FaceButton_Right,31);
    if(F==34)CheckSlot(7,TEXT("retain closest defender"));
    if(F==36)
    {
        ResetSide(false);Practice.snap(Game);
        CoverFor(8).result=Yard::Cornerback::Interception;
        Game.m[8].p={0,Game.spot+23};
        Game.m[2].p={3,Game.spot+19};
        LiveRun(8,true);Backfield.chosen=1;
    }
    Tap(EKeys::Gamepad_FaceButton_Right,37);
    if(F==41)CheckSlot(2,TEXT("pick return"));
    if(F==46)
    {
        ResetSide(false);Practice.snap(Game);LiveRun(3);
        Backfield.drop({4,Game.spot+14},1.1f,{},1.f);
        Game.m[2].p={4,Game.spot+12};Game.m[6].p={1,Game.spot+11};
        LooseSelection=2;
    }
    Tap(EKeys::Tab,47);
    if(F==51)CheckSlot(6,TEXT("fumble chase"));
    auto TestCamera=[&](bool Ok,const TCHAR* Test)
    {
        if(!Ok)++Errors;
        UE_LOG(LogTemp,Display,TEXT("SwitchCheck %s %s yaw=%.1f"),Ok?TEXT("PASS"):TEXT("FAIL"),Test,ViewYaw);
    };
    if(F==56)
    {
        ResetSide(true);Practice.snap(Game);
        Game.m[1].p={0,Game.spot+32};
        Game.m[9].p={1,Game.spot+5};
        for(int J:Yard::Scrimmage::Defense)if(J!=9) Game.m[J].p={float(J)-8,Game.spot-12};
        LiveRun(1);Practice.releaseGrade=83;
    }
    if(F==65)TestCamera(!ChaseView && FMath::Abs(ViewYaw)<.1f,TEXT("fixed angle after catch"));
    Tap(EKeys::Tab,66);
    if(F==93)TestCamera(!ChaseView && ChaseTurn<=0 && FMath::Abs(ViewYaw)<.1f,TEXT("keep downfield orientation on switch"));
    if(F==94)
    {
        ResetSide(true);Practice.snap(Game);LiveRun(3);
        Game.m[3].p={0,Game.spot+28};
    }
    Tap(EKeys::Gamepad_FaceButton_Right,95);
    if(F==101)TestCamera(!ChaseView && FMath::Abs(ViewYaw)<.1f,TEXT("normal handoff holds angle"));
    // Exercise real input edges through the field dispatcher, with a clean
    // play for each press. A wrong phase can fire two actions on one button.
    using Play=Yard::PassPractice;
    const FKey Face[]={EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_RightShoulder};
    for(int I=0;I<4;++I)
    {
        const int At=104+I*9;
        if(F==At){ResetSide(false);Practice.snap(Game);}
        Tap(Face[I],At+2);
        if(F==At+5)TestCamera(Practice.phase==Play::Flight && Game.receiver==FieldPad::Slot[I] &&
            !DuelMoves[0].Kind && !Practice.landsDown(),TEXT("single-button pass without running move"));
    }
    auto Run=[&](bool Def)
    {
        ResetSide(Def);Practice.snap(Game);LiveRun(3);
        Game.m[3].p.y=Game.spot+18;
    };
    if(F==141)Run(false);
    Tap(EKeys::Gamepad_FaceButton_Right,143);
    if(F==146)TestCamera(DuelMoves[0].Spinning() && StyleBeat<=0,TEXT("B spins after possession"));
    if(F==149)Run(false);
    Tap(EKeys::Gamepad_FaceButton_Top,151);
    if(F==154)TestCamera(DuelMoves[0].Hurdling(),TEXT("Y hurdle"));
    if(F==157)Run(false);
    Tap(EKeys::Gamepad_FaceButton_Left,159);
    if(F==162)TestCamera(DuelMoves[0].Diving(),TEXT("X dive"));
    if(F==165)Run(false);
    Tap(EKeys::Gamepad_RightShoulder,167,4);
    if(F==170)TestCamera(ProtectHeld && BallCover>0 && !DuelMoves[0].Kind,TEXT("RB guard without dive"));
    if(F==173){ResetSide(false);Practice.snap(Game);}
    Tap(EKeys::Gamepad_RightTrigger,175);
    if(F==178)TestCamera(!Backfield.exchange && Practice.phase==Play::Reading,TEXT("RT leaves QB in pocket"));
    Tap(EKeys::Gamepad_RightThumbstick,180);
    if(F==183)TestCamera(Practice.discard && Practice.phase==Play::Flight,TEXT("RS throwaway"));
    auto Flight=[&](bool Def)
    {
        ResetSide(Def);Practice.snap(Game);Practice.fire(Game);
        Game.travel=Play::Release;
        Practice.launch(Game,Game.m[0].p,1.8f);
    };
    if(F==186)Flight(true);
    Tap(EKeys::Gamepad_FaceButton_Left,188);
    if(F==191)TestCamera(CoverFor(UserCorner).playIntent<0 && !CoverMove.Diving(),TEXT("X swat without dive"));
    if(F==195)Flight(true);
    Tap(EKeys::Gamepad_FaceButton_Top,197);
    if(F==200)TestCamera(CoverFor(UserCorner).playIntent>0 && CoverFor(UserCorner).two && !CoverMove.Diving() && !AirMoves[UserCorner].Diving(),TEXT("Y two-hand pick without dive"));
    if(F==203)Flight(false);
    Tap(EKeys::Gamepad_FaceButton_Top,205);
    if(F==208)TestCamera(Practice.jumping(),TEXT("Y aggressive catch"));
    if(F==211)Run(true);
    Tap(EKeys::Gamepad_FaceButton_Left,213);
    if(F==216)TestCamera(CoverMove.Diving() || DuelMoves[1].Diving(),TEXT("X dive on pursuit"));
    if(F==219)Run(false);
    Tap(EKeys::Gamepad_FaceButton_Bottom,221);
    if(F==224)TestCamera(Game.shove>0,TEXT("A stiff arm on run"));
    if(F==227)Run(false);
    auto Axis=[&](FKey K,float Value)
    {
        PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            K,IE_Axis,Value,true,FPlatformTime::Cycles64()));
    };
    if(F>=230 && F<=233)Axis(EKeys::Gamepad_RightX,F==230?.95f:0.f);
    if(F==234)TestCamera(DuelMoves[0].Kind==FDuelMove::CutRight && FMath::Abs(ViewYaw)<.5f,TEXT("RS juke without camera drift"));
    if(F==237){ResetSide(false);Practice.snap(Game);}
    Tap(EKeys::Gamepad_LeftShoulder,239,6);
    Tap(EKeys::Gamepad_FaceButton_Left,241);
    if(F==244)TestCamera(Practice.highPass && Practice.phase==Play::Flight,TEXT("LB high throw"));
    if(F==247)Flight(false);
    Tap(EKeys::Gamepad_FaceButton_Left,249);
    if(F==252)TestCamera(Practice.striding(),TEXT("X catch in stride"));
    if(F==255)Flight(false);
    Tap(EKeys::Gamepad_FaceButton_Bottom,257);
    if(F==260)TestCamera(Practice.requestedForm==RushCatch::Window::Gather,TEXT("A possession catch"));
    if(F==263){ResetSide(false);Practice.snap(Game);}
    Tap(EKeys::Gamepad_FaceButton_Bottom,265);
    if(F==268)TestCamera(Backfield.exchange || Game.carrier==3,TEXT("A optional handoff"));
    if(F==271){PadLayout=1;ResetSide(false);Practice.snap(Game);}
    Tap(EKeys::Gamepad_LeftTrigger,273,7);
    Tap(EKeys::Gamepad_FaceButton_Top,275);
    if(F==278)TestCamera(Practice.phase==Play::Flight && Game.receiver==3,TEXT("classic LT+Y back"));
    // The original dive spawn is now the snapping center's position.
    // Test his pickup first. Then isolate the open-lane dive with him outside.
    if(F==279)
    {
        PadLayout=0;ResetSide(true);Practice.snap(Game);Backfield.autoRelease=8.f;
        Game.m[UserCorner].p=Game.m[0].p+Yard::V{.1f,3.4f};
        Game.m[UserCorner].v={0,-5.8f};
    }
    if(F==281)TestCamera(Game.block[6].other==UserCorner,TEXT("center stops an inside blitz"));
    if(F==282)
    {
        PadLayout=0;ResetSide(true);Practice.snap(Game);
        Backfield.autoRelease=8.f;
        Game.m[6].p.x=-2.5f;
        Game.m[UserCorner].p=Game.m[0].p+Yard::V{.1f,2.85f};
        Game.m[UserCorner].v={0,-5.8f};
    }
    Tap(EKeys::Gamepad_FaceButton_Left,283);
    if(F==286)TestCamera(CoverMove.Diving() || DuelMoves[1].Diving(),TEXT("X starts pocket dive"));
    if(F==305)TestCamera(Backfield.sackEligible && Game.carrier==0 && Physical.Actor[1]==UserCorner,TEXT("dive reaches passer"));
    if(F==308)
    {
        ResetSide(true);Practice.snap(Game);
        Backfield.autoRelease=8.f;
        auto& WR=Game.m[Game.receiver];
        WR.v={0,7.9f};Game.m[8].p=WR.p+Yard::V{0,.54f};Game.m[8].v={0,-6.8f};
    }
    if(F==319)TestCamera(Game.m[Game.receiver].down<=0 && !Physical.Recovery[Game.receiver].Active() &&
        !PassImpact(),TEXT("upright through route contact"));
    if(F==323 || F==338)
    {
        ResetSide(true);Practice.snap(Game);
        Backfield.autoRelease=8.f;
        Game.m[UserCorner].p=Game.m[0].p+Yard::V{.05f,1.68f};
        Game.m[UserCorner].v={0,F==323?-6.4f:0.f};
    }
    Tap(EKeys::Gamepad_FaceButton_Left,324);
    Tap(EKeys::Gamepad_FaceButton_Left,339);
    if(F==327 || F==342)
    {
        const auto& Hit=CoverMove.Driving()?CoverMove:DuelMoves[1];
        TestCamera(Hit.Driving() && Hit.PowerHit()==(F==327),
            F==327?TEXT("X running shoulder drive"):TEXT("X planted wrap"));
    }
    if(F==354)
    {
        UE_LOG(LogTemp,Display,TEXT("SwitchCheck complete failures=%d"),Errors);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
