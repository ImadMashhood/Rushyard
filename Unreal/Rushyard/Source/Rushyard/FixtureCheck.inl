// A separate save and an unattended process are required for scripted plays.
#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("FixtureCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    using ST=Yard::SpecialTeams;
    using R=Yard::MatchRules;
    static int F=0,Errors=0;
    ++F;
    if((F==40 || F==559) && FParse::Param(FCommandLine::Get(),TEXT("KickShots")))
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Kick-%d.png"),F),false,false);
    const int Off=MatchClock.openingReceiver;
    auto Tap=[&](FKey Id,int At)
    {
        if(F==At || F==At+1)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,
            FInputDeviceId::CreateFromInternalId(0),Id,F==At?IE_Pressed:IE_Released,F==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Test=[&](bool Ok,const TCHAR* Name)
    {
        if(!Ok)++Errors;
        UE_LOG(LogTemp,Display,TEXT("FixtureCheck %s frame=%d %s"),Ok?TEXT("PASS"):TEXT("FAIL"),F,Name);
    };
    if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
        for(int Pic:{16,60,210,440,474,522,547,619,727,868,939,1137,1618,1684,1721,1763,1809,1838,1903,1920})
            if(Pic==F)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Game-%d.png"),F),true,false);
    if(F==1)
    {
        Test(KickActive && Kicks.kind==ST::Kickoff && PlayCorner,TEXT("receiving kickoff"));
        Kicks.kick(Game,0,.75f,0);Kicks.seed=37;
    }
    if(F==5 || F==6 || F==1781 || F==1782)
    {
        const float Axis=(F==5 || F==1781)?.85f:0.f;
        PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            EKeys::Gamepad_RightX,IE_Axis,Axis,true,FPlatformTime::Cycles64()));
    }
    if(F==8)Test(FMath::Abs(ViewYaw)<179,TEXT("kick return free camera"));
    if(F==10)Test(KickEye.X<Kicks.place.y*100 && KickLook.X>KickEye.X,TEXT("kickoff behind kicking team"));
    if(F==120)Test(Kicks.stage==ST::Flight && KickEye.X>KickLook.X,TEXT("kickoff flight behind receiver"));
    Tap(EKeys::F,78);
    if(F==95)Test(Kicks.fair,TEXT("call fair catch"));
    if(F==436)Test(!KickActive && CallingPlay && Choice[0]==Off && !PlayCorner,TEXT("offense after catch"));
    Tap(EKeys::T,442);
    if(F==449)
    {
        Test(MatchClock.breaks[Off]==2,TEXT("timeout"));
        PutUnit(Off,77*Yard::YardMetres,true);OpenBook();
    }
    Tap(EKeys::K,457);Tap(EKeys::SpaceBar,480);Tap(EKeys::SpaceBar,529);Tap(EKeys::SpaceBar,556);
    // This scenario asserts a made field goal and its downstream score.
    // Pin the outside rush. The kick-motion cases exercise the inside block.
    if(F==459)Kicks.seed=17;
    if(F==559)Test(KickActive && Kicks.kind==ST::FieldGoal && Kicks.stage==ST::Snap && Kicks.power>.82f &&
        FMath::Abs(Kicks.accuracy)<.08f,TEXT("three press kick meter"));
    if(F==765)Test(KickActive && Kicks.outcome==ST::Good && Game.ball.y>ST::GoalLine,TEXT("dead kick keeps travelling beyond uprights"));
    if(F==875)
    {
        Test(Downs.points[Off]==3 && KickActive && Kicks.kind==ST::Kickoff,TEXT("made kick to kickoff"));
        PutUnit(Off,32*Yard::YardMetres,true);Downs.down=4;OpenBook();
    }
    Tap(EKeys::Gamepad_LeftTrigger,877);Tap(EKeys::Gamepad_FaceButton_Bottom,898);
    Tap(EKeys::Gamepad_FaceButton_Bottom,944);Tap(EKeys::Gamepad_FaceButton_Bottom,971);
    if(F==974)
    {
        Test(KickActive && Kicks.kind==ST::Punt && Kicks.stage==ST::Snap,TEXT("pad punt"));
        Kicks.seed=37;
    }
    static bool SawReturn=false;
    if(F>975 && F<1500 && MatchClock.kickRun && !KickActive && PassDuel())SawReturn=true;
    if(F==1500)
    {
        Test(SawReturn,TEXT("punt return to live tackle system"));
        MatchClock.screen=R::Field;MatchClock.kickRun=false;LocalClub=Off;
        PutUnit(Off,85*Yard::YardMetres,true);
        CallingPlay=false;BreakTime=0;Practice.snap(Game);LiveRun(3);
        RepCall=Yard::Touchdown;Practice.ended=true;SpotPlay();OpenBook();
        Test(MatchClock.screen==R::Conversion,TEXT("conversion choice"));
    }
    Tap(EKeys::Two,1525);
    if(F==1533)Test(MatchClock.tryPlay && CallingPlay && FMath::Abs(Yard::yards(Downs.spot)-95)<.01,TEXT("two-point placement"));
    if(F==1540)
    {
        CallingPlay=false;Practice.snap(Game);LiveRun(3);
        RepCall=Yard::Touchdown;Practice.ended=true;SpotPlay();OpenBook();
        Test(Downs.points[Off]==11 && KickActive && Kicks.kind==ST::Kickoff,TEXT("two-point scoring"));
        MatchClock.period=2;MatchClock.seconds=0;AfterSeries(true,false,Off);
    }
    Tap(EKeys::Enter,1635);
    if(F==1640)
    {
        Test(KickActive && Choice[0]==Off && MatchClock.period==3 && MatchClock.breaks[Off]==3,TEXT("halftime reverse kickoff"));
        PutUnit(Off,83*Yard::YardMetres,true);OpenBook();CallingPlay=false;Practice.snap(Game);LiveRun(0);
        RepCall=Yard::Touchdown;Practice.ended=true;SpotPlay();OpenBook();
    }
    Tap(EKeys::Enter,1695);
    if(F==1701)Test(KickActive && Kicks.kind==ST::ExtraPoint,TEXT("PAT choice"));
    if(F==1745)
    {
        MatchClock.tryPlay=false;MatchClock.period=4;MatchClock.seconds=0;
        AfterSeries(true,false,Off);
        Test(MatchClock.screen==R::Final,TEXT("final scoreboard"));
    }
    Tap(EKeys::Enter,1772);
    if(F==1780)
    {
        Test(Overlay==EOverlay::Home && !CanResume,TEXT("final exits to main menu"));
        FromHome=false;EnterOverlay(EOverlay::Off);
        Choice[0]=MatchClock.openingReceiver;Choice[1]=MatchClock.other;PlayCorner=OpeningDefense;
        StartFixture();
        Test(MatchClock.period==1 && KickActive && Kicks.kind==ST::Kickoff && !Downs.points[Off],TEXT("fresh kickoff"));
        PlayCorner=true;
        StartKick(ST::FieldGoal);
    }
    if(F==1785)
    {
        Test(KickActive && Kicks.goal() && FMath::Abs(ViewYaw)<179,TEXT("goal defense free camera"));
        PutUnit(MatchClock.rival(LocalClub),35*Yard::YardMetres,true);
        StartKick(ST::Kickoff);
        Game.m[Kicks.returner].p={0,Yard::FieldLength+3};
        CameraChoice[0]=FieldViews::Zoom;CameraChoice[1]=FieldViews::Wide;
        ViewPitch=67;ViewYaw=52;
        Kicks.take(Game,Kicks.returner);FinishKick();
        Test(FieldView()==FieldViews::Zoom && ViewPitch==29 && FieldHeading()==180 && FieldRange==0,
             TEXT("return clears kick camera and uses carrier lens"));
    }
    Tap(EKeys::RightMouseButton,1790);
    if(F==1794)Test(!RepCall && UserSlot()==Game.carrier && DuelMoves[0].Hurdling(),TEXT("end zone kickoff return accepts hurdle"));
    if(F==1796)
    {
        PutUnit(MatchClock.rival(LocalClub),35*Yard::YardMetres,true);
        StartKick(ST::Kickoff);
        Game.m[Kicks.returner].p={0,Yard::FieldLength+2};
        Kicks.take(Game,Kicks.returner);FinishKick();
    }
    Tap(EKeys::F,1800);
    if(F==1804)
    {
        Test(FMath::Abs(Yard::yards(Downs.spot)-35)<.1f,TEXT("downing direct kickoff at 35"));
        PutUnit(LocalClub,70*Yard::YardMetres,true);
        StartKick(ST::FieldGoal);
    }
    Tap(EKeys::One,1818);
    if(F==1850)
    {
        Test(!KickActive && Practice.holderPass && RunCall<0 && Practice.phase==Yard::PassPractice::Reading,TEXT("holder can pass"));
        PutUnit(LocalClub,85*Yard::YardMetres,true);
        MatchClock.tryPlay=true;
        StartKick(ST::ExtraPoint);
    }
    Tap(EKeys::Gamepad_FaceButton_Top,1864);
    if(F==1895)
    {
        Test(!KickActive && Practice.holderPass && RunCall==3 && Game.carrier==0 && MatchClock.tryPlay,TEXT("holder can run for two"));
        MatchClock.tryPlay=false;
        PutUnit(LocalClub,30*Yard::YardMetres,true);
        PackageIndex=0;OpenBook();
    }
    Tap(EKeys::H,1901);
    if(F==1904)
    {
        Test(CallingPlay && PackageIndex==1,TEXT("flex personnel key"));
        Folder=Card=CallPage=0;ChooseCard();
        Test(Practice.splitBack && FMath::Abs(Lineup[3].x)>10,TEXT("split back alignment"));
        // A spy, zone defender or blitzer should not automatically follow
        // the back outside. Test man coverage independently of the CPU draw.
        for(int J=0;J<Yard::lineupSize();++J)Game.m[J].p=Lineup[J];
        SetScheme(0);
        Test(FMath::Abs(Game.m[10].p.x)>10 && CoverFor(10).mark==3,TEXT("split back man coverage"));
        PassReset(false);OpenBook();
    }
    Tap(EKeys::Gamepad_RightStick_Up,1910);
    if(F==1913)
    {
        Test(CallingPlay && PackageIndex==2 && !KickActive,TEXT("pad personnel does not call punt"));
        PackageIndex=3;Folder=6;Card=CallPage=0;ChooseCard();
        Test(!Practice.splitBack && FMath::Abs(Lineup[3].x)<2,TEXT("designed handoff keeps back in box"));
    }
    // Let the opponent set its actual cadence. Skip only the walk from the huddle.
    static int Previous=-1;
    for(int Trial=0;Trial<6;++Trial)
    {
        const int At=1925+Trial*208;
        if(F==At)
        {
            PutUnit(MatchClock.rival(LocalClub),36*Yard::YardMetres,true);
            OpenBook();Folder=Card=CallPage=0;ChooseCard();
            Test(Practice.script!=Previous && CpuCadence>=1.65f && CpuCadence<=3.05f,TEXT("varied opponent call and cadence"));
            Previous=Practice.script;
            Test(Game.m[9].id==Yard::Slots[LocalClub][0],TEXT("two-way quarterback at safety"));
        }
        Tap(EKeys::Enter,At+3);
        if(F==At+52)Test(Practice.phase==Yard::PassPractice::Ready,TEXT("opponent waits for cadence"));
        if(F==At+199)Test(Practice.phase!=Yard::PassPractice::Ready && Game.clock>0,TEXT("opponent snapped autonomously"));
    }
    if(F==3173)
    {
        PutUnit(MatchClock.rival(LocalClub),35*Yard::YardMetres,true);
        StartKick(ST::Kickoff);
        Game.m[Kicks.returner].p={0,Yard::FieldLength-1.f};
        Kicks.take(Game,Kicks.returner);FinishKick();
        Game.m[Game.carrier].p.y=Yard::FieldLength+2.f;
        Game.m[Game.carrier].v={};
    }
    if(F==3176)
    {
        Test(!Practice.ended && !RepCall && Game.m[Game.carrier].p.y>Yard::FieldLength+1,
             TEXT("retreat through return goal line stays live"));
        Game.m[Game.carrier].p.y=Yard::FieldLength-12.f;
        RepCall=Yard::Tackle;Practice.ended=true;SpotPlay();
        Test(Downs.result==Yard::PracticeSeries::Returned && FMath::Abs(Downs.spot-12.f)<.01f && Downs.change,
             TEXT("returned kick earns field position without takeaway"));
        MatchClock.kickRun=false;
        PutUnit(LocalClub,2*Yard::YardMetres,true);
        CallingPlay=false;Practice.snap(Game);LiveRun(0);
        Game.m[0].p={0,-5.f};Game.m[0].v={};
        Game.m[Physical.Actor[1]].p={0,-2.5f};
    }
    if(F==3179)
    {
        Test(Game.m[0].p.y<-3.f && !RepCall,TEXT("QB live inside own end zone"));
        Test(Game.m[Physical.Actor[1]].p.y<0,TEXT("pursuer can enter opponent end zone"));
        RepCall=Yard::Tackle;Practice.ended=true;SpotPlay();
        Test(Downs.result==Yard::PracticeSeries::Safety,TEXT("sack inside goal awards safety"));
        NextSnap();
        Test(KickActive && FMath::Abs(Yard::yards(Game.spot)-20)<.1f,TEXT("free kick after safety"));
    }
    if(F==3180)
    {
        UE_LOG(LogTemp,Display,TEXT("FixtureCheck complete failures=%d"),Errors);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
