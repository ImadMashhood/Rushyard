#pragma once
#include "CoreMinimal.h"
#include "KitWear.h"
class UTexture2D;

// Field registered to the stadium's second UV set. R pressure, G sheared
// turf, BA the signed direction of the last load in field coordinates.
struct FTurfWear
{
    static constexpr int Width=4096, Height=2048, Tile=512;
    static constexpr float Cell=2.75f; // cm
    enum EProbe { HeelL,HeelR,ToeL,ToeR,KneeL,KneeR,HipL,HipR,
                  ShoulderL,ShoulderR,ElbowL,ElbowR,Chest,Waist,Count };
    struct FProbe
    {
        FVector Last{},Sample{},PreviousOffset{};
        bool Planted=false,Valid=false;
        float Run=0;
    };
    enum ESample : uint8 { Sampled=1, Moving=2, Pivoting=4, DivingPose=8, HurdlingPose=16, WetField=32 };
    struct FContact
    {
        FProbe Probes[Count];
        int Player=-1, Serial=-1;
        uint8 SampleFlags=0;
        float DiveWindow=0, HurdleWindow=0;
        bool PivotMark=false, LandingMark=false, HurdleMark=false;
    } State[16];
    struct FRegion
    {
        int Left=Width,Top=Height,Right=0,Bottom=0;
        void Include(int X,int Y)
        {
            Left=FMath::Min(Left,X); Top=FMath::Min(Top,Y);
            Right=FMath::Max(Right,X+1); Bottom=FMath::Max(Bottom,Y+1);
        }
    } Dirty[Height/Tile][Width/Tile];

    FKitWear Kit;
    TArray<FColor> Map;
    TArray<int32> Active;
    float Time=-1, Wetness=0, Decay=0;
    bool Audit=false,Marked=false;
    UTexture2D* Create();
    void Reset();
    void Step(int Slot,int Player,const FVector* Points,const FTransform* Skin,
              float Speed,int Serial,float Dt,bool Pivot=false,bool Diving=false,bool Hurdling=false);
    void Trace(FVector From,FVector To,FVector Axis,float Length,float Radius,
               float Pressure,float Shear,bool Studs);
    void Upload(UTexture2D* Texture,float Dt);
};
