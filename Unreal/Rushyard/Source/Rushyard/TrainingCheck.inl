#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("TrainingCheck")) &&
    FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    using Session=Yard::TrainingSet;
    static int F=0,Errors=0;
    ++F;
    auto Tap=[&](FKey Key,int At)
    {
        if(F==At || F==At+1)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            Key,F==At?IE_Pressed:IE_Released,F==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Test=[&](bool OK,const TCHAR* Label)
    {
        if(!OK)++Errors;
        UE_LOG(LogTemp,Display,TEXT("TrainingCheck %s %s frame=%d"),OK?TEXT("PASS"):TEXT("FAIL"),Label,F);
    };
    auto Shot=[&](const TCHAR* Label)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))FScreenshotRequest::RequestScreenshot(FString(Label)+TEXT(".png"),true,false);
    };
    const FKey A=EKeys::Gamepad_FaceButton_Bottom,Down=EKeys::Gamepad_DPad_Down;
    Tap(Down,10);Tap(Down,13);Tap(A,16);
    if(F==24){Test(Overlay==EOverlay::Drills,TEXT("training menu"));Shot(TEXT("Drills"));}
    Tap(A,28);
    if(F==45)
    {
        int Count=0;
        for(int J:Yard::Scrimmage::PlayersOnField)Count+=PracticeActive(J);
        Test(Training.kind==Session::Run && Training.stage==Session::Countdown && Count==6 &&
            Game.carrier==3 && UserSlot()==3,TEXT("five zones and one runner"));
        Shot(TEXT("Countdown"));
    }
    if(F==213)Test(Training.stage==Session::LiveRep && Training.rep==1,TEXT("automatic start"));
    if(F==249)Shot(TEXT("Live"));
    for(int I=0;I<10;++I)
    {
        const int Start=260+I*4;
        if(F==Start)
        {
            Test(Training.rep==I+1,TEXT("next rep"));
            Training.time=0;
        }
        if(F==Start+1){RepCall=Yard::Touchdown;Practice.ended=true;}
        if(F==Start+2)Training.time=0;
    }
    if(F==304)
    {
        Test(Training.stage==Session::Results && Training.successes==10 && Training.points==3000,TEXT("ten touchdowns"));
        Shot(TEXT("Results"));
    }
    Tap(EKeys::Gamepad_FaceButton_Right,310);Tap(EKeys::Gamepad_DPad_Right,313);Tap(A,316);
    if(F==326)
    {
        Test(Training.kind==Session::Stop && PlayCorner && UserSlot()==8 && Physical.Actor[1]==8,TEXT("defensive start"));
        Training.time=0;
    }
    if(F==366)
    {
        Test(Game.m[3].p.y>Game.spot+1,TEXT("CPU run"));
        Shot(TEXT("Defense"));
    }
    if(F==370){Game.m[8].down=1;RepCall=Yard::Tackle;Practice.ended=true;}
    if(F==373)Test(Training.points==200,TEXT("user tackle"));
    Tap(EKeys::Escape,377);Tap(Down,380);Tap(A,383);
    Tap(Down,386);Tap(Down,389);Tap(A,392);Tap(Down,395);Tap(A,398);
    if(F==408)
    {
        Test(Training.kind==Session::Pass && CallingPlay && !PlayCorner,TEXT("passing playbook"));
        Shot(TEXT("Playbook"));
    }
    Tap(EKeys::Gamepad_LeftShoulder,410);Tap(A,414);Tap(A,423);
    if(F==431)Test(Practice.script==24 && RunCall<0 && !Gathering() && PracticeActive(4) && PracticeActive(5) && PracticeActive(11),TEXT("pass with linemen"));
    Tap(A,433);
    if(F==450)
    {
        Test(Practice.phase!=Yard::PassPractice::Ready,TEXT("snap"));
        Practice.phase=Yard::PassPractice::Complete;Practice.releaseGrade=87;
        Game.carrier=Game.receiver=1;Game.m[8].p=Game.m[1].p;Practice.ended=true;
    }
    if(F==454)
    {
        Test(Training.points==250 && Training.successes==1,TEXT("covered completion"));
        Training.time=0;
    }
    if(F==460)
    {
        Test(CallingPlay && Training.rep==2,TEXT("another play"));
        UE_LOG(LogTemp,Display,TEXT("TrainingCheck complete failures=%d"),Errors);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
