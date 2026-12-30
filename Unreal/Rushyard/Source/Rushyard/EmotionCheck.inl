#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("EmotionCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int Frame=0,Failures=0;
    ++Frame;
    const bool Pictures=!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    const bool Movie=Pictures && FParse::Param(FCommandLine::Get(),TEXT("EmotionFilm"));
    const int Off=MatchClock.openingReceiver;
    const auto Test=[&](bool Ok,const TCHAR* Name)
    {
        if(!Ok)++Failures;
        UE_LOG(LogTemp,Display,TEXT("EmotionCheck %s frame=%d %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Frame,Name);
    };
    auto Key=[&](FKey Id,int Begin,int End)
    {
        if(Frame==Begin || Frame==End)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,
            FInputDeviceId::CreateFromInternalId(0),Id,Frame==Begin?IE_Pressed:IE_Released,Frame==Begin?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Place=[&](int Friends,float At)
    {
        LocalClub=Off;MatchClock.screen=Yard::MatchRules::Field;MatchClock.kickRun=MatchClock.tryPlay=false;
        PutUnit(Off,At-1,true);CallingPlay=false;BreakTime=0;SetMenu(false);Practice.snap(Game);
        int N=0;
        for(int J=0;J<Yard::lineupSize();++J)
        {
            auto& A=Game.m[J];A.v={};A.down=A.contact=0;
            A.p={float(J-7)*1.3f,At-23};
            if(J!=3 && Yard::offense(J) && N<Friends)
            {
                A.p={float((N%2?-1:1)*(2+N/2)),At-2-N*.47f};++N;
            }
        }
        Game.m[3].p={0,At};Game.m[3].v={0,6.45f};LiveRun(3);
    };
    auto& S=Personality.now;
    if(Frame==1)Place(0,Yard::FieldLength-14.5f);
    Key(EKeys::L,19,20);
    if(Frame==29)
    {
        UE_LOG(LogTemp,Display,TEXT("Gesture run v=%.2f style=%.3f id=%d"),Game.m[3].v.length(),StyleBeat,S.trick);
        Test(StyleBeat>0 && S.trick>=0,TEXT("style input during a carry"));
        Test(!CanFlourish({0,-1}),TEXT("hard cut cancellation"));
        Game.m[3].contact=.05f;
    }
    if(Frame==31)Test(StyleBeat<=0,TEXT("contact interrupts flourish"));
    Key((FootballPad() || SwapPad())?EKeys::Gamepad_LeftShoulder:EKeys::Gamepad_FaceButton_Right,40,41);
    if(Frame==46)Test(StyleBeat>0,TEXT("pad flourish"));
    if(Frame==195)Test(RepCall==Yard::Touchdown && S.team() && S.move<5,TEXT("run through goal line triggers solo"));
    if(Frame==277)Test(S.locked && CutLive && S.cast[3].role==0,TEXT("score camera and motion"));
    Key(EKeys::SpaceBar,316,317);
    if(Frame==324)Test(MatchClock.screen==Yard::MatchRules::Conversion,TEXT("skip to conversion"));
    // Isolate every lens, the two sides of the field and the join timing.
    if(Frame>=330 && Frame<2230)
    {
        const int Take=(Frame-330)/380;
        const int T=(Frame-330)%380;
        if(!T)
        {
            Place(Take==1?0:Take==2?1:5,Yard::FieldLength+.04f);
            const float X=Take==0?Yard::Sideline-.6f:Take==3?-Yard::Sideline+.8f:0;
            for(int J=0;J<Yard::lineupSize();++J) if(Yard::offense(J))
                Game.m[J].p.x=FMath::Clamp(X+Game.m[J].p.x,-Yard::Sideline+.15f,Yard::Sideline-.15f);
            RepCall=Yard::Touchdown;Practice.ended=true;
            // Re-draw for forced coverage of a requested family in this test only.
            Personality.lastGroup=-1;SpotPlay();
            for(int Retry=0;Retry<10 && S.count<(Take==1?1:Take==2?2:4);++Retry)BeginReactions(false);
            S.shot=Take;
            S.move=Take==1?2:Take==2?6:Take==3?8:9;
        }
        if(T==154)
        {
            UE_LOG(LogTemp,Display,TEXT("EmotionCheck view=%d cast=%d age=%.3f start=%.3f head=%.1f"),Take,S.count,S.age,S.start,Crown[3].Z);
            Test(CutLive && S.locked && !CutEye.ContainsNaN() && CutEye.Z>20 && (CutEye-CutAim).Size()>120,TEXT("valid shot"));
            Test(Take==1?S.count==1:Take==2?S.count==2:S.count>=4,TEXT("arrivals from actual positions"));
            Test(S.cast[7].reaction>=25 && S.cast[1].reaction<25,TEXT("opposing emotions"));
        }
        if(T==352)Test(Game.m[3].v.length()>.3f,TEXT("peel toward huddle"));
        if(T==377)Test(MatchClock.screen==Yard::MatchRules::Conversion,TEXT("automatic conversion"));
    }
    if(Frame==2230)
    {
        Place(3,55);RepCall=Yard::Tackle;Practice.ended=true;SpotPlay();
        Test(S.cast[3].reaction<25 && S.cast[8].reaction>=25,TEXT("offense celebrates even a short gain"));
    }
    if(Frame==2234)
    {
        Place(3,55);Game.m[3].p.y=53;RepCall=Yard::Tackle;Practice.ended=true;Game.m[3].down=.85f;SpotPlay();
    }
    if(Frame==2260)Test(!S.team() && Movers[3].ReactAge<=0 && S.cast[3].reaction>=25,TEXT("grounded athlete waits"));
    if(Frame==2370)
    {
        Test(!S.team() && !CutLive && S.cast[8].reaction<25,TEXT("defense celebrates lost yardage"));
        Place(0,Yard::FieldLength-28.f);
    }
    Key(EKeys::Gamepad_DPad_Up,2394,2395);
    static bool ClearedTurf=false,MarkedLanding=false;
    if(Frame>2394 && Tracks)
    {
        const auto& Landing=TurfWear.State[3];
        ClearedTurf|=Landing.HurdleWindow>0;
        MarkedLanding|=Landing.HurdleMark;
    }
    if(Frame==2500)
    {
        if(Tracks)Test(ClearedTurf && MarkedLanding,TEXT("hurdle clears turf and triggers landing transfer"));
        UE_LOG(LogTemp,Display,TEXT("EmotionCheck complete failures=%d"),Failures);
        FPlatformMisc::RequestExit(false);
    }
    if(Pictures && ((Movie && Frame%2==0) || (!Movie && (Frame==75 || Frame==267 || Frame==2340 || Frame==2420 || Frame==2462 ||
        (Frame>=330 && (Frame-330)%380%60==36)))))
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Gesture-%04d.png"),Frame),true,false);
}
#endif
