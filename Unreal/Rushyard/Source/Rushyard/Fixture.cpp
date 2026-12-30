#include "YardMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

using ST=Yard::SpecialTeams;
using Rules=Yard::MatchRules;
using Chain=Yard::PracticeSeries;

void AYardHUD::StartFixture()
{
    BlitzTrend=0;SawRush=false;
    Equipment.ResetMatch();
    if(Tracks)TurfWear.Reset();
    MatchClock.start(Choice[0],Choice[1]);
    // Decode both benches before kickoff so a new face never stalls a live play.
    for(int Club:Choice)for(int I=0;I<10;++I)PortraitAtlas(Squads.player(Club,I));
    OpeningDefense=PlayCorner;
    LocalClub=Choice[int(PlayCorner)];
    Downs={};Stats={};Downs.home=Squads.active?Squads.clubs[MatchNet.Active()?0:LocalSide]:Choice[0];BreakNotice=0;
    PutUnit(Choice[1],35*Yard::YardMetres,true);
    StartKick(ST::Kickoff);
}

// Change possession once, after the last return frame. Clubs retain their
// stats, colors and user through both changes of direction on a turnover.
void AYardHUD::PutUnit(int Club,float Location,bool ResetSeries)
{
    KickActive=false;
    if(ResetSeries)
    {
        Rules::first(Downs,Location);
        Stats.DrivePlays=Stats.Firsts=0;Stats.DriveYards=0;
    }
    bool SwapTeams=Choice[0]!=Club;
    if(SwapTeams)Swap(Choice[0],Choice[1]);
    PlayCorner=!MatchNet.Active() && LocalClub!=Club;
    Linebacker=false;UserCorner=9;
    Downs.change=SwapTeams;
    ResetMatch();
    Downs.ready();
    PassReset(false);
    LastSide=-1;
}

void AYardHUD::AfterSeries(bool EndDrive,bool ScheduleKick,int Club)
{
    auto& M=MatchClock;
    M.tryPlay=M.kickRun=false;
    KickActive=CallingPlay=false;BreakTime=0;
    NextOffense=Club;NextKick=ScheduleKick;
    if(M.boundary(Downs,EndDrive))
    {
        CueField(TEXT("Horn"),.5f);
        SetMenu(false);ClearMenuInput();KickWait=0;
        return;
    }
    PutUnit(Club,Downs.spot,EndDrive);
    if(ScheduleKick)StartKick(ST::Kickoff);
    else OpenBook();
}

bool AYardHUD::NextSnap()
{
    auto& M=MatchClock;
    if(M.tryPlay){AfterSeries(true,true,M.scoring);return true;}
    if(Downs.result==Chain::Safety)
    {
        AfterSeries(true,true,Choice[Downs.change?1:0]);return true;
    }
    if(Downs.result==Chain::Scored)
    {
        M.screen=Rules::Conversion;
        M.kickRun=false;KickWait=0;
        CallingPlay=false;BreakTime=0;SetMenu(false);ClearMenuInput();
        return true;
    }
    const bool End=Downs.change || M.kickRun;
    const int Club=Choice[Downs.change?1:0];
    // Ordinary downs already have their offense, series and spot. Leave
    // the standard huddle path in charge unless the interval changed.
    if(!End && M.seconds>M.runoff)return false;
    AfterSeries(End,false,Club);return true;
}

bool AYardHUD::FixtureTick(float Dt)
{
    auto& M=MatchClock;
    Dt=FMath::Min(.1f,Dt);
    auto Key=[this](FKey K){return Pressed(K);};
    const bool OK=Key(EKeys::Enter)||Key(EKeys::SpaceBar)||Key(EKeys::Gamepad_FaceButton_Bottom);
    BreakNotice=FMath::Max(0.f,BreakNotice-Dt);
    if(KickActive){TickKick(Dt);return true;}
    if(M.screen!=Rules::Field)
    {
        KickWait+=Dt;
        if(KickWait<.18f)return true;
        if(M.screen==Rules::Final)
        {
            // RoomTick handles the final screen for both connected seats.
            if(OK && !MatchNet.Active())OpenHome();
            return true;
        }
        if(M.screen==Rules::Conversion)
        {
            const bool Cpu=!MatchNet.Active() && LocalClub!=M.scoring;
            const int Margin=Downs.points[M.scoring]-Downs.points[M.rival(M.scoring)];
            const bool Two=Cpu?(Margin==-2 || Margin==1 || Margin==5) && M.period>=4:Key(EKeys::Two)||Key(EKeys::Gamepad_FaceButton_Top);
            if(Cpu?KickWait<1.f:!OK && !Two)return true;
            M.screen=Rules::Field;M.tryPlay=true;
            PutUnit(M.scoring,Yard::FieldLength-(Two?5:15)*Yard::YardMetres,true);
            if(Two)OpenBook();else StartKick(ST::ExtraPoint);
            return true;
        }
        if(OK || KickWait>5.f)
        {
            M.screen=Rules::Field;
            if(M.overtime()){PutUnit(M.otOffense(),75*Yard::YardMetres,true);OpenBook();}
            else if(M.period==3){PutUnit(M.openingReceiver,35*Yard::YardMetres,true);StartKick(ST::Kickoff);}
            else
            {
                PutUnit(NextOffense,Downs.spot,NextKick || Downs.change);
                if(NextKick)StartKick(ST::Kickoff);else OpenBook();
            }
        }
        return true;
    }
    LocalClub=Choice[int(PlayCorner)];
    const bool OtherTimeout=MatchNet.Active() && (RoomPad(true).Press(EKeys::T)||RoomPad(true).Press(EKeys::Gamepad_LeftThumbstick));
    if((Practice.ended || CallingPlay || Practice.phase==Yard::PassPractice::Ready) &&
       ((OtherTimeout && M.timeout(Squads.clubs[1-RoomAttack()])) ||
        ((Key(EKeys::T)||Key(EKeys::Gamepad_LeftThumbstick)) && M.timeout(MatchNet.Active()?Squads.clubs[RoomAttack()]:LocalClub))))
    {
        if(!Practice.ended){PassReset(false);OpenBook();}
        BreakNotice=1.6f;CueField(TEXT("Whistle1"),.4f);return true;
    }
    // Until the call is locked the player can spend a timeout to
    // cancel the between-play runoff. Browsing pages costs no time.
    if(!CallingPlay && !Practice.ended && M.runoff>0)
    {
        M.tick(M.runoff);M.runoff=0;
    }
    if(CallingPlay && !M.tryPlay)
    {
        const bool Cpu=PlayCorner && Downs.down==4 && CallTime>.55f;
        const float Range=Yard::yards(Yard::FieldLength-Downs.spot)+17;
        const int Special=MatchNet.Active()?(RoomAttack()?MatchNet.Remote:MatchNet.Local).Special:0;
        const bool Goal=Cpu?Range<=57:!PlayCorner && (Special==1||Key(EKeys::K)||Key(EKeys::Gamepad_RightThumbstick));
        const bool PuntIt=Cpu?!M.overtime() && !Goal && Downs.target-Downs.spot>1.1f &&
            !(M.period==4 && M.seconds<55 && Downs.points[Choice[0]]<Downs.points[Choice[1]]):
            !PlayCorner && (Special==2||Key(EKeys::P)||Key(EKeys::Gamepad_LeftTrigger));
        if(Goal || PuntIt){StartKick(Goal?ST::FieldGoal:ST::Punt);return true;}
    }
    // The clock runs during play, never during a slow-motion replay or a menu.
    if(!Gathering() && !Practice.ended && Practice.phase!=Yard::PassPractice::Ready && !Contest.Racing)
        M.tick(Dt*FMath::Min(BigHit.Rate(),FMath::Min(PickShot.rate(),Backfield.replaySpeed())));
    return false;
}

void AYardHUD::StartKick(ST::Kind Type)
{
    CallingPlay=false;BreakTime=0;
    ClearMenuInput();SetMenu(false);
    if(FieldGuide)FieldGuide->SetVisibility(false);
    MatchClock.tick(MatchClock.runoff);MatchClock.runoff=0;BreakNotice=0;
    KickActive=true;KickWait=KickTime=KickDebt=KickAim=KickAccuracy=0;
    FakeChoice=0;KickPhase=0;
    Kicks.setup(Game,Type,Type==ST::Kickoff?(MatchClock.safetyKick?20:35)*Yard::YardMetres:Downs.spot,FMath::Rand());
    MatchClock.safetyKick=false;
    KickPower=Kicks.cpuPower();
    KickOther=Kicks.goal()?10:Kicks.returner;
    KickUser=PlayCorner?KickOther:Kicks.kicker;
    Game.ctrl=KickUser;
    ViewYaw=Kicks.goal()?0.f:180.f;
    ViewPitch=Kicks.goal()?22.f:31.f;
    Aiming=false;
    MotionSerial=-1;KickEye=FVector::ZeroVector;
    TickKick(0.f);
    UE_LOG(LogTemp,Display,TEXT("Kicking type=%d spot=%.2f club=%d user=%d"),int(Type),Game.spot,Choice[0],KickUser);
}

void AYardHUD::FinishKick()
{
    auto& M=MatchClock;
    const auto& K=Kicks;
    if(K.outcome==ST::Return || K.outcome==ST::Recovered)
    {
        KickActive=false;
        M.kickRun=true;
        Backfield.laneTicks=0;Backfield.returnPath={};
        RepCall=0;RepTime=0;DrillTick=1;FieldControl=true;
        Backfield.exchange=false;Backfield.fumbled=false;
        DuelMoves[0]=DuelMoves[1]=CoverMove={};Contest={};BigHit={};
        Practice.script=-1;RunCall=-1;Practice.loose=false;
        Practice.tipped=false;Practice.hops=0;Practice.releaseGrade=0;
        Backfield.recovered=K.winner;
        Backfield.pickupPoint=Game.ball;Backfield.pickupHeight=Game.z;
        Backfield.gather=.30f;
        if(K.receiving)CoverFor(K.winner).result=Yard::Cornerback::Interception;
        LiveRun(K.winner,K.receiving);
        Backfield.interceptedBy=-1;
        Backfield.turn=1;
        ViewPitch=29;
        ChaseView=Aiming=false;
        ChaseTurn=0;
        ViewYaw=K.receiving?180.f:0.f;
        if(!MatchNet.Active() && K.receiving!=PlayCorner)
        {
            const int Free=NearestSelectable(Game.ball,-1,PlayCorner);
            if(Free>=0)
            {
                if(PlayCorner)UserCorner=Free;else Backfield.chosen=Free;
                if(!GameFlow && FieldView()==FieldViews::Classic)
                {
                    const auto To=Game.ball-Game.m[Free].p;
                    ViewYaw=FMath::RadiansToDegrees(FMath::Atan2(To.x,To.y));
                }
            }
        }
        FieldRange=0;
        Game.ctrl=UserSlot();
        return;
    }
    const bool Made=K.outcome==ST::Good;
    const int Award=K.kind==ST::ExtraPoint?1:3;
    if(Made)
    {
        Downs.points[Choice[0]]+=Award;
        auto& Line=Stats.Player[Choice[0]][Game.m[K.kicker].id];
        if(Award==1)++Line.XP;else ++Line.FG;
    }
    const bool Score=Made || K.kind==ST::ExtraPoint;
    if(!Score)Rules::first(Downs,K.nextSpot);
    AfterSeries(true,Score,Choice[Score?0:int(K.receiving)]);
}

float AYardHUD::StrikeAge() const
{
    if(!KickActive || Kicks.stage<ST::Approach)return -1.f;
    return Kicks.strikeTime();
}

void AYardHUD::HolderPlay(bool Keep)
{
    auto Shape=Game;
    KickActive=false;
    PassReset(false);
    Practice.script=Keep?51:44;
    Practice.side=1;
    SetScheme(CoverageMode>0?CoverageMode-1:0);
    Swap(Shape.m[0],Shape.m[3]);
    Swap(Movers[0],Movers[3]);
    for(int I=0;I<Yard::lineupSize();++I)
    {
        Game.m[I].id=Shape.m[I].id;
        Game.m[I].p=Shape.m[I].p;
        Game.m[I].v=Shape.m[I].v;
    }
    for(int J:{1,2,3,6})Practice.releasePoint[J]=Game.m[J].p-Practice.routeFor(J,0);
    Practice.holderPass=true;
    Practice.snap(Game);
    Game.ctrl=Game.carrier=0;Game.ball=Game.m[0].p;
    if(Keep){RunCall=3;LiveRun(0);}
    FakeChoice=0;
    CueField(TEXT("Lock"),.6f);
}

void AYardHUD::TickKick(float Dt)
{
    auto& K=Kicks;
    auto Key=[this](FKey Id){return Pressed(Id);};
    auto Held=[this](FKey Id){return Holding(Id);};
    if(PlayCorner && !K.goal() && Dt>0)UpdateDuelView(Dt);
    KickWait+=Dt;
    const bool Tap=Dt>0 && KickWait>.12f && (Key(EKeys::SpaceBar)||Key(EKeys::Enter)||Key(EKeys::Gamepad_FaceButton_Bottom)||Key(EKeys::LeftMouseButton));
    const bool WasDone=K.stage==ST::Done;
    if((K.blocked || K.muffed) && K.stage==ST::Loose && K.age<.24f)Dt*=.34f;
    if(WasDone)
    {
        if(Tap || KickWait>2.15f){FinishKick();return;}
        K.coast(Game,Dt);
    }
    if(!WasDone)
    {
        const bool CycleKick=Key(EKeys::Gamepad_FaceButton_Right);
        const int AimKick=PlayCorner?AimSwitch(KickUser,CycleKick):-1;
        if(AimKick>=0)KickUser=AimKick;
        else if((PlayCorner || K.stage!=ST::Ready) && (Key(EKeys::Tab)||CycleKick||(!FootballPad() && Key(EKeys::Gamepad_RightThumbstick))))
            KickUser=NearestSelectable(K.stage==ST::Flight?K.landing:Game.ball,KickUser,PlayCorner,CycleKick);
        if(MatchNet.Active())
        {
            const auto& Other=RoomPad(true);
            const bool CycleOther=Other.Press(EKeys::Gamepad_FaceButton_Right);
            const int AimOther=AimSwitch(KickOther,CycleOther);
            if(AimOther>=0)KickOther=AimOther;
            else if(CycleOther || Other.Press(EKeys::Tab))
                KickOther=NearestSelectable(K.stage==ST::Flight?K.landing:Game.ball,KickOther,true,CycleOther);
        }
        Game.ctrl=KickUser;
    }
    if(K.stage==ST::Ready)
    {
        if(PlayCorner)
        {
            if(KickWait>1.65f)
                K.kick(Game,K.goal()?0.f:FMath::FRandRange(-.5f,.5f),K.cpuPower()+FMath::FRandRange(-.05f,.06f),FMath::FRandRange(-.33f,.33f));
        }
        else
        {
            if(!KickPhase && K.goal() && KickWait>.12f)
            {
                if(Key(EKeys::One)||Key(EKeys::Gamepad_FaceButton_Left))FakeChoice=1;
                if(Key(EKeys::Two)||Key(EKeys::Gamepad_FaceButton_Top))FakeChoice=2;
                if(FakeChoice){K.kick(Game,0,.9f,0);return;}
            }
            if(!KickPhase && K.kind!=ST::Kickoff && K.kind!=ST::ExtraPoint && (Key(EKeys::N)||Key(EKeys::Gamepad_FaceButton_Right)))
            {
                KickActive=false;PassReset(false);OpenBook();return;
            }
            float AX=AxisValue(EKeys::Gamepad_LeftX);
            if(FMath::Abs(AX)<.19f)AX=0;
            float MX=0,MY=0;
            if(!MatchNet.Active())PlayerOwner->GetInputMouseDelta(MX,MY);
            if(KickPhase!=2)
                KickAim=FMath::Clamp(KickAim+Dt*(AX+float(Held(EKeys::D))-float(Held(EKeys::A)))*1.1f+MX*.0019f,-1.f,1.f);
            KickTime+=Dt;
            if(!KickPhase && Tap){KickPhase=1;KickTime=0;CueField(TEXT("Tick"),.6f);}
            else if(KickPhase==1)
            {
                KickPower=.1f+.9f*(1-FMath::Abs(1-FMath::Fmod(KickTime*1.08f,2.f)));
                if(Tap){KickPhase=2;KickTime=0;CueField(TEXT("Tick"),.6f,1.2f);}
            }
            else if(KickPhase==2)
            {
                KickAccuracy=FMath::Cos(KickTime*3.45f);
                if(Tap)K.kick(Game,KickAim,KickPower,KickAccuracy);
            }
        }
    }
    if(!WasDone && K.stage!=ST::Ready)
    {
        ReadMovement();
        const int Mask=MoveHeld|MovePending;
        Yard::V Stick{float(!!(Mask&8)-!!(Mask&2)),float(!!(Mask&1)-!!(Mask&4))};
        if(!Mask)Stick={AxisValue(EKeys::Gamepad_LeftX),AxisValue(EKeys::Gamepad_LeftY)};
        if(Stick.length()<=.19f)Stick={};
        if(Stick.length()>1)Stick=Stick.unit();
        Stick=ViewToField(Stick);
        if(PlayCorner && !K.goal() && K.stage!=ST::Loose && (Key(EKeys::F)||Key(EKeys::Gamepad_FaceButton_Top)))K.fair=true;
        KickDebt+=Dt;
        while(KickDebt>=1.f/60 && K.stage!=ST::Done)
        {
            KickDebt-=1.f/60;
            const auto Prev=K.stage;
            const int Manual=KickUser==K.kicker && Prev<ST::Flight?-1:KickUser;
            if(MatchNet.Active())
            {
                const auto& Other=RoomPad(true);
                if(Other.Press(EKeys::F)||Other.Press(EKeys::Gamepad_FaceButton_Top))K.fair=true;
                K.step(Game,1.f/60,Manual,Stick,K.fair,KickOther,RoomStick(true));
            }
            else K.step(Game,1.f/60,Manual,Stick,K.fair);
            if(FakeChoice && K.stage==ST::Approach){HolderPlay(FakeChoice==2);return;}
            if(Prev!=ST::Loose && K.stage==ST::Loose && (K.blocked || K.muffed))
            {
                const int Free=NearestSelectable(Game.ball,-1,PlayCorner);
                if(Free>=0)KickUser=Free;
                Game.ctrl=KickUser;
                CueField(TEXT("Boot"),.7f,.68f,KickUser);
            }
            if(Prev==ST::Approach && K.stage>=ST::Flight)
            {
                if(K.kind==ST::Kickoff)KickEye=FVector::ZeroVector;
                CueField(TEXT("Boot"),.75f,1.1f,K.kicker);
                if(PlayCorner && K.goal() && K.fieldable())KickUser=K.returner;
                if(!PlayCorner && KickUser==K.kicker && !K.goal())
                    KickUser=NearestSelectable(K.landing,KickUser,false);
            }
            if(K.kind!=ST::Kickoff)MatchClock.tick(1.f/60);
        }
        MovePending=0;
    }
    AnimatePlayers(Dt);
    LastSide=Game.side;
    const FVector At(Game.ball.y*100,Game.ball.x*100,Game.z*100);
    const float Air=FMath::SmoothStep(0.f,.70f,StrikeAge());
    const FVector Base(K.place.y*100,0,95);
    FVector Target=FMath::Lerp(Base,At,.86f*Air);
    Target.X+=560;
    Target.Z=FMath::Max(78.,Target.Z);
    FVector Eye=Target+FVector(-1580,60,475+Air*200);
    if(K.kind==ST::Kickoff && K.stage<ST::Flight)
    {
        // Frame the entire run-up behind the kicker. Cut on boot contact.
        const auto& Boot=Game.m[K.kicker].p;
        Target=Base+FVector(300,Boot.x*30,25);
        Eye=FVector(FMath::Min(double(K.place.y*100-1100),double(Boot.y*100-550)),Boot.x*65,460);
    }
    else if(!K.goal())
    {
        const auto& Receiver=Game.m[K.returner];
        const FVector Human(Receiver.p.y*100,Receiver.p.x*100,115);
        const auto Heading=ViewToField({0,1});
        const FVector Forward(Heading.y,Heading.x,0);
        const float Tilt=FMath::DegreesToRadians(FMath::Clamp(ViewPitch-5.f,12.f,70.f));
        Target=Human+Forward*360+(At-Human).GetClampedToMaxSize(620)*.23;
        Eye=Target-Forward*(1600*FMath::Cos(Tilt))+FVector::UpVector*(1600*FMath::Sin(Tilt));
    }
    else
    {
        const FVector Tee(K.place.y*100,0,80);
        const FVector Track=FMath::Lerp(Tee,At,double(Air));
        const FVector Posts(ST::GoalLine*100,0,450);
        Target=Track+(Posts-Track).GetClampedToMaxSize(2900)*.12;
        Eye=Track+FVector(-1510,35,475);
    }
    const float Blend=KickEye.IsNearlyZero()?1.f:1.f-FMath::Exp(-Dt*8);
    KickEye=FMath::Lerp(KickEye,Eye,Blend);KickLook=FMath::Lerp(KickLook,Target,Blend);
    Follow->SetActorLocationAndRotation(KickEye,(KickLook-KickEye).Rotation());
    Follow->GetCameraComponent()->SetFieldOfView(K.goal()?58:80);
    if(!WasDone && K.stage==ST::Done)
    {
        KickWait=0;
        UE_LOG(LogTemp,Display,TEXT("Kick result=%d slot=%d spot=%.2f blocked=%d"),int(K.outcome),K.winner,K.nextSpot,int(K.blocked));
        if(K.outcome==ST::Return || K.outcome==ST::Recovered)FinishKick();
        else CueField(K.outcome==ST::Good?TEXT("Salute"):TEXT("Whistle1"),.56f);
    }
}
