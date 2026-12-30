#pragma once

#include "CoreMinimal.h"
#include "Rosters.h"

class UProceduralMeshComponent;
class UTexture2D;

// Physical contacts arrive in N s. Rendering and the loose-part integrator
// use world centimetres, radians and the same simulation clock as the tackle.
struct FImpactKit
{
    enum {Left,Right,Shell,Guard,Lens,Parts};
    enum {Chest=3,Hip,HandL,HandR,ElbowL,ElbowR,KneeL,KneeR,Points};
    struct FSpring
    {
        FVector Shift{},Velocity{},Angle{},Spin{};
        float Lock=0;
        void Advance(float Dt,bool Pad);
    };
    struct FLoose
    {
        FTransform Pose=FTransform::Identity;
        FVector Velocity{},Spin{};
        bool Free=false,Resting=false;
        void Release(const FTransform& Start,FVector Momentum,FVector Axis);
        void Advance(float Dt,int Part);
    };
    struct FSuit
    {
        int Id=-1,Serial=-1;
        bool Seen=false,Valid=false,Enabled=false;
        FTransform Mount[Parts],Parent[3];
        FVector Old[Points]{},Now[Points]{},Up{},Forward{},Across{};
        FVector Load[3]{};
        FSpring Springs[3];
        FLoose Loose[3];
        float Width=1, Shock=0;
        void Strike(int Part,FVector Impulse,FVector Inertia,float& Fatigue);
        void Advance(float Dt);
        FTransform Result(int Part) const;
    };
    FSuit Suit[16];
    float Stress[2*Yard::PoolCount]{};
    int Indices[Parts]{};
    bool Active=false,Trace=false;
    // Bleeding follows a roster identity across downs and substitutions.
    struct FWound { float Remaining=0,Next=0,SprayLock=0; };
    FWound Wounds[2*Yard::PoolCount]{};
    enum EEffect { Saliva, Blood, Chip, Pool, Sweat };
    struct FDrop
    {
        FVector Point,Velocity;
        float Size,Life;
        EEffect Type;
        float Age=0;
        float Wet=1;
    };
    TArray<FDrop> Drops;
    FRandomStream Spray{43691};
    void Burst(const FSuit& A,float Severity,bool Broken,FVector Direction);
    void Deposit(FVector Point,float Size);
    void AdvanceDrops(float Dt,bool Live);
    UTexture2D* CreateStains();
    void Draw(UProceduralMeshComponent* Mesh,UTexture2D* Stains,FVector Eye);
    void PaintTurf(UTexture2D* Stains);
    TSet<int32> PaintedTiles;
    float PaintDelay=0;
    void Step(float Dt,bool Live=true);
    void ResetMatch();
};
