#pragma once
#include "CoreMinimal.h"
#include "Drive.h"

// Standard hit stick. Project the change in runner momentum onto the
// opponent's approach. The runner's mass cancels on both sides of the test.
struct FHitStick
{
    enum EHighlight { Normal, KneeHelmet, KneeChest, Masks, Hyperextension, Cooked, DropKick, Counter, Flip, Save, Lift, Neck, LineHit, ReturnKick, Sky, Twin, VaultEscape, Clip };
    EHighlight Event=Normal;
    int JointActor=0, JointIndex=0;
    const TCHAR* Label() const
    {
        static const TCHAR* Labels[]={TEXT("HIT STICK"),TEXT("KNEE / HELMET"),TEXT("KNEE / CHEST"),
            TEXT("MASK TO MASK"),TEXT("HYPEREXTENSION"),TEXT("CLEAN JUKE"),TEXT("DROP KICK"),TEXT("SPINEBUSTER"),
            TEXT("OVER THE TOP"),TEXT("STUCK THE LANDING"),TEXT("UPENDED"),TEXT("HEAVY IMPACT"),
            TEXT("CLOTHESLINE"),TEXT("REVERSAL   /   DROP KICK"),TEXT("MOSSED"),TEXT("DOUBLE TROUBLE"),TEXT("DOUBLE ESCAPE"),TEXT("LOW CLIP")};
        return Labels[Event];
    }
    bool Fire(EHighlight Kind)
    {
        if (Active())
        {
            // Keep one orbit if a more specific impact follows the first hit.
            if (Event>=LineHit)return false;
            if (Kind==Hyperextension || Kind==Flip || Kind==Save || Event==Normal) Event=Kind;
            return false;
        }
        // One orbit per collision, including the landing and any secondary roll.
        if (Fired) return false;
        Event=Kind; Fired=true; Armed=false; Age=0;
        return true;
    }
    bool Armed=false, Fired=false;
    float Age=0, Incoming=0, Closing=0, Speed=0, Pan=1;
    Yard::V Axis{};
    FVector History[4]{};
    static constexpr float Seconds=1.48f;
    bool Active() const { return Fired && Age<Seconds; }
    float Blend() const
    {
        return Active()?FMath::SmoothStep(0.f,.26f,Age)*(1-FMath::SmoothStep(.94f,Seconds,Age)):0;
    }
    float Rate() const
    {
        if(Active() && (Event==DropKick || Event==Counter || Event==LineHit || Event==Twin || Event==ReturnKick || Event==Clip))
            return .54f-.33f*FMath::SmoothStep(.07f,.16f,Age)+.79f*FMath::SmoothStep(.51f,1.12f,Age);
        return Active()?.15f+.85f*FMath::SmoothStep(.83f,1.35f,Age):1.f;
    }
    void Entry(const Yard::Man& Runner,const Yard::Man& Defender)
    {
        Axis=Defender.v.unit()*-1.f;
        Speed=Runner.v.length();
        Incoming=Axis.x*Runner.v.x+Axis.y*Runner.v.y;
        Closing=Incoming+Defender.v.length();
        Armed=Incoming>=2.8f && Defender.v.length()>5.f && Closing>=9.5f;
        Pan=Axis.y*(Defender.p.x-Runner.p.x)-Axis.x*(Defender.p.y-Runner.p.y)<0 ? -1.f : 1.f;
    }
    bool Observe(int Tick,FVector Hip)
    {
        if (!Armed || Tick<=0 || Fired) return false;
        if (Tick>12) { Armed=false; return false; }
        auto& Old=History[Tick%4];
        const FVector Velocity=(Hip-Old)*.15; // cm across four 60 Hz samples to m/s
        Old=Hip;
        if (Tick<=4) return false;
        const float After=Velocity.X*Axis.y+Velocity.Y*Axis.x;
        if (After>-.25f || Incoming-After<FMath::Max(4.f,Speed)) return false;
        return Fire(Normal);
    }
};

// Draw between two solved frames while the contact simulation keeps its
// fixed step. Never feed these temporary transforms to the balance solver.
struct FContactPicture
{
    struct FPose
    {
        FTransform Body, Helmet;
        TArray<FTransform> Bones;
        TArray<FVector> Labels[6];
    };
    TArray<FPose> Player;
    FContactPicture(){Player.SetNum(16);}
    FTransform Ball;
};
