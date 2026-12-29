// Last-pass glove constraint. The contact test has already run against the
// independent flight. This only poses the fingers over a secured ball, or
// the QB's grip before launch. Never pull a flying pass into the hand.
// Possession can change in the glove sweep later than the initial
// selection of Holder for ball flight. Seal the receiver on that tick.
const int GloveSlot=PassLab && Practice.phase==PassDrill::Complete &&
    !Game.passing ? Game.carrier : Holder;
const bool Winding=PassLab && Game.passing && !Practice.airborne && GloveSlot==0;
const bool AtHands=!Game.passing && !Backfield.fumbled && !Backfield.exchange &&
    !(PartyBall && Performance.prop.released) && Game.pitchTime<=0 &&
    Game.call!=Yard::Incomplete && (!PassLab || Practice.phase!=PassDrill::Miss || HasPick());
if ((GameFlow || (PassLab && Practice.grid>=0)) && (Winding || AtHands) &&
    !Portrait && !KickActive && !Contest.Special() && Bodies[GloveSlot]->IsVisible())
{
    auto* MeshGrip=Bodies[GloveSlot];
    const FTransform GripWorld=MeshGrip->GetComponentTransform();
    auto& Links=MeshGrip->BoneSpaceTransforms;
    TArray<FTransform,TInlineAllocator<64>> PoseGrip;
    PoseGrip.SetNumUninitialized(BoneParents.Num());
    for(int B=0;B<BoneParents.Num();++B)
        PoseGrip[B]=BoneParents[B]<0?Links[B]:Links[B]*PoseGrip[BoneParents[B]];
    const FVector LongAxis=Spin.Vector();
    const float Seal=Winding ? 1-Ease(Release-.054f,Release,ThrowTime) :
        PassLab && Practice.phase==PassDrill::Complete && GloveSlot==Game.receiver ?
        .87f+.13f*Ease(.0f,.065f,Practice.since) : 1.f;
    bool Adjusted=false;
    for(int Arm=0;Arm<2;++Arm)
    {
        const FVector CenterPalm=Arm?Palm[GloveSlot]:Other[GloveSlot];
        const float HoldWeight=Seal*(1-Ease(15.f,22.f,float((CenterPalm-Ball).Size())));
        if(HoldWeight<.001f)continue;
        auto SeatLink=[&](int B,const FVector& EndPoint,double Padding,double MaxDegrees)
        {
            const int Parent=BoneParents[B];
            const FVector Pivot=GripWorld.TransformPosition(PoseGrip[B].GetLocation());
            const FVector Axis=EndPoint-Pivot;
            const FVector Delta=EndPoint-Ball;
            if(Axis.SizeSquared()<.04 || Delta.SizeSquared()<1.)return;
            // Nearest correction along the local surface gradient of the
            // prolate ball. Expand it by knuckle/glove thickness.
            const FVector Major=LongAxis*FVector::DotProduct(Delta,LongAxis);
            const FVector Gradient=Major/FMath::Square(15.62+Padding)+
                (Delta-Major)/FMath::Square(8.85+Padding);
            const double Error=FVector::DotProduct(Delta,Gradient)-1.;
            const FVector Shift=Gradient*(-Error/(2*FMath::Max(.0001,Gradient.SizeSquared())));
            // Modest cap on each phalanx protects the natural curl even
            // when the grip is briefly out of reach during a transition.
            const FVector Aim=Axis+Shift.GetClampedToMaxSize(.83*Axis.Size());
            FQuat Turn=FQuat::FindBetweenVectors(Axis,Aim).GetNormalized();
            const double Angle=Turn.GetAngle();
            if(Angle<.0001)return;
            Turn=FQuat::Slerp(FQuat::Identity,Turn,
                HoldWeight*FMath::Min(1.,FMath::DegreesToRadians(MaxDegrees)/Angle));
            const FQuat ParentRot=GripWorld.GetRotation()*PoseGrip[Parent].GetRotation();
            Links[B].SetRotation((ParentRot.Inverse()*Turn*ParentRot*Links[B].GetRotation()).GetNormalized());
            PoseGrip[B]=Links[B]*PoseGrip[Parent];
            Adjusted=true;
        };
        SeatLink(JointIndex[20+Arm],CenterPalm,1.55,23.);
        for(int Digit=0;Digit<5;++Digit)
        {
            for(int Segment=0;Segment<3;++Segment)
            {
                const int JointID=24+Arm*15+Digit*3+Segment;
                const int B=JointIndex[JointID];
                PoseGrip[B]=Links[B]*PoseGrip[BoneParents[B]];
                // Terminal phalanges have no child. Continue the last
                // measured link by a fingertip without scaling any bone.
                FVector Tip;
                if(Segment<2)
                    Tip=PoseGrip[B].TransformPosition(Links[JointIndex[JointID+1]].GetLocation());
                else
                {
                    const int Prior=JointIndex[JointID-1];
                    const FVector Span=PoseGrip[B].GetLocation()-PoseGrip[Prior].GetLocation();
                    const FQuat Delta=Links[B].GetRotation()*RefLocal[JointID].GetRotation().Inverse();
                    const auto& P=PoseGrip[Prior];
                    Tip=PoseGrip[B].GetLocation()+P.TransformVector(
                        Delta.RotateVector(P.InverseTransformVector(Span)))*.82;
                }
                SeatLink(B,GripWorld.TransformPosition(Tip),Digit==0?1.13:.92,
                         Digit==0 ? (Segment==0?39.:28.) : (Segment==0?24.:Segment==1?19.:13.));
            }
        }
        // The knuckles are pivots, so bending a digit alone cannot
        // remove a penetration at its base. Pool the remaining errors
        // to rotate the wrist before relaxing the grip. This correction
        // never shifts the mesh, ball or wrist centre.
        const int PadSolveCarpal=JointIndex[20+Arm];
        const FQuat PadSolveCorrection=RushGlove::SeatWrist(PoseGrip.GetData(),PadSolveCarpal,
            JointIndex+24+Arm*15,15,GripWorld,Ball,LongAxis,HoldWeight);
        if(!PadSolveCorrection.Equals(FQuat::Identity,1.e-6))
        {
            const FQuat ParentRot=GripWorld.GetRotation()*PoseGrip[BoneParents[PadSolveCarpal]].GetRotation();
            Links[PadSolveCarpal].SetRotation((ParentRot.Inverse()*PadSolveCorrection*ParentRot*
                Links[PadSolveCarpal].GetRotation()).GetNormalized());
            Adjusted=true;
        }
    }
    if(AtHands && PassLab && !PartyBall && Practice.phase==PassDrill::Complete &&
       GloveSlot==Game.receiver && !Practice.downOnCatch() && !HasPick() &&
       Practice.since>.025f && Practice.since<.49f)
    {
        // Recompute the digits after the isolated wrist solve. Both hands
        // must use the same football position for this final constraint.
        for(int B=0;B<BoneParents.Num();++B)
            PoseGrip[B]=BoneParents[B]<0?Links[B]:Links[B]*PoseGrip[BoneParents[B]];
        FQuat Turns[2]={FQuat::Identity,FQuat::Identity};
        const double Blend=Ease(.025f,.083f,Practice.since)*(1-Ease(.38f,.49f,Practice.since));
        if(RushGlove::TuckClearance(PoseGrip.GetData(),JointIndex,GripWorld,LongAxis,Blend,Ball,Turns))
        {
            for(int GloveSide=0;GloveSide<2;++GloveSide)
            {
                const int WristBone=JointIndex[20+GloveSide];
                const auto BaseRot=GripWorld.GetRotation()*PoseGrip[BoneParents[WristBone]].GetRotation();
                const auto Delta=FQuat::Slerp(FQuat::Identity,Turns[GloveSide],Blend);
                Links[WristBone].SetRotation((BaseRot.Inverse()*Delta*BaseRot*
                    Links[WristBone].GetRotation()).GetNormalized());
            }
            Adjusted=true;
        }
    }
    if(Adjusted)MeshGrip->RefreshBoneTransforms();
}
