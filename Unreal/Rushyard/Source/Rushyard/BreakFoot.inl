            if(ContactStep.id && M.Traction[K]!=ContactStep.id)
            {
                // In a pivot the toe itself remains planted through the turn.
                // Lead the expected translation by half the stance window.
                const FVector Travel=Field(P.v,0)*(ContactStep.offset/60.f);
                const FVector Base=Field(P.p,.1f)+Travel.GetClampedToMaxSize(61.);
                const float LateralPlace=K?1.f:-1.f;
                const float WidthPlace=ContactStep.id==1?24.f:16.f;
                M.CleatPlant[K]=Base+Facing.RotateVector(FVector(12.,WidthPlace*LateralPlace,0.));
            }
            M.Traction[K]=ContactStep.id;
            if(ContactStep.id)
            {
                // Anchor the metatarsal rather than the end of a rotating
                // cleat. Permit toe-off after load, never during the pivot.
                const auto ContactBody=World.TransformPosition(Bone(22+K).GetLocation());
                FVector PinDelta=M.CleatPlant[K]-ContactBody;
                PinDelta.Z=Depth;
                // At full extension lift the heel and let toe-off occur.
                // Never stretch a leg or carry a plant into the next step.
                Adjust=FMath::Lerp(Adjust,PinDelta.GetClampedToMaxSize(94.),ContactStep.load);
                M.Planted[K]=ContactStep.load>=.999f;
                if(ContactStep.id==1 && ContactStep.offset>0 && !M.Planted[K] && ContinueArms)
                {
                    // A cut can arrive during the backswing. Limit the
                    // approaching toe to a sprinting swing velocity before
                    // the final support solve, even while the hip rotates.
                    const auto& PriorPoseCS=Body->GetComponentSpaceTransforms();
                    if(PriorPoseCS.IsValidIndex(JointIndex[22+K]))
                    {
                        const auto PrevToe=BeforePivot.TransformPosition(PriorPoseCS[JointIndex[22+K]].GetLocation());
                        const FVector SweepTo=ContactBody+Adjust-PrevToe;
                        Adjust+=SweepTo.GetClampedToMaxSize(1980.*Dt)-SweepTo;
                    }
                }
            }
            if(ContactStep.floor>0)
                Adjust.Z=FMath::Max(Adjust.Z,Depth+ContactStep.floor);
