#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "PortraitUV.h"

// Id refers to the original player's roster, even when a draft changes their team.
bool AYardHUD::DrawPortrait(int Id,float CenterX,float Bottom,float Size)
{
    auto* Atlas=PortraitAtlas(Id);
    if(!Atlas)return false;
    const auto& R=Yard::PortraitUV[Id];
    const float W=Atlas->GetSizeX(),H=Atlas->GetSizeY();
    const float Scale=Size/FMath::Max(R.W,R.H);
    DrawTexture(Atlas,LeftEdge+(CenterX-.5f*Scale*R.W)*HudScale,TopEdge+(Bottom-Scale*R.H)*HudScale,
        R.W*Scale*HudScale,R.H*Scale*HudScale,R.X/W,R.Y/H,R.W/W,R.H/H);
    return true;
}

// All coordinates use the same virtual frame as the selection ring and score strip.
void AYardHUD::DrawPlayerNames()
{
    const int J=MatchNet.Active()?MatchNet.View.Slot[MatchNet.Seat()]:UserSlot();
    if(J<0 || J>=Yard::lineupSize() || !Bodies[J] || !Bodies[J]->IsVisible() || (!MatchNet.Active() && !KickActive && !PracticeActive(J)))return;
    const auto& Man=Game.m[J];
    const FVector Feet(Man.p.y*100,Man.p.x*100,0);
    if(((Feet-Follow->GetActorLocation())|Follow->GetActorForwardVector())<=0 || Man.id<0 || Man.id>=10)return;
    const auto Pixel=Project(Feet);
    const float FootX=(Pixel.X-LeftEdge)/HudScale,FootY=(Pixel.Y-TopEdge)/HudScale;
    if(FootX<0 || FootX>1600 || FootY<0 || FootY>900)return;
    const int Club=Choice[Yard::defense(J)?1:0];
    FString Label=RosterName(Squads.player(Club,Man.id)).ToUpper();
    int32 Space;
    if(Label.FindChar(' ',Space))Label=Label.Mid(Space+1).TrimStart();
    if(Label.Len()>18)Label=Label.Left(17)+TEXT(".");
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    FSlateFontInfo Info(Faces[0].Get(),FMath::Max(6.f,13.5f*HudScale));
    const float Half=Measure->Measure(Label,Info).X*.5f/HudScale+9;
    const float X=FMath::Clamp(FootX,Half+6,1594-Half);
    const float Top=ShowScore && X>465 && X<1135?111.f:14.f;
    const float Bottom=Practice.ended && Recap.Player>=0 && X>366 && X<1234?712.f:884.f;
    // Clear the near edge of the ring even for a low or zoomed camera.
    const FVector Near=Feet+(Follow->GetActorLocation()-Feet).GetSafeNormal2D()*102;
    const float NearY=(Project(Near).Y-TopEdge)/HudScale;
    const float Clearance=FMath::Max(FootY+33,NearY+19);
    if(Clearance>Bottom)return;
    float Y=FMath::Max(Clearance,Top);
    // Avoid covering an offensive target's button when defenders line up tight.
    TArray<FVector2D,TInlineAllocator<4>> Buttons;
    if(!PlayCorner && !KickActive && !Practice.ended && Practice.phase<=Yard::PassPractice::Reading &&
       !Game.committed && !Backfield.exchange && RunCall<0 && !DuelMoves[0].Kind)
    {
        for(int I=0;I<(Backfield.spread?((ShowBack || Practice.script>=0)?3:2):1);++I)
        {
            const auto P=Game.m[FieldPad::Slot[I]].p;
            const auto XY=Project({P.y*100,P.x*100,251});
            Buttons.Add(FVector2D((XY.X-LeftEdge)/HudScale,(XY.Y-TopEdge)/HudScale));
        }
    }
    for(const auto& Icon:Buttons)
        if(FMath::Abs(X-Icon.X)<Half+22 && FMath::Abs(Y-Icon.Y)<34)
        {
            if(Icon.Y+35>Bottom)return;
            Y=Icon.Y+35;
        }
    Panel(X-Half,Y-11,2*Half,22,Volt);
    Panel(X-Half,Y-11,4,22,ClubInk[Squads.brand(Club)]);
    Caption(Label,X+1,Y,18,Coal,true);
}

void AYardHUD::DrawRecap()
{
    const auto& Player=Yard::Players[Recap.Player/10][Recap.Player%10];
    const TCHAR* Actions[]={TEXT("RUN"),TEXT("CATCH"),TEXT("SACK"),TEXT("RETURN"),TEXT("FUMBLE RECOVERED BY"),TEXT("INTERCEPTION BY"),TEXT("FUMBLE RECOVERED BY")};
    const bool Turnover=Recap.Kind==FPlayRecap::Interception || Recap.Kind==FPlayRecap::Takeaway;
    const auto Tint=ClubInk[Squads.brand(Recap.Club)];
    const auto Accent=Recap.Yards<0?Gold:Volt;
    const FString Label=RosterName(Recap.Player).ToUpper();
    FString Result=Actions[Recap.Kind];
    if(RepCall==Yard::Touchdown)Result+=MatchClock.tryPlay?TEXT("   /   TWO POINTS"):TEXT("   /   TOUCHDOWN");
    else if(Downs.result==Yard::PracticeSeries::Converted)Result+=TEXT("   /   FIRST DOWN");
    else if(Downs.result==Yard::PracticeSeries::Safety)Result+=TEXT("   /   SAFETY");
    const FString Gain=Turnover?FString(Recap.Kind==FPlayRecap::Interception?TEXT("INT"):TEXT("FUMBLE")):Recap.Yards==0?FString(TEXT("NO GAIN")):
        FString::Printf(TEXT("%+d %s"),Recap.Yards,FMath::Abs(Recap.Yards)==1?TEXT("YD"):TEXT("YDS"));
    const float Y=740+12*(1-FMath::SmoothStep(0.f,.14f,WhistleTime));
    Slab(416,Y+5,754,114,19,FLinearColor(0,0,0,.35f));
    Slab(416,Y,754,114,19,Coal);
    Slab(416,Y,159,114,19,Tint);
    Slab(414,Y,7,114,19,Accent);
    if(!DrawPortrait(Recap.Player,507,Y+114,153))Crest(Recap.Club,505,Y+57,105);
    Caption(FString::Printf(TEXT("%s   #%02d     /     %s"),ID3[Squads.brand(Recap.Club)],Player.jersey,*Result),611,Y+30,19,Accent,true,false);
    Caption(Label,610,Y+75,FMath::Min(39.f,618.f/Label.Len()),White,true,false);
    Slab(973,Y,197,114,19,Accent);
    Caption(Gain,1080,Y+57,Turnover?28:Recap.Yards?38:33,Coal,true);
}
