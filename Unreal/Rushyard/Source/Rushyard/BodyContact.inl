        // Offense is solved first. Slide a falling defender around the
        // carrier, using sphere centers along the two live skeletons.
        // Apply translation before grip IK. Preserve all four sole heights.
        const bool Paired = SolvePairs && I>=7 &&
            (TiedUp || (Dead && (I==Game.hit || I==Lock.help)) ||
             (!Dead && Down && Game.stumble[Game.carrier]>0));
        FVector Resolve = FVector::ZeroVector;
        if (Paired)
        {
            const int CarrierIndex = PairCarrier;
            const FVector Along = FRotator(0,Movers[CarrierIndex].Yaw,0).Vector();
            const FVector Across = FVector::CrossProduct(FVector::UpVector,Along);
            // The first player goes toward the flank of the original hit.
            // The helper takes the opposite half of the lane.
            const float Lane = (Lock.flank<0 ? -1.f : 1.f)*(I==Lock.help ? -1.f : 1.f);
            const FVector Sideway = Across*Lane;
            const int Samples[] = {12,14,15,1};
            const double Radii[] = {19.,24.,17.,17.5};
            const auto *OtherMesh = Bodies[CarrierIndex];
            const auto &OtherBones = OtherMesh->GetComponentSpaceTransforms();
            const auto &OtherWorld = OtherMesh->GetComponentTransform();
            double Before = 0;
            for (int a=0; a<4; ++a)
            {
                const FVector Own = World.TransformPosition(Bone(Samples[a]).GetLocation());
                for (int b=0; b<4; ++b)
                {
                    const FVector Target = OtherWorld.TransformPosition(OtherBones[JointIndex[Samples[b]]].GetLocation());
                    const FVector GapVec = Own-Target;
                    const double MinGap = Radii[a]+Radii[b];
                    Before = FMath::Max(Before,MinGap-GapVec.Size());
                    const double Offset = FVector::DotProduct(GapVec, Sideway);
                    const double Remaining = MinGap*MinGap - (GapVec.SizeSquared()-Offset*Offset);
                    if (Remaining<=0 || Offset < -MinGap-2.) continue;
                    const double Need = FMath::Sqrt(Remaining)-Offset;
                    if (Need>0 && Need>FVector::DotProduct(Resolve,Sideway))
                        Resolve=Sideway*Need;
                }
            }
            // Ease the landing toward a parallel shoulder roll. Preserve the
            // approach during contact instead of crossing back under the ball.
            if (Dead && !Game.late)
            {
                const double SettleSide = Ease(.04f,.40f,Game.after)*60.;
                const double Current = FVector::DotProduct(Field(P.p-Game.m[CarrierIndex].p,0),Sideway);
                Resolve=Sideway*FMath::Max(FVector::DotProduct(Resolve,Sideway),SettleSide-Current);
            }
            Resolve=Resolve.GetClampedToMaxSize(81.);
            M.Separation += (Resolve-M.Separation).GetClampedToMaxSize(Dt*600.);
            if (LabAudit || LabFilm)
            {
                double Remaining = 0;
                for (int a=0;a<4;++a)
                    for (int b=0;b<4;++b)
                    {
                        const FVector Own = World.TransformPosition(Bone(Samples[a]).GetLocation())+M.Separation;
                        const FVector Target = OtherWorld.TransformPosition(OtherBones[JointIndex[Samples[b]]].GetLocation());
                        Remaining = FMath::Max(Remaining,Radii[a]+Radii[b]-FVector::Dist(Own,Target));
                    }
                UE_LOG(LogTemp,Display,TEXT("LabPads,%d,%d,%d,%.4f,%.4f,%.4f"),LabDrill+1,LabFrame,I,Before,Remaining,M.Separation.Size());
            }
        }
        else if (!M.Separation.IsNearlyZero())
        {
            M.Separation = FMath::VInterpConstantTo(M.Separation,FVector::ZeroVector,Dt,270.f);
        }
        if (!M.Separation.IsNearlyZero())
            Body->AddWorldOffset(M.Separation);
