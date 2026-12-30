#include "YardMode.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/GameViewportClient.h"

void AYardHUD::SpotPlay()
{
    if(Training.active() || !DrivePractice() || !Practice.ended || Downs.result!=Yard::PracticeSeries::Pending)return;
    if(PlayCorner && GameFlow && !MatchNet.Active() && !MatchClock.kickRun && Practice.script>=0)
        BlitzTrend=FMath::Clamp(BlitzTrend+(SawRush?1:-1),0,3);
    const bool Incomplete=Practice.phase==Yard::PassPractice::Miss && !HasPick();
    const bool Takeaway=!Incomplete && Yard::defense(Game.carrier);
    const bool Touch=(MatchClock.kickRun?Kicks.insideGoal:Backfield.pickInGoal) &&
        Takeaway && !Backfield.fumbled && RepCall!=Yard::Touchdown;
    const float Spot=Touch?Yard::FieldLength-(MatchClock.kickRun?Kicks.touchSpot():20*Yard::YardMetres):Backfield.fumbled?Backfield.spill.y:Game.m[Game.carrier].p.y;
    if(RepCall==Yard::Tackle && Backfield.sackEligible && Game.carrier==0 && Spot<Game.spot &&
        !Backfield.spills && !Practice.releaseGrade && !DuelMoves[0].Diving() && !Contest.SlamWon())
    {
        RepCall=Yard::Sack;
        Game.call=Yard::Sack;Game.hit=Physical.Actor[1];
    }
    // Freeze credit before the whistle moves the chains or flips possession.
    if(MatchClock.kickRun && Kicks.kind==Yard::SpecialTeams::Kickoff)Recap={};
    else if(!Incomplete && !Touch && !Backfield.fumbled)
    {
        const bool Sack=RepCall==Yard::Sack;
        const int Slot=Sack?Physical.Actor[1]:Game.carrier;
        if(Slot>=0 && Slot<Yard::lineupSize() && (!Sack || Yard::defense(Slot)))
        {
            Recap.Club=Choice[Yard::defense(Slot)?1:0];
            Recap.Player=Squads.player(Recap.Club,Game.m[Slot].id);
            const bool Return=MatchClock.kickRun;
            Recap.Kind=Sack?FPlayRecap::Sack:
                Takeaway && Backfield.spills?FPlayRecap::Takeaway:
                Takeaway && !Return?FPlayRecap::Interception:
                Backfield.spills?FPlayRecap::Recovery:
                Return?FPlayRecap::Return:Practice.releaseGrade>0 && RelayStep<=0?FPlayRecap::Catch:FPlayRecap::Run;
            const float Start=Return?Recap.ReturnStart:Downs.spot;
            const float End=RepCall==Yard::Touchdown?(Takeaway?0.f:Yard::FieldLength):Spot;
            Recap.Yards=FMath::RoundToInt(Yard::yards((End-Start)*(Takeaway?-1.f:1.f)));
        }
    }
    if(GameFlow)
    {
        const int Club=Choice[0];
        ++Stats.DrivePlays;
        auto& Passer=Stats.Player[Club][Game.m[0].id];
        if(Practice.releaseGrade>0)
        {
            ++Passer.Attempts;
            if(!Incomplete && Backfield.interceptedBy<0)++Passer.Completions;
        }
        for(int J:Yard::Scrimmage::Defense)if(PracticeActive(J))
        {
            auto& Defender=Stats.Player[Choice[1]][Game.m[J].id];
            if(Backfield.interceptedBy==J)++Defender.Picks;
            if((RepCall==Yard::Tackle || RepCall==Yard::Sack) && Physical.Actor[1]==J && !Takeaway)
            {
                ++Defender.Stops;
                if(RepCall==Yard::Sack)++Defender.Sacks;
            }
        }
        if(!Incomplete && !Takeaway)
        {
            const float End=RepCall==Yard::Touchdown?Yard::FieldLength:Spot;
            Stats.DriveYards+=Yard::yards(End-Downs.spot);
            if(End+.0001f>=Downs.target)++Stats.Firsts;
        }
    }
    if(MatchClock.enabled)
    {
        if(!Incomplete && !MatchClock.tryPlay)
        {
            auto& Line=Stats.Player[Choice[Takeaway]][Game.m[Game.carrier].id];
            if(RepCall==Yard::Touchdown)++Line.TD;
            if(!Takeaway && !MatchClock.kickRun){++Line.Runs;Line.Yards+=Yard::yards((RepCall==Yard::Touchdown?Yard::FieldLength:Spot)-Downs.spot);}
        }
        MatchClock.whistle(Downs,Choice[0],Choice[1],Spot,Incomplete,Takeaway,RepCall==Yard::Touchdown,RepCall==Yard::Out,
            Touch,MatchClock.kickRun && Backfield.spills>0 && Takeaway!=Kicks.receiving);
    }
    else Downs.finish(Choice[0],Choice[1],Spot,Incomplete,Takeaway,RepCall==Yard::Touchdown);
    if(GameFlow)BeginReactions(Incomplete);
    UE_LOG(LogTemp,Display,TEXT("Series call=%d result=%d down=%d ball=%.2f goal=%.2f swap=%d score=%d/%d"),
        RepCall,int(Downs.result),Downs.down,Yard::yards(Downs.spot),Yard::yards(Downs.target),int(Downs.change),
        Downs.points[Choice[0]],Downs.points[Choice[1]]);
}

void AYardHUD::PassReset(bool Repeat)
{
    Recap={};
    SeriesCheck=PassCheck && FParse::Param(FCommandLine::Get(),TEXT("SeriesCheck"));
    // These two input recordings use absolute field coordinates and
    // restart at the same yard line even after a scripted turnover.
    const bool FixedDefense=FParse::Param(FCommandLine::Get(),TEXT("DefenseMovesCheck")) ||
                            FParse::Param(FCommandLine::Get(),TEXT("YardDefenseCheck"));
    if(FixedDefense)Downs={};
    if(DrivePractice())
    {
        if(Downs.home<0)Downs.home=Choice[0];
        if(Downs.change)
        {
            Swap(Choice[0],Choice[1]);
            PlayCorner=!MatchNet.Active() && !PlayCorner;
            UserCorner=Linebacker?10:9;
            ResetMatch();
        }
        if(Downs.change || Downs.result==Yard::PracticeSeries::Scored)
        {
            Stats.DrivePlays=Stats.Firsts=0;
            Stats.DriveYards=0;
        }
        Downs.ready();
    }
    Practice.scrimmage=DrivePractice() && !FixedDefense?Downs.spot:Yard::PassPractice::Line;
    if(Physical.Socket<0) Physical.Connect();
    if (Repeat) Practice.setup(Game,Practice.pattern,Practice.side);
    else Practice.next(Game,FMath::RandRange(0,40319),FMath::RandBool()?1.f:-1.f);
    if(DrivePractice() && !FixedDefense){Game.goal=Downs.target;Game.down=Downs.down;}
    const bool Covered=FParse::Param(FCommandLine::Get(),TEXT("Covered"));
    const bool SoloTest=(PassFilm || PassCheck) && !Covered;
    if(PlayCorner) CoverageMode=FMath::Max(1,CoverageMode);
    Coverage.reset(Game,PlayCorner?CoverageMode:SoloTest?0:CoverageMode);
    // Review fixtures pin their original participants. Interactive practice
    // always uses all skill positions, irrespective of the seat selected.
    const bool FullSkills=(!(PassFilm || PassCheck) || SeriesCheck || FParse::Param(FCommandLine::Get(),TEXT("SkillCheck"))) &&
        !FixedDefense;
    Backfield.setup(Game,Practice.side,FullSkills || !PlayCorner);
    Backfield.spread=FullSkills;Backfield.sackEligible=false;
    Backfield.eight=FullSkills && Yard::lineupSize()==16;
    const bool Multi=TwoDeep && (FullSkills || !(PassFilm || PassCheck) || FParse::Param(FCommandLine::Get(),TEXT("TwoDeep")) || FParse::Param(FCommandLine::Get(),TEXT("ScrimmageCheck")) || FParse::Param(FCommandLine::Get(),TEXT("PolishCheck")));
    Backfield.autoRelease=PassCheck && !SeriesCheck?1.10f:FMath::FRandRange(1.85f,2.65f);
    Backfield.hold=PassCheck?.15f:FMath::FRandRange(.05f,.34f);
    DeepCorner.reset(Game,Coverage.active && (PlayCorner || Multi) ? 3 : 0,Yard::Scrimmage::Help);
    if(!DeepCorner.active) UserCorner=8;
    if(!Coverage.active) PlayCorner=false;
    for(int K:{7,10,13,11,12,Yard::DeepSlot}){ExtraCover[K]={};ExtraPose[K]={};}
    if(FullSkills)
    {
        const float S=Practice.side;
        Game.m[2].p=Practice.routeFor(2,0);
        Practice.swingOrigin=Game.m[3].p;Practice.swingStart=.25f;
        // Seven different players per side, including after F2 cycles the primary.
        constexpr int Attack[4][7]={{3,4,7,5,6,9,0},{9,4,7,8,0,3,5},{2,5,4,7,6,9,1},{7,2,9,5,0,1,6}};
        constexpr int Stop[4][7]={{1,7,4,8,6,0,2},{1,2,4,8,7,6,3},{8,4,7,3,0,1,9},{9,2,5,4,8,3,6}};
        int Used=0;
        if(!Squads.active)for(int J:{0,1,3,2,6,4,5})
        {
            int Id=J==1?Game.picks[0][1]:Attack[Choice[0]][J==0?0:J==2?2:J==6?3:J==4?5:J==5?6:4];
            if(Used&(1<<Id))for(int Other:Attack[Choice[0]])if(!(Used&(1<<Other))){Id=Other;break;}
            Game.m[J].id=Id;Used|=1<<Id;
        }
        // Draw the fullback and last defender from unused teammates.
        // F2 can move any of the ten players into the primary receiver seat.
        if(!Squads.active && Backfield.eight)
        {
            int Best=-1;
            for(int K=0;K<10;++K)
                if(!(Used&(1<<K)) && (Best<0 || Game.force[0][K]>Game.force[0][Best]))Best=K;
            Game.m[Yard::CenterSlot].id=Best;
        }
        int Index=0,Defended=0;
        for(int J:Yard::Scrimmage::Defense)
        {
            if(J==Yard::DeepSlot && !Backfield.eight)continue;
            auto& CB=CoverFor(J);
            const int Mark=J==7?2:J==13?3:J==10?3:1;
            if(J!=8 && J!=9)CB.reset(Game,Coverage.active?CoverageMode:0,J);
            if(!Squads.active && J==Yard::DeepSlot)
            {
                int Best=-1;
                for(int K=0;K<10;++K)
                    if(!(Defended&(1<<K)) && (Best<0 || Game.skill[1][K].cover>Game.skill[1][Best].cover))Best=K;
                Game.m[J].id=Best;
            }
            else if(!Squads.active)Game.m[J].id=Stop[Choice[1]][Index++];
            if(!Squads.active)Defended|=1<<Game.m[J].id;
            if(!CB.active){Backfield.inactive|=1<<J;continue;}
            CB.mark=Mark;CB.zone=J==9 || J==13 || J==Yard::DeepSlot;
            const auto Start=Game.m[Mark].p;
            if(J==Yard::DeepSlot)Game.m[J].p={-1.9f*S,Game.spot+FMath::Min(16.5f,6.45f+.51f*(Yard::FieldLength-Game.spot))};
            else if(J==9)Game.m[J].p={Backfield.eight?1.9f*S:0.f,Game.spot+FMath::Min(11.8f,4.7f+.38f*(Yard::FieldLength-Game.spot))};
            else if(J==13)Game.m[J].p={3.35f*S,Game.spot+3.7f};
            else if(J==10)Game.m[J].p={-2.1f*S,Game.spot+4.6f};
            else if(J!=8)Game.m[J].p=Start+Yard::V{(J==7?-S:S)*(CoverageMode==2?.95f:-.72f),CoverageMode==3?4.6f:2.65f};
            for(auto& Read:CB.history)Read={Start,{}};
            CB.face=(Start-Game.m[J].p).unit();
        }
        if(Squads.active)
        {
            for(int Unit=0;Unit<2;++Unit)
            {
                const int Team=Squads.team(Choice[Unit]);
                for(int R=0;R<(Backfield.eight?8:7);++R)
                    Game.m[Yard::MatchSquads::Positions[Unit][R]].id=Squads.starter[Team][Unit][R];
            }
        }
        else if(PackageIndex&2)
        {
            // The local club keeps its offensive seven on defense. Opponents
            // retain their own personnel. Preserve the eighth roster seat.
            const int Club=Choice[1];
            if(Club==LocalClub)
            {
                constexpr int TowardDefense[]={9,8,7,13,10,11,12};
                int Taken=0;
                for(int N=0;N<7;++N)
                {
                    Game.m[TowardDefense[N]].id=Attack[Club][N];
                    Taken|=1<<Attack[Club][N];
                }
                if(Backfield.eight)
                {
                    int Spare=-1;
                    for(int N=0;N<10;++N)if(!(Taken&(1<<N)) && (Spare<0 || Game.force[1][N]>Game.force[1][Spare]))Spare=N;
                    Game.m[Yard::DeepSlot].id=Spare;
                }
            }
        }
        Backfield.alignLine(Game);
        for(int J:Yard::Scrimmage::Defense)
            Game.m[J].p.y=FMath::Min(Game.m[J].p.y,Yard::FieldLength+Yard::EndZone-1.2f);
        if(PlayCorner && Linebacker && UserCorner==9)UserCorner=10;
        if(!PracticeActive(UserCorner))UserCorner=8;
    }
    else if(PlayCorner)
    {
        // One man corner and one user-selected underneath or deep assignment.
        // Indianapolis uses Grove Street as its box defender in this ten-player roster.
        constexpr int Man[]={1,1,8,9}, Safety[]={6,7,0,3}, Box[]={8,6,3,4};
        const int TeamIndex=Choice[1];
        Game.m[8].id=Man[TeamIndex];
        Game.m[9].id=Linebacker?Box[TeamIndex]:Safety[TeamIndex];
        Game.m[9].p.y=Game.spot+(Linebacker?4.3f:9.5f);
        DeepCorner.face=(Game.m[1].p-Game.m[9].p).unit();
    }
    RoutePaint();
    Game.ctrl=UserSlot();
    CornerPose=ZonePose={};
    RunnerAI={};
    Gloves={};
    AirDivePressed=false;
    SkillStick={};Game.shove=0;
    ArmReady=StripUntil=Game.powerUntil=-1;
    StripSlot=Game.powerSlot=-1;
    LooseSelection=AirSelection=LastSelection=-1;
    for(auto& Move:AirMoves)Move={};
    Personality.reset();CutLive=false;CutAngle=0;
    BallCover=StyleBeat=NextShed=SlotMotion=0;ProtectHeld=false;ExtraBlitz=-1;
    WhistleTime=0;
    SawRush=false;
    RelayStep=0; ExchangeTime=0; RunCall=-1; DefenseCall=0; EscapeLane={};
    Physical.ClearRecoveries();
    Physical.ResetOne(0,1);
    CpuCadence=FMath::FRandRange(1.65f,3.05f);
    RepCall=DefenderReady=0;
    RepStarted=false;
    RepTime=LastBallEdge=0;
    BigHit={}; Contest={}; HaveContactFrame=false;
    Game.injury=0;
    DuelMoves[0]=DuelMoves[1]=CoverMove={};
    ChaseView=false; ChaseTurn=ReturnYaw=0;
    DuelRequests[0]=DuelRequests[1]=FDuelMove::Idle;
    SpinBuffer=0;
    DiveAim=SpinStick={};
    ViewNotice=2.75f;FieldRange=0; ViewYaw=!GameFlow && PlayCorner && FieldView()==FieldViews::Classic?180:0;
    ViewPitch=29;
    MotionSerial=-1;
    ControlSeat=PlayCorner?1:0;
    ReleasePoint=FVector::ZeroVector;
    MovePending=0;
    UE_LOG(LogTemp,Display,TEXT("Throwing route=%d side=%.0f"),Practice.pattern,Practice.side);
}

void AYardHUD::PassInput(bool Snap)
{
    if(GameFlow && Practice.ended)return;
    using P=Yard::PassPractice;
    auto Press=[this](FKey Key){ return Pressed(Key); };
    auto Down=[this](FKey Key){ return Holding(Key); };
    static const bool DefenseCheck=FParse::Param(FCommandLine::Get(),TEXT("YardDefenseCheck"));
    if(DefenseCheck)
    {
        const int Step=++PassFrame;
        if(Step==1) {Practice.pattern=P::Slant; Practice.side=1; PassReset(true);}
        auto TestPress=[&](int At,FKey Key)
        {
            if(Step==At || Step==At+2)
                PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                    Key,Step==At?IE_Pressed:IE_Released,Step==At?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        TestPress(33,EKeys::SpaceBar);
        MoveHeld=Step>=39 && Step<55?2:0;
        TestPress(161,EKeys::T);
        TestPress(169,EKeys::F5);
        TestPress(184,EKeys::Tab);
        TestPress(193,EKeys::Tab);
        TestPress(204,EKeys::V);
        TestPress(216,EKeys::V);
        TestPress(227,EKeys::SpaceBar);
        if(Step%10==0 || Step==188 || Step==198 || Step==214)
            UE_LOG(LogTemp,Display,TEXT("CoverageTest frame=%d user=%d LB=%d RB=%d visible=%d pair=%d/%d depth=%.2f x=%.2f phase=%d ball=%d"),
                Step,UserSlot(),int(Linebacker),int(Backfield.hasBack),int(Bodies[3]->IsVisible()),
                Game.m[8].id,Game.m[9].id,Game.m[9].p.y-P::Line,Game.m[9].p.x,int(Practice.phase),int(Practice.airborne));
        if(Step>360) FPlatformMisc::RequestExit(false);
    }
    if((PassFilm || PassCheck) && SignatureReview())return;
    if(Contest.Racing || Contest.Special())
    {
        if(!GameFlow && Press(EKeys::T)) PassReset(true);
        return;
    }
    const bool CanSwitch=Backfield.fumbled || (Practice.phase==P::Flight && Practice.airborne) ||
        (PassDuel()?ControlSeat==1:PlayCorner);
    const bool Cycle=Press(EKeys::Gamepad_FaceButton_Right) && CanSwitch &&
        (FootballPad() || (PlayCorner && GameFlow));
    if(!Cycle && PlayCorner && !HasPick() && !KickActive && !Contest.Racing && !CoverMove.Kind)
    {
        const int Aimed=AimSwitch(UserSlot(),false);
        if(Aimed>=0)
        {
            if(Backfield.fumbled)LooseSelection=Aimed;
            else {UserCorner=Aimed;Linebacker=Aimed==10;}
            Game.ctrl=Aimed;
        }
    }
    if(Press(EKeys::Tab) || Cycle || (!FootballPad() && Press(EKeys::Gamepad_RightThumbstick)))SelectNearest(Cycle);
    ReadContextControls();
    const bool Modern=FootballPad();
    const bool RelayPending=Yard::Calls::relay(Practice.script) && RelayStep>=0;
    const bool Exchange=!Practice.splitBack && !Practice.holderPass && !RelayPending && !PlayCorner && !Game.committed && Practice.phase<=P::Reading && !DuelMoves[0].Kind &&
        (Press(EKeys::H) || (Modern ? (Practice.phase==P::Reading && Backfield.hasBack &&
          Press(EKeys::Gamepad_FaceButton_Bottom)) : Press(EKeys::Gamepad_RightTrigger)));
    const FKey PassKeys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
    const FKey NumKeys[]={EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour};
    const FKey OldKeys[]={EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Left,
        EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_FaceButton_Right};
    const FKey Face[]={EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_RightShoulder};
    FKey PadKeys[4];
    for(int I=0;I<4;++I)PadKeys[I]=Modern?Face[FieldPad::Target[I]]:OldKeys[I];
    const bool Modifier=Backfield.spread && Down(EKeys::Gamepad_LeftTrigger);
    int Target=-1;
    if(!PlayCorner && !RelayPending && RunCall<0 && !Exchange && !Backfield.exchange && Practice.phase<=P::Reading &&
        !Practice.ended && !Game.committed && !DuelMoves[0].Kind)
        for(int K=0;K<(Backfield.spread?4:1);++K)
            if(Press(PassKeys[K]) || Press(NumKeys[K]) || ((Modern ? Practice.phase==P::Reading : Modifier==(K!=0)) && Press(PadKeys[K]))) {Target=K;break;}
    const bool Throw=Target>=0;
    Snap|=Press(EKeys::Gamepad_FaceButton_Bottom) && Practice.phase!=P::Flight;
    const bool ChangeRole=((PlayCorner || !GameFlow) && Press(EKeys::F5)) || (PlayCorner && Press(EKeys::Gamepad_FaceButton_Top));
    if (!MatchNet.Active() && Practice.phase==P::Ready && (Press(EKeys::V) || Press(EKeys::Gamepad_Special_Left) || ChangeRole))
    {
        if(ChangeRole)
        {
            if(PlayCorner){Linebacker=Backfield.spread?UserCorner!=10:!Linebacker; UserCorner=Linebacker && Backfield.spread?10:9;}
            else TwoDeep=!TwoDeep;
        }
        else {PlayCorner=!PlayCorner;UserCorner=PlayCorner?(Backfield.spread && Linebacker?10:9):8;}
        if(GameFlow && ChangeRole && PlayCorner){Game.ctrl=UserCorner;return;}
        if(PlayCorner || (TwoDeep && Press(EKeys::F5))) CoverageMode=FMath::Max(1,CoverageMode);
        PassReset(true);
        if(GameFlow)OpenBook();
        return;
    }
    if (PassCheck || PassFilm)
    {
        static const bool Scrim=FParse::Param(FCommandLine::Get(),TEXT("ScrimmageCheck"));
        if(SeriesCheck && FParse::Param(FCommandLine::Get(),TEXT("GaitReel")))
        {
#include "GaitReel.inl"
        }
        if(SeriesCheck)
        {
#include "SeriesCheck.inl"
        }
        if(PassCheck && FParse::Param(FCommandLine::Get(),TEXT("SkillCheck")))
        {
#include "SkillCheck.inl"
        }
        else if(PassCheck && FParse::Param(FCommandLine::Get(),TEXT("PolishCheck")))
        {
#if !UE_BUILD_SHIPPING
            // During real-time testing inject play changes at 3.75 s intervals.
            // No simulation ticks or rendering frames are forced by this clock.
            if(FParse::Param(FCommandLine::Get(),TEXT("LiveRate")))
            {
                static double StartTime=FPlatformTime::Seconds();
                const int Now=int((FPlatformTime::Seconds()-StartTime)*60.);
                if(Now<PassFrame){MoveHeld=1;return;}
                // Preserve the start of each trial and its outcome sample
                // even if the render thread missed a frame boundary.
                if(PassFrame%225!=0)
                {
                    const int Next=PassFrame%225<=222?222:225;
                    PassFrame=FMath::Min(Now,PassFrame+Next-(PassFrame%225));
                }
            }
#endif
            const int Test=PassFrame/225,Step=PassFrame++%225;
#if !UE_BUILD_SHIPPING
            if((Test==1 || Test==2 || Test==3 || Test==6 || Test==7) && Step<208 && !(Step%2) &&
               FParse::Param(FCommandLine::Get(),TEXT("TackleReel")))
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Tackle-%04d.png"),PassFrame),false,false);
#endif
            if(Test>=8){UE_LOG(LogTemp,Display,TEXT("Polish complete"));FPlatformMisc::RequestExit(false);return;}
            if(!Step)
            {
                PlayCorner=false;CoverageMode=1;TwoDeep=true;Practice.pattern=P::Go;Practice.side=1;
                PassReset(true);Practice.snap(Game);
                Game.m[0].p={-9,30};Game.m[1].p={-8,40};Game.m[3].p={0,36};
                Game.m[8].p={0,49};Game.m[9].p={6,56};
                LiveRun(3);
                if(Test==0){Game.m[3].p={0,89};Game.m[3].v={0,7};}
                if(Test==1 || Test==2)
                {
                    Game.m[3].p={-11,29};
                    Game.m[1].p=Test==1?Yard::V{1,43}:Yard::V{-8,26};
                    Game.m[8].p=Test==2?Yard::V{1,43}:Yard::V{10,69};
                    Backfield.drop({1,44},.48f,{-3.6f,0},1);
                }
                if(Test==7)
                {
                    for(int J:{0,1,3,8,9})Game.m[J].down=1.5f;
                    Game.m[1].p={1,43};
                    Backfield.drop({1,44},.48f,{-3.6f,0},1);
                }
                if(Test==3){Game.m[1].p={0,37.04f};Game.m[1].v={0,-6};Game.m[3].v={0,7};}
                if(Test==4 || Test==5)
                {
                    const int Runner=Test==4?3:0;
                    Game.m[Runner].p={0,36};Game.m[Runner].v={0,6};
                    Game.m[1].p={1,40};Game.m[1].v={0,6};
                    Game.m[8].p={0,44};Game.m[8].v={0,-7};
                    LiveRun(Runner);
                }
                if(Test==6)
                {
                    Game.m[8].p={0,39};Game.m[8].v={0,-5};
                    Game.m[9].p={1,41};Game.m[9].v={0,-7};
                    Game.m[3].v={0,7};
                }
            }
            MoveHeld=1;
            if(Step==222)UE_LOG(LogTemp,Display,TEXT("Polish test=%d user=%d runner=%d y=%.2f call=%d spill=%d recovered=%d friendly=%d pile=%d"),
                Test,UserSlot(),Game.carrier,Game.m[Game.carrier].p.y,RepCall,int(Backfield.fumbled),Backfield.recovered,Backfield.friendly,Backfield.pile);
            return;
        }
        else if(Scrim)
        {
            const int Test=PassFrame/320,Step=PassFrame++%320;
            if(Test>=10){ UE_LOG(LogTemp,Display,TEXT("Practice check complete")); FPlatformMisc::RequestExit(false); return; }
            if(!Step)
            {
                PlayCorner=false;UserCorner=8;CoverageMode=Test==8?0:1;TwoDeep=true;
                Practice.pattern=P::Go;Practice.side=1;PassReset(true);
            }
            auto Input=[&](int At,FKey K)
            {
                if(Step==At || Step==At+2)
                    PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                        K,Step==At?IE_Pressed:IE_Released,Step==At?1.f:0.f,false,FPlatformTime::Cycles64()));
            };
            MoveHeld=0;
            if(Test==2 || Test==4) Input(7,EKeys::V);
            if(Test==2) Input(13,EKeys::Tab);
            Input(21,Test==1?EKeys::H:EKeys::SpaceBar);
            if(Test==0 || Test==1 || Test==5 || Test==6 || Test==8) MoveHeld=Step>24?1:0;
            if(Test==3 || Test==7 || Test==9) Input(84,EKeys::One);
            if(Test==5 || Test==8) Input(79,EKeys::LeftMouseButton);
            if(Test==6) MoveHeld=Step>24?4:0;
            if((Test==3 || Test==4) && Step==113)
            {
                // Optional return lane fixture with a free safety between
                // the intercepting corner and a receiver closing from depth.
                if(Test==4 && FParse::Param(FCommandLine::Get(),TEXT("ReturnBlockCheck")))
                {
                    Game.m[8].p={0,36}; Game.m[8].v={0,-5};
                    Game.m[9].p={2,33}; Game.m[9].v={-2,-5};
                    Game.m[1].p={1,29}; Game.m[1].v={0,6};
                }
                Coverage.pick(Game,Practice);LiveRun(8,true);
            }
            if(Test==3) Input(151,EKeys::Tab);
            if(Test==4 && Step>154) MoveHeld=4;
            if(Test==7 && Step==111 && Practice.airborne)
            {
                Practice.deflect(Game,{0,1},1.2f,true);
            }
            if(Test==9 && Step==111 && Practice.airborne)
            {
                Game.ball=Game.m[1].p+Yard::V{0,.72f};
                Game.z=.68f;
                Game.m[8].p=Game.ball+Yard::V{.18f,1.35f}; Game.m[8].v={0,-6};
                Practice.deflect(Game,{.2f,1.7f},-3.6f,true);
            }
            if(Step==65 || Step==130 || Step==174 || Step==309)
                UE_LOG(LogTemp,Display,TEXT("Practice check test=%d frame=%d ctrl=%d runner=%d pair=%d end=%d yaw=%.0f pos=%.2f speed=%.2f flight=%d hops=%d"),
                    Test,Step,UserSlot(),Game.carrier,Physical.Actor[1],int(Practice.ended),ViewYaw,Game.m[Game.carrier].p.y,Game.m[Game.carrier].v.length(),int(Physical.Flying),Practice.hops);
        }
        else
        {
        static const bool Grid=PassCheck && FParse::Param(FCommandLine::Get(),TEXT("CatchGrid"));
        if (Grid)
        {
            static const bool Export=FParse::Param(FCommandLine::Get(),TEXT("ReceiverArchive")) || FParse::Param(FCommandLine::Get(),TEXT("FilmCatches"));
            const int Span=Export?139:101;
            const int CaseID=PassFrame/Span, Beat=PassFrame++%Span;
            if (CaseID>=RushCatch::Window::Count) { FPlatformMisc::RequestExit(false); return; }
            MoveHeld=0;
            if (!Beat)
            {
                Practice.pattern=P::Go; Practice.side=1;
                PassReset(true); Practice.grid=CaseID; Practice.snap(Game);
            }
            if (Beat==30) Practice.fire(Game);
            if (Practice.charging) Practice.button(Game,true);
            return;
        }
        static const bool PoseTrials=PassCheck && FParse::Param(FCommandLine::Get(),TEXT("PoseBench"));
        static const bool Controls=PassCheck && FParse::Param(FCommandLine::Get(),TEXT("CarrierCheck"));
        static const bool AllGrabs=PassCheck && FParse::Param(FCommandLine::Get(),TEXT("AllGrabs"));
        const int Frame=PassFrame%340;
        static const bool RawReel=PassFilm && FParse::Param(FCommandLine::Get(),TEXT("RawReel"));
        if ((AllGrabs || RawReel) && !PassFrame)
        {
            // Raw pixels keep the offscreen review pass independent of PNG
            // compression. Encode after rendering and remove the scratch frames.
            const FString Dir=FPaths::ProjectSavedDir()/TEXT("CatchReview");
            IFileManager::Get().MakeDirectory(*Dir,true);
            UGameViewportClient::OnScreenshotCaptured().AddWeakLambda(this,
                [this,Dir](int32 W,int32 H,const TArray<FColor>& Pixels)
                {
                    const FString Out=Dir/(RawReel ?
                        FString::Printf(TEXT("CatchReel-%d-%03d.bgra"),(PassFrame-1)/340,(PassFrame-1)%340) :
                        FString::Printf(TEXT("%05d.bgra"),PassFrame-1));
                    TArrayView64<const uint8> Raw(reinterpret_cast<const uint8*>(Pixels.GetData()),int64(W)*H*4);
                    if (!FFileHelper::SaveArrayToFile(Raw,*Out))
                        UE_LOG(LogTemp,Error,TEXT("Failed to save %s"),*Out);
                });
        }
        const int TakeIndex=PassFrame/340;
        // Re-stage selected input sequences from the automated practice
        // run with the sideline camera. Outcomes still use live glove IK.
        static const bool CoverReview=PassFilm && FParse::Param(FCommandLine::Get(),TEXT("CoverageReel"));
        constexpr int Examples[]={7,77,70,6};
        static const bool ContactCheck=FParse::Param(FCommandLine::Get(),TEXT("CatchContactCheck"));
        constexpr int Reps[]={77,77,77,77,71,6,7,5,1,4,35,2,70,71,76,66};
        static const bool RareCheck=FParse::Param(FCommandLine::Get(),TEXT("RareCheck"));
        const int Trial=RareCheck?66:ContactCheck?Reps[TakeIndex%UE_ARRAY_COUNT(Reps)]:
            CoverReview ? Examples[TakeIndex%UE_ARRAY_COUNT(Examples)] : TakeIndex;
        static const bool MakeReel=FParse::Param(FCommandLine::Get(),TEXT("CatchReel"));
        static const bool HighOnly=FParse::Param(FCommandLine::Get(),TEXT("HighOnly"));
        const int DemoIndex=(Trial/2)%3;
        const int Case=PassFilm && !CoverReview?(MakeReel?DemoIndex+1:1):Trial<90 ? 1+Trial/30 : Trial<98 ? 0 : 4;
        const int Lane=Trial%10;
        const bool Pad=!PassFilm && Trial%2;
        const int Start=PassFilm && !CoverReview?(MakeReel && DemoIndex==0?81:104):Lane==8?36:Lane==9?172:82;
        const int Kind=PassFilm && !CoverReview?(MakeReel?(DemoIndex==0?0:DemoIndex==1?2:1):1):Trial/10%3;
        ++PassFrame;
        if (!Frame)
        {
            if (TakeIndex>=(RareCheck?1:ContactCheck?int(UE_ARRAY_COUNT(Reps)):CoverReview?int(UE_ARRAY_COUNT(Examples)):PoseTrials?5:Controls?8:AllGrabs?RushCatch::Window::Count:PassFilm?(MakeReel?(HighOnly?2:6):1):106))
            {
                UE_LOG(LogTemp,Display,TEXT("Throwing FINAL completions=%d attempts=%d"),Practice.catches,Practice.attempts);
                FPlatformMisc::RequestExit(false);
                return;
            }
            constexpr int Routes[]={P::Go,P::Curl,P::Post};
            if(FParse::Param(FCommandLine::Get(),TEXT("Covered"))) CoverageMode=1+(Trial/8)%3;
            Practice.pattern=PassFilm && !CoverReview?(MakeReel?Routes[DemoIndex]:P::Post):Lane==9?P::Out:Lane%P::Count;
            Practice.side=Trial%16<8?1.f:-1.f;
            if (PoseTrials) Practice.pattern=Trial==4?P::Dig:P::Go;
            PassReset(true);
            if(AllGrabs)Practice.grid=TakeIndex;
        }
        // Exercise the player controller's actual key bindings. These
        // events are delivered to WasInputKeyJustPressed on the next tick.
        auto Tap=[&](FKey Key,int Start,int Length=2)
        {
            if (Frame==Start || Frame==Start+Length)
                PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                    Key,Frame==Start ? IE_Pressed : IE_Released,
                    Frame==Start ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
        };
        if (PoseTrials)
        {
            Tap(EKeys::SpaceBar,24);
            MoveHeld=0;
            if (Trial<2)
            {
                ViewYaw=Trial==1 && Frame>=91 ? 180.f : 0.f;
                MoveHeld=Frame>=34 && (Frame<91 || Trial==1)?1:0;
            }
            else
            {
                if (Trial==2) MoveHeld=Frame>=49 && Frame<104 ? 8 : 0;
                Tap(EKeys::One,82,Trial==2?22:3);

            }
        }
        else if (Controls)
        {
            // Press the actual bindings through the snap, rollout, release
            // and catch. Last two reps check a QB dive and a chained dive.
            Tap(Pad?EKeys::Gamepad_FaceButton_Bottom:EKeys::SpaceBar,24);
            const FKey Moves[]={EKeys::Q,EKeys::Gamepad_DPad_Right,EKeys::X,EKeys::Gamepad_FaceButton_Top,
                EKeys::RightMouseButton,EKeys::Gamepad_DPad_Up,EKeys::LeftMouseButton,EKeys::Gamepad_DPad_Up};
            Tap(Moves[Trial],34);
            if (Trial==7) Tap(EKeys::Gamepad_RightShoulder,53);
            if (Trial<6)
            {
                MoveHeld=(Frame>=97 && Frame<133)?8:0;
                Tap(Pad?EKeys::Gamepad_FaceButton_Left:EKeys::One,106,22);
                Tap(Trial==5 ? EKeys::Gamepad_RightShoulder : Moves[Trial],245);
                Tap(Pad?EKeys::Gamepad_FaceButton_Bottom:EKeys::Enter,319);
            }
            if (Frame==330)
                UE_LOG(LogTemp,Display,TEXT("Carrier check rep=%d state=%d ended=%d"),Trial,Practice.phase,int(Practice.ended));
        }
        else
        {
            Tap(Pad?EKeys::Gamepad_FaceButton_Bottom:EKeys::SpaceBar,PassFilm && !CoverReview?35:24);
            Tap(Pad?EKeys::Gamepad_FaceButton_Left:EKeys::One,Start,Kind==0?3:Kind==1?12:22);
            const int Pick=Start+25;
            if (Case==4) Tap(Pad?EKeys::Gamepad_RightShoulder:EKeys::LeftMouseButton,Pick);
            MoveHeld=Frame>=38 && Frame<75 && Start>75 ? (Trial%16<8?6:9) : 0;
            if (Practice.phase==P::Complete && Practice.since>(Case==2?.67f:.25f) && Frame<315)
                MoveHeld=PassFilm && MakeReel ? (Case==3?3:1) : 9;
        }
        if (ContactCheck)
        {
            if (!Frame) UE_LOG(LogTemp,Display,TEXT("CatchCheck rep=%d trial=%d"),TakeIndex,Trial);
            if (TakeIndex<5)
            {
                constexpr int At=159;
                const FKey Moves[]={EKeys::Q,EKeys::SpaceBar,EKeys::RightMouseButton,EKeys::LeftMouseButton};
                if(TakeIndex<4) Tap(Moves[TakeIndex],At);
                if(Frame>=155) MoveHeld=TakeIndex==4?0:1;
            }
            if(TakeIndex>=9 && Practice.phase==P::Flight && Practice.airborne)
            {
                const float Left=Practice.left(Game);
                if((TakeIndex<12 && Practice.loose) ||
                    (TakeIndex>=12 && Left<.06f && Practice.intent!=P::LayoutCatch))
                    Practice.choose(Game,P::LayoutCatch);
            }
        }
        if(RareCheck)
        {
            if(Practice.phase==P::Flight && Practice.airborne && Practice.left(Game)<.06f && Practice.intent!=P::LayoutCatch)
                Practice.choose(Game,P::LayoutCatch);
            if(Frame==172 || Frame==204 || Frame==278)
            {
                UE_LOG(LogTemp,Display,TEXT("Rare test frame=%d rate=%.3f since=%.4f user=%d"),Frame,Backfield.replaySpeed(),Practice.since,UserSlot());
                if(PassFilm) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("RouteLab-%d.png"),Frame),false,false);
            }
        }
        if (Frame==315)
            UE_LOG(LogTemp,Display,TEXT("Throwing exit state=%d carrier=%d speed=%.2f"),Practice.phase,Game.ctrl,Game.m[1].v.length());
        if (Frame==64)
            UE_LOG(LogTemp,Display,TEXT("Throwing QB speed=%.2f"),Game.m[0].v.length());
        if (PassFilm && MakeReel && Frame>=12 && Frame<316 &&
            (CoverReview || Trial%2==0 || (Frame>=88 && Frame<=294)))
        {
            if (RawReel) FScreenshotRequest::RequestScreenshot(false);
            else FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s-%d-%03d.png"),HighOnly?TEXT("HighCatch"):TEXT("CatchReel"),Trial,Frame),false,false);
        }
        else if (PassFilm && !MakeReel && (PassFrame==25 || PassFrame==90 || PassFrame==123 || PassFrame==145 || PassFrame==185 || PassFrame==220))
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("RouteLab-%d.png"),PassFrame),false,false);
        }
    }
    else if (!GameFlow && Practice.phase==P::Ready && (Press(EKeys::F3) || Press(EKeys::F4)))
    {
        CoverageMode=Press(EKeys::F3)?(PlayCorner?1+(CoverageMode+1)%3:CoverageMode?0:1):1+CoverageMode%3;
        PassReset(true);
        return;
    }
    else if (!GameFlow && Practice.phase==P::Ready && (Press(EKeys::F1) || Press(EKeys::F2)))
    {
        if (Press(EKeys::F1))
        {
            Downs={};
            Choice[0]=(Choice[0]+1)%4;
            Choice[1]=(Choice[0]+1)%4;
            ResetMatch();
        }
        else
        {
            int Next=(Game.picks[0][1]+1)%10;
            if (Next==Game.picks[0][0]) Next=(Next+1)%10;
            Game.picks[0][1]=Next;
        }
        PassReset(true);
        return;
    }
    else if (!GameFlow && (Press(EKeys::T) || ((!Modern || Practice.phase==P::Ready || Practice.ended) && Press(EKeys::Gamepad_LeftShoulder)))) { PassReset(true); return; }
    else if (!GameFlow && (Press(EKeys::N) || (!Throw && (!Modern || Practice.ended) && Press(EKeys::Gamepad_FaceButton_Right)))) { PassReset(false); return; }

    if (Snap && Practice.ended) { PassReset(false); Practice.snap(Game); return; }
    if (Practice.phase==P::Ready)
    {
        if(GameFlow && PlayCorner && !PassCheck)
        {
            CpuCadence-=FMath::Min(GetWorld()->GetDeltaSeconds(),.1f);
            Snap=CpuCadence<=0.f;
        }
        if(GameFlow && !Snap)return;
        if(Snap || Throw || Exchange)Practice.snap(Game);
        if(GameFlow && Snap)
        {
            if(RunCall==3)LiveRun(0);
            else if(RunCall==0 || RunCall==1 || RunCall==4 || RunCall==7)Backfield.exchange=true;
            return;
        }
    }
    if(((RunCall==2 && Game.clock>=.48f) || (RunCall==5 && Game.clock>=.25f)) && Practice.phase==P::Reading)Backfield.exchange=true;
    if(Exchange) Backfield.exchange=true;
    auto Deliver=[&](int To)
    {
        if(To!=Game.receiver && Physical.Tick>=0)
        {
            for(int J:Physical.Actor)Physical.Detach(J);
            Physical.ResetOne(To,Backfield.nearest(Game,To,DeepCorner.active),true);
        }
        Practice.selectTarget(Game,To);
        Practice.fire(Game);
        UE_LOG(LogTemp,Display,TEXT("Practice target=%d cpu=%d time=%.2f"),To,int(PlayCorner),Game.clock);
    };
    if(Modern && !PlayCorner && Practice.phase==P::Flight && Practice.airborne && UserSlot()==Game.receiver)
    {
        using W=RushCatch::Window;
        const float InputAge=MatchNet.Active() && RoomAttack()==1?MatchNet.GuestCatchAge(Practice.left(Game)):0.f;
        if(Press(EKeys::Gamepad_FaceButton_Top))Practice.requestCatch(Game,W::Jump,InputAge);
        else if(Press(EKeys::Gamepad_FaceButton_Bottom))Practice.requestCatch(Game,W::Gather,InputAge);
        else if(Press(EKeys::Gamepad_FaceButton_Left))Practice.requestCatch(Game,W::Stride,InputAge);
    }
    if (Practice.phase==P::Flight && Practice.airborne &&
        !(PlayCorner && CoverFor(UserCorner).playIntent>0) &&
        (Press(EKeys::LeftMouseButton) || Press(EKeys::Gamepad_RightShoulder)))AirDivePressed=true;
    if(PlayCorner)
    {
        if(Practice.phase==P::Reading && !Backfield.exchange && RunCall<0)
        {
            const bool Ready=Backfield.readyToPass(Game,DrivePractice());
            const bool Hot=GameFlow && Practice.script>=0 && SawRush && Game.clock>=(BlitzTrend>=2?.63f:.93f) &&
                !Yard::Calls::relay(Practice.script);
            if(!Ready && !Hot)return;
            const int TargetSlot=GameFlow?ReadPocket(Hot && !Ready):Backfield.spread?Backfield.readField(Game):1;
            if(TargetSlot>=0)
            {
                if(Hot)Backfield.hold=.32f;
                Deliver(TargetSlot);
            }
            else if(TargetSlot==-1)
            {
                // Commit to an open gap at the line. Evaluate only once so
                // defenders can still close it without the QB zigzagging.
                const auto From=Game.m[0].p;
                float BestLane=-100;
                for(float Lateral:{0.f,-2.4f,2.4f,-4.6f,4.6f})
                {
                    const Yard::V Lane{FMath::Clamp(From.x+Lateral,-Yard::Sideline+1.f,Yard::Sideline-1.f),Game.spot+1.5f};
                    float Space=9.f;
                    for(int J:Yard::Scrimmage::Defense)if(PracticeActive(J) && Game.m[J].down<=0)
                    {
                        const auto& Opp=Game.m[J];
                        const auto Gap=Opp.p+Opp.v*.32f-From;
                        const auto D=Lane-From;
                        const float Fraction=FMath::Clamp(Yard::Drive::dot(Gap,D)/FMath::Max(.01f,Yard::Drive::dot(D,D)),.12f,1.f);
                        Space=FMath::Min(Space,(Gap-D*Fraction).length()+(Game.block[J].other>=0?1.f:0.f));
                    }
                    const float Grade=Space-.18f*FMath::Abs(Lateral);
                    if(Grade>BestLane){BestLane=Grade;EscapeLane=Lane;}
                }
                LiveRun(0);return;
            }
        }
        Practice.button(Game,Game.travel<Backfield.hold);
        return;
    }
    if (Throw && Practice.phase==P::Reading)
    {
        Deliver(FieldPad::Slot[Target]);
        Practice.highPass=Modern && Down(EKeys::Gamepad_LeftShoulder);
    }
    const int KeyIndex=Game.receiver==2?1:Game.receiver==3?2:0;
    if(Practice.discard)return;
    Practice.button(Game,(Game.receiver==3 && (Down(PassKeys[3]) || Down(NumKeys[3]) || Down(PadKeys[3]))) || Down(PassKeys[KeyIndex]) || Down(NumKeys[KeyIndex]) || Down(PadKeys[KeyIndex]));
    if (Practice.phase==P::Flight)
    {
        Practice.plant=Movers[Game.receiver].Step-FMath::FloorToFloat(Movers[Game.receiver].Step)<.5f?1.f:-1.f;
        if (!Practice.airborne && (Press(EKeys::LeftMouseButton) || (!Modern && Press(EKeys::Gamepad_RightShoulder)))) Practice.choose(Game,P::LayoutCatch);
    }
}
