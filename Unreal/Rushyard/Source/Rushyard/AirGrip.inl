        // Analytic arm IK. The wrist receives a full orientation first, so
        // the wrist-to-palm offset is included in the reachability test.
        // Keep shoulders attached to the moving pads. Solve wrist and elbow
        // in unscaled skeleton space, then rebuild the weighted glove chains.
        const bool SecureCarryHands=GameFlow && Carry && BallCover>.001f && I==UserSlot() && !Dead && !PhysicalHit;
        const bool HugBall=PassLab && I==Game.carrier && Carry && Practice.intent==PassDrill::LayoutCatch;
        const bool KickHands=BootPose.hand[0].weight>0 || BootPose.hand[1].weight>0;
        if (KickHands || SecureCarryHands || DivingForBall || ScrambleReach>0 || HugBall || (AirQB && !Vault && (!Game.passing || M.Launch>.001f)) ||
            AirReach>.001f || Contend>.001f)
        {
            const FVector Shoulders = World.TransformPosition(
                (Bone(2).GetLocation()+Bone(3).GetLocation())*.5);
            const FQuat ChestYaw = FRotator(0,M.Yaw+Twist+SpinYaw,0).Quaternion();
            const FVector ChestFront = ChestYaw.RotateVector(FVector::ForwardVector);
            const FVector ChestSide = ChestYaw.RotateVector(FVector::RightVector);
            const FVector Cradle = Shoulders + ChestYaw.RotateVector(FVector(29,6,-12));
            const FVector CarrySpot = World.TransformPosition(FVector(19,25,133));
            const auto Gather = RushAir::ReadGather(Game.passing ? 0.f : 1.f-AirReach,float(M.AirCatch.Z));
            if (Receiving)
            {
                // The last target stays relative to the moving upper body so
                // the player can turn and tuck without dropping the football.
                const float Across = FMath::Clamp(.4f*AirTurn+15*CatchCue.lateral,-27.f,27.f);
                const float Far = 54 + 9*CatchCue.missed - .17f*FMath::Abs(CatchCue.height);
                M.AirCatch = FVector(Far,Across,CatchCue.height);
                if (PassLab && Practice.airborne)
                {
                    // Reach relative to the remaining route displacement. The
                    // glove solver is length limited, so a miss stays a miss.
                    const float Wait=FMath::Max(0.f,Practice.left(Game));
                    const auto Future=Practice.handTravel(Game,Wait);
                    const FVector Target=Field((Wait>0?Practice.meet:Game.ball)-Future,100*Practice.heightAt(Game.travel+Wait));
                    M.AirCatch=ChestYaw.UnrotateVector(Target-Shoulders-FVector(0,0,3));
                }
            }
            const FVector ReachSpot = Shoulders + ChestYaw.RotateVector(M.AirCatch);
            const FVector PullSpot = Shoulders + ChestYaw.RotateVector(
                FVector(29,9,FMath::Clamp(M.AirCatch.Z-RushAir::Pull,-25.,-5.)));
            const FVector ReceiveSpot = FMath::Lerp(
                FMath::Lerp(ReachSpot,PullSpot,double(Gather.pull)),
                CarrySpot,double(Gather.tuck));
            for (int Arm=0; Arm<2; ++Arm)
            {
                const float Sgn = Arm ? 1.f : -1.f;
                const FVector Outward = ChestSide*Sgn;
                FVector Goal = Cradle + Outward*8;
                FVector FingerDir = ChestFront*.58 + FVector::UpVector*.82;
                FVector BendHint = Outward*.48 - FVector::UpVector;
                float BlendArm = 1.f;
                if (KickHands)
                {
                    const auto& GloveTarget=BootPose.hand[Arm];
                    BlendArm=GloveTarget.weight;
                    if(BlendArm<=0)continue;
                    Goal=Field(GloveTarget.at,GloveTarget.z)+Outward*8;
                    FingerDir=ChestFront*.61+FVector::UpVector*(Goal.Z>Shoulders.Z-6?.79:-.79);
                }
                else if (DivingForBall)
                {
                    const auto& Plan=Gloves.diver[I].plan;
                    // Aim the hands before arrival. Remove the remaining
                    // launch displacement so the elbows can flex naturally.
                    float Remaining=0;
                    for(int N=Skill.Frame+1;N<=Plan.arrival;++N)
                        Remaining+=Yard::AirDivePlan::thrust(N,Skill.Windup)*Skill.Speed/60.f;
                    const float Time=(Plan.arrival-Skill.Frame)/60.f;
                    const FVector At=Field(Plan.goal-Skill.Axis*Remaining,100*Plan.height);
                    Goal=At+Outward*7.4;
                    BlendArm=Plan.assisted()?Ease(0,Skill.Windup+1,Skill.Frame)*Ease(-.12f,-.03f,Time):0.f;
                    FingerDir=ChestFront+FVector::UpVector*FMath::Clamp((At.Z-Shoulders.Z)*.016,-.6,.65);
                    BendHint+=Outward*.55;
                }
                else if (ScrambleReach>0)
                {
                    const FVector At=Field(Backfield.intercept[I],100*ReachHeight-3);
                    Goal=FMath::Lerp(At+Outward*7,Cradle+Outward*7,GatherReach>0?double(1-GatherReach):0.);
                    BlendArm=ScrambleReach;
                    FingerDir=ChestFront*.69+FVector::UpVector*(ReachHeight<1.15f?-.67:.8);
                    BendHint+=Outward*.4;
                    M.AirCatch=ChestYaw.UnrotateVector(At-Shoulders);
                }
                else if(SecureCarryHands)
                {
                    Goal=Cradle+Outward*9;
                    BlendArm=BallCover;
                    FingerDir=FVector::UpVector*.7-Outward*.7;
                }
                else if (AirQB)
                {
                    if (!Game.passing)
                    {
                        if (MixPoses) BlendArm=Ease(0,.12f,Game.clock);
                        Goal += FVector::UpVector*(10+3*PassCue.rush-5*Run);
                    }
                    else
                    {
                        BlendArm = M.Launch;
                        if (ThrowHit)
                            BlendArm *= Arm ? 1-Ease(Release,Release+.15f,ThrowTime) : 1-.88f*Trauma;
                        const float Load = PassCue.cock, Send = PassCue.extend, End = PassCue.finish;
                        Goal += FVector::UpVector*10;
                        if (Arm)
                        {
                            const FVector Shoulder = World.TransformPosition(Bone(3).GetLocation());
                            const FVector Back = Shoulder + ChestYaw.RotateVector(
                                FVector(-18-13*PassCue.depth+8*PassCue.crowded,17,25-13*PassCue.sidearm));
                            const FVector ForwardSlot = Shoulder + Facing.RotateVector(
                                FVector(61-7*PassCue.rush,4+22*PassCue.sidearm,
                                         19+15*PassCue.depth-26*PassCue.sidearm+7*PassCue.crowded));
                            const FVector AcrossBody = Shoulders + ChestYaw.RotateVector(
                                FVector(40,-16-8*PassCue.depth,-17+8*PassCue.retreat));
                            // Lift the wrist over the helmet on the way to extension.
                            // Keep pressure on the throwing side from winding up through a rusher.
                            Goal = FMath::Lerp(Goal,Back,double(Load));
                            Goal = FMath::Lerp(Goal,ForwardSlot,double(Send)) +
                                   FVector::UpVector*(17*(1-PassCue.sidearm)*4*Send*(1-Send));
                            if(DynamicMotion && PassLab && !ThrowHit)
                            {
                                // Delay extension along the throwing lane, keeping the lateral
                                // helmet clearance and the final release target intact.
                                const float Loaded=Release*(Practice.type==PassDrill::Bullet?.50f:.43f);
                                const float Lag=Send-RushAdapt::extension(ThrowTime,Loaded,Release);
                                Goal-=Facing.RotateVector(FVector(68,-16,64*PassCue.depth))*Lag;
                            }
                            Goal = FMath::Lerp(Goal,AcrossBody,double(End));
                            BendHint = FMath::Lerp(BendHint, Outward-FVector::UpVector*.19-ChestFront*.4,
                                double(Load*(1-End)));
                            FingerDir = FMath::Lerp(FingerDir,
                                Facing.RotateVector(FVector(1,.05,-.19-End*.5)),double(Send));
                        }
                        else
                        {
                            const FVector Point = Shoulders + Facing.RotateVector(FVector(48,-25,-5));
                            const FVector GuardHand = Shoulders + ChestYaw.RotateVector(FVector(20,-22,-19));
                            Goal = FMath::Lerp(Goal,Point,double(Load));
                            Goal = FMath::Lerp(Goal,GuardHand,double(Send));
                        }
                        const auto& Recorded=Delivery.limb[Arm];
                        const float Influence=DeliveryMix*Recorded.armQuality;
                        const float ContactGuard=Arm ? 1-Ease(-.12f,-.04f,ThrowTime-Release)+
                            Ease(.025f,.11f,ThrowTime-Release) : 1.f;
                        Goal.Z+=.69*ContactGuard*Influence*
                            FMath::Clamp(Recorded.wrist+Shoulders.Z-Goal.Z,-24.,24.);
                        BendHint+=FVector::UpVector*(Influence*.015*Recorded.elbow);
                    }
                }
                else if (CornerActor)
                {
                    // Meet the projected interception point. Only the active
                    // swatting arm extends. A pick closes both palms.
                    const FVector GoalPoint=CoverState.stolen()?ReceiveSpot:Field(CoverState.meet,100*CoverState.meetZ-3);
                    const bool Both=CoverState.two || CoverState.stolen();
                    BlendArm=CoverState.stolen()?Ease(.01f,.37f,AirReach):
                        Contend*(Both || Sgn==CoverState.hand ? 1.f : 0.f);
                    Goal=GoalPoint+Outward*(Both?8.:0.);
                    const FVector LocalGoal=ChestYaw.UnrotateVector(Goal-Shoulders);
                    Goal+=ChestFront*FMath::Max(0.,12.-LocalGoal.X);
                    FingerDir=ChestFront*.65+FVector::UpVector*(LocalGoal.Z<-21?-.72:.85);
                    BendHint+=Outward*.65;
                    if(!CoverState.stolen()) M.AirCatch=ChestYaw.UnrotateVector(GoalPoint-Shoulders);
                }
                else if (Contend>0)
                {
                    // Reach towards the actual receiver's corrected glove pair.
                    // The offensive players are evaluated first every step.
                    const FVector Opposite = (Palm[Game.receiver]+Other[Game.receiver])*.5;
                    Goal = Opposite + Outward*12 + FVector::UpVector*(Arm ? 9 : -7);
                    BlendArm = Contend*(Arm ? 1.f : .56f);
                }
                else
                {
                    FingerDir = ChestFront*.68 + FVector::UpVector*
                        (.78 - 1.47*Ease(6,20,-float(M.AirCatch.Z)));
                    // Fit heights describe wrists. Compensate the 9 cm palm
                    // offset separately above and below the ball.
                    const double PalmRise = 9.*FingerDir.GetSafeNormal().Z;
                    // Keep both palms near the ball until it is at the ribs.
                    Goal = ReceiveSpot + Outward*(8+6*Gather.tuck)
                           + FVector::UpVector*FMath::Lerp(-3.,PalmRise,double(Receiving ? AirReach : 1-Gather.tuck));
                    if (PassLab)
                    {
                        // Open a pocket on the incoming side of the ball. Absorb
                        // its velocity into both hands before pulling to the ribs.
                        const float Spread=Receiving ? Ease(.0f,.125f,Practice.left(Game)) : 0.f;
                        // Make room for the 8.85 cm short radius, glove pads
                        // and the thumb, including the frame of contact.
                        const float Cup=10.8f+3.2f*Gather.tuck;
                        Goal=ReceiveSpot+Outward*(Cup+(TrackID>=0 ? Technique.spread : 6*Spread));
                        if (WindowCatch && Receiving)
                            Goal-=ChestFront*(Spread*7);
                        if (WindowCatch && !Receiving)
                            Goal-=ChestFront*(6*Ease(0,.06f,Practice.since)*(1-Ease(.06f,.19f,Practice.since)));
                    }
                    if(TrackID>=0)
                    {
                        const auto& Recorded=Technique.film.limb[Arm];
                        Goal.Z+=RushFilm::handAdjustment(Recorded,WindowAge,
                            float(Goal.Z-Shoulders.Z),CatchPose.Weight);
                        // Projected elbow rise keeps both arms independent.
                        // Shoulder, wrist and physical reach stay constrained.
                        BendHint+=FVector::UpVector*(Recorded.elbow*.014*Recorded.armQuality*CatchPose.Weight);
                    }
                    BlendArm = Receiving ? AirReach : Ease(.01f,.37f,AirReach);
                    if (ScrambleReach>0 || HugBall)
                    {
                        const float LockBall=Ease(.035f,.21f,Practice.since);
                        // The index and thumb need clearance on both sides of
                        // the ball as it is rolled toward the shoulder.
                        const FVector PocketPoint=Cradle+Outward*12.2;
                        Goal=FMath::Lerp(Goal,PocketPoint,double(LockBall));
                        BlendArm=FMath::Max(BlendArm,LockBall);
                    }
                    // The near hand leads a wide reach, followed by the far
                    // hand. Preserve two points of contact for the tuck.
                    const float Wide = Ease(11,26,FMath::Abs(float(M.AirCatch.Y)));
                    if (Receiving && M.AirCatch.Y*Sgn < 0)
                        BlendArm *= 1-Wide*(1-Ease(.72f,1.f,AirReach));
                    // The outside glove leads even after the chest has turned
                    // far enough that the target is centred between the pads.
                    const float Lead=ReachCue.lead*Sgn;
                    BlendArm+=Lead>0 ? Lead*.56f*(1-BlendArm) : Lead*.32f*BlendArm;
                    BendHint += ChestFront*(.38*Ease(10,22,-float(M.AirCatch.Z)));
                    if (CatchPose.Weight>0)
                    {
                        // The hands meet the same point but the elbows and
                        // forearms retain the chosen clip's approach.
                        const float* KeyArm=CatchPose.V+13+Arm*4;
                        BendHint+=CatchPose.Weight*(Outward*KeyArm[1]*.021 + ChestFront*KeyArm[3]*.009);
                        FingerDir+=FVector::UpVector*(CatchPose.Weight*(KeyArm[0]-60)*.005);
                    }
                }
                if (PassLab && !AirQB && (AirReach>.001f || Contend>0 || ScrambleReach>0))
                {
                    // A far glove must travel around the pads. In chest
                    // space, keep the forearm in front until it can cross.
                    const FVector LocalGoal=ChestYaw.UnrotateVector(Goal-Shoulders);
                    const float Cross=1-Ease(-8.f,8.f,float(LocalGoal.Y)*Sgn);
                    // Extend around the face mask first on a high back-shoulder
                    // ball. A vertical reach can pass over the helmet only
                    // after both the palm and the wrist clear the crown.
                    const float Central=1-Ease(12,28,FMath::Abs(float(LocalGoal.Y)));
                    const float MaskGate=Central*Ease(8,22,float(LocalGoal.Z))*
                        (1-Ease(41,60,float(LocalGoal.Z)));
                    const float FrontLimit=FMath::Max((13+15*Cross)*(1-Ease(17,46,float(LocalGoal.Z))),
                        WindowCatch && Practice.grid<0?MaskGate*27.f:0.f);
                    const float Clearance=FMath::Max(0.f,FrontLimit-float(LocalGoal.X));
                    Goal+=ChestFront*Clearance;
                    if(LocalGoal.X<16 && LocalGoal.Z<24 && LocalGoal.Y*Sgn<4)
                        Goal+=Outward*FMath::Min(22.,4-LocalGoal.Y*Sgn);
                    BendHint+=Outward*.56+ChestFront*(.28+.80*Cross);
                }
                if (BlendArm<.001f) continue;
                const FVector H = Bone(2+Arm).GetLocation();
                const FVector E = Bone(4+Arm).GetLocation();
                const FVector W = Bone(20+Arm).GetLocation();
                const auto TransformArm = [&](int J,FQuat Desired)
                {
                    const int B = JointIndex[J], Parent = BoneParents[B];
                    const FQuat DesiredLocal = CS[Parent].GetRotation().Inverse()*Desired;
                    Local[B].SetRotation(FQuat::Slerp(Local[B].GetRotation(),DesiredLocal,double(BlendArm)).GetNormalized());
                    CS[B] = Local[B]*CS[Parent];
                };
                const FVector ZAxis = World.InverseTransformVector(-FingerDir).GetSafeNormal();
                const FVector YAxis = World.InverseTransformVector(ChestSide).GetSafeNormal();
                const FQuat Glove = FRotationMatrix::MakeFromZY(ZAxis,YAxis).ToQuat();
                const FVector Offset = Glove.RotateVector(FVector(1,Sgn,-9));
                const FVector ToWrist = World.InverseTransformPosition(Goal)-Offset-H;
                const FVector AimAxis = ToWrist.GetSafeNormal();
                FVector Pole = FVector::VectorPlaneProject(World.InverseTransformVector(BendHint),AimAxis).GetSafeNormal();
                if (AimAxis.IsNearlyZero() || Pole.IsNearlyZero()) continue;
                const double U = (E-H).Size(), L = (W-E).Size();
                const double R = FMath::Clamp(ToWrist.Size(),FMath::Abs(U-L)+5.,U+L-.12);
                const double Along = (U*U-L*L+R*R)/(2*R);
                const double Radius=FMath::Sqrt(FMath::Max(0.,U*U-Along*Along));
                if (PassLab && !AirQB && Radius>1.)
                {
                    // Rotate around the shoulder-wrist axis. This keeps the
                    // glove and bone lengths fixed while clearing the ribs.
                    auto Cost=[&](FVector Candidate)
                    {
                        const FVector Elbow=World.TransformPosition(H+AimAxis*Along+Candidate*Radius);
                        const FVector Rel=ChestYaw.UnrotateVector(Elbow-Shoulders);
                        const double SideGap=FMath::Max(0.,24.-Sgn*Rel.Y);
                        const double FrontGap=FMath::Max(0.,20.-Rel.X);
                        const FVector Forearm=ChestYaw.UnrotateVector((Elbow+World.TransformPosition(H+R*AimAxis))*.5-Shoulders);
                        const double ArmGap=FMath::Max(0.,FMath::Min(23.-Sgn*Forearm.Y,22.-Forearm.X));
                        const double FaceGap=WindowCatch && Practice.grid<0 && Forearm.Z>8. && Forearm.Z<41. ?
                            FMath::Max(0.,FMath::Min(18.-Sgn*Forearm.Y,24.-Forearm.X)) : 0.;
                        return FMath::Square(FMath::Min(SideGap,FrontGap))+FMath::Square(ArmGap)+
                            FMath::Square(FaceGap)+8*(1-FVector::DotProduct(Pole,Candidate));
                    };
                    FVector Best=Pole;
                    double Lowest=Cost(Pole);
                    if (Lowest>1.)
                        for (int Angle : {-30,30,-60,60,-90,90,-120,120,180})
                        {
                            const FVector Candidate=Pole.RotateAngleAxis(Angle,AimAxis);
                            const double Score=Cost(Candidate);
                            if (Score<Lowest) { Best=Candidate; Lowest=Score; }
                        }
                    Pole=Best;
                }
                const FVector TargetElbow = H + AimAxis*Along + Pole*Radius;
                const FQuat ShoulderRot = FQuat::FindBetweenVectors(E-H,TargetElbow-H)*Bone(2+Arm).GetRotation();
                const FQuat ElbowRot = FQuat::FindBetweenVectors(W-E,H+R*AimAxis-TargetElbow)*Bone(4+Arm).GetRotation();
                TransformArm(2+Arm,ShoulderRot);
                TransformArm(4+Arm,ElbowRot);
                CS[JointIndex[18+Arm]] = Local[JointIndex[18+Arm]]*Bone(4+Arm);
                TransformArm(20+Arm,Glove*Rest(20+Arm).GetRotation());
                for (int Digit=0; Digit<15; ++Digit)
                {
                    const int B = JointIndex[24+Arm*15+Digit];
                    CS[B] = Local[B]*CS[BoneParents[B]];
                }
            }
        }
