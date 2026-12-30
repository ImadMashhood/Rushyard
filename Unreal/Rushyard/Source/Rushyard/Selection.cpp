#include "Selection.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraActor.h"
#include "YardMode.h"
#include "Engine/Canvas.h"
#include "ProceduralMeshComponent.h"

int AYardHUD::NearestSelectable(Yard::V Target,int Current,bool Defensive,bool PadSwitch,Yard::V Aim) const
{
    unsigned Unavailable=0;
    for(int J=0;J<Yard::lineupSize();++J)
    {
        const bool Locked=Physical.Tick>=0 &&
            (J==Physical.Helper || J==Physical.Actor[1] || (J==Physical.Actor[0] && !Physical.Resumed));
        const bool Committed=AirMoves[J].Diving() || (PassDuel() && Physical.Actor[1]==J &&
            (DuelMoves[1].Kind || Physical.ProneFrames || Contest.Stunned()));
        if((!KickActive && !PracticeActive(J)) || Locked || Committed || Physical.Recovery[J].Active())
            Unavailable|=1u<<J;
    }
    if(Defensive && Current>=0 && Current<Yard::lineupSize() && Aim.length()>.5f)
    {
        // Favor a teammate in the requested direction. Ignore players
        // behind the stick, and keep nearby teammates easy to reach.
        float Best=1.e9f;
        int Next=-1;
        for(int J:Yard::Scrimmage::Defense)
        {
            if(J==Current || J>=Yard::lineupSize() || (Unavailable&(1u<<J)) ||
                Game.m[J].down>0 || Game.block[J].other>=0)continue;
            const auto Gap=Game.m[J].p-Game.m[Current].p;
            const float Distance=Gap.length();
            if(Distance<.05f)continue;
            const float Along=(Gap.x*Aim.x+Gap.y*Aim.y)/Distance;
            if(Along<.55f)continue;
            const float Cost=Distance+(1.f-Along)*18.f;
            if(Cost<Best){Best=Cost;Next=J;}
        }
        return Next;
    }
    // B/Circle cycles only while the defense is lining up. Share this
    // decision between local play, both network seats and special teams.
    if(PadSwitch)
    {
        const bool PreSnap=KickActive?Kicks.stage==Yard::SpecialTeams::Ready:
            Practice.phase==Yard::PassPractice::Ready && !Backfield.fumbled;
        if(PreSnap && Defensive)return Yard::Selection::cycle(Game,Current,true,Unavailable);
        // Use the current ball position rather than the projected catch point.
        // Keep control when the closest eligible player is already selected.
        const Yard::V Ball=KickActive?Game.ball:Backfield.fumbled?Backfield.spill:
            Game.passing && Practice.airborne?Game.ball:Game.m[Game.carrier].p;
        return Yard::Selection::closest(Game,Ball,Current,Defensive,Unavailable,true);
    }
    const bool Targeted=Defensive && Game.passing && Practice.airborne && !Practice.loose && !Practice.tipped && !Backfield.fumbled;
    return Yard::Selection::closest(Game,Targeted?Game.m[Game.receiver].p:Target,Current,Defensive,Unavailable,Targeted);
}

int AYardHUD::AimSwitch(int Current,bool Button)
{
    auto& G=SwitchGesture;
    const int Seat=MatchNet.Active()?1-RoomAttack():2;
    const bool Ready=KickActive?Kicks.stage==Yard::SpecialTeams::Ready:
        Practice.phase==Yard::PassPractice::Ready;
    if(G.Seat!=Seat || G.Ready!=Ready){G={};G.Seat=Seat;G.Ready=Ready;}
    const double Now=FPlatformTime::Seconds();
    Yard::V Stick;
    if(MatchNet.Active())
    {
        const auto& Keys=RoomPad(true);
        Stick={Keys.FlickX/32767.f,Keys.FlickY/32767.f};
        const Yard::V Held{Keys.X/32767.f,Keys.Y/32767.f};
        if(Held.length()>Stick.length())Stick=Held;
    }
    else Stick={AxisValue(EKeys::Gamepad_LeftX),AxisValue(EKeys::Gamepad_LeftY)};
    // A sustained pursuit direction is movement, not a new flick.
    if(Stick.length()>=.55f && (G.Last.length()<.55f || (Stick-G.Last).length()>.82f))
    {
        G.Aim=ViewToField(Stick.unit());
        G.Until=Now+.11;
    }
    G.Last=Stick;
    if(Button){G.From=Current;G.FollowUntil=Now+.10;}
    if(G.From<0 || Now>G.FollowUntil || Now>G.Until)return -1;
    const int Next=NearestSelectable({},G.From,true,false,G.Aim);
    G.From=-1;G.Until=0;
    return Next;
}

void AYardHUD::SelectNearest(bool PadSwitch)
{
    if(KickActive || Practice.ended || Contest.Racing || Contest.Special())return;
    const bool Return=HasPick();
    const bool Flight=Game.passing && Practice.airborne;
    // Control stays with a possessed ball. Either side can chase a spill,
    // and an offensive player can switch to a second airborne-ball attempt.
    if(!Backfield.fumbled && !Flight && PlayCorner==Return)return;
    const int Old=UserSlot();
    const auto Focus=Yard::Selection::target(Game,Practice,Backfield.fumbled,Backfield.spill);
    const int Aimed=PlayCorner && !Return && PadSwitch?AimSwitch(Old,true):-1;
    const int Next=Aimed>=0?Aimed:NearestSelectable(Focus,Old,PlayCorner,PadSwitch && (PlayCorner || Return || Backfield.fumbled));
    if(Next==Old)return;
    if(CoverMove.Kind)
    {
        // A committed dive belongs to its original actor. Do not transfer
        // the old launch or a queued juke to the new defender.
        if(PassDuel() && Old==Physical.Actor[1] && Physical.Tick<0)
            DuelMoves[1]=CoverMove;
        else if(CoverMove.AirTick()>0 && !Physical.Recovery[Old].Active() && Physical.Tick<0)
        {
            Physical.Detach(Old,34);
            Game.m[Old].down=.62f;
        }
        CoverMove={};
    }
    DuelRequests[1]=FDuelMove::Idle;
    if(Backfield.fumbled)LooseSelection=Next;
    else if(PlayCorner){UserCorner=Next;Linebacker=Next==10;}
    else if(Return)Backfield.chosen=Next;
    else AirSelection=Next;
    Game.ctrl=Next;
    // During coverage the defense keeps the original field orientation.
    // Only an actual transfer after a completed pass can reframe pursuit.
    if(FieldView()==FieldViews::Classic && PlayCorner && !Return && !Backfield.fumbled && !Flight && Practice.releaseGrade>0 &&
       Practice.phase==Yard::PassPractice::Complete)
    {
        const auto Line=Game.m[Game.carrier].p-Game.m[Next].p;
        ChaseYaw=Line.length()>.25f?FMath::RadiansToDegrees(FMath::Atan2(Line.x,Line.y)):ViewYaw;
        ChaseView=true;ChaseTurn=.4f;ReturnYaw=ViewYaw;
    }
}

void AYardHUD::DrawSelection()
{
    const int Slot=MatchNet.Active()?MatchNet.View.Slot[MatchNet.Seat()]:UserSlot();
    if(!PlayerRing || Slot<0 || Slot>=Yard::lineupSize())return;
    const auto At=Game.m[Slot].p;
    const FVector Ground(At.y*100,At.x*100,2);
    const double Now=FPlatformTime::Seconds();
    if(LastSelection!=Slot){LastSelection=Slot;SelectionTime=Now;}
    const double Pulse=FMath::Clamp(1.-(Now-SelectionTime)*3.65,0.,1.);
    PlayerRing->SetWorldTransform(FTransform(FRotator(0,Movers[Slot].Yaw,0),Ground,FVector(1.+Pulse*.17)));
    RingRequested=true;
}

void AYardHUD::DrawLandingRing(Yard::V Spot)
{
    if(!Canvas || FMath::Abs(Spot.x)>Yard::Sideline || Spot.y<-Yard::EndZone ||
       Spot.y>Yard::FieldLength+Yard::EndZone)return;
    const FVector Center(Spot.y*100,Spot.x*100,3);
    if(Follow && FVector::DotProduct(Center-Follow->GetActorLocation(),Follow->GetActorForwardVector())<150)return;
    const auto Amber=FLinearColor(1,.61f,.095f,.62f);
    FVector Prev{};
    for(int I=0;I<=40;++I)
    {
        const float Angle=I*PI/20;
        const FVector P=Project(Center+FVector(83*FMath::Cos(Angle),83*FMath::Sin(Angle),0));
        if(I && I%10)
        {
            DrawLine(Prev.X,Prev.Y,P.X,P.Y,FLinearColor(0,0,0,.19f),2.3f*HudScale);
            DrawLine(Prev.X,Prev.Y,P.X,P.Y,I%10<3?FLinearColor(1,1,1,.7f):Amber,1.55f*HudScale);
        }
        Prev=P;
    }
}
