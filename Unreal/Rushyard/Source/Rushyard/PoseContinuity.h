#pragma once
#include "CoreMinimal.h"

// Transition residuals, in parent space. A steady stride is sampled directly.
// Interruptions start from the previous visible pose, including unfinished blends.
namespace RushPose
{
enum Layer : uint32
{
    Stance=1, Moving=2, Cut=4, Jump=8, Spin=16, StiffArm=32, Pass=64,
    Reach=128, Possession=256, Block=512, Grip=1024, Fall=2048, Rise=4096,
    Hit=8192, Strike=16384, Whistle=32768, Charge=65536, Release=131072,
    Vault=262144, Dive=524288, Juke=1048576, Landing=2097152, Sprint=4194304
};
inline FVector LogDelta(const FQuat& From,const FQuat& To)
{
    FQuat Q=To*From.Inverse();
    if (Q.W<0.) Q=Q*(-1.);
    return Q.ToRotationVector();
}
// Closed form for a critically damped offset. Duration is the time to ~1% error.
struct Tail
{
    FVector Gap{},Slope{};
    double Omega=0, Age=0;
    void Start(FVector Delta, FVector Velocity, double Duration)
    {
        Age=0; Omega=6.65/Duration;
        Gap=Delta;
        Slope=Velocity+Delta*Omega;
    }
    FVector Step(double Dt)
    {
        Age+=Dt;
        const double X=Age*Omega;
        if (X>=9.) { Omega=0; return FVector::ZeroVector; }
        return (Gap+Slope*Age)*FMath::Exp(-X);
    }
};
// Smoothly limit exceptional changes such as a pole reversing near a
// straight limb. Below the knee of the curve the original motion is exact.
inline FQuat Slew(const FQuat& From,const FQuat& To,double Dt,double Speed)
{
    if (Dt<=0) return From;
    const double Range=Dt*Speed, Knee=.64*Range;
    const double Cos=FMath::Abs(From|To);
    if (Cos>=FMath::Cos(Knee*.5)) return To;
    const double Arc=2*FMath::Acos(FMath::Min(1.,Cos));
    const double Travel=Knee+(Range-Knee)*(1-FMath::Exp((Knee-Arc)/(Range-Knee)));
    return FQuat::Slerp(From,To,Travel/Arc).GetNormalized();
}
struct Rotation
{
    FQuat Last=FQuat::Identity, PreviousTarget=FQuat::Identity;
    FVector Rate{};
    Tail Offset{};
    FQuat Mix(const FQuat& Target, double Dt, bool Begin, double Duration, double Speed)
    {
        if (Dt<=0) return Last;
        const FVector Incoming=LogDelta(PreviousTarget,Target)/Dt;
        PreviousTarget=Target;
        if (Begin)
        {
            const FVector Delta=LogDelta(Last,Target);
            if (Delta.SizeSquared()>.00012) Offset.Start(-Delta,Rate-
                (Incoming.SizeSquared()<196.?Incoming:FVector::ZeroVector),Duration);
            else Offset.Omega=0;
        }
        FQuat Out=Target;
        if (Offset.Omega)
            Out=(FQuat::MakeFromRotationVector(Offset.Step(Dt))*Target).GetNormalized();
        Out=Slew(Last,Out,Dt,Speed);
        Rate=(LogDelta(Last,Out)/Dt).GetClampedToMaxSize(14.);
        Last=Out;
        return Out;
    }
};
template<int Count> struct History
{
    Rotation Bones[Count+1];
    FQuat Solved[22]{};
    Tail Lift{};
    double Height=0, RiseSpeed=0, PreviousTargetZ=0;
    uint32 Mask=0;
    bool Valid=false;
    // An incoming catch must not restart the runner's stride. A change in
    // direction should not reset the throwing arm or an unrelated finger.
    static uint32 Channels(int J)
    {
        constexpr uint32 Common=Stance|Grip|Fall|Rise|Hit|Strike|Whistle|Block|Dive|Vault|Charge|Release;
        constexpr uint32 Travel=Moving|Cut|Jump|Spin|Juke|Landing|Sprint;
        constexpr uint32 Hands=Pass|Reach|Possession|StiffArm;
        if ((J>=6 && J<=11) || J==22 || J==23) return Common|Travel;
        if (J>=24) return Common|Hands;
        return Common|Travel|Hands;
    }
    static double Duration(int J,uint32 Changed)
    {
        const bool Leg=(J>=6 && J<=11) || J==22 || J==23;
        if (Changed&(Hit|Charge|Strike)) return Leg?.063:.074;
        if (Changed&(Fall|Grip|Release)) return Leg?.084:.105;
        if (Changed&Rise) return .15;
        if (J>=24) return .052;
        if (Changed&(Pass|Reach|Possession)) return .082;
        return Leg?.088:.125;
    }
};
}
