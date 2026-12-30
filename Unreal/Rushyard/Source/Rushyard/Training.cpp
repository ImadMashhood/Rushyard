#include "Training.h"
#include "YardMode.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

using FSession=Yard::TrainingSet;

void AYardHUD::StartTraining(FSession::Kind Kind)
{
    Training={};
    Training.kind=Kind;
    FromHome=CanResume=KickActive=CallingPlay=false;
    MatchClock={};Stats={};PackageIndex=0;
    PlayCorner=Kind==FSession::Stop;
    TwoDeep=true;Linebacker=false;CoverageMode=1;
    Squads.reset(PendingTeams[0],PendingTeams[1],false);
    Squads.active=true;
    LocalClub=Squads.clubs[0];
    Choice[0]=Squads.clubs[int(PlayCorner)];
    Choice[1]=Squads.clubs[int(!PlayCorner)];
    Equipment.ResetMatch();
    EnterOverlay(EOverlay::Off);
    NextAttempt();
}

void AYardHUD::NextAttempt()
{
    Training.begin();
    Downs={};Downs.home=LocalClub;
    Downs.spot=(Training.running()?70.f:45.f)*Yard::YardMetres;
    Downs.target=Yard::FieldLength;
    UserCorner=8;
    BreakTime=BalanceDebt=0;
    DrillTick=0;
    ResetMatch();
    PassReset(false);
    if(!Training.running()){OpenBook();return;}
    // One back against two shallow zones, two outside lanes and a safety.
    // The defensive version isolates the user's one-on-one tackle.
    static constexpr int Slots[]={8,7,10,13,9};
    static constexpr Yard::V Zones[]={{-3.8f,6},{3.8f,6},{-8,13},{8,13},{0,20}};
    const float Mirror=Training.rep%2?1.f:-1.f;
    Backfield.inactive=0xffff & ~(1<<3);
    for(int J:Yard::Scrimmage::Defense)CoverFor(J).active=false;
    Game.m[3].p={PlayCorner?Mirror*(Training.rep%4)*1.5f:0.f,Game.spot};
    for(int I=0;I<(PlayCorner?1:5);++I)
    {
        const int J=Slots[I];
        Backfield.inactive&=~(1<<J);
        CoverFor(J).active=true;
        auto& A=Game.m[J];
        A.p=PlayCorner?Yard::V{0,Game.spot+10.f}:Yard::V{Zones[I].x*Mirror,Game.spot+Zones[I].y};
        Training.zone[J]=A.p;
        A.v={};
    }
    Game.m[3].v={};
    LiveRun(3,false,8);
    if(FieldGuide)FieldGuide->SetVisibility(false);
    ViewNotice=0;
    AnimatePlayers(0);
    RepCamera(1.f/60);
}

void AYardHUD::WatchEscape(float Dt)
{
    if(Training.kind!=FSession::Run || Game.carrier!=3 || Backfield.fumbled)return;
    for(int J:Yard::Scrimmage::Defense)if(PracticeActive(J))
    {
        const auto Gap=Game.m[J].p-Game.m[3].p;
        const bool Pair=Physical.Actor[1]==J;
        const bool Wrap=Pair && Physical.Tick>=0 && !Physical.Resumed && !Physical.Flying;
        const bool Shed=(Pair && Physical.Resumed && Training.contact[J]) ||
            (Physical.Releases[J].Runner==3 && Physical.Releases[J].Until>Game.clock);
        const bool Attempt=Pair && (DuelMoves[1].Diving() || DuelMoves[1].Driving() ||
            (DuelMoves[0].Kind && Gap.length()<1.25f &&
             Yard::Drive::dot(Game.m[3].v-Game.m[J].v,Gap.unit())>1.f));
        Training.evade(J,Gap,Gap.length(),Attempt,Wrap,Shed,Dt);
    }
}

void AYardHUD::TrainingTick(float Dt)
{
    auto& T=Training;
    auto Key=[this](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    const bool Accept=Key(EKeys::Enter)||Key(EKeys::Gamepad_FaceButton_Bottom)||Key(EKeys::SpaceBar);
    if(T.stage==FSession::Results)
    {
        if(Accept)StartTraining(T.kind);
        else if(Key(EKeys::Gamepad_FaceButton_Right)||Key(EKeys::BackSpace))
        {
            T={};OpenHome();EnterOverlay(EOverlay::Drills);
        }
        return;
    }
    if(Gathering()){CallTick(Dt);return;}
    T.flash=FMath::Max(0.f,T.flash-Dt);
    if(T.stage==FSession::Countdown)
    {
        const int Before=FMath::CeilToInt(T.time);
        T.time-=Dt;
        RepCamera(Dt);
        if(T.time>0)
        {
            if(FMath::CeilToInt(T.time)!=Before)CueField(TEXT("Tick"),.6f);
            return;
        }
        T.stage=FSession::LiveRep;T.time=0;
        CueField(TEXT("Whistle0"),.5f);
    }
    if(T.stage==FSession::Between)
    {
        T.time-=Dt;
        if(T.time<=0 || (Accept && T.time<.8f))
        {
            if(T.rep==FSession::Attempts)T.stage=FSession::Results;
            else NextAttempt();
        }
        else if(Practice.ended || (T.kind==FSession::Pass && PassDuel()))OneTick(Dt);
        return;
    }
    if(!T.running() && Practice.phase==Yard::PassPractice::Ready){CallTick(Dt);if(Gathering())return;}
    // A tackle can put the nearest defender down on the very tick the
    // catch is secured. Sample both sides of the possession change.
    auto Covered=[&](){
        if(Game.receiver<=0 || Game.receiver>=Yard::lineupSize())return false;
        for(int J:Yard::Scrimmage::Defense)if(PracticeActive(J) && Game.m[J].down<=0 &&
            (Game.m[J].p-Game.m[Game.receiver].p).length()<1.8f)return true;
        return false;
    };
    const bool Tight=T.kind==FSession::Pass && Covered();
    OneTick(Dt);
    if(Practice.phase!=Yard::PassPractice::Ready && !Contest.Racing)T.time+=Dt;
    if(T.kind==FSession::Pass)
    {
        if(HasPick())T.finish(false,false,FSession::Picked);
        else if(Practice.phase==Yard::PassPractice::Complete && Game.carrier==Game.receiver &&
                Game.receiver>0 && Practice.releaseGrade>0 && !Backfield.fumbled)
        {
            T.finish(true,Tight || Covered());
        }
        else if(Practice.ended || (PassDuel() && Game.carrier!=0) || T.time>12.f)
            T.finish(false,false,Backfield.sackEligible && RepCall==Yard::Tackle?FSession::Sack:FSession::Missed);
    }
    else if(Practice.ended || T.time>18.f || Backfield.fumbled)
    {
        const bool Stop=RepCall==Yard::Tackle && Physical.Actor[1]==UserSlot() &&
            (Physical.Grounded || Physical.Stopped || Game.m[UserSlot()].down>0);
        T.finish(T.kind==FSession::Stop?Stop:RepCall==Yard::Touchdown);
    }
}
