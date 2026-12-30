// Development-only match input tests. Each case runs through live frames
// and isolates saves with the same guard as the ordinary call-flow checks.
#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("BookCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int F=0,Errors=0;
    ++F;
    auto Verify=[&](bool Ok,const TCHAR* Test){
        Errors+=!Ok;
        UE_LOG(LogTemp,Display,TEXT("Book test %s frame=%d %s"),Ok?TEXT("PASS"):TEXT("FAIL"),F,Test);
    };
    auto Send=[&](FKey K,int At,int Duration=1)
    {
        if(F==At || F==At+Duration)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,
            FInputDeviceId::CreateFromInternalId(0),K,F==At?IE_Pressed:IE_Released,F==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    const bool TapCheck=FParse::Param(FCommandLine::Get(),TEXT("TapCheck"));
    const bool SonyTap=TapCheck && FParse::Param(FCommandLine::Get(),TEXT("SonyPadCheck"));
    if(SonyTap)YardSony::TestFrame(1000+F+1);
    if(TapCheck)UsingPad=SonyTap || FParse::Param(FCommandLine::Get(),TEXT("XboxTap"));
    const bool Shots=!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    if(Shots && (F==13 || F==26 || F==59 || F==127 || F==144 || F==156 || F==224 || F==310))
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Call-%d.png"),F),true,false);
    Send(EKeys::E,16);Send(EKeys::Down,18);Send(EKeys::Right,20);Send(EKeys::F,22);Send(EKeys::G,24);
    Send(EKeys::BackSpace,27);
    if(F==31)Verify(Folder==0 && Favorite[0]==13 && SavedMirror[0],TEXT("folder back, save mirror"));
    Send(EKeys::R,32);Send(EKeys::Enter,38);
    if(F==42)Verify(Practice.script==13 && Practice.side<0 && !Gathering(),TEXT("quick favorite"));
    Send(EKeys::SpaceBar,48);
    auto Race=[&](int At,FDuelContest::EStyle Style,int Seat)
    {
        if(F!=At)return;
        PlayCorner=Seat==1;Downs={};PassReset(false);Practice.snap(Game);LiveRun(3);
        Game.m[3].p={0,Game.spot+2};Game.m[9].p={.24f,Game.spot+3.9f};
        ControlSeat=Seat;
        if(Style==FDuelContest::Moss)
        {
            Game.ball=Game.m[3].p+Yard::V{.1f,.9f};
            Game.z=2.12f;
        }
        if(At==78)
        {
            DuelMoves[1].Kind=FDuelMove::Dive;
            DuelMoves[1].Speed=10;DuelMoves[1].Threat=true;
            DuelMoves[1].Frame=DuelMoves[1].Windup;
        }
        if(Style==FDuelContest::Double)Game.m[10].p={-1.f,Game.spot+3.5f};
        // The input fixture teleports actors. Refresh the poses before freezing
        // the contest, as the live camera reads the rendered torso positions.
        AnimatePlayers(1.f/60);
        BeginSpecial(Style,3,9,Style==FDuelContest::Double?10:-1);
    };
    Race(55,FDuelContest::Moss,0);
    if(F==56)Verify(Contest.Racing && Contest.Beat<0,TEXT("Moss waits for X before contact"));
    if(F==60 || F==107 || F==258)
    {
        const auto Center=(Landmarks[Contest.Actors[0]][14]+Landmarks[Contest.Actors[1]][14])*.5;
        const auto Aim=(Center-Follow->GetActorLocation()).GetSafeNormal();
        Verify((Aim|Follow->GetActorForwardVector())>.93,TEXT("tap camera holds participants"));
    }
    Race(63,FDuelContest::Clothesline,1);
    if(F==64)Verify(Contest.Racing && Contest.Beat<0,TEXT("crossing Hit Stick waits for X before stomp"));
    Race(78,FDuelContest::Classic,0);
    const FKey TapButton=TapCheck && UsingPad?EKeys::Gamepad_FaceButton_Left:EKeys::X;
    if(!SonyTap)Send(TapButton,83,26);
    if(F==107)Verify(Contest.Inputs==1 && Contest.Racing,TEXT("held X counts once"));
    if(!SonyTap)for(int N=0;N<9;++N)Send(TapButton,114+N*5);
    if(F==127 && TapCheck)
        Verify(Contest.Inputs==4 && YardSony::Active()==SonyTap,TEXT("local quick-time input and tap count"));
    if(F==180 && TapCheck)
    {
        UE_LOG(LogTemp,Display,TEXT("TapCheck complete failures=%d"),Errors);
        FPlatformMisc::RequestExit(false);
    }
    if(F==174)Verify(!Contest.Racing && !Contest.DefenderWins,TEXT("carrier beat CPU"));
    Race(187,FDuelContest::Double,1);
    for(int N=0;N<9;++N)Send(EKeys::Gamepad_FaceButton_Left,192+N*5);
    if(F==258)Verify(Contest.Round==1 && Contest.Racing && Contest.HighWon,TEXT("second round, defender wins high"));
    if(F==407)Verify(!Contest.Racing && Contest.DefenderWins && !Contest.LowWon,TEXT("split decision"));
    if(F>=420 && F<420+12*142)
    {
        const int K=(F-420)/142;
        constexpr int Id[]={32,33,34,35,36,38,52,53,54,55,29,37};
        const int At=420+142*K;
        if(F==At)
        {
            PlayCorner=false;Downs={};PassReset(false);OpenBook();
            Folder=Id[K]/8;CallPage=Id[K]/4%2;Card=Id[K]%4;Flipped=(K%2)!=0;
            ChooseCard();
        }
        // Keep pass rush out of these exchange-only reps. The separate
        // pocket tests below put the user in contact during the windup.
        if(F==At+6)for(int J:Yard::Scrimmage::Defense)if(PracticeActive(J))
            Game.m[J].p.y=Game.spot+16.f;
        Send(EKeys::Enter,At+3);Send(EKeys::SpaceBar,At+8);
        if((K>=2 && K<=4)||K>=10)Send(EKeys::One,At+(K==4?46:86),12);
        if(F==At+119)
        {
            UE_LOG(LogTemp,Display,TEXT("Book case id=%d phase=%d step=%d runner=%d passer=%d"),Id[K],Practice.phase,RelayStep,Game.carrier,Game.m[0].id);
            if(K<2 || K==5)Verify(Backfield.run && Game.carrier==(K==1?2:1),TEXT("receiver exchange"));
            else if(K>=6 && K<=9)Verify(Backfield.run && (Game.carrier==3 || (K==8 && Game.carrier==0)),TEXT("ground series"));
            else Verify(Practice.releaseGrade>0 && (K>4 || RelayStep==-1),TEXT("pass after exchange"));
        }
    }
    if(F==2125 || F==2265)
    {
        PlayCorner=true;UserCorner=10;Linebacker=true;Downs={};
        PassReset(false);OpenBook();Folder=0;Card=0;CallPage=0;ChooseCard();
        // Isolate the rush from randomized handoffs and cadence.
        Practice.script=0;RunCall=-1;CpuCadence=.22f;
    }
    for(int Trial=0;Trial<2;++Trial)
    {
        const int At=2125+140*Trial;
        Send(EKeys::Enter,At+3);Send(EKeys::SpaceBar,At+8);
        if(F==At+9)Verify(Practice.phase==Yard::PassPractice::Ready,TEXT("defender cannot snap for opponent"));
        if(F==At+24)
        {
            auto& QB=Game.m[0];
            auto& Rush=Game.m[UserCorner];
            Game.detach(UserCorner,.2f);
            Rush.p=QB.p+Yard::V{0,.72f};Rush.v={0,-7.f};
            Practice.fire(Game);
            if(Trial)Game.travel=Yard::PassPractice::Release-.002f;
        }
        if(F==At+28)Verify(Backfield.sackEligible && !Game.passing && Backfield.run &&
            Physical.Actor[1]==UserCorner && !Practice.releaseGrade,TEXT("user rusher interrupts windup before release"));
        if(F==At+126)
        {
            UE_LOG(LogTemp,Display,TEXT("Sack rep call=%d y=%.2f spot=%.2f down=%d eligible=%d"),RepCall,Game.m[0].p.y,Game.spot,Downs.down,int(Backfield.sackEligible));
            if(RepCall==Yard::Sack)Verify(Recap.Kind==FPlayRecap::Sack && Recap.Club==Choice[1] &&
                Recap.Player==Squads.player(Choice[1],Game.m[UserCorner].id) && Downs.down==2 && Downs.spot<Game.spot && Stats.Player[Choice[1]][Game.m[UserCorner].id].Sacks>0,TEXT("credited sack for loss"));
        }
    }
    if(F==2405)
    {
        UE_LOG(LogTemp,Display,TEXT("Book checks complete failures=%d"),Errors);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
