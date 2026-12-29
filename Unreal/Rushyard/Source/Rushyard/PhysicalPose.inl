        // Remember the last two unconstrained entry poses, including
        // hand IK and planted cleats. Never feed a blended pose back to SOMA.
        if (Physical.Socket>=0 && Dt>0)
        {
            auto &Sample=Physical.Samples[I];
            Sample.Older=Sample.Last;
            auto &Snapshot=Sample.Last;
            const FVector Position=World.TransformPosition(Bone(12).GetTranslation())*.01;
            Snapshot.Hip[0]=Position.X; Snapshot.Hip[1]=-Position.Y; Snapshot.Hip[2]=Position.Z;
            for (int J=0;J<21;++J)
            {
                const int Index=FPhysicalPose::Joint[J];
                const FQuat Q=World.GetRotation()*Bone(Index).GetRotation()*Rest(Index).GetRotation().Inverse();
                auto &Values=Snapshot.Rot[J];
                Values[0]=-Q.X; Values[1]=Q.Y; Values[2]=-Q.Z; Values[3]=Q.W;
            }
            if (Lost || Sample.Delta<=0) Sample.Older=Snapshot;
            Sample.Delta=Dt;
        }
        const auto& Solo=Physical.Recovery[I];
        const bool Independent=Solo.Weight>0;
        const bool Pinned=!Independent && I==Physical.Actor[1] && Physical.ProneFrames>0;
        if(Pinned)
        {
            auto& Sample=Physical.Samples[I];
            Sample.Older=Sample.Last=Physical.Prone;
            if(Dt>0)--Physical.ProneFrames;
        }
        if (Independent || Pinned || (Physical.Influence(I)>0 && (I==Physical.Actor[0] || I==Physical.Actor[1] || I==Physical.Helper)))
        {
            const auto &Sim=Independent?Solo.Pose:Pinned?Physical.Prone:I==Physical.Helper?Physical.HelperResult:Physical.Result.Body[I==Physical.Actor[1]?1:0];
            const double Alpha=Independent?Solo.Weight:Pinned?Ease(0,17,Physical.ProneFrames):Physical.Influence(I);
            const FVector StartHip=World.TransformPosition(Bone(12).GetTranslation());
            // The flight worker already fades the integrated pelvis back onto the stride.
            FVector NewHip=FMath::Lerp(StartHip,Independent?Sim.Center():Sim.Center()+Physical.Shift,Alpha);
            // Keep the driven torso and preserve the phase of the stepping
            // legs. At sprint speed both simulated feet can trail the hips
            // after release. Guide the legs in world space so the chest
            // leaning forward cannot rotate the entire stride behind it.
            const double StepAssist=PairMode && I==Physical.Actor[0] && Physical.Recovering && !Physical.Grounded ?
                Ease(.012f,.15f,Game.clock-Physical.ReleaseClock)*(.75f+.25f*Ease(.2f,2.7f,M.Pace)) : !OneHit && Physical.Recovering && I==Physical.Actor[0] ?
                .79*Ease(.015f,.17f,Game.clock-Physical.ReleaseClock)*Ease(1.f,5.f,P.v.length()) : 0.;
            NewHip.Z=FMath::Lerp(NewHip.Z,StartHip.Z,.94*StepAssist);
            const FQuat SimRoot=Sim.Rotation(0);
            const FQuat NewRoot=FQuat::Slerp(World.GetRotation(),SimRoot,Alpha);
            // Derive local targets in a separate parent chain before blending.
            // Fingers, helmet and helper bones retain their parent attachment.
            TArray<FQuat,TInlineAllocator<64>> TargetChain;
            TargetChain.SetNumUninitialized(CS.Num());
            for (int B=0;B<CS.Num();++B)
            {
                const int Parent=BoneParents[B];
                const FQuat ParentQ=Parent<0?SimRoot:TargetChain[Parent];
                FQuat Goal=Local[B].GetRotation();
                for (int J=0;J<21;++J)
                {
                    const int Index=FPhysicalPose::Joint[J];
                    if (JointIndex[Index]!=B) continue;
                    // Preserve both gloves relative to the driven chest.
                    // A motor correction must never tear a secured ball loose.
                    if (!Physical.KickLive && (Physical.Securing || (PassLab && IsRunner && Practice.intent==PassDrill::LayoutCatch && Carry)) && J>=5 && J<=12) break;
                    FQuat TargetWorld=Sim.Rotation(J);
                    if (J>=13 && StepAssist>0)
                        TargetWorld=FQuat::Slerp(TargetWorld,Physical.Samples[I].Last.Rotation(J),StepAssist);
                    Goal=(ParentQ.Inverse()*TargetWorld*Rest(Index).GetRotation()).GetNormalized();
                    // Once upright, give the shoulders and arms back to
                    // the individual post-play gesture while the legs finish.
                    const double UpperRelease=J>=5 && J<=12 && !Pinned ?
                        (CanReact?AccentMix:0.f)*Ease(145.f,166.f,float(Crown[I].Z)) : 0.;
                    // Keep the simulated parent chain intact. Blending each
                    // arm joint independently in world space switches arcs
                    // when the elbow passes through 180° during a dive.
                    const bool DiveArm=Physical.Flying && Layout && Skill.Stretch && J>=5 && J<=12;
                    const double DriveArm=DiveArm ? 1.-ExtendBall : 1.;
                    auto Resolved=FQuat::Slerp(Local[B].GetRotation(),Goal,Alpha*(1.-UpperRelease)*DriveArm).GetNormalized();
                    if (DiveArm && ContinueArms)
                    {
                        const auto& PrevCS=Body->GetComponentSpaceTransforms();
                        if (Parent>=0 && PrevCS.IsValidIndex(B))
                        {
                            const auto PrevJoint=PrevCS[Parent].GetRotation().Inverse()*PrevCS[B].GetRotation();
                            Resolved=RushPose::Slew(PrevJoint,Resolved,Dt,21.);
                        }
                    }
                    Local[B].SetRotation(Resolved);
                    break;
                }
                TargetChain[B]=ParentQ*Goal;
                CS[B]=Parent<0?Local[B]:Local[B]*CS[Parent];
            }
            Body->SetWorldLocationAndRotation(NewHip-NewRoot.RotateVector(
                World.GetScale3D()*Bone(12).GetLocation()),NewRoot);
            // Account for the larger cleats, shell and shoulder pads on this mesh.
            double MinZ=LowestSole();
            for (int J : {0,1,2,3,4,5,8,9,12,14,20,21})
            {
                const float Radius=J==1?13:J==12?12:J==14?15:J<=3?9:5;
                MinZ=FMath::Min(MinZ,World.TransformPosition(Bone(J).GetLocation()).Z-Radius);
            }
            if (MinZ<0) Body->AddWorldOffset(FVector(0,0,-MinZ));
        }
