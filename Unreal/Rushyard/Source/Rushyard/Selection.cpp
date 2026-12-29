#include "Selection.h"
#include "Camera/CameraActor.h"
#include "YardMode.h"
#include "Engine/Canvas.h"

int AYardHUD::NearestSelectable(Yard::V Target,int Current,bool Defensive) const
{
    unsigned Unavailable=0;
    for(int J=0;J<Yard::lineupSize();++J)
    {
        const bool Locked=Physical.Tick>=0 &&
            (J==Physical.Helper || J==Physical.Actor[1] || (J==Physical.Actor[0] && !Physical.Resumed));
        const bool Committed=AirMoves[J].Diving() || (PassDuel() && Physical.Actor[1]==J &&
            (DuelMoves[1].Kind || Physical.ProneFrames || Contest.Stunned()));
        if(!PracticeActive(J) || Locked || Committed || Physical.Recovery[J].Active())
            Unavailable|=1u<<J;
    }
    return Yard::Selection::closest(Game,Target,Current,Defensive,Unavailable);
}

void AYardHUD::SelectNearest()
{
    if(KickActive || Practice.ended || Contest.Racing || Contest.Special())return;
    const bool Return=HasPick();
    const bool Flight=Game.passing && Practice.airborne;
    // Control stays with a possessed ball. Either side can chase a spill,
    // and an offensive player can switch to a second airborne-ball attempt.
    if(!Backfield.fumbled && !Flight && PlayCorner==Return)return;
    const int Old=UserSlot();
    const auto Focus=Yard::Selection::target(Game,Practice,Backfield.fumbled,Backfield.spill);
    const int Next=NearestSelectable(Focus,Old,PlayCorner);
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
    if(PlayCorner && !Return && !Backfield.fumbled && !Flight && Practice.releaseGrade>0 &&
       Practice.phase==Yard::PassPractice::Complete)
    {
        const auto Line=Game.m[Game.carrier].p-Game.m[Next].p;
        ChaseYaw=Line.length()>.25f?FMath::RadiansToDegrees(FMath::Atan2(Line.x,Line.y)):ViewYaw;
        ChaseView=true;ChaseTurn=.4f;ReturnYaw=ViewYaw;
    }
}

// Project an annulus in field coordinates. The same mesh follows camera
// pitch, return orbits and the changing scale of the field at depth.
void AYardHUD::DrawSelection()
{
    const int Slot=UserSlot();
    if(Slot<0 || Slot>=Yard::lineupSize() || !Canvas)return;
    const auto At=Game.m[Slot].p;
    const FVector Ground(At.y*100,At.x*100,2);
    const FVector Pixel=Project(Ground);
    if(Pixel.X<LeftEdge-80 || Pixel.X>LeftEdge+1600*HudScale+80 ||
       Pixel.Y<TopEdge-80 || Pixel.Y>TopEdge+900*HudScale+80)return;
    const double Now=FPlatformTime::Seconds();
    if(LastSelection!=Slot){LastSelection=Slot;SelectionTime=Now;}
    const float Pulse=FMath::Clamp(1.f-float(Now-SelectionTime)*3.65f,0.f,1.f);
    auto Accent=FLinearColor::FromSRGBColor(FColor(213,255,82));
    Accent.A=.79f;
    const auto Border=FLinearColor(.015f,.044f,.055f,.24f);
    const FVector Front=FRotator(0,Movers[Slot].Yaw,0).Vector();
    const FVector Side(-Front.Y,Front.X,0);
    auto Screen=[&](const FVector& Offset)
    {
        const auto P=Project(Ground+Offset);
        return FVector2D(P.X,P.Y);
    };
    const auto Center=FVector2D(Pixel.X,Pixel.Y);
    const double Scale=FMath::Clamp(23.*HudScale/FMath::Max(1.,(Screen(FVector::RightVector*58)-Center).Size()),1.,1.4);
    const double Radius=58*Scale;
    TArray<FCanvasUVTri> Tris;
    Tris.Reserve(360);
    auto Tri=[&](FVector2D A,FVector2D B,FVector2D C,FLinearColor Tint)
    {
        FCanvasUVTri& T=Tris.AddDefaulted_GetRef();
        T.V0_Pos=A;T.V1_Pos=B;T.V2_Pos=C;
        T.V0_Color=T.V1_Color=T.V2_Color=Tint;
    };
    // Four breaks leave the bright band readable over paint or hash marks.
    constexpr int Steps=48;
    FVector2D Last[6]{};
    for(int I=0;I<=Steps;++I)
    {
        const float Angle=2*PI*(I+.5f)/Steps;
        const auto Ray=Front*FMath::Cos(Angle)+Side*FMath::Sin(Angle);
        const double Outer=Radius+12+24*(1-Pulse);
        const double Width=2.35+Pulse;
        const double R[]={Radius-Width-1.25,Radius+Width+1.25,Radius-Width,Radius+Width,Outer,Outer+4};
        for(int K=0;K<(Pulse>0?6:4);K+=2)
        {
            const auto A=Screen(Ray*R[K]),B=Screen(Ray*R[K+1]);
            if(I && (K!=2 || I%12!=0))
            {
                FLinearColor Tint=K?Accent:Border;
                if(K==4)Tint.A=.5f*Pulse;
                // Thin the far arc further behind the selected player's legs.
                if(A.Y<Center.Y && FMath::Abs(A.X-Center.X)<(Screen(Side*Radius)-Center).Size()*.58)Tint.A*=.18f;
                Tri(Last[K],Last[K+1],B,Tint);
                Tri(Last[K],B,A,Tint);
            }
            Last[K]=A;Last[K+1]=B;
        }
    }
    for(int Layer=0;Layer<2;++Layer)
    {
        const double Base=Radius+(Layer?12:9);
        const double Span=Layer?11:17;
        Tri(Screen(Front*Base-Side*Span),Screen(Front*(Radius+(Layer?26:32))),
            Screen(Front*Base+Side*Span),Layer?Accent:Border);
    }
    Canvas->K2_DrawTriangle(nullptr,MoveTemp(Tris));
    if(ShowNames && !KickActive && !Game.passing && !Backfield.fumbled && Game.carrier>=0 &&
       Game.carrier<Yard::lineupSize() && Practice.phase!=Yard::PassPractice::Miss)
    {
        const int J=Game.carrier;
        const auto& Man=Game.m[J];
        const auto NameAt=Project(FVector(Man.p.y*100,Man.p.x*100,0));
        const float X=(NameAt.X-LeftEdge)/HudScale,Y=(NameAt.Y-TopEdge)/HudScale+48;
        if(X>60 && X<1540 && Y>125 && Y<883)
        {
            FString Name=UTF8_TO_TCHAR(Yard::Players[Choice[Yard::defense(J)?1:0]][Man.id].name);
            int32 Space;
            if(Name.FindChar(' ',Space))Name=Name.Mid(Space+1);
            Slab(X-66,Y-12,132,24,6,FLinearColor(.01f,.022f,.04f,.74f));
            Caption(Name.ToUpper(),X,Y,FMath::Clamp(180.f/FMath::Max(1,Name.Len()),12.f,17.f),FLinearColor::White,true);
        }
    }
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
