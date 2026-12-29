#include "YardMode.h"
#include "Camera/CameraActor.h"
#include "Rosters.h"
#include "SouthUniforms.h"
#include "ProceduralMeshComponent.h"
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
const TCHAR *City[] = {TEXT("HOUSTON"), TEXT("INDIANAPOLIS"), TEXT("JACKSONVILLE"), TEXT("TENNESSEE")};
const TCHAR *Nick[] = {TEXT("MEXICANS"), TEXT("INCESTS"), TEXT("COUGARS"), TEXT("TRIGGERS")};
const TCHAR *ID3[] = {TEXT("HOU"), TEXT("IND"), TEXT("JAX"), TEXT("TEN")};
} // namespace
void AYardHUD::Caption(const FString &Msg, float X, float Y, float Size, FLinearColor C, bool Display,
                       bool Centered)
{
    if (Msg.IsEmpty())
        return;
    FSlateFontInfo Info(Faces[Display ? 0 : 1].Get(), FMath::Max(6.f, Size * .75f * HudScale));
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
void AYardHUD::Crest(int Club, float X, float Y, float Size)
{
    auto *Tex = Art[Club == 2 ? 4 : 3].Get();
    if (!Tex)
        return;
    int Regions[][4] = {{14, 80, 612, 498}, {625, 90, 615, 498}, {0, 0, 1254, 1254}, {566, 731, 680, 435}};
    auto R = Regions[Club];
    float W = Size, H = Size * R[3] / R[2];
    DrawTexture(Tex, LeftEdge + (X - W * .5f) * HudScale, TopEdge + (Y - H * .5f) * HudScale, W * HudScale,
                H * HudScale, R[0] / 1254.f, R[1] / 1254.f, R[2] / 1254.f, R[3] / 1254.f);
}
void AYardHUD::DrawHUD()
{
    Super::DrawHUD();
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("MotionReview")))return;
#endif
    if ((KitCheck && KitFrame>152) || ArenaStudy || MotionTest || !Canvas || !Follow || Art.Num() < 5)
        return;
    HudScale = FMath::Min(Canvas->SizeX / 1600.f, Canvas->SizeY / 900.f);
    if (HudScale <= 0)
        return;
    LeftEdge = (Canvas->SizeX - 1600 * HudScale) * .5;
    TopEdge = (Canvas->SizeY - 900 * HudScale) * .5;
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
    if(Overlay==EOverlay::Off && MatchClock.enabled && (KickActive || MatchClock.screen!=Yard::MatchRules::Field))DrawFixture();
    else if(Overlay==EOverlay::Off && Gathering())DrawCalls();
    else if(Overlay==EOverlay::Off)PassHUD();
    else DrawOverlay();
}

#include "GameOverlay.inl"
#include "FixtureUI.inl"
