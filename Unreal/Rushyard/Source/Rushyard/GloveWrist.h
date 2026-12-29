#pragma once
#include "CoreMinimal.h"

// Keep the two iterations out of the main pose solver. The compiled
// hot loop only needs the wrist and the fifteen measured digit pivots.
namespace RushGlove
{
static FORCENOINLINE FQuat SeatWrist(
    const FTransform* PoseGrip, int Wrist,const int* Indices,int Count,
    const FTransform& GripWorld,const FVector& Ball,const FVector& LongAxis,
    double HoldWeight)
{
    const FVector OriginW=GripWorld.TransformPosition(PoseGrip[Wrist].GetLocation());
    FQuat Correction=FQuat::Identity;
    for(int Iteration=0;Iteration<2;++Iteration)
    {
        FVector Vote=FVector::ZeroVector;
        double Total=0.;
        for(int DigitBone=0;DigitBone<Count;++DigitBone)
        {
            const int B=Indices[DigitBone];
            const FVector Lever=Correction.RotateVector(
                GripWorld.TransformPosition(PoseGrip[B].GetLocation())-OriginW);
            const FVector OffsetW=OriginW+Lever-Ball;
            const FVector Nose=LongAxis*FVector::DotProduct(OffsetW,LongAxis);
            const FVector G=Nose/FMath::Square(16.48)+(OffsetW-Nose)/FMath::Square(9.74);
            const double LengthG=FMath::Max(G.Size(),.0001);
            const double Depth=.5*(1-FVector::DotProduct(OffsetW,G))/LengthG;
            if(Depth<=.6)continue;
            const FVector Torque=FVector::CrossProduct(Lever,G/LengthG);
            const double ErrorCm=FMath::Min(3.,Depth-.6);
            const double Confidence=FMath::Min(1.,.8*ErrorCm);
            Vote+=Torque*(Confidence*ErrorCm/FMath::Max(Torque.SizeSquared(),16.));
            Total+=Confidence;
        }
        if(Total<.001 || Vote.IsNearlyZero())break;
        const FVector Radians=(Vote*(HoldWeight/Total)).GetClampedToMaxSize(.15);
        Correction=FQuat(Radians.GetSafeNormal(),Radians.Size())*Correction;
    }
    return Correction;
}

// While tucking a newly secured catch, the same knuckle can be pinned
// between the two palms. Share the clearance error with the held football.
// All lengths are cm. The only permitted changes are a small rotation at
// each wrist and a limited offset of the displayed ball within the grip.
static FORCENOINLINE bool TuckClearance(const FTransform* Pose,const int* Joints,
    const FTransform& World,const FVector& LongAxis,double Weight,FVector& Ball,
    FQuat (&Turn)[2])
{
    FVector Wrist[2],Lever[2][15];
    for(int Hand=0;Hand<2;++Hand)
    {
        Wrist[Hand]=World.TransformPosition(Pose[Joints[20+Hand]].GetLocation());
        for(int K=0;K<15;++K)
            Lever[Hand][K]=World.TransformPosition(Pose[Joints[24+15*Hand+K]].GetLocation())-Wrist[Hand];
    }
    const FVector Initial=Ball;
    bool Changed=false;
    for(int Iter=0;Iter<6;++Iter)
    {
        FVector Seat=FVector::ZeroVector;
        double Total=0.;
        for(int Hand=0;Hand<2;++Hand)
        {
            FVector Vote=FVector::ZeroVector;
            double Sum=0.;
            for(const FVector& Local:Lever[Hand])
            {
                const FVector Arm=Turn[Hand].RotateVector(Local);
                const FVector Gap=Wrist[Hand]+Arm-Ball;
                const FVector Axial=LongAxis*FVector::DotProduct(Gap,LongAxis);
                const FVector G=Axial/FMath::Square(16.02)+(Gap-Axial)/FMath::Square(9.27);
                const double Error=1.-FVector::DotProduct(Gap,G);
                if(Error<=0.)continue;
                const double Scale=1./FMath::Max(.00001,G.Size());
                const FVector Normal=G*Scale;
                const double Depth=FMath::Min(5.,.5*Error*Scale);
                const double W=Depth*Depth;
                const double Push=W*FMath::Min(3.,Depth);
                const FVector Torque=FVector::CrossProduct(Arm,Normal);
                Vote+=Torque*(Push/FMath::Max(16.,Torque.SizeSquared()));
                Seat-=Normal*Push;
                Sum+=W;
            }
            Total+=Sum;
            if(Sum<.0001 || Vote.IsNearlyZero())continue;
            const FVector Angle=Vote*(.72/FMath::Max(.05,Sum));
            Turn[Hand]=FQuat(Angle.GetSafeNormal(),FMath::Min(.05,Angle.Size()))*Turn[Hand];
        }
        if(Total<.0001)break;
        Changed=true;
        Ball=Initial+(Ball-Initial+Seat*(.38/FMath::Max(.05,Total))).GetClampedToMaxSize(3.5);
    }
    Ball=FMath::Lerp(Initial,Ball,Weight);
    return Changed;
}
}
