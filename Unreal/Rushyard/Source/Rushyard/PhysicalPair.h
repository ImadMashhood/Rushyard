#pragma once
#include "CoreMinimal.h"
#include "Drive.h"
#include "TackleBalance.h"

// Component-space bind deltas and pelvis in SI units, Y points left.
// tools/field/contact.py converts the arm bind and drives 52 motors per body.
struct FPhysicalPose
{
    static constexpr int Joint[]={12,13,14,15,0,16,17,2,3,4,5,20,21,6,7,8,9,10,11,22,23};
    float Hip[3]{}, Rot[21][4]{};
    FVector Center() const { return FVector(Hip[0],-Hip[1],Hip[2])*100; }
    FQuat Rotation(int J) const
    {
        const float* Q=Rot[J];
        return FQuat(-Q[0],Q[1],-Q[2],Q[3]).GetNormalized();
    }
};
struct FPhysicalPair
{
    struct FSample { FPhysicalPose Older,Last; float Delta=0; };
    struct FPacket { float Counter[6]{}; FPhysicalPose Body[2]; } Result;
    TArray<FSample> Samples;
    // These actors continue independently when the two tackle slots change.
    struct FRecovery
    {
        FPhysicalPose Pose{}, Previous{};
        Yard::V Offset{}; // Field separation from other independent bodies.
        int Mode=0, Age=0, Hold=0, Ground=0, Fade=0, Rise=0, ClearFrames=0;
        bool Assisted=false;
        Yard::V RiseHit{};
        int NextHit=0;
        // One impulse per contact, even if the standing body keeps pushing.
        void OnRiseHit(Yard::V Normal,float Closing)
        {
            if(!Assisted || Fade || Age<NextHit || Closing<2.5f)return;
            RiseHit=Normal*Yard::lo(3.f,.32f*Closing);
            NextHit=Age+18;
            ClearFrames=-1;
        }
        float Weight=0;
        bool Released=false,Passive=false;
        bool Active() const {return Mode || Age;}
    } Recovery[16];
    FPhysicalPose PreviousStopper{},PreviousRunner{};
    void Detach(int I,int Delay=16,bool PassiveFall=false);
    // One ordered packet for independent bodies. Only launched, detached
    // bodies past their last velocity input may run ahead of the game thread.
    struct FAnswer {float Id,Age,Ground,Rise,Done,Calls; FPhysicalPose Pose;};
    TArray<FAnswer> Answers;
    uint32 PendingMask=0, ReadyMask=0;
    bool ReadRecoveries();
    double RecoveryStarted=0.;
    bool RecoveryReady();
    bool Parallel=false,Adaptive=false;
    bool CpuMode=false,CpuLocal=false,ProtectLoose=false;
    int ProtectedUser=-1,ProtectedOpponent=-1;
    void AdvanceRecoveries(Yard::Drive& G,bool Prefetch=false,const void* PairStep=nullptr);
    // A released tackler can still overlap the same runner for a few frames.
    // Track that specific pair across solver reassignments, never the whole team.
    struct FRelease { int Runner=-1; float Until=0; } Releases[16];
    // Counters survive a change of primary pursuer. Keep the spot
    // local to the current carrier so returns count the right way.
    struct FTackleTrace
    {
        int Contacts=0, Dives=0, DiveHits=0, Breaks=0, Carrier=-1;
        float FirstY=0;
        bool Help=false, Active=false;
    } Trace;
    void ClearRecoveries()
    {
        Trace={};
        ReadyMask=0;
        for(auto& R:Recovery) R={};
        for(auto& R:Releases) R={};
    }
    void ProtectExit(float Clock)
    {
        if(Actor[0]>=0 && Actor[1]>=0 && Tick>=0 && !Grounded && (Recovering || Resumed))
        {
            Releases[Actor[1]]={Actor[0],Clock+.36f};
            if(Trace.Active){++Trace.Breaks;Trace.Active=false;}
        }
    }

    int Socket=-1, Tick=-1, Actor[2]={-1,-1}, Serial=-1;
    float Weight=0, Exit=0, Fade=0;
    bool Limp=false, Recovering=false, HandingBack=false;
    int ReleaseTick=0;
    float ReleaseClock=0, StartWeight=0, OtherWeight=0, Stability[5]{};
    bool DriveHit=false;
    int Flight[2]{}, Event=0, DiveMask=0;
    bool NoProbe=false;
    FPhysicalPose Prone{};
    int ProneFrames=0;
    bool SoloRise=false,Flying=false, Kick=false, Slam=false, KickLive=false;
    int InjuredMask=0;
    bool DefenderDown=false, HandEscape=false;
    int FinishType=0;
    int Helper=-1;
    FPhysicalPose HelperResult{};
    int HeavyMask=0, HurdleMask=0;
    float DownFraction=1.f;
    float CoverageLoad=0.f;
    // Integrated world impulses (N s), left arch, right arch, helmet.
    FVector KitLoad[16][3]{};
    uint8 MissingKit[16]{}; // bit 0 is the guard, bit 1 is the shell
    bool Securing=false;
    void SecureStep(Yard::V Velocity);
    float Influence(int I) const {
        if (Helper>=0 && I==Helper) return Tick>=0?1.f:0.f;
        if (Securing) return I==Actor[1] ? OtherWeight : 0.f;
        if (Tick<0 && Flying) return Flight[I==Actor[1]] ? 1.f : 0.f;
        return I==Actor[1] && (Recovering || Resumed) ? OtherWeight : Weight; }
    FVector Shift=FVector::ZeroVector;
    void OneStep(Yard::Drive& G,bool Playable,bool Covering=false,bool Defer=false);
    // The pipe is ordered. No other writer may use it while a pair owns the reply.
    struct FContactRequest
    {
        bool Pending=false, Playable=false, Covering=false, Pressure=false, Triple=false;
        float Limit=0, Load=0, PriorResume=0;
        double Started=0;
    } Contact;
#if PLATFORM_LINUX
    // A combined response consists of two separate SOCK_SEQPACKET messages.
    // Hold the first privately until the independent body packet is available.
    float StagedPair[272+27]{};
    int StagedBytes=0;
#endif
    bool ContactReady();
    void FinishOne(Yard::Drive& G,bool Sent=true);
    void ResetOne(int Runner=3,int Defender=10,bool KeepSamples=false);
    Yard::WrapProgress Wrap;
    bool Stopped=false;
    bool Grounded=false, Resumed=false, Learned=false, ActiveLanding=true;
    int ClearTicks=0;
    static constexpr int PlayBalance=19, PlayBlend=17;
    Yard::V Intent{},HelpImpulse{};
    float TurnRate=0;
    void Connect();
    void Close();
    int64 SendPacket(const void* Data, SIZE_T Bytes);
    int64 ReceivePacket(void* Data, SIZE_T Capacity);
#if PLATFORM_WINDOWS
    void* WorkerPipe=nullptr;
    FProcHandle WorkerProcess;
    FString WorkerLog;
    bool WorkerFailed=false;
    bool CheckWorker();
    bool LaunchWorker(FString& Path);
#endif
    void Step(const Yard::Drive& Game,float Dt,bool Reset,bool Exclude);
    const TCHAR* Label() const
    {
        if (Recovering) return HandingBack ? TEXT("GAIT BLEND") : TEXT("SOMA   /   RECOVER");
        return Limp && Result.Counter[1]?TEXT("KO   /   PASSIVE"):Result.Counter[2]?TEXT("SETTLING"):TEXT("SOMA   /   AI");
    }
};
