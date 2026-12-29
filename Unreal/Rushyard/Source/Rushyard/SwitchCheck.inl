#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("SwitchCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int F=0,Errors=0;
    ++F;
    auto Tap=[&](FKey K,int At)
    {
        if(F==At || F==At+1)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,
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
    Tap(EKeys::Gamepad_RightThumbstick,18);
    if(F==22)CheckSlot(13,TEXT("pad nearest"));
    if(F==26)
    {
        ResetSide(true);Practice.snap(Game);Practice.fire(Game);
        Game.travel=Yard::PassPractice::Release;
        Practice.launch(Game,Game.m[0].p,1.8f);
        for(int J:Yard::Scrimmage::Defense)Game.m[J].p={float(J)-10,Game.spot+18.f};
        Game.m[7].p=Practice.meet+Yard::V{.42f,0};
    }
    Tap(EKeys::Tab,27);
    if(F==31)CheckSlot(7,TEXT("projected arrival"));
    if(F==36)
    {
        ResetSide(false);Practice.snap(Game);
        CoverFor(8).result=Yard::Cornerback::Interception;
        Game.m[8].p={0,Game.spot+23};
        Game.m[2].p={3,Game.spot+19};
        LiveRun(8,true);Backfield.chosen=1;
    }
    Tap(EKeys::Gamepad_RightThumbstick,37);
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
    if(F==65)TestCamera(!ChaseView && FMath::Abs(ViewYaw)==180,TEXT("fixed angle after catch"));
    Tap(EKeys::Tab,66);
    if(F==93)TestCamera(ChaseView && ChaseTurn<=0 && FMath::Abs(ViewYaw)<25,TEXT("pursuit pan only after switch"));
    if(F==94)
    {
        ResetSide(true);Practice.snap(Game);LiveRun(3);
        Game.m[3].p={0,Game.spot+28};
    }
    Tap(EKeys::Gamepad_RightThumbstick,95);
    if(F==101)TestCamera(!ChaseView && FMath::Abs(ViewYaw)==180,TEXT("normal handoff holds angle"));
    if(F==102)
    {
        UE_LOG(LogTemp,Display,TEXT("SwitchCheck complete failures=%d"),Errors);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
