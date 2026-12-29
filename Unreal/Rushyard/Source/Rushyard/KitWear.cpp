#include "KitWear.h"
#include "Materials/MaterialInstanceDynamic.h"

void FKitWear::Reset()
{
    if(!Texture)
    {
        Map.SetNumZeroed(Width*Height);
        Texture.Reset(UTexture2D::CreateTransient(Width,Height,PF_B8G8R8A8,NAME_None,
            TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Map.GetData()),Map.Num()*sizeof(FColor))));
        if(!Texture) return;
        Texture->SRGB=false;
        Texture->NeverStream=true;
        Texture->Filter=TF_Bilinear;
        Texture->UpdateResource();
    }
    for(int I=0;I<Players;++I)
    {
        Splashes[I]=0;
        if(!Marked[I]) continue;
        for(int Y=0;Y<GarmentRub::Height;++Y)
            FMemory::Memzero(Map.GetData()+(Y+Top(I))*Width+Left(I),GarmentRub::Width*sizeof(FColor));
        Dirty[I]={0,0,GarmentRub::Width,GarmentRub::Height};
        Marked[I]=false;
    }
    for(auto& ID:Bound) ID=-2;
}

void FKitWear::Mark(int Player,FVector P,FVector Slide,float Strength,float Wetness)
{
    if(!Texture || Player<0 || Player>=Players || P.ContainsNaN() || Slide.ContainsNaN()
        || !FMath::IsFinite(Strength) || !FMath::IsFinite(Wetness)) return;
    GarmentRub::Stamp(Map.GetData()+Top(Player)*Width+Left(Player),Width,Dirty[Player],Player,
                      P.X,P.Y,P.Z,Slide.X,Slide.Y,Slide.Z,Strength,Wetness);
    if(!Dirty[Player].Empty()) Marked[Player]=true;
}

void FKitWear::Splash(int Player,int Foot,float Slip,float Impact,float Wetness)
{
    if(!Texture || Player<0 || Player>=Players || !FMath::IsFinite(Slip)
        || !FMath::IsFinite(Impact) || !FMath::IsFinite(Wetness)) return;
    GarmentRub::Splash(Map.GetData()+Top(Player)*Width+Left(Player),Width,Dirty[Player],Player,
                       Foot,Slip,Impact,Wetness,Splashes[Player]++);
    if(!Dirty[Player].Empty()) Marked[Player]=true;
}

void FKitWear::Upload()
{
    if(!Texture) return;
    // Merge overlapping bone contacts per player. Never copy the clean space
    // between two players on opposite ends of the atlas during a tackle.
    for(int I=0;I<Players;++I)
    {
        auto& Rect=Dirty[I];
        if(Rect.Empty()) continue;
        const int X=Left(I)+Rect.Left,Y=Top(I)+Rect.Top;
        const int W=Rect.Right-Rect.Left,H=Rect.Bottom-Rect.Top;
        const int Pitch=W*sizeof(FColor);
        auto* Data=static_cast<uint8*>(FMemory::Malloc(H*Pitch));
        for(int Row=0;Row<H;++Row)
            FMemory::Memcpy(Data+Row*Pitch,Map.GetData()+(Y+Row)*Width+X,Pitch);
        Texture->UpdateTextureRegions(0,1,new FUpdateTextureRegion2D(X,Y,0,0,W,H),Pitch,sizeof(FColor),Data,
            [](uint8* Bytes,const FUpdateTextureRegion2D* Area){ FMemory::Free(Bytes); delete Area; });
        Rect={};
    }
}

void FKitWear::Bind(int Slot,int Player,UMaterialInstanceDynamic** Materials)
{
    const int ID=Texture && Player>=0 && Player<Players && Marked[Player]?Player:-1;
    if(Bound[Slot]==ID) return;
    Bound[Slot]=ID;
    // Print meshes move in an independent space. Keep lettering, insignia
    // and trim clean rather than dragging a stain over them in world space.
    const auto Tile=ID<0?FLinearColor(0,0,0,0):FLinearColor(Left(ID),Top(ID),1,0);
    for(int J:{0,2,9}) if(auto* MI=Materials[J])
    {
        if(ID>=0) MI->SetTextureParameterValue(TEXT("WearAtlas"),Texture.Get());
        MI->SetVectorParameterValue(TEXT("WearTile"),Tile);
    }
}
