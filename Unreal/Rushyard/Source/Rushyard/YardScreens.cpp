#include "YardMode.h"
#include "SonyPad.h"
#include "Camera/CameraActor.h"
#include "ClubCodes.h"
#include "PortraitUV.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "ClubArtwork.h"
#include "SouthUniforms.h"
#include "ProceduralMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
namespace
{
FLinearColor Ink(const TCHAR *Hex)
{
    return FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
}
const FLinearColor White=FLinearColor::White, Dim=Ink(TEXT("B0C4D3")), Gold=Ink(TEXT("FFD140"));
const TCHAR *City[] = {TEXT("HOUSTON"), TEXT("INDIANAPOLIS"), TEXT("JACKSONVILLE"), TEXT("TENNESSEE"),
    TEXT("BUFFALO"), TEXT("MIAMI"), TEXT("NEW ENGLAND"), TEXT("NEW YORK"), TEXT("BALTIMORE"), TEXT("CINCINNATI"), TEXT("CLEVELAND"), TEXT("PITTSBURGH"), TEXT("DENVER"), TEXT("KANSAS CITY"), TEXT("LAS VEGAS"), TEXT("LOS ANGELES")};
const TCHAR *Nick[] = {TEXT("MEXICANS"), TEXT("INCESTS"), TEXT("COUGARS"), TEXT("TRIGGERS"),
    TEXT("CHICKENS"), TEXT("CUBANS"), TEXT("NATIONALISTS"), TEXT("PLANES"), TEXT("MURDERERS"), TEXT("BAGELS"), TEXT("BLACKS"), TEXT("SCHMEATERS"), TEXT("POTHEADS"), TEXT("CHEROKEE CHICKSAW CHICKATAW NAVAJO"), TEXT("RAPPERS"), TEXT("RICHERS")};
using Yard::ID3;
} // namespace
void AYardHUD::Caption(const FString &Msg, float X, float Y, float Size, FLinearColor C, bool Display,
                       bool Centered)
{
    if (Msg.IsEmpty())
        return;
    FSlateFontInfo Info(Faces[Display ? 0 : 1].Get(), FMath::Max(1.f, Size * .75f * HudScale));
    FCanvasTextItem Item({LeftEdge + X * HudScale, TopEdge + Y * HudScale}, FText::FromString(Msg), Info, C);
    Item.bCentreX = Centered;
    Item.bCentreY = true;
    Canvas->DrawItem(Item);
}
void AYardHUD::Panel(float X, float Y, float W, float H, FLinearColor C)
{
    DrawRect(C, LeftEdge + X * HudScale, TopEdge + Y * HudScale, W * HudScale, H * HudScale);
}
void AYardHUD::Stroke(float X, float Y, float A, float B, FLinearColor C, float W)
{
    DrawLine(LeftEdge + X * HudScale, TopEdge + Y * HudScale, LeftEdge + A * HudScale, TopEdge + B * HudScale,
             C, W * HudScale);
}
void AYardHUD::VegasName(float X,float Y,float Size)
{
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    auto Width=[&](const TCHAR* Text,float Height){
        return Measure->Measure(FString(Text),FSlateFontInfo(Faces[0].Get(),Height*.75f*HudScale)).X/HudScale;
    };
    Caption(TEXT("RAP"),X,Y,Size,White,true,false);
    X+=Width(TEXT("RAP"),Size);
    Caption(TEXT("p"),X,Y+.38f*Size,.1f*Size,White,true,false);
    Caption(TEXT("ERS"),X+Width(TEXT("p"),.1f*Size),Y,Size,White,true,false);
}
void AYardHUD::Crest(int Club, float X, float Y, float Size)
{
    Club=Squads.brand(Club);
    auto* Sheet=Art[3+Club/4].Get();
    if(!Sheet){Caption(ID3[Club],X,Y,.34f*Size,White,true);return;}
    const auto& R=Yard::ClubRegion[Club];
    const float Aspect=Size/FMath::Max(R.W,R.H);
    const float W=R.W*Aspect,H=R.H*Aspect;
    DrawTexture(Sheet,LeftEdge+(X-.5f*W)*HudScale,TopEdge+(Y-.5f*H)*HudScale,W*HudScale,H*HudScale,
                R.X/1254.f,R.Y/1254.f,R.W/1254.f,R.H/1254.f);
}
void AYardHUD::DrawHUD()
{
    Super::DrawHUD();
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("MotionReview")))return;
#endif
    if ((KitCheck && KitFrame>152) || ArenaStudy || MotionTest || !Canvas || !Follow || Art.Num() < 7)
        return;
    HudScale = FMath::Min(Canvas->SizeX / 1600.f, Canvas->SizeY / 900.f);
    if (HudScale <= 0)
        return;
    LeftEdge = (Canvas->SizeX - 1600 * HudScale) * .5;
    TopEdge = (Canvas->SizeY - 900 * HudScale) * .5;
    RingRequested=false;
    if(MatchNet.State!=FMatchLink::Offline)
    {
        RoomDraw();
        if(PlayerRing)PlayerRing->SetVisibility(RingRequested);
        DrawNowPlaying();
        return;
    }
    DrawMatch();
    if(PlayerRing)PlayerRing->SetVisibility(RingRequested);
    DrawNowPlaying();
}

void AYardHUD::DrawMatch()
{
    // When the near frame would cut across the lens, keep a faint field
    // reference in the overlay without drawing the solid uprights.
    if(Overlay==EOverlay::Off && !Gathering())for(int K=0;K<2;++K)
    {
        if(!GoalFrames[K] || GoalFrames[K]->IsVisible())continue;
        const float X=K?Yard::FieldCm+100*Yard::EndZone:-100*Yard::EndZone;
        const auto Ghost=[&](FVector A,FVector B)
        {
            const auto Eye=Follow->GetActorLocation(),Dir=Follow->GetActorForwardVector();
            const double L=(A-Eye)|Dir,R=(B-Eye)|Dir;
            if(FMath::Max(L,R)<80.)return;
            if(L<80.)A=FMath::Lerp(A,B,(80.-L)/(R-L));
            else if(R<80.)B=FMath::Lerp(B,A,(80.-R)/(L-R));
            const auto From=Project(A),To=Project(B);
            const FVector2D Start(From.X,From.Y),End(To.X,To.Y);
            const auto Edge=(End-Start).GetSafeNormal();
            const FVector2D Side(-Edge.Y*4*HudScale,Edge.X*4*HudScale);
            TArray<FCanvasUVTri> Strip;
            for(auto Point:{Start+Side,End-Side})
            {
                auto& Tri=Strip.AddDefaulted_GetRef();
                Tri.V0_Pos=Point;Tri.V1_Pos=Start-Side;Tri.V2_Pos=End+Side;
                Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=FLinearColor(1,.74f,.1f,.055f);
            }
            Canvas->K2_DrawTriangle(nullptr,MoveTemp(Strip));
        };
        Ghost({X,-281.94,304.8},{X,281.94,304.8});
        for(double Side:{-281.94,281.94})Ghost({X,Side,304.8},{X,Side,1219.2});
    }
    const bool Field=Overlay==EOverlay::Off && !Gathering() &&
        (!MatchClock.enabled || MatchClock.screen==Yard::MatchRules::Field);
    if(Overlay==EOverlay::Off && MatchClock.enabled && (KickActive || MatchClock.screen!=Yard::MatchRules::Field))DrawFixture();
    else if(Overlay==EOverlay::Off && Gathering())DrawCalls();
    else if(Overlay==EOverlay::Off)PassHUD();
    else DrawOverlay();
    if(Field && ShowNames && !PassFilm && !PassCheck)DrawPlayerNames();
    if(Training.active() && Overlay==EOverlay::Off)DrawTraining();
    if(Field && Practice.ended && !KickActive && Recap.Player>=0)DrawRecap();
}

#include "GameOverlay.inl"

void AYardHUD::DrawNowPlaying()
{
    if(!MenuSong || NowPlaying.IsEmpty() || Overlay==EOverlay::Off || MatchNet.Active())return;

    constexpr float Duration=4.8f;
    const float Age=float(FPlatformTime::Seconds()-MenuSongStartedAt);
    if(Age>=Duration)return;
    const float Reveal=FMath::SmoothStep(0.f,.28f,Age)*
        (1.f-FMath::SmoothStep(Duration-.32f,Duration,Age));
    const float X=1200.f, Y=775.f+18.f*(1.f-Reveal);
    auto Tint=[Reveal](FLinearColor Color){Color.A*=Reveal;return Color;};

    Panel(X+4,Y+5,365,91,Tint(FLinearColor(0,0,0,.55f)));
    Panel(X,Y,365,91,Tint(Coal));
    Panel(X+361,Y,4,91,Tint(Volt));

    const float RecordX=X+51,RecordY=Y+45;
    Disc(RecordX,RecordY,33,Tint(Ink(TEXT("354254"))));
    Disc(RecordX,RecordY,31,Tint(Ink(TEXT("131B28"))));
    for(float Radius:{28.f,24.f,19.f})
    {
        Disc(RecordX,RecordY,Radius,Tint(Ink(TEXT("283546"))));
        Disc(RecordX,RecordY,Radius-1.f,Tint(Ink(TEXT("131B28"))));
    }
    Disc(RecordX,RecordY,10,Tint(Volt));
    Disc(RecordX,RecordY,2,Tint(Coal));
    const float Spin=Age*4.5f;
    for(float Offset:{0.f,float(PI)})
    {
        const float Angle=Spin+Offset;
        Stroke(RecordX+23*FMath::Cos(Angle),RecordY+23*FMath::Sin(Angle),
            RecordX+29*FMath::Cos(Angle),RecordY+29*FMath::Sin(Angle),Tint(Dim),2);
    }
    Caption(TEXT("NOW PLAYING"),X+99,Y+24,17,Tint(Volt),true,false);
    const float TitleSize=FMath::Clamp(580.f/FMath::Max(1,NowPlaying.Len()),18.f,32.f);
    Caption(NowPlaying.ToUpper(),X+99,Y+57,TitleSize,Tint(Paper),true,false);
}

#include "RoomDraw.inl"
#include "FixtureUI.inl"
#include "PlayerHUD.inl"
