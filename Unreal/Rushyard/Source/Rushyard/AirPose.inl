        // Keep the head on the pass before the shoulder turn. The upper spine
        // supplies the first part of the turn. The helmet takes the remainder.
        if (AirReach>0.f || AirQB || Contend>0.f)
        {
            const float Sight = AirReach>0.f
                ? AirReach*FMath::Clamp(FMath::FindDeltaAngleDegrees(M.Yaw+Twist,M.CatchYaw),-52.f,52.f)
                : AirQB ? (Game.passing ? -Twist*.7f : 24*FMath::Sin(4*Game.clock+.2f)-14)
                        : Contend*FMath::Clamp(FMath::FindDeltaAngleDegrees(M.Yaw,Bearing(Game.ball-P.p)),-52.f,52.f);
            const float LiftEyes = AirReach*(8+(Receiving ? CatchCue.height : float(M.AirCatch.Z))*.33f) + 11*Contend;
            const float ReadWeight=WindowCatch && Receiving && Practice.grid<0 && !DivingForBall && !Hurt ?
                1-Ease(.18f,.38f,Practice.left(Game)) : 0.f;
            const float ClipPitch=CatchPose.Weight>0 ? FMath::Min(24.f,LiftEyes-CatchPose.Weight*CatchPose.V[4]*.15f) : LiftEyes;
            const float FollowYaw=FMath::Clamp(GazeYaw-.74f*Twist,-52.f,52.f);
            Joint(0,Neck.Inverse()*FRotator(-Lean*.72f*(1-Fall)+Mix(ClipPitch,GazePitch,ReadWeight)+Breath*1.4f,
                Mix(Sight,FollowYaw,ReadWeight),-Roll*.55f).Quaternion());
        }
        if(CornerActor && !CoverState.stolen())
        {
            const auto CornerLook=CoverState.playingBall()?Game.ball:Game.m[CoverState.mark].p;
            const float CornerScan=FMath::Clamp(FMath::FindDeltaAngleDegrees(M.Yaw+Twist,Bearing(CornerLook-P.p)),-49.f,49.f);
            Joint(0,Neck.Inverse()*FRotator(-Lean*.55f+Contend*FMath::Clamp((Game.z-1.55f)*24.f,-20.f,25.f),CornerScan,-Roll*.5f).Quaternion());
        }
        if (AirReach>0 || AirQB || Contend>0)
        {
            // Open the glove as the pass separates, then close at the catch.
            const float OpenHand = AirQB && Game.passing ? Ease(Release-.033f,Release+.015f,ThrowTime) : 0.f;
            const float ClampBall = Receiving ? 0.f : TrackID>=0 ?
                Ease(-.005f,.080f,WindowAge) : 1.f;
            for (int Arm=0; Arm<2; ++Arm)
            {
                const float SideSign = Arm ? 1.f : -1.f;
                const float CloseHand = AirQB ? Mix(1.f,.16f,Arm ? OpenHand : PassCue.cock) :
                    Contend>0 ? .18f : Mix(.76f,Mix(.11f,1.f,ClampBall),AirReach);
                for (int Finger=0; Finger<5; ++Finger)
                    for (int Link=0; Link<3; ++Link)
                    {
                        // Open through arrival, then close from the index
                        // finger to the little finger instead of making a
                        // fist before the football has reached the palms.
                        const float Stagger = Finger ? .0035f*(Finger-1) : .009f;
                        const float CurlWeight=TrackID>=0 && !Receiving && AirReach>.05f ?
                            Mix(.11f,1.f,Ease(Stagger,.082f+Stagger,WindowAge)) : CloseHand;
                        const float Curl = CurlWeight*(Link==1 ? 30.f : Link==0 ? 19.f : 17.f)
                            *(Finger==0?.75f:.93f+.045f*Finger);
                        const float Fan = !Link && Finger ? (Finger-2.5f)*5*(1-CloseHand) : 0.f;
                        Joint(24+Arm*15+Finger*3+Link,
                            FQuat(Finger ? FVector(-SideSign,0,0) : FVector(0,-1,0), FMath::DegreesToRadians(Curl))
                            * FQuat(FVector(0,1,0),FMath::DegreesToRadians(Fan)));
                    }
            }
        }
