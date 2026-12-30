#include "TurfWear.h"
#include "TurfRut.h"
#include "YardMode.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

UTexture2D* FTurfWear::Create()
{
    Audit=FParse::Param(FCommandLine::Get(),TEXT("TurfAudit"));
    Wetness=FParse::Param(FCommandLine::Get(),TEXT("WetField"))?1.f:.40f;
    Map.SetNumZeroed(Width*Height);
    auto* Tex=UTexture2D::CreateTransient(Width,Height,PF_B8G8R8A8,NAME_None,
        TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Map.GetData()),Map.Num()*4));
    if(!Tex)return nullptr;
    Tex->SRGB=false;
    Tex->NeverStream=true;
    Tex->Filter=TF_Bilinear;
    Tex->UpdateResource();
    return Tex;
}
void FTurfWear::Reset()
{
    if(Marked)
    {
        // Clear only used parts of the map on the GPU. A new drive doesn't reset wear.
        for(int I=0;I<Map.Num();++I)
        {
            if(!Map[I].R && !Map[I].G)continue;
            const int X=I%Width,Y=I/Width;
            Dirty[Y/Tile][X/Tile].Include(X,Y);
            Map[I]=FColor(0,0,0,0);
        }
        Active.Reset();
        Marked=false;
    }
    Time=0; Decay=0;
    for(auto& S:State) S={};
    Kit.Reset();
}

void AYardHUD::BindTracks(UProceduralMeshComponent* Surface)
{
    if(Tracks || Stains)
        if(auto* MI=Surface->CreateDynamicMaterialInstance(0))
        {
            if(Tracks)MI->SetTextureParameterValue(TEXT("Tracks"),Tracks);
            if(Stains)MI->SetTextureParameterValue(TEXT("Stains"),Stains);
        }
}

// Integrate a short contact patch along the actual path between two low samples.
// The axis of an initial print comes from the sole. Once sliding, the ridges,
// displaced fibres and the ends of the grooves follow the motion vector.
void FTurfWear::Trace(FVector From,FVector To,FVector Axis,float Length,float Radius,
                      float Pressure,float Shear,bool Studs)
{
    // Include the painted runout. Leave a clean guard band at each end
    // of the texture so a slide through the back line cannot wrap around.
    if(FMath::Abs(To.Y)>Yard::Sideline*100+183 || To.X< -Yard::EndZone*100-108 ||
       To.X>Yard::FieldCm+Yard::EndZone*100+108 || Pressure<=0)return;
    const float Travel=(To-From).Size2D();
    Axis=(Travel>.01f ? To-From : Axis).GetSafeNormal2D();
    if(Axis.IsNearlyZero())Axis=FVector::ForwardVector;
    const float U=Axis.X,V=Axis.Y;
    const float X=(From.X+1059.2f)/Cell-.5f,Y=(From.Y+2816.f)/Cell-.5f;
    const float Pad=FMath::Max(Length,Radius)/Cell+1;
    const int L=FMath::Max(1,FMath::FloorToInt(X+FMath::Min(0.f,Travel*U/Cell)-Pad));
    const int R=FMath::Min(Width-1,FMath::CeilToInt(X+FMath::Max(0.f,Travel*U/Cell)+Pad));
    const int T=FMath::Max(0,FMath::FloorToInt(Y+FMath::Min(0.f,Travel*V/Cell)-Pad));
    const int B=FMath::Min(Height,FMath::CeilToInt(Y+FMath::Max(0.f,Travel*V/Cell)+Pad));
    const float Sweep=Travel/Length;
    for(int J=T;J<B;++J)for(int I=L;I<R;++I)
    {
        const float Along=((I-X)*U+(J-Y)*V)*Cell;
        const float Across=((J-Y)*U-(I-X)*V)*Cell/Radius;
        const float End=(Along-FMath::Clamp(Along,0.f,Travel))/Length;
        const float Edge=1.f-End*End-Across*Across;
        if(Edge<=0)continue;
        const int Index=J*Width+I;
        uint32 Bits=uint32(Index)*0x9e3779b1u;
        Bits=(Bits^(Bits>>15))*0x85ebca6bu;
        const float Grain=float(Bits>>24)/255.f;
        // Two offset rows of studs also leave two channels on a skidding foot.
        const float Lane=FMath::Abs(Across)-.55f;
        const float Ridge=FMath::Max(0.f,1.f-12.f*Lane*Lane);
        const float Lug=Travel>0?1.f:FMath::Max(0.f,1.f-8.f*FMath::Square(FMath::Abs(End)-.43f));
        const float Pattern=Studs?.39f+.61f*Ridge*Lug:.56f+.40f*Ridge+.12f*Across;
        const float Coverage=FMath::Min(1.f,Edge*2.25f)*Pattern*(.69f+.44f*Grain);
        const int Force=FMath::Clamp(FMath::RoundToInt(Pressure*Coverage*354),0,255);
        if(!Force)continue;
        FColor& Pixel=Map[Index];
        if(!Pixel.R) Active.Add(Index);
        if(Force>=Pixel.R*.68f)
        {
            Pixel.B=uint8(127.5f+127.5f*U);
            Pixel.A=uint8(127.5f+127.5f*V);
        }
        Pixel.G=uint8(Yard::Rut::scour(Pixel.G,Along/Length,Across,Sweep,Ridge,Shear*1.90f,Wetness,Grain,Studs));
        if(Travel<.01f && Pressure>(Studs?.415f:.20f))
            Pixel.G=uint8(Yard::Rut::stamp(Pixel.G,Force/255.f,Grain,Wetness,Studs));
        Pixel.R=uint8(FMath::Min(Yard::Rut::pressureLimit(Pixel.G),FMath::Max(int(Pixel.R),Force)));
        Dirty[J/Tile][I/Tile].Include(I,J);
        Marked=true;
    }
}

void FTurfWear::Step(int Slot,int Player,const FVector* Points,const FTransform* Skin,
                     float Speed,int Serial,float Dt,bool Pivot,bool Diving,bool Hurdling)
{
    if(Player<0 || Player>=20 || Slot<0 || Slot>=16 || Dt<=0)return;
    auto& S=State[Slot];
    if(S.Player!=Player || S.Serial!=Serial) {S={}; S.Player=Player; S.Serial=Serial;}
    // Only the stationary threshold matters for cleat contacts. Keep the
    // move flags from this pose, including dives during physical recovery.
    S.SampleFlags=Sampled | (Speed>=.2f?Moving:0) | (Pivot?Pivoting:0) |
        (Diving?DivingPose:0) | (Hurdling?HurdlingPose:0) | (Wetness>.5f?WetField:0);
    if(!Pivot)S.PivotMark=false;
    S.DiveWindow=Diving?.42f:FMath::Max(0.f,S.DiveWindow-Dt);
    if(S.DiveWindow<=0) S.LandingMark=false;
    const bool Landing=S.DiveWindow>0;
    // Arm only after both cleats have genuinely cleared the field. A short
    // grace period covers a delayed landing after the move clock finishes.
    S.HurdleWindow=FMath::Max(0.f,S.HurdleWindow-Dt);
    if(!Hurdling) S.HurdleMark=false;
    if(Hurdling && !S.HurdleMark && Points[HeelL].Z>8 && Points[ToeL].Z>8 &&
       Points[HeelR].Z>8 && Points[ToeR].Z>8) S.HurdleWindow=.21f;
    if(Diving) S.HurdleWindow=0;
    // Bone-to-pad distances in cm. The boot probes are already on the outsole.
    constexpr float HeightCm[Count]={0,0,0,0,10,10,15,15,15,15,7,7,17,14};
    constexpr float HalfWidth[Count]={5,5,6.3f,6.3f,7,7,10,10,10,10,4,4,13,10};
    for(int N=0;N<Count;++N)
    {
        auto& P=S.Probes[N];
        const FVector Pos=Points[N];
        if(Pos.ContainsNaN() || Pos.Z< -32) { P={}; continue; }
        const bool Foot=N<KneeL;
        // Pads and jersey have thickness outside the retargeted joints.
        const bool Jersey=N==Chest || N==Waist || N==ShoulderL || N==ShoulderR;
        const float Shell=N==Chest?7.f:N==ShoulderL || N==ShoulderR?5.f:N==Waist?3.f:0.f;
        const float Gap=Pos.Z-HeightCm[N]-Shell;
        const FVector Motion=Pos-P.Sample;
        const bool Continuous=P.Valid && Dt<.12f && FMath::Abs(Motion.Z)<15.f+Dt*2100.f &&
                              Motion.Size2D()<FMath::Min(85.f,9.f+Dt*2050.f);
        P.Sample=Pos; P.Valid=true;
        if(!Continuous) P.Planted=false;
        const float Touch=Foot?4.1f:Landing && Jersey?10.f:5.f;
        if(Gap>Touch+(P.Planted?2.1f:0.f)) {P.Planted=false;continue;}
        const bool First=!P.Planted;
        FVector From=First?Pos:P.Last;
        if(First && !Foot && Continuous && Motion.Z<-.5 && Motion.Size2D()>1.)
        {
            // Start at the swept entry point instead of losing the initial
            // slide when the next pose already has a stationary torso.
            const float Fraction=FMath::Clamp(float((Touch-Gap)/(-Motion.Z)),0.f,1.f);
            From=Pos-Motion*Fraction;
        }
        const float Travel=(Pos-From).Size2D();
        if(Foot && Pivot && !S.PivotMark && Continuous)
        {
            // The first loaded stud twists a short scar in the direction
            // of the cut. A little spray reaches the outside of that knee.
            const FVector Boot=(Points[ToeL+N%2]-Points[HeelL+N%2]).GetSafeNormal2D();
            const FVector Cut=Motion.Size2D()>.6?Motion.GetSafeNormal2D():FVector(-Boot.Y,Boot.X,0.);
            Trace(Pos-Cut*6.,Pos+Cut*2.,Boot,7.f,5.f,.91f,.24f,true);
            Kit.Mark(Player,FVector(6,N%2?21:-21,56),FVector(1,1,4),.18f,Wetness);
            S.PivotMark=true;
        }
        if(!First && Travel<(Foot?1.65f:1.85f))continue;
        if(First)P.Run=0;
        P.Run+=Travel;
        P.Planted=true; P.Last=Pos;
        const float Impact=Continuous?FMath::Clamp(float(-Motion.Z)/(Dt*540.f),0.f,1.f):0;
        const float Load=FMath::Clamp(1.f-Gap*.115f,.28f,1.f);
        const float Slip=Continuous?FMath::Clamp(float(Motion.Size2D())/(Dt*620.f),0.f,1.f):0;
        FVector Axis;
        float Pressure,Shear,Length;
        if(Foot)
        {
            const bool Touchdown=First && S.HurdleWindow>0 && Continuous && Motion.Z<0;
            if(!Touchdown && Speed<.2f && Impact<.25f && Slip<.25f) {P.Planted=false;continue;}
            Axis=Points[ToeL+(N%2)]-Points[HeelL+(N%2)];
            if(Axis.ContainsNaN()) {P.Planted=false;continue;}
            const bool Toe=N>=ToeL;
            // Centre the two pressure pads inside the ends of the actual boot.
            const FVector Offset=Axis.GetSafeNormal2D()*(Toe?-7.:5.);
            // Preserve the previous endpoint through a pivot.
            if(First) From+=Offset;
            else From+=P.PreviousOffset;
            P.PreviousOffset=Offset;
            Length=Toe?8.7f:5.6f;
            Pressure=Yard::Rut::compression(Load,Impact,Slip,true);
            const float Side=FMath::Abs(float((Axis.GetSafeNormal2D()^(Pos+Offset-From).GetSafeNormal2D()).Z));
            Shear=First?0.f:Slip*(.058f+.26f*Side*Side)*(.31f+.69f*Pressure);
            if(First && !Touchdown && Continuous && Motion.Z<-.1 && Impact>.08f)
            {
                const float Fraction=FMath::Clamp(float((Touch-Gap)/-Motion.Z),0.f,1.f);
                From-=Motion.GetSafeNormal2D()*FMath::Min(6.f,float(Motion.Size2D())*Fraction);
                Shear=Load*Slip*(.06f+.16f*Impact);
            }
            if(Touchdown)
            {
                // Limit the skid to the part of the sweep below the contact
                // threshold. A vertical landing compresses without a streak.
                const float Fraction=FMath::Clamp(float((Touch-Gap)/-Motion.Z),0.f,1.f);
                const float Skid=FMath::Min(9.f,float(Motion.Size2D())*Fraction);
                From-=Motion.GetSafeNormal2D()*Skid;
                Pressure=FMath::Max(Pressure,.33f+.65f*Impact);
                Shear=Slip*(.26f+.42f*Impact);
                Kit.Splash(Player,N%2,Slip,Impact,Wetness);
                S.HurdleWindow=0; S.HurdleMark=true;
            }
            Trace(From,Pos+Offset,Axis,Length,HalfWidth[N],Pressure,Shear,true);
        }
        else
        {
            // A shoulder can roll from back to front. Transform the turf contact
            // into this joint's bind space at every step, never the player root.
            const FVector Surface=Pos-FVector(0,0,HeightCm[N]);
            const FVector Slide(Pos.X-From.X,Pos.Y-From.Y,0);
            const FVector Bind=Skin[N].InverseTransformPosition(Surface);
            const FVector Stroke=Skin[N].InverseTransformVector(Slide);
            Axis=Continuous && Motion.Size2D()>1.?Motion:Skin[N].GetUnitAxis(EAxis::Z);
            Length=HalfWidth[N]*(1.f+.46f*Impact);
            if(First && Impact>.14f && Continuous && Motion.Size2D()>1)
            {
                const auto Direction=Motion.GetSafeNormal2D();
                // Stop at the first surface contact. A limb travelling a long
                // way in the air must not cut a path through untouched grass.
                const float Gouge=FMath::Min3(Travel,19.f,float(Motion.Size2D())*(.6f+.65f*Impact));
                Trace(Pos-Direction*Gouge,Pos,Direction,Length,HalfWidth[N],Load*(.2f+.8f*Impact),Load*1.12f*Impact*Impact,false);
            }
            Pressure=Yard::Rut::compression(Load,Impact,Slip,false);
            Shear=(.11f+.18f*Slip)*FMath::Min(1.f,P.Run/4.f)*Load*(.45f+.55f*Impact);
            Trace(From,Pos,Axis,Length,HalfWidth[N],Pressure,Shear,false);
            if(N!=ElbowL && N!=ElbowR)
            {
                const float Strength=First?(.31f+.54f*Impact):(.15f+.11f*Slip)*FMath::Min(2.f,Travel/6.f);
                const float Transfer=FMath::Max(Load*Strength,Landing && First && Jersey?.60f:0.f);
                Kit.Mark(Player,Bind,Stroke,1.2f*Transfer,Landing?FMath::Max(.58f,Wetness):Wetness);
                if(Landing && Jersey && !S.LandingMark)
                {
                    // Centre an additional short rub on the impacted side
                    // of the pads. The sign of bind X distinguishes back/front.
                    FVector Pad=Bind;
                    Pad.Y=FMath::Clamp(Pad.Y,-20.,20.);
                    Pad.Z=FMath::Clamp(Pad.Z,121.,148.);
                    Kit.Mark(Player,Pad,Stroke,.79f,FMath::Max(Wetness,.64f));
                    S.LandingMark=true;
                }
            }
        }
        if(Audit)UE_LOG(LogTemp,Display,TEXT("TurfTrace slot=%d part=%d start=%d pos=%.2f,%.2f,%.2f travel=%.2f load=%.3f shear=%.3f"),
            Slot,N,int(First),Pos.X,Pos.Y,Pos.Z,Travel,Pressure,Shear);
    }
}

void FTurfWear::Upload(UTexture2D* Texture,float Dt)
{
    Kit.Upload();
    Time+=Dt;
    if(Time<.033f)return;
    Decay+=Time*27.f;
    const int Recovery=FMath::Min(255,FMath::FloorToInt(Decay));
    Decay=FMath::Frac(Decay);Time=0;
    for(int J=Active.Num()-1;J>=0;--J)
    {
        const int Index=Active[J],X=Index%Width,Y=Index/Width;
        auto& Pixel=Map[Index];
        Pixel.R=uint8(FMath::Max(0,int(Pixel.R)-Recovery));
        if(!Pixel.R) Active.RemoveAtSwap(J,1,EAllowShrinking::No);
        Dirty[Y/Tile][X/Tile].Include(X,Y);
    }
    // Pack only the dirty rectangle in each tile. Distant players no longer
    // require copying the entire empty rectangle between them every update.
    for(auto& Row:Dirty)for(auto& D:Row)
    {
        const int W=D.Right-D.Left,H=D.Bottom-D.Top;
        if(W<=0 || H<=0)continue;
        auto* Area=new FUpdateTextureRegion2D(D.Left,D.Top,0,0,W,H);
        auto* Data=static_cast<uint8*>(FMemory::Malloc(W*H*4));
        for(int J=0;J<H;J++)
            FMemory::Memcpy(Data+J*W*4,Map.GetData()+(D.Top+J)*Width+D.Left,W*4);
        Texture->UpdateTextureRegions(0,1,Area,W*4,4,Data,[](uint8* Bytes,const FUpdateTextureRegion2D* Region)
            { FMemory::Free(Bytes);delete Region; });
        D={};
    }
}
int AYardHUD::WearPlayer(int Slot) const
{
    // Slots change sides on turnovers. The atlas stays indexed by original
    // team and roster id, including when both seats picked the same club.
    const bool Attack=Yard::offense(Slot);
    const int Team=MatchNet.Active() && !MatchNet.Host ? (MatchNet.View.Possession^int(!Attack)) :
        DrivePractice()?int(Choice[Attack?0:1]!=Downs.home):(Attack?Game.side:1-Game.side);
    return Team*10+Game.m[Slot].id;
}

void AYardHUD::SampleWear(int Slot,TConstArrayView<FTransform> PoseBones,const FTransform& World,
                          float Speed,int Serial,float Dt,bool Pivot,bool Diving,bool Hurdling)
{
    // Both the animated host and the guest use the final component-space
    // skeleton. Keep marks on the impacted part as the jersey deforms.
    auto Relative=[&](int J){return (RefLocal[J]*ParentBind[J]).Inverse()*PoseBones[JointIndex[J]];};
    auto Sole=[&](int K,bool Front)
    {
        const FVector Pos(Front?21.5:-6.,K?22.:-22.,.3);
        return World.TransformPosition(Relative((Front?22:10)+K).TransformPosition(Pos));
    };
    FVector Contacts[FTurfWear::Count]={Sole(0,false),Sole(1,false),Sole(0,true),Sole(1,true)};
    FTransform SkinToWorld[FTurfWear::Count];
    constexpr int Parts[]={8,9,6,7,2,3,4,5,14,13};
    static_assert(UE_ARRAY_COUNT(Parts)==FTurfWear::Count-FTurfWear::KneeL);
    for(int N=FTurfWear::KneeL;N<FTurfWear::Count;++N)
    {
        const int J=Parts[N-FTurfWear::KneeL];
        Contacts[N]=World.TransformPosition(PoseBones[JointIndex[J]].GetLocation());
        SkinToWorld[N]=Relative(J)*World;
    }
    TurfWear.Step(Slot,WearPlayer(Slot),Contacts,SkinToWorld,Speed,Serial,Dt,Pivot,Diving,Hurdling);
}

void AYardHUD::FlushTracks(float Dt)
{
    TurfWear.Upload(Tracks,Dt);
    for(int I=0;I<Yard::lineupSize();I++)
        TurfWear.Kit.Bind(I,InMenu||Portrait?-1:WearPlayer(I),Dye[I]);
}
