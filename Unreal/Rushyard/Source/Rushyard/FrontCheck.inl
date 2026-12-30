#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("FrontCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int F=0,Failures=0;
    ++F;
    static const bool SonyTest=FParse::Param(FCommandLine::Get(),TEXT("SonyPadCheck"));
    if(SonyTest)YardSony::TestFrame(F+1);
    auto Tap=[&](FKey Key,int At)
    {
        if(SonyTest && At>=30 && At<=76 && Key.IsGamepadKey())return;
        if(F==At || F==At+1)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            Key,F==At?IE_Pressed:IE_Released,F==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Test=[&](bool OK,const TCHAR* Label)
    {
        if(!OK)++Failures;
        UE_LOG(LogTemp,Display,TEXT("FrontCheck %s %s frame=%d page=%d row=%d"),OK?TEXT("PASS"):TEXT("FAIL"),Label,F,int(Overlay),MenuRow);
    };
    if(F==2)Test(FMatchLink::CheckInvites(),TEXT("10000 ten-character lobby codes, paste, guest lookup, expiry and tamper rejection"));
    auto Shot=[&](const TCHAR* Label)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))FScreenshotRequest::RequestScreenshot(FString(Label)+TEXT(".png"),true,false);
    };
    const FKey A=EKeys::Gamepad_FaceButton_Bottom,Down=EKeys::Gamepad_DPad_Down,Right=EKeys::Gamepad_DPad_Right;
    Tap(EKeys::F6,7);Tap(EKeys::F6,13);Tap(EKeys::Gamepad_RightThumbstick,19);
    Tap(EKeys::F6,22);Tap(EKeys::F6,27);
    for(int Skip=32;Skip<=92;Skip+=5)Tap(EKeys::F6,Skip);
    if(F==25){Test(Overlay==EOverlay::Home,TEXT("launch menu"));Shot(TEXT("Menu-Home"));}
    Tap(A,30);Tap(EKeys::Gamepad_LeftStick_Left,33);Tap(EKeys::Gamepad_LeftTrigger,36);
    Tap(Down,39);
    if(F==41)Test(LocalSide==1 && MenuRow==1,TEXT("LT plays away, down leaves side alone"));
    Tap(EKeys::Gamepad_RightTrigger,43);
    if(F==46)Test(LocalSide==0 && MenuRow==0,TEXT("RT plays home"));
    if(F==49)Shot(TEXT("Menu-Teams"));
    Tap(A,52);Tap(EKeys::Gamepad_RightStick_Up,58);
    if(F==61){Test(Overlay==EOverlay::AttackUnit,TEXT("standard offense"));Shot(TEXT("Menu-Offense"));}
        if(F==64){Test(MenuRow==3,TEXT("QB up selects the center"));MenuRow=Backfield.eight?8:7;}
    Tap(EKeys::Gamepad_RightTrigger,64);Tap(EKeys::Gamepad_LeftTrigger,67);
    if(F==69)Test(Overlay==EOverlay::AttackUnit,TEXT("LT restores offense"));
    Tap(EKeys::Gamepad_RightTrigger,70);
    if(F==73){Test(Overlay==EOverlay::StopUnit,TEXT("standard defense"));Shot(TEXT("Menu-Defense"));}
    if(F==76)MenuRow=Backfield.eight?8:7;
    Tap(A,76);
    if(F==79)Test(Overlay==EOverlay::CoinToss,TEXT("coin toss before standard kickoff"));
    if(F==80 && Overlay==EOverlay::CoinToss)MenuAge=1.85f;
    if(F==83)
    {
        Test(KickActive && Squads.active && !Squads.draft && LocalClub==Yard::ClubCount-1 && MatchClock.openingReceiver==Squads.clubs[int(OpeningDefense)],TEXT("coin toss determines opening receiver"));
        Test(Game.m[Yard::MatchSquads::Positions[0][0]].id==Squads.starter[Squads.team(Choice[0])][0][0],TEXT("standard starter"));
    }
    Tap(EKeys::Escape,85);
    if(F==88 && Overlay==EOverlay::Pause)MenuRow=3;
    Tap(A,88);Tap(Down,91);Tap(A,94);
    if(F==97)
    {
        Test(Overlay==EOverlay::Home && !CanResume,TEXT("quit ends match and returns to menu"));
        MenuRow=1;
    }
    Tap(A,97);
    if(F==103)Test(Overlay==EOverlay::Draft && PendingTeams[0]!=PendingTeams[1],TEXT("draft skips team selection"));
    if(F==106)
    {
        const bool DraftOpened=Overlay==EOverlay::Draft && PendingSquads.round==0;
        Test(DraftOpened,TEXT("draft opens"));
        if(!DraftOpened)
        {
            UE_LOG(LogTemp,Display,TEXT("FrontCheck complete failures=%d"),Failures);
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    if(F==107){Test(LocalDraft.Phase==Yard::DraftFlow::Coin,TEXT("draft coin precedes picking"));Shot(TEXT("Menu-Draft-Coin"));}
    if(F==109 && Overlay==EOverlay::Draft){LocalDraft.First=1;LocalDraft.Age=2.f;}
    if(F==111){Test(LocalDraft.Phase==Yard::DraftFlow::Round,TEXT("round announcement"));Shot(TEXT("Menu-Draft-Round"));}
    if(F==112)LocalDraft.Age=.85f;
    if(F==115){Test(LocalDraft.Phase==Yard::DraftFlow::Picking && LocalDraft.turn()==1,TEXT("coin winner picks first"));Shot(TEXT("Menu-Draft-Opponent"));}
    if(F==116)LocalDraft.Age=.65f;
    if(F==118){Test(LocalDraft.Phase==Yard::DraftFlow::Reveal && PendingSquads.picks[1]==1,TEXT("CPU selects a player"));Shot(TEXT("Menu-Draft-Reveal"));}
    if(F==120)LocalDraft.Age=1.2f;
    Tap(Right,120);
    if(F==122){Test(PoolPage==1,TEXT("position tab"));Shot(TEXT("Menu-Draft-Position"));PoolPage=0;}
    if(F==122)
    {
        for(int I=0;I<40;++I)for(int J=0;J<I;++J)
            if(PendingSquads.board[I]==PendingSquads.board[J])Test(false,TEXT("duplicate draft candidate"));
        MenuRow=PendingSquads.owner(PendingSquads.board[0])<0?0:1;
    }
    Tap(A,123);
    if(F==128)Test(LocalDraft.Phase==Yard::DraftFlow::Reveal && PendingSquads.picks[0]==1,TEXT("human selects a player"));
    if(F==133 && Overlay==EOverlay::Draft)
    {
        while(LocalDraft.Count<20)
        {
            if(LocalDraft.Phase!=Yard::DraftFlow::Picking)
            {
                LocalDraft.advance(2.f);
                continue;
            }
            const int Seat=LocalDraft.turn(),Id=PendingSquads.draftCpu(Seat);
            if(!PendingSquads.draftPlayer(Seat,Id))break;
            LocalDraft.picked(Id);
        }
    }
    if(F==134)LocalDraft.Age=1.2f;
    if(F==158)
    {
        Test(Overlay==EOverlay::AttackUnit && PendingSquads.round==10,TEXT("both drafted lineups open after twenty unique picks"));
        if(Overlay!=EOverlay::AttackUnit){FPlatformMisc::RequestExit(false);return;}
    }
    Tap(A,159);Tap(Down,161);
    if(F==163){Test(EditingRole==0,TEXT("browse QB choices"));Shot(TEXT("Menu-Pick"));}
    Tap(A,164);
    if(F==168)MenuRow=Backfield.eight?8:7;
    Tap(EKeys::Gamepad_RightTrigger,168);
    if(F==175)MenuRow=Backfield.eight?8:7;
    Tap(A,175);
    if(F==178 && Overlay==EOverlay::CoinToss)MenuAge=1.85f;
    if(F==181)
    {
        Test(KickActive && Squads.active && Squads.draft && !FromHome,TEXT("draft kickoff"));
        bool Valid=true;
        for(int T=0;T<2;++T)
        {
            PutUnit(Squads.clubs[T],25,true);
            for(int U=0;U<2;++U)
            {
                int Used=0;
                for(int R=0;R<(Backfield.eight?8:7);++R)
                {
                    const int Slot=Yard::MatchSquads::Positions[U][R],Index=Game.m[Slot].id;
                    const int Id=Squads.player(Choice[U],Index);
                    Valid&=Index==Squads.starter[T^U][U][R] && !(Used&(1<<Index)) && Squads.owner(Id)==(T^U) &&
                        Game.ability(Slot).pass==Yard::Scouting[Id/10][Id%10].pass &&
                        Game.force[U][Index]==Yard::Players[Id/10][Id%10].power;
                    Used|=1<<Index;
                }
            }
        }
        Test(Valid,TEXT("both clubs, ratings and starters after possession change"));
        OpenBook();ChooseCard();
    }
    Tap(A,184);
    if(F==207)
    {
        Test(PlayCorner && (!FieldGuide->GetProcMeshSection(1) || !FieldGuide->GetProcMeshSection(1)->ProcVertexBuffer.Num()) && FMath::Abs(ViewYaw)<.1f,TEXT("hidden routes and downfield camera"));
        Shot(TEXT("Menu-Field"));
    }
    if(F==216)
    {
        bool Valid=true;
        for(int Id=0;Id<Yard::PoolCount;++Id)
        {
            const auto* Face=PortraitAtlas(Id);
            const auto& R=Yard::PortraitUV[Id];
            Valid&=Face && R.W>0 && R.H>0 && R.X>=0 && R.Y>=0 &&
                R.X+R.W<=Face->GetSizeX() && R.Y+R.H<=Face->GetSizeY();
        }
        Test(Valid,TEXT("every caricature fits its atlas"));
        bool Marks=Art.Num()==8 && Art[7] && Art[7]->GetSizeX()==2048 && MarkMaterials.Num()==4;
        for(int D=0;D<4 && Marks;++D)Marks=Art[D+3] && Art[D+3]->GetSizeX()==1254 && MarkMaterials[D];
        Test(Marks,TEXT("four division sheets and helmet materials"));
        for(int Club=0;Club<Yard::ClubCount;++Club)
            Valid&=MatchClock.breaks[Club]==3;
        Test(Valid,TEXT("all clubs have timeouts"));
    }
    // Execute the same whistle path as a real play with a controlled spot.
    for(int Case=0;Case<6;++Case)
    {
        const int At=220+Case*27;
        if(F==At)
        {
            CallingPlay=false;BreakTime=0;
            PutUnit(Squads.clubs[Case%2],35*Yard::YardMetres,true);
            Test(Recap.Player<0,TEXT("next snap clears previous recap"));
            const bool Sack=Case==2,Miss=Case==4,TD=Case==5;
            const int Carrier=Sack?0:Case==0 || TD?1:3;
            const int Gain[]={13,6,-7,0,0,65};
            Game.carrier=Carrier;
            if(Miss)
            {
                Game.carrier=0;Game.receiver=1;
                Game.m[1].p={-5.f,Game.spot+19.f};
                Game.ball=Game.m[1].p+Yard::V{.7f,2.f};
            }
            Game.m[Carrier].p.y=Downs.spot+Gain[Case]*Yard::YardMetres;
            Physical.Actor[1]=10;
            Backfield.sackEligible=Sack;
            Practice.phase=Miss?Yard::PassPractice::Miss:Yard::PassPractice::Complete;
            Practice.releaseGrade=Case==0 || Miss || TD?90.f:0.f;
            RepCall=TD?Yard::Touchdown:Sack?Yard::Tackle:Yard::Out;
            Practice.ended=true;
            SpotPlay();
            const int Club=Choice[Sack?1:0],Slot=Sack?10:Carrier;
            const int Id=Squads.player(Club,Game.m[Slot].id);
            Test(Miss?Recap.Player<0:Recap.Player==Id && Recap.Club==Club && Recap.Yards==Gain[Case] &&
                Recap.Kind==(Sack?FPlayRecap::Sack:Practice.releaseGrade?FPlayRecap::Catch:FPlayRecap::Run),
                TEXT("whistle identity and net yardage"));
            if(Sack)Test(Stats.Player[Club][Game.m[Slot].id].Sacks==1,TEXT("recap agrees with sack stat"));
        }
        if(F==At+21)
        {
            const TCHAR* Labels[]={TEXT("Menu-Catch"),TEXT("Menu-Run"),TEXT("Menu-Sack"),TEXT("Menu-NoGain"),TEXT("Menu-Miss"),TEXT("Menu-TD")};
            if(Case==4)
            {
                const auto P=Game.m[Game.receiver].p;
                Test(FVector::Dist2D(Tracked,FVector(P.y*100,P.x*100,94))<350,
                     TEXT("incompletion holds on receiver"));
            }
            Shot(Labels[Case]);
        }
    }
    if(F==387)
    {
        // Exercise two expansion teams, including the longest club name.
        PendingTeams[0]=13;PendingTeams[1]=14;
        StartOnDefense=false;DraftMode=false;
        EnterOverlay(EOverlay::Teams,0);
    }
    if(F==391)Shot(TEXT("Menu-West"));
    if(F==395)
    {
        PendingSquads.reset(13,14,false);
        StartSelectedGame();
        PutUnit(13,Yard::YardMetres*72,true);
        Practice.script=0;
        Test(Game.m[0].id==2 && MatchClock.timeout(13),TEXT("expansion starter and timeout"));
    }
    if(F==421)Shot(TEXT("Menu-OffenseField"));
    if(F==425 || F==460)
    {
        const bool Draft=F==460;
        PendingSquads.reset(7,7,Draft);
        if(Draft)for(int J=0;J<10;++J)PendingSquads.choose(PendingSquads.draftCpu(0),0);
        StartOnDefense=Draft;
        StartSelectedGame();
        PutUnit(Yard::MirrorClub,35*Yard::YardMetres,true);
        Test(LocalClub==7 && Choice[0]==Yard::MirrorClub && Choice[1]==7 && Downs.home==7 &&
            MatchClock.timeout(Yard::MirrorClub) && MatchClock.breaks[7]==3 &&
            Squads.brand(Choice[0])==7 && Squads.brand(Choice[1])==7 &&
            (Squads.player(7,0)!=Squads.player(Yard::MirrorClub,0))==Draft,TEXT("mirror clubs keep separate sides"));
    }
    if(F==452)Shot(TEXT("Menu-Mirror"));
    if(F==478)
    {
        MatchClock.kickRun=true;
        Kicks.kind=Yard::SpecialTeams::Kickoff;
        Game.carrier=9;
        Game.m[9].p.y=Game.spot-7;
        Practice.ended=true;Practice.phase=Yard::PassPractice::Complete;RepCall=Yard::Out;
        SpotPlay();
        Test(Recap.Player<0 && Downs.result!=Yard::PracticeSeries::Pending,TEXT("kickoff skips return card"));
    }
    // Exercise both local HUD seats against a real, host-generated frame.
    // The relay test separately starts two independent packaged games.
    if(F==483)
    {
        MatchNet.Close();MatchNet.Host=true;MatchNet.State=FMatchLink::Waiting;
        MatchNet.Entry=TEXT("TESTROOM22");MatchNet.Local.Club=3;MatchNet.View.Club[1]=4;
        OnlineLineupUnit=-1;SetMenu(true);
    }
    if(F==486)Shot(TEXT("Online-Lobby"));
    Tap(EKeys::R,488);
    if(F==491)
    {
        Test(MatchNet.Local.Club!=3,TEXT("host changes club before guest joins"));
        MatchNet.State=FMatchLink::Lobby;MatchNet.View.DraftMode=1;
        MatchNet.View.Draft.begin(1,613);MatchNet.View.Draft.enter(Yard::DraftFlow::Picking);
        OnlineDraftSquads.reset(MatchNet.Local.Club,4,true,613);
        MatchNet.Remote.Highlight=OnlineDraftSquads.board[18];
        PoolPage=MenuRow=0;
    }
    if(F==493)
    {
        Test(MatchNet.View.Highlight==OnlineDraftSquads.board[18],TEXT("remote cursor follows opponent across groups"));
        Shot(TEXT("Online-Draft"));
    }
    if(F==497)
    {
        MatchNet.Close();MatchNet.Host=true;MatchNet.State=FMatchLink::Playing;
        MatchNet.View.Club[0]=3;MatchNet.View.Club[1]=4;
        PendingSquads.reset(3,4,false);StartOnDefense=false;StartSelectedGame();
    }
    if(F==501)Shot(TEXT("Online-Receive"));
    if(F==503)
    {
        MatchNet.Host=false;RoomApply();
        Test(KickActive && MatchNet.View.Role==1 && MatchNet.View.Slot[1]==Kicks.kicker,TEXT("guest sees kick meter for its own kicker"));
    }
    if(F==505)Shot(TEXT("Online-Kick"));
    if(F==507){MatchNet.Host=true;PutUnit(3,35*Yard::YardMetres,true);OpenBook();}
    Tap(EKeys::Gamepad_RightShoulder,510);Tap(Down,513);Tap(Right,516);
    if(F==519)
    {
        Test(Folder==1 && CallPage==1 && Card==1,TEXT("online playbook folder page card"));
        Shot(TEXT("Online-Offense"));
    }
    Tap(A,521);
    if(F==524)
    {
        Test(MatchNet.Local.Pick==13,TEXT("offense commits the illustrated card"));
        MatchNet.Host=false;RoomApply();MatchNet.Local.Pick=-1;Folder=CallPage=Card=0;
    }
    if(F==527)Shot(TEXT("Online-Defense"));
    Tap(Right,529);Tap(A,532);
    if(F==535)
    {
        Test(MatchNet.Local.Pick==1,TEXT("defense selects its own card"));
        MatchNet.Host=true;MatchNet.Remote.Pick=1;MatchNet.Local.Pick=13;
    }
    if(F==538)
    {
        Test(Practice.script==13 && DefenseCall==1 && !CallingPlay,TEXT("host applies both human selections"));
        BreakTime=.001f;
    }
    if(F==548)
    {
        Test(MatchNet.View.PhaseId==FMatchLink::Ready && MatchNet.View.Slot[1]==UserCorner,TEXT("pre-snap defensive ownership"));
        Shot(TEXT("Online-Ready"));
    }
    if(F==550){MatchNet.Host=false;RoomApply();}
    if(F==553)Shot(TEXT("Online-Cover"));
    if(F==555)
    {
        MatchNet.Host=true;
        const int Old=UserCorner;
        MatchNet.Remote.Keys.Edge=1ull<<10;
        RoomDefense();MatchNet.Remote.Keys.Edge=0;
        Test(UserCorner!=Old && Yard::defense(UserCorner),TEXT("remote switch stays on defense"));
        PutUnit(4,46*Yard::YardMetres,true);OpenBook();
    }
    if(F==558)
    {
        Test(MatchNet.View.Role==1 && MatchNet.View.Possession==1,TEXT("playbook switches seats after possession"));
        Shot(TEXT("Online-Changed"));
    }
    if(F>=560 && F<576)
    {
        const int Scheme=F-560;
        if(F>560)Test(DefenseCall==Scheme-1 && Practice.script==13,TEXT("defensive call survived reset"));
        PutUnit(4,46*Yard::YardMetres,true);OpenBook();RoomPublish();
        MatchNet.Local.Pick=Scheme;MatchNet.Remote.Pick=13;
        MatchNet.Local.Flip=Scheme%2;MatchNet.Remote.Flip=1-Scheme%2;
    }
    if(F==576)
    {
        Test(DefenseCall==15 && Practice.script==13 && RoomFlipDefense && !Flipped,TEXT("all 16 defensive calls and independent flips"));
        UE_LOG(LogTemp,Display,TEXT("FrontCheck complete failures=%d"),Failures);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
