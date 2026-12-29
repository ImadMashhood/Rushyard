        // Drive wrists toward live pad/hip anchors. Contact IK is deliberately
        // reach-limited. Never stretch a forearm or teleport a detached glove.
        const bool SweepArm=Contest.Special() && Contest.HitHigh() &&
            (Contest.Style==FDuelContest::Clothesline || Contest.Style==FDuelContest::Double)
            && I==Contest.Actors[1];
        if (SweepArm || BeltGrip>0 || ExtendBall>0 || ((OnPads || (TiedUp && !Carry && WrapWeight > 0)) && Contend <= 0))
        {
            const int OtherActor = SweepArm?Contest.Actors[0]:BeltGrip>0 ? Physical.Actor[1] : ExtendBall>0 ? I : OnPads ? Pads.other : PairCarrier;
            const auto GapNow = Game.m[OtherActor].p - P.p;
            const FVector PushAxis = (Field(GapNow,0)-M.Separation).GetSafeNormal();
            const FVector CrossAxis = FVector::CrossProduct(FVector::UpVector,PushAxis);
            const bool LowGrip = Helping || Lock.low;
            const float Fade = SweepArm?Contest.Stage(4,14)*(1-Contest.Stage(19,26)):BeltGrip>0 ? BeltGrip : ExtendBall>0 ? ExtendBall : OnPads ? Ease(-.01f,.095f,Pads.age) *
                (1 - Ease(-.12f,0,Pads.age-Pads.duration)) : WrapWeight;
            FVector TargetCenter = Field(Game.m[OtherActor].p,123);
            if (!SweepArm && !OnPads && ExtendBall<=0 && BeltGrip<=0)
            {
                // The carrier was solved earlier in this tick (offense 0..6,
                // defense 7..13). Track the pressed belt through the fall.
                const auto *Opponent = Bodies[OtherActor];
                const auto &Links = Opponent->GetComponentSpaceTransforms();
                const int Anchor = JointIndex[LowGrip ? 12 : 13];
                if (Links.IsValidIndex(Anchor))
                    TargetCenter = Opponent->GetComponentTransform().TransformPosition(Links[Anchor].GetLocation());
            }
            for (int Arm=0; Arm<2; ++Arm)
            {
                if(SweepArm && !Arm)continue;
                const float ArmSide = Arm ? 1.f : -1.f;
                const float Swimmer = OnPads && Yard::defense(I) && Pads.lateral * ArmSide > 0 ?
                    Ease(-.25f,-.09f,Pads.age-Pads.duration) : 0.f;
                const float HeightOffset = OnPads ? (Yard::defense(I) ? -6 : 3) + 44*Swimmer :
                    (LowGrip ? -19 : 2) + (Helping ? 1 : -1)*4*ArmSide;
                const float GapOffset = OnPads ? -23 : -3 + 11 * Ease(0,.17f,CatchAge);
                const float SpreadGrip = OnPads ? 15 + 7*Swimmer : (LowGrip ? 21 : 19);
                const FVector GripGoal = SweepArm ?
                    Crown[OtherActor]+FVector(Contest.Line.y,Contest.Line.x,0)*16-
                        FVector(-Contest.Line.x,Contest.Line.y,0)*(32*Contest.Stage(8,18))+FVector(0,0,-6) :
                    BeltGrip>0 ?
                    Field(Game.m[Physical.Actor[1]].p,Contest.BeltHeight()-(Arm?2:22)*(1-Contest.DriveDown()))+
                        CrossAxis*(Arm?16:-19)-PushAxis*(Arm?8:27) :
                    ExtendBall>0 ?
                    World.TransformPosition((Bone(2).GetLocation()+Bone(3).GetLocation())*.5)+
                    Facing.RotateVector(FVector(67,8*ArmSide,-3)) :
                    TargetCenter + PushAxis * GapOffset +
                    CrossAxis * (ArmSide * SpreadGrip) + FVector(0,0,HeightOffset);
                const FVector PalmNow = GripPoint(Arm);
                const FVector S0 = Bone(2+Arm).GetLocation(), E0 = Bone(4+Arm).GetLocation();
                const FVector H0 = Bone(20+Arm).GetLocation();
                const FVector Goal = World.InverseTransformPosition(GripGoal);
                const FVector Direction = (Goal-S0).GetSafeNormal();
                const FVector Wrist = Goal - Direction * (PalmNow-H0).Size();
                const double UpperLength = (E0-S0).Size(), LowerLength = (H0-E0).Size();
                const FVector Desired = FMath::Lerp(H0,Wrist,double(Fade));
                const FVector ReachAxis = (Desired-S0).GetSafeNormal();
                if (ReachAxis.IsNearlyZero()) continue;
                const double Range = FMath::Clamp((Desired-S0).Size(),
                    FMath::Abs(UpperLength-LowerLength)+5.,UpperLength+LowerLength-.4);
                const FVector Outside = ExtendBall>0 ? FVector(.3,ArmSide,0) : World.InverseTransformVector(CrossAxis*ArmSide - FVector::UpVector*.66);
                const FVector BendAxis = FVector::VectorPlaneProject(
                    FMath::Lerp((E0-S0).GetSafeNormal(),Outside,double(Fade)), ReachAxis).GetSafeNormal();
                if (BendAxis.IsNearlyZero()) continue;
                const double At = (UpperLength*UpperLength - LowerLength*LowerLength + Range*Range) / (2*Range);
                const FVector ElbowGoal = S0 + ReachAxis*At +
                    BendAxis*FMath::Sqrt(FMath::Max(0.,UpperLength*UpperLength - At*At));
                const FVector HandGoal = S0 + ReachAxis*Range;
                const FQuat UpperTurn = FQuat::FindBetweenVectors(E0-S0,ElbowGoal-S0);
                const FQuat ForeTurn = FQuat::FindBetweenVectors(H0-E0,HandGoal-ElbowGoal);
                auto RebindArm = [&](int Index, FQuat ComponentRotation)
                {
                    const int B = JointIndex[Index], Parent = BoneParents[B];
                    Local[B].SetRotation((CS[Parent].GetRotation().Inverse()*ComponentRotation).GetNormalized());
                    CS[B] = Local[B] * CS[Parent];
                };
                RebindArm(2+Arm,UpperTurn*Bone(2+Arm).GetRotation());
                RebindArm(4+Arm,ForeTurn*Bone(4+Arm).GetRotation());
                RebindArm(18+Arm,ForeTurn*Bone(18+Arm).GetRotation());
                const FVector HandForward = ForeTurn.RotateVector(PalmNow-H0);
                const FQuat GloveTurn = FQuat::FindBetweenVectors(HandForward,Direction);
                const FQuat WristTurn = FQuat::Slerp(FQuat::Identity,GloveTurn,
                    Fade*FMath::Min(1.,.86/FMath::Max(.01,double(GloveTurn.GetAngle()))));
                RebindArm(20+Arm,WristTurn*ForeTurn*Bone(20+Arm).GetRotation());
                for (int Link=24+Arm*15; Link<39+Arm*15; ++Link)
                {
                    const int B = JointIndex[Link];
                    if (!OnPads)
                    {
                        const int Digit = (Link - 24 - Arm*15)/3;
                        const FQuat Curl(Digit ? FVector(-ArmSide,0,0) : FVector(0,-1,0), .35*Fade);
                        const auto BindFrame = ParentBind[Link].GetRotation();
                        Local[B].SetRotation((BindFrame.Inverse()*Curl*BindFrame*Local[B].GetRotation()).GetNormalized());
                    }
                    CS[B] = Local[B] * CS[BoneParents[B]];
                }
            }
        }
