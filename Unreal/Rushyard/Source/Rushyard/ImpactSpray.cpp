#include "ImpactKit.h"
#include "Engine/Texture2D.h"
#include "ProceduralMeshComponent.h"

namespace
{
constexpr int MaxDrops=768;
constexpr float BleedTime=15.f,StainTime=18.f;
FVector Mouth(const FImpactKit::FSuit& A)
{
    return A.Now[FImpactKit::Shell]+A.Forward*13.5-A.Up*7.;
}
}

void FImpactKit::Burst(const FSuit& A,float Severity,bool Broken,FVector Direction)
{
    auto& W=Wounds[A.Id];
    const bool Severe=Severity>=55.f && W.Remaining<=0.f;
    const bool Spit=Severity>=27.f && W.SprayLock<=0;
    if(!Spit && !Severe && !Broken)return;
    if(Spit)W.SprayLock=.75f;
    if(Severe){W.Remaining=BleedTime;W.Next=.12f;}
    if(Trace)UE_LOG(LogTemp,Display,TEXT("Impact spray id=%d shock=%.1f spit=%d chips=%d bleed=%d"),
        A.Id,Severity,Spit,Broken,Severe);

    const FVector Out=(A.Forward*.89-Direction*.52+FVector::UpVector*.21).GetSafeNormal();
    const float Intensity=FMath::Clamp(Severity/50.f,.55f,1.45f);
    const FVector Z=FVector::UpVector;
    // World lengths are cm. Emit mostly fine mist with a few larger beads.
    // The wet edges below the helmet and the mouth have separate origins.
    auto Emit=[&](EEffect Type,int Count)
    {
        for(int J=0;J<Count && Drops.Num()<MaxDrops;++J)
        {
            const float Size=FMath::Square(Spray.FRand());
            FVector P=Mouth(A)+Spray.VRand()*1.25;
            FVector V=Out*Spray.FRandRange(165,590)*Intensity+Z*90.;
            if(Type==Chip)
            {
                P=A.Now[Shell]+A.Forward*13.+Spray.VRand()*3.;
                Drops.Add({P,V+Spray.VRand()*320.,float(Spray.FRandRange(.45f,1.8f)),2.f,Chip});
                continue;
            }
            if(Type==Sweat)
            {
                const float Side=Spray.FRand()>.5f?1.f:-1.f;
                P=A.Now[Shell]+A.Across*(Side*11.)+A.Forward*Spray.FRandRange(-6,9)-A.Up*8.;
                V=(A.Across*(Side*.37)-Direction*.65+Spray.VRand()*.56)*Spray.FRandRange(135,525)+Z*135.;
                Drops.Add({P,V,.024f+.074f*Size,float(Spray.FRandRange(.17f,.47f)),Sweat});
            }
            else if(Type==Saliva)
            {
                V+=Spray.VRand()*Spray.FRandRange(32,157)+A.Across*85.;
                Drops.Add({P,V,.037f+.108f*Size,float(Spray.FRandRange(.26f,.65f)),Saliva});
            }
            else
            {
                // A few heavy beads fall close to the player. The finer
                // spray is carried by the impact and slows quickly in air.
                if(J<2)V=Spray.VRand()*18.-Z*65.;
                else V=V*.68+Spray.VRand()*107.;
                Drops.Add({P,V,J<2?.215f+.065f*Size:.042f+.117f*Size,1.65f,Blood});
            }
        }
    };
    if(Spit){Emit(Sweat,int(87*Intensity));Emit(Saliva,int(34*Intensity));}
    if(Broken)Emit(Chip,9);
    if(Severe)Emit(Blood,10);
}

void FImpactKit::Deposit(FVector Point,float Size)
{
    Point.Z=0;
    // Repeated drops saturate the fibres locally. Keep older dry edges
    // intact when a fresh droplet lands in their centre.
    for(auto& D:Drops)
    {
        if(D.Type!=Pool || FVector::DistSquared2D(Point,D.Point)>FMath::Square(D.Size*.53f+1.45f))continue;
        D.Size=FMath::Min(19.f,FMath::Sqrt(D.Size*D.Size+Size*Size));
        D.Wet=FMath::Min(1.f,D.Wet+Size/FMath::Max(1.f,D.Size));
        D.Life=StainTime;
        return;
    }
    if(Drops.Num()<MaxDrops)Drops.Add({Point,{},Size,StainTime,Pool});
}

void FImpactKit::AdvanceDrops(float Dt,bool Live)
{
    PaintDelay-=Dt;
    for(int I=Drops.Num()-1;I>=0;--I)
    {
        auto& D=Drops[I];
        D.Life-=Dt;
        D.Age+=Dt;
        if(D.Life<=0){Drops.RemoveAtSwap(I,1,EAllowShrinking::No);continue;}
        if(D.Type==Pool)
        {
            D.Wet*=FMath::Exp(-Dt/(2.6f+.21f*D.Size));
            continue;
        }
        if(D.Type!=Chip)
        {
            // Quadratic drag, strongest for small airborne droplets.
            D.Velocity/=1.+.00020*D.Velocity.Size()*Dt/D.Size;
        }
        D.Velocity.Z-=981.*Dt;
        D.Point+=D.Velocity*Dt;
        if(D.Point.Z>D.Size)continue;
        if(D.Type==Chip)
        {
            D.Point.Z=D.Size;
            D.Velocity*=.63;
            D.Velocity.Z*=-.52;
            continue;
        }
        const FDrop Landed=D;
        Drops.RemoveAtSwap(I,1,EAllowShrinking::No);
        if(Landed.Type==Blood && Landed.Size>.073f)Deposit(Landed.Point,Landed.Size*8.f);
    }
    if(!Live)return;
    for(auto& W:Wounds)
    {
        W.SprayLock=FMath::Max(0.f,W.SprayLock-Dt);
        W.Remaining=FMath::Max(0.f,W.Remaining-Dt);
        W.Next=FMath::Max(0.f,W.Next-Dt);
    }
    for(const auto& A:Suit)
    {
        if(!A.Seen || !A.Enabled || !A.Valid || A.Id<0 || A.Id>=2*Yard::PoolCount)continue;
        auto& W=Wounds[A.Id];
        if(W.Remaining<=0 || W.Next>0 || Drops.Num()>=MaxDrops)continue;
        const float Flow=W.Remaining/BleedTime;
        W.Next=(.30f+1.65f*FMath::Square(1.f-Flow))*Spray.FRandRange(.8f,1.18f);
        const FVector Carry=((A.Now[Hip]-A.Old[Hip])/Dt).GetClampedToMaxSize(850.);
        Drops.Add({Mouth(A)+Spray.VRand()*1.7,Carry*.92+FVector(0,0,-44)+Spray.VRand()*8.,
                   float((.085f+.128f*Flow)*Spray.FRandRange(.87f,1.1f)),1.65f,Blood});
    }
}

// Same field registration as the rut map at twice its linear resolution.
// The CPU only rasterises occupied tiles. R is pigment, G is surface water.
namespace
{
constexpr int MapW=8192,MapH=4096,TileSize=48;
constexpr float CellCm=1.375f;
struct FStainTile
{
    uint8 Pixels[TileSize*TileSize*2]{};
};
}
UTexture2D* FImpactKit::CreateStains()
{
    if(IsRunningDedicatedServer() || FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))return nullptr;
    TArray64<uint8> Empty;
    Empty.SetNumZeroed(MapW*MapH*2);
    auto* Tex=UTexture2D::CreateTransient(MapW,MapH,PF_R8G8,NAME_None,Empty);
    if(!Tex)return nullptr;
    Tex->SRGB=false;
    Tex->NeverStream=true;
    Tex->Filter=TF_Bilinear;
    Tex->UpdateResource();
    return Tex;
}

void FImpactKit::PaintTurf(UTexture2D* Texture)
{
    if(!Texture || PaintDelay>0)return;
    PaintDelay=1.f/15;
    TMap<int32,FStainTile> Tiles;
    constexpr int Stride=(MapW+TileSize-1)/TileSize;
    for(const auto& D:Drops)
    {
        if(D.Type!=Pool)continue;
        const float U=(D.Point.X+1059.2)/CellCm-.5,V=(D.Point.Y+2816.)/CellCm-.5;
        // Capillary spread is fastest on first contact. Leave an irregular
        // rust-coloured trace as the wet film drains down between blades.
        const float Spread=FMath::Sqrt(1.f-FMath::Exp(-D.Age*.48f));
        const float Radius=FMath::Max(.82f,D.Size*(.59f+.76f*Spread)/CellCm);
        const float Pigment=(.62f+.38f*D.Wet)*FMath::SmoothStep(0.f,26.f,D.Life);
        const int L=FMath::Max(0,FMath::FloorToInt(U-1.5f*Radius));
        const int R=FMath::Min(MapW-1,FMath::CeilToInt(U+1.5f*Radius));
        const int T=FMath::Max(0,FMath::FloorToInt(V-1.5f*Radius));
        const int B=FMath::Min(MapH-1,FMath::CeilToInt(V+1.5f*Radius));
        for(int Y=T;Y<=B;++Y)for(int X=L;X<=R;++X)
        {
            const float A=(X-U)/Radius,C=(Y-V)/Radius;
            uint32 Bits=uint32(X+Y*MapW)*0x9e3779b1u;
            Bits=(Bits^(Bits>>15))*0x85ebca6bu;
            const float Pore=float(Bits>>24)/255.f;
            const float D2=A*A+.82f*C*C+.17f*A*C;
            const float Ink=(1.f-FMath::SmoothStep(.09f,1.2f,D2+.36f*(Pore-.5f)))*(.81f+.19f*Pore);
            if(Ink<=0)continue;
            auto& Tile=Tiles.FindOrAdd((Y/TileSize)*Stride+X/TileSize);
            uint8* P=&Tile.Pixels[2*((Y%TileSize)*TileSize+X%TileSize)];
            P[0]+=uint8((255-P[0])*Ink*Pigment);
            P[1]+=uint8((255-P[1])*Ink*Ink*D.Wet);
        }
    }
    // Clear the last contents of expired tiles once, including on a reset.
    TSet<int32> Current;
    for(const auto& It:Tiles)Current.Add(It.Key);
    for(int I:PaintedTiles)Tiles.FindOrAdd(I);
    PaintedTiles=MoveTemp(Current);
    for(const auto& It:Tiles)
    {
        const int X=(It.Key%Stride)*TileSize,Y=(It.Key/Stride)*TileSize;
        auto* Area=new FUpdateTextureRegion2D(X,Y,0,0,FMath::Min(TileSize,MapW-X),FMath::Min(TileSize,MapH-Y));
        auto* Data=static_cast<uint8*>(FMemory::Malloc(sizeof(FStainTile)));
        FMemory::Memcpy(Data,It.Value.Pixels,sizeof(FStainTile));
        Texture->UpdateTextureRegions(0,1,Area,TileSize*2,2,Data,[](uint8* Bytes,const FUpdateTextureRegion2D* Region)
            {FMemory::Free(Bytes);delete Region;});
    }
}

void FImpactKit::Draw(UProceduralMeshComponent* Mesh,UTexture2D* Stains,FVector Eye)
{
    PaintTurf(Stains);
    if(!Mesh)return;
    struct FBatch { TArray<FVector> V,N; TArray<FVector2D> UV,State; TArray<int32> Tri; };
    FBatch Batch[2];
    for(const auto& D:Drops)
    {
        if(D.Type==Pool)continue;
        const bool Hard=D.Type==Chip;
        auto& B=Batch[Hard];
        const int Base=B.V.Num();
        if(!Hard)
        {
            // Project velocity into the image plane. A bead travelling
            // toward the lens stays round. Sideways motion produces a
            // fine streak with reduced opacity and a soft specular rim.
            const FVector N=(Eye-D.Point).GetSafeNormal();
            const FVector Travel=D.Velocity-N*(D.Velocity|N);
            FVector X,Y;
            if(Travel.IsNearlyZero())N.FindBestAxisVectors(X,Y);
            else {Y=Travel.GetSafeNormal();X=Y^N;}
            // Maintain a sub-pixel footprint as the camera pulls back.
            // Attenuate its coverage rather than losing it between pixels.
            const bool Water=D.Type!=Blood;
            const double Width=FMath::Max(D.Size*(Water?1.38:1.08),FVector::Dist(Eye,D.Point)*.00055);
            const double Stretch=FMath::Min(D.Size*(Water?5.4:3.3),Travel.Size()*.00126);
            const float Alpha=FMath::SmoothStep(0.f,.11f,D.Life)*FMath::Min(1.,(Water?2.5:1.65)*D.Size/Width)
                *(Water?1.24f:1.f);
            if(Alpha<.06f)continue;
            X*=Width*1.26;
            Y*=Width*1.26+Stretch;
            B.V.Append({D.Point-X-Y,D.Point+X-Y,D.Point+X+Y,D.Point-X+Y});
            B.UV.Append({{0,1},{1,1},{1,0},{0,0}});
            for(int K=0;K<4;++K){B.N.Add(N);B.State.Add({Alpha,D.Type==Blood?1.:0.});}
            B.Tri.Append({Base,Base+2,Base+1,Base,Base+3,Base+2});
            continue;
        }
        const FVector Axis=D.Velocity.GetSafeNormal(1.e-6,FVector::UpVector);
        FVector X,Y;
        Axis.FindBestAxisVectors(X,Y);
        if(((X^Y)|Axis)<0)Y=-Y;
        const double Width=D.Size*FMath::SmoothStep(0.f,.18f,D.Life);
        B.V.Add(D.Point+Axis*(Width*1.32));
        B.N.Add(Axis);
        B.V.Add(D.Point-Axis*(Width*1.32));
        B.N.Add(-Axis);
        const int Rim=B.V.Num();
        for(int K=0;K<4;++K)
        {
            const double T=.5*PI*K;
            const FVector Radial=X*FMath::Cos(T)+Y*FMath::Sin(T)*.34;
            B.V.Add(D.Point+Radial*Width);
            B.N.Add(Radial.GetSafeNormal());
            const int J=Rim+(K+1)%4;
            B.Tri.Append({Base,J,Rim+K,Base+1,Rim+K,J});
        }
    }
    for(int I=0;I<2;++I)
    {
        auto& B=Batch[I];
        if(B.V.IsEmpty())
        {
            if(const auto* Section=Mesh->GetProcMeshSection(I);Section && !Section->ProcVertexBuffer.IsEmpty())
                Mesh->ClearMeshSection(I);
            continue;
        }
        Mesh->CreateMeshSection(I,B.V,B.Tri,B.N,B.UV,B.State,{}, {}, {}, {},false);
    }
}
