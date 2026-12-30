#include "ImpactKit.h"
#include "Perimeter.h"

void FImpactKit::ResetMatch()
{
    for(auto& S:Suit) S=FSuit{};
    for(float& Damage:Stress) Damage=0;
    for(auto& W:Wounds) W={};
    Drops.Reset();
    PaintDelay=0;
    Spray.Reset();
}

void FImpactKit::FSpring::Advance(float Dt,bool Pad)
{
    Lock=FMath::Max(0.f,Lock-Dt);
    if(Shift.IsNearlyZero(.001) && Velocity.IsNearlyZero(.001) &&
       Angle.IsNearlyZero(.0001) && Spin.IsNearlyZero(.0001))return;
    const double K=Pad?520.:1050.,D=Pad?20.:31.;
    while(Dt>0)
    {
        const float H=FMath::Min(Dt,1.f/240);
        Velocity-=(Shift*K+Velocity*D)*H;
        Spin-=(Angle*K+Spin*D)*H;
        Shift=(Shift+Velocity*H).GetClampedToMaxSize(Pad?7.5:2.1);
        Angle=(Angle+Spin*H).GetClampedToMaxSize(Pad?.38:.13);
        Dt-=H;
    }
}

void FImpactKit::FLoose::Release(const FTransform& Start,FVector Momentum,FVector Axis)
{
    if(Free)return;
    Pose=Start;
    Velocity=Momentum.GetClampedToMaxSize(1250.);
    Spin=Axis;
    Free=true;
}

void FImpactKit::FLoose::Advance(float Dt,int Part)
{
    if(!Free || Resting)return;
    const FVector Radius=Part==Shell?FVector(17,15,16):Part==Guard?FVector(9,15,10):FVector(11,13.7,5.8);
    while(Dt>0)
    {
        const double H=FMath::Min(double(Dt),1./180);
        Dt-=H;
        Velocity.Z-=981.*H;
        const FVector Start=Pose.GetLocation();
        FVector X=Start+Velocity*H;
        Yard::V P{float(X.Y*.01),float(X.X*.01)},V{float(Velocity.Y*.01),float(Velocity.X*.01)};
        float Height=float(X.Z*.01),Up=float(Velocity.Z*.01);
        if(Yard::Arena.resolve({float(Start.Y*.01),float(Start.X*.01)},float(Start.Z*.01),P,Height,V,Up,float(Radius.Y*.01)))
        {
            X=FVector(P.y*100,P.x*100,Height*100);
            Velocity=FVector(V.y*100,V.x*100,Up*100);
            Spin*=.75;
        }
        FQuat Q=Pose.GetRotation();
        const double W=Spin.Size();
        if(W>.0001)Q=(FQuat(Spin/W,W*H)*Q).GetNormalized();
        // Ellipsoid support distance along the field normal varies with orientation.
        const double Bottom=(Q.UnrotateVector(FVector::UpVector)*Radius).Size();
        if(X.Z<=Bottom)
        {
            X.Z=Bottom;
            if(Velocity.Z<-55.)
            {
                Velocity.Z*=-.37;
                Velocity.X*=.74;Velocity.Y*=.74;Spin*=.71;
            }
            else
            {
                Velocity.Z=0;
                Velocity*=FMath::Exp(-6.*H);
                Spin*=FMath::Exp(-9.*H);
                Resting=Velocity.SizeSquared()<10. && Spin.SizeSquared()<.02;
            }
        }
        Pose.SetLocation(X);
        Pose.SetRotation(Q);
        if(Resting)break;
    }
}

void FImpactKit::FSuit::Strike(int Part,FVector Impulse,FVector Inertia,float& Fatigue)
{
    auto& S=Springs[Part];
    const float LoadSize=Impulse.Size();
    if(LoadSize<3.f || S.Lock>0 || (Part==Shell && Loose[0].Free))return;
    const FVector N=Impulse/LoadSize;
    const float Force=FMath::Min(1.f,LoadSize/(Part==Shell?49.f:34.f));
    if(Part!=Shell)
    {
        // Tension at the inner strap tips the rim away from a rising blow.
        const FVector Side=Part==Left?-Across:Across;
        const double Lift=FMath::Clamp(.46+.74*(N|Up),-.35,1.1);
        S.Velocity+=(N*143.+Up*(Lift*181.))*Force;
        S.Spin+=FVector::CrossProduct(Side,N+Up*Lift)*(9.*Force);
        S.Lock=.105f;
        return;
    }
    S.Lock=LoadSize>=18.f?.33f:.052f;
    S.Velocity+=N*(91.*Force);
    S.Spin+=FVector::CrossProduct(Up,N)*(6.*Force);
    if(LoadSize<35.f)return;
    // Only separated, substantial shell blows fatigue the fasteners. A
    // sustained pile-up cannot advance several stages on one contact.
    // Extreme measured blows can shear a fresh fastener or eject the shell.
    Fatigue+=LoadSize>=138.f?3.25f:LoadSize>=115.f?1.12f:FMath::Clamp((LoadSize-34.f)/87.f,.04f,.91f);
    const FVector Axis=(Up^N)*14.+Across*7.;
    const FVector Launch=Inertia*.60+N*330.+FVector::UpVector*230.;
    if(Fatigue>=3.25f)
    {
        Loose[0].Release(Result(Shell),Launch,Axis);
        Fatigue=0;
    }
    else if(Fatigue>=1.08f && !Loose[1].Free)
        Loose[1].Release(Result(Guard),Launch+Forward*330.-Across*100.,Axis*1.4);
    else if(Fatigue>=1.96f && !Loose[2].Free)
        Loose[2].Release(Result(Lens),Launch+Forward*250.+Across*130.,-Axis*1.3);
}

void FImpactKit::FSuit::Advance(float Dt)
{
    for(int K=0;K<3;++K)
    {
        Springs[K].Advance(Dt,K!=Shell);
        Loose[K].Advance(Dt,K+Shell);
    }
}

FTransform FImpactKit::FSuit::Result(int Part) const
{
    if(Part>=Shell && Loose[Part-Shell].Free)return Loose[Part-Shell].Pose;
    if(Part>Shell)return Mount[Part].GetRelativeTransform(Mount[Shell])*Result(Shell);
    FTransform T=Mount[Part];
    const auto& S=Springs[Part];
    T.AddToTranslation(S.Shift);
    const double Angle=S.Angle.Size();
    if(Angle>.00001)T.SetRotation((FQuat(S.Angle/Angle,Angle)*T.GetRotation()).GetNormalized());
    return T;
}

namespace
{
// Moving sphere TOI. Reject already-overlapping spheres and receding contacts.
// A hand passing the rim between two frames still produces a local impulse.
FVector SweepKit(FVector From,FVector To,double Radius,double Mass,float Dt)
{
    const FVector D=To-From;
    const double A=D.SizeSquared(),B=From|D,C=From.SizeSquared()-Radius*Radius;
    if(A<.0001 || B>=0 || C<0 || B*B<A*C)return {};
    const double T=(-B-FMath::Sqrt(B*B-A*C))/A;
    if(T>1.)return {};
    const FVector N=(From+D*T).GetSafeNormal();
    return N*(Mass*FMath::Clamp(-(N|D)*.01/Dt,0.,14.));
}
}

void FImpactKit::Step(float Dt,bool Live)
{
    if(Dt<=0 || !Active)return;
    AdvanceDrops(Dt,Live);
    constexpr double Radius[Points]={13,13,16,18,16,7,7,8,8,10,10};
    for(int I=0;I<16;++I)
    {
        auto& A=Suit[I];
        if(!A.Seen || !A.Enabled || A.Id<0 || A.Id>=2*Yard::PoolCount){A.Valid=false;continue;}
        if(!A.Valid || Dt>.08f || FVector::DistSquared(A.Now[Hip],A.Old[Hip])>10000.)continue;
        float Severity=A.Shock;
        FVector Direction=-A.Forward;
        bool Broken=false;
        for(int Part=0;Part<3;++Part)
        {
            if(Part==Shell && A.Loose[0].Free)continue;
            const double R=Radius[Part]*(Part==Shell?1.:A.Width);
            FVector Hit=A.Load[Part];
            float Force=Hit.Size();
            // Solved tackles have authoritative impulses. For the rest of the
            // field, sweep final limb poses including post-IK hands and knees.
            if(Hit.SizeSquared()<9.)
            {
                if(A.Old[Part].Z>R && A.Now[Part].Z<=R)
                    Hit.Z=FMath::Clamp((A.Old[Part].Z-A.Now[Part].Z)*.049/Dt,0.,62.);
                for(int J=0;J<16;++J)
                {
                    const auto& B=Suit[J];
                    if(I==J || !B.Seen || !B.Enabled || !B.Valid ||
                        FVector::DistSquared(A.Now[Hip],B.Now[Hip])>260.*260. ||
                        FVector::DistSquared(B.Now[Hip],B.Old[Hip])>10000.)continue;
                    for(int K=0;K<Points;++K)
                    {
                        const double Other=K==Shell && B.Loose[0].Free?11.:Radius[K]*(K<2?B.Width:1.);
                        const double Mass=K<HandL?4.2:K<ElbowL?1.1:2.4;
                        const auto Candidate=SweepKit(A.Old[Part]-B.Old[K],A.Now[Part]-B.Now[K],R+Other,Mass,Dt);
                        if(Candidate.SizeSquared()>Hit.SizeSquared())
                        {
                            Hit=Candidate;
                            // Reject fast isolated limb swings, turf bounces and
                            // pose changes as sources of severe trauma.
                            const FVector Travel=(A.Now[Hip]-A.Old[Hip])-(B.Now[Hip]-B.Old[Hip]);
                            const double Closing=-(Travel|Hit.GetSafeNormal())*.01/Dt;
                            Force=FMath::Min(Hit.Size(),FMath::Clamp(Closing*3.9,0.,57.));
                        }
                    }
                }
            }
            if(Hit.SizeSquared()<9. || A.Springs[Part].Lock>0)continue;
            const auto Launch=((A.Now[Part]-A.Old[Part])/Dt).GetClampedToMaxSize(1100.);
            const int Before=A.Loose[0].Free+A.Loose[1].Free+A.Loose[2].Free;
            A.Strike(Part,Hit,Launch,Stress[A.Id]);
            Broken|=Before<A.Loose[0].Free+A.Loose[1].Free+A.Loose[2].Free;
            if(Force>Severity){Severity=Force;Direction=Hit.GetSafeNormal();}
            if(Trace)UE_LOG(LogTemp,Display,TEXT("Equipment id=%d part=%d impulse=%.2f solver=%.2f fatigue=%.2f free=%d%d%d"),
                A.Id,Part,Hit.Size(),A.Load[Part].Size(),Stress[A.Id],A.Loose[0].Free,A.Loose[1].Free,A.Loose[2].Free);
        }
        if(Severity>=27 || Broken) Burst(A,Severity,Broken,Direction);
    }
    for(auto& A:Suit)if(A.Seen && A.Enabled)
    {
        A.Advance(FMath::Min(.08f,Dt));
        for(int K=0;K<Points;++K)A.Old[K]=A.Now[K];
        A.Valid=true;
    }
}
