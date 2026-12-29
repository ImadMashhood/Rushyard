        // Apply before gripping the ball and before the contact handoff.
        // The worker simulates in heading space. Only field translation and
        // steering come from gameplay. Keep the throwing arm on the ball.
        if(Trial.Frames && (Trial.Age<1.f || Trial.Weight[I]>0.f))
        {
            const bool Available=!Dead && !Whistled && !Ready && !Down && !Layout &&
                !TiedUp && !OnPads && !Vault && !StrikePose && !Slamming &&
                !Skill.Spinning() && !Skill.Hurdling() && DodgeT==0 && Special.Weight==0;
            const float DesiredRun=Available?Ease(2.0f,4.7f,M.Pace)*(1-Ease(.13f,.6f,GaitSide))*
                (1-Ease(.04f,.35f,Trial.Age))*(1-Ease(.02f,.45f,Open))*
                (1-Ease(.04f,.54f,M.Reach+M.Dive+M.Block+M.Drive+M.Launch+AccentMix)):0.f;
            float& W=Trial.Weight[I];
            W=Reset?0.f:FMath::FInterpConstantTo(W,DesiredRun,Dt,DesiredRun>W?7.f:16.f);
            if(W>.001f)
            {
                const auto& Pred=Trial.Pose[I];
                const auto Start=World.TransformPosition(Bone(12).GetLocation());
                // Build a clean absolute target chain, then blend locally so
                // the entire leg remains connected at intermediate weights.
                TArray<FQuat,TInlineAllocator<64>> Chain;
                Chain.SetNumUninitialized(CS.Num());
                const FQuat WorldRoot=World.GetRotation();
                for(int B=0;B<BoneParents.Num();++B)
                {
                    const int Parent=BoneParents[B];
                    const FQuat ParentRot=Parent<0?WorldRoot:Chain[Parent];
                    FQuat Goal=Local[B].GetRotation();
                    for(int J=0;J<21;++J)
                    {
                        const int Index=FPhysicalPose::Joint[J];
                        if(JointIndex[Index]!=B)continue;
                        if(Carry && J>=5 && J<=12 && !(J%2))break;
                        Goal=(ParentRot.Inverse()*Facing*Pred.Rotation(J)*Rest(Index).GetRotation()).GetNormalized();
                        Local[B].SetRotation(FQuat::Slerp(Local[B].GetRotation(),Goal,W).GetNormalized());
                        break;
                    }
                    Chain[B]=ParentRot*Goal;
                    CS[B]=Parent<0?Local[B]:Local[B]*CS[Parent];
                }
                FVector TargetHip=Field(P.p,Pred.Hip[2]*100.f);
                Body->AddWorldOffset(FMath::Lerp(Start,TargetHip,double(W))-World.TransformPosition(Bone(12).GetLocation()));
                Body->AddWorldOffset(FVector(0,0,-FMath::Min(0.,LowestSole())));
                M.Planted[0]=M.Planted[1]=false;
                if(!Trial.Logged && W>.94f)
                {
                    Trial.Logged=true;
                    UE_LOG(LogTemp,Display,TEXT("Gen5 live stride slot=%d speed=%.2f weight=%.3f batches=%d"),I,Speed,W,Trial.Frames);
                }
            }
        }
