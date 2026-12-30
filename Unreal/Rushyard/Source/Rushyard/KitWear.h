#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "GarmentRub.h"

class UMaterialInstanceDynamic;

// One atlas for the roster. A player keeps their own marks when possession
// changes the order of meshes, or they leave the field and return.
struct FKitWear
{
    void Reset();
    void Mark(int Player,FVector BindPosition,FVector BindSlide,float Strength,float Wetness);
    void Splash(int Player,int Foot,float Slip,float Impact,float Wetness);
    void Upload();
    void Bind(int Slot,int Player,UMaterialInstanceDynamic** Materials);
#if !UE_BUILD_SHIPPING
    int BoundPlayer(int Slot) const {return Bound[Slot];}
#endif
private:
    static constexpr int Players=20,Columns=4;
    static constexpr int Width=Columns*GarmentRub::Width, Height=(Players/Columns)*GarmentRub::Height;
    static int Left(int Player) {return Player%Columns*GarmentRub::Width;}
    static int Top(int Player) {return Player/Columns*GarmentRub::Height;}
    TStrongObjectPtr<UTexture2D> Texture;
    TArray<FColor> Map;
    GarmentRub::Area Dirty[Players];
    bool Marked[Players]{};
    uint32 Splashes[Players]{};
    int Bound[16]{};
};
