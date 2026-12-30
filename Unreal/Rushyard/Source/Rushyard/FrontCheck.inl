#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("FrontCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int F=0,Failures=0;
    ++F;
    auto Tap=[&](FKey Key,int At)
    {
        if(F==At || F==At+1)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            Key,F==At?IE_Pressed:IE_Released,F==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Test=[&](bool OK,const TCHAR* Label)
    {
        if(!OK)++Failures;
        UE_LOG(LogTemp,Display,TEXT("FrontCheck %s %s frame=%d page=%d row=%d"),OK?TEXT("PASS"):TEXT("FAIL"),Label,F,int(Overlay),MenuRow);
    };
    auto Shot=[&](const TCHAR* Label)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))FScreenshotRequest::RequestScreenshot(FString(Label)+TEXT(".png"),true,false);
    };
    const FKey A=EKeys::Gamepad_FaceButton_Bottom,Down=EKeys::Gamepad_DPad_Down,Right=EKeys::Gamepad_DPad_Right;
    Tap(EKeys::F6,7);Tap(EKeys::F6,13);Tap(EKeys::Gamepad_RightThumbstick,19);
    if(F==25){Test(Overlay==EOverlay::Home,TEXT("launch menu"));Shot(TEXT("Menu-Home"));}
    Tap(A,30);Tap(EKeys::Gamepad_DPad_Left,33);Tap(Down,36);Tap(Down,39);Tap(Right,42);Tap(Down,45);
    if(F==49)Shot(TEXT("Menu-Teams"));
    Tap(A,52);Tap(Right,55);Tap(EKeys::Up,58);
    if(F==61){Test(Overlay==EOverlay::AttackUnit,TEXT("standard offense"));Shot(TEXT("Menu-Offense"));}
    Tap(A,64);Tap(Right,67);Tap(EKeys::Up,70);
    if(F==73){Test(Overlay==EOverlay::StopUnit,TEXT("standard defense"));Shot(TEXT("Menu-Defense"));}
    Tap(A,76);
    if(F==83)
    {
        Test(KickActive && Squads.active && !Squads.draft && LocalClub==Yard::ClubCount-1 && OpeningDefense,TEXT("selected standard club kicks"));
        Test(Game.m[0].id==Squads.starter[0][0][0],TEXT("standard starter"));
    }
    Tap(EKeys::Escape,85);Tap(Down,88);Tap(A,91);
    Tap(Down,94);Tap(A,97);Tap(EKeys::Up,100);Tap(A,103);
    if(F==106)Test(Overlay==EOverlay::Draft && PendingSquads.round==0,TEXT("draft opens"));
    Tap(Right,107);Tap(A,110);Tap(EKeys::Gamepad_FaceButton_Left,113);
    if(F==116)Test(!PendingSquads.round,TEXT("undo both picks"));
    for(int K=0;K<10;++K)
    {
        const int At=118+K*4;
        if(F==At)
        {
            int Id=(K*17+15)%Yard::PoolCount;
            while(PendingSquads.owner(Id)>=0)Id=(Id+1)%Yard::PoolCount;
            PoolPage=Id/10;MenuRow=Id%10;
        }
        Tap(A,At);
    }
    if(F==140)Shot(TEXT("Menu-Draft"));
    if(F==158)Test(Overlay==EOverlay::AttackUnit && PendingSquads.round==10,TEXT("ten paired picks"));
    Tap(A,159);Tap(Down,161);
    if(F==163){Test(EditingRole==0,TEXT("browse QB choices"));Shot(TEXT("Menu-Pick"));}
    Tap(A,164);Tap(EKeys::Up,166);Tap(A,168);Tap(Right,170);Tap(EKeys::Up,172);Tap(A,175);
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
        if(Draft)for(int J=0;J<10;++J)PendingSquads.choose(70+J,0);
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
    if(F==483)
    {
        UE_LOG(LogTemp,Display,TEXT("FrontCheck complete failures=%d"),Failures);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
