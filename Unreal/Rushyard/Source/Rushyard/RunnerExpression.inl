        // All upper-body accents share the cleat cycle, including through a
        // change of pace. Never restart the arm cycle on a change of clip.
        FArmCue Expression[2]{};
        float ExpressionMix[2]{}, GazePitch=0, GazeYaw=0;
        const bool Striding=PassLab && GroundMove && !OnPads && !TiedUp && !Swinging &&
            !Skill.Kind && !DivingForBall && !StrikePose && !Slamming && !Layout && !Hurt;
        const float FreeHands=1-FMath::Clamp(FMath::Max3(M.Drive,M.Reach,M.Block)+M.Launch+
            M.Dive+Fall+Airborne+ScrambleReach+CatchPose.Weight+M.Set+Pocket+Contend,0.f,1.f);
        const float PumpTarget=Striding ? Ease(.55f,3.2f,M.Pace)*FreeHands : 0.f;
        M.ReleaseEase=Damp(M.ReleaseEase,PumpTarget,PumpTarget>M.ReleaseEase?10.f:24.f,Dt);
        const float ArmDrive=Striding ? FMath::Min(FreeHands,M.ReleaseEase) : 0.f;
        // Exertion only affects the upper body, never the player's speed.
        M.SprintLoad=FMath::Clamp(M.SprintLoad+Dt*(Striding?.23f*Sprint-.08f:-.23f),0.f,1.f);
        float Threat=0;
        if(Carry && Striding)
            for(int J=0;J<Yard::lineupSize();++J)
                if(Yard::defense(J)!=Yard::defense(I) && PracticeActive(J) && Game.m[J].down<=0)
                    Threat=FMath::Max(Threat,1-Ease(1.1f,3.1f,(Game.m[J].p-P.p).length()));
        M.Protect=Damp(M.Protect,Threat,Threat>M.Protect?12.f:5.f,Dt);
        if(ArmDrive>.001f)
        {
            const float PhaseAngle=2*PI*(M.Step+.106f);
            const float Counter=FMath::Cos(PhaseAngle), Trail=FMath::Sin(PhaseAngle);
            const float FreeCycle=FMath::Clamp(1-.58f*Open-.30f*Brake,0.f,1.f);
            const float UpperPower=ArmDrive*FreeCycle;
            const float Windup=FMath::Clamp(Burst+.6f*Sprint,0.f,1.f);
            Twist-=UpperPower*(((Carry?4.f:6.f)+StrideRhythm.Effort*2.f)*Counter+3.f*Trail);
            Roll+=UpperPower*((2.4f+Sprint)*Trail+M.Cut*4.f+StrideRhythm.Bias*1.6f);
            Lean-=UpperPower*(1.6f*(1-2*Trail*Trail)+2.5f*Burst);
            GazeYaw=ArmDrive*(M.Cut*8.f+M.SideStep*7.f+1.8f*StrideRhythm.Bias);
            GazePitch=(-1.7f*Trail-3*M.SprintLoad+1.35f*StrideRhythm.Effort)*UpperPower;
            Lean-=UpperPower*(4*M.Protect+2.6f*M.SprintLoad);
            for(int Arm=0;Arm<2;++Arm)
            {
                const float Direction=Arm?1.f:-1.f;
                const float Thrust=Direction*Counter;
                const float OutsideArm=FMath::Max(0.f,-Direction*M.Cut);
                const auto MotionArm=StrideDynamics::Pump(StrideRhythm,Arm?OtherStride:Stride,
                    Direction,Counter,Trail,Lean,Windup,Quickness,Sprint,M.SprintLoad,Open,Brake,OutsideArm);
                Expression[Arm]={MotionArm.Shoulder,MotionArm.Spread,MotionArm.Elbow,MotionArm.Inward};
                ExpressionMix[Arm]=.78f*ArmDrive;
                if(Carry && Arm)
                {
                    Expression[Arm]={-12+Thrust*9,6+2*Windup,105+Thrust*4,29+3*Trail};
                    ExpressionMix[Arm]*=.60f+.26f*M.Protect;
                }
                else if(Carry)
                {
                    Expression[Arm].Blend({20,11,108,34},.74f*M.Protect);
                }
            }
        }

        // Delay each reaction until this athlete is back on his feet,
        // including independent recoveries late in a pile. A turnover swaps
        // the beneficiaries even though the original player slots persist.
        const bool CanReact=Whistled && !Down && M.Fall<.03f && !Hurt && !Swinging &&
            !Skill.Kind && !StrikePose && !Slamming && Crown[I].Z>138 && !Lost;
        // During the huddle the captains signal with the free hand while
        // teammates shift weight and nod. Fade before accelerating to the line.
        if(Huddling && CallingPlay) M.ReactAge=-1;
        else if(Huddling && M.ReactAge<0) M.ReactAge=FMath::Min(0.f,M.ReactAge+Dt*5.f);
        else M.ReactAge=CanReact ? FMath::Max(0.f,M.ReactAge)+Dt : 0.f;
        if(M.ReactAge<0)
        {
            const float Listen=Ease(0.f,1.f,-M.ReactAge);
            const bool CallingCaptain=I==0 || I==9;
            const float CallPhase=FMath::Fmod(CallTime+(I==9?.8f:0.f),3.45f);
            const float Signal=Ease(.22f,.61f,CallPhase)*(1-Ease(1.07f,1.63f,CallPhase));
            const float Rock=FMath::Sin(CallTime*1.63f+I*2.38f);
            const float NodTime=FMath::Fmod(CallTime+I*.47f,4.1f);
            const float Agree=Ease(1.f,1.20f,NodTime)*(1-Ease(1.20f,1.50f,NodTime));
            Lean-=Listen*(CallingCaptain?3.f:7.f+Rock*2);
            Roll+=Listen*Rock*3;
            GazePitch+=Listen*(CallingCaptain?3*Rock:3-12*Agree);
            GazeYaw+=Listen*(CallingCaptain?17.f:6.f)*Rock;
            if(CallingCaptain)
            {
                Expression[0]={28+54*Signal,18+5*Rock,75-47*Signal,17+11*Rock};
                ExpressionMix[0]=Listen*.92f;
            }
            else if(I==2 || I==6 || I==7 || I==13)
            {
                // Roll the shoulders and loosen one arm between calls.
                const int SideIndex=I%2;
                const float WarmPhase=FMath::Fmod(CallTime+.69f*I,4.8f);
                const float Lift=Ease(.4f,1.23f,WarmPhase)*(1-Ease(1.31f,2.33f,WarmPhase));
                Expression[SideIndex]={12+61*Lift,17+26*Lift,36+55*Lift,12};
                ExpressionMix[SideIndex]=Listen*.85f;
                Twist+=Listen*Lift*(SideIndex?-11.f:11.f);
            }
            else if((I+P.id)%3==0)
            {
                Expression[0]=Expression[1]={-15,31,74,21};
                ExpressionMix[0]=Listen*.9f;
            }
        }
        Yard::Emotion::Pose Accent{};
        Yard::Emotion::Capture::Steps ExpressionSteps{};
        float AccentMix=0;
        const bool Styling=Carry && StyleBeat>0 && Performance.runner==I && Striding && !Whistled;
        if(GameFlow && (CanReact || Styling) && !Physical.Recovery[I].Active() &&
            !TiedUp && !OnPads && !Layout && !KickActive)
        {
            const auto& Part=Performance.cast[I];
            Yard::Emotion::Context Gesture{};
            Gesture.speed=Speed; Gesture.stride=M.Step; Gesture.turn=M.Cut;
            Gesture.ball=Carry || ScoringGesture;Gesture.sign=Styling?Performance.runSign:Part.sign;
            Gesture.energy=Styling?1.14f-.31f*M.SprintLoad:Part.energy;
            const int LookAt=Styling?Performance.partner:Part.focus;
            if(LookAt>=0 && LookAt!=I)
            {
                Gesture.look=FMath::Clamp(FMath::FindDeltaAngleDegrees(M.Yaw,
                    Bearing(Game.m[LookAt].p-P.p)),-75.f,75.f);
                Gesture.count=2;
            }
            if(Styling)
            {
                Gesture.t=1-StyleBeat/Performance.runLength;
                Accent=Yard::Emotion::flourish(Performance.trick,Gesture);
            }
            else if(Part.role>=0)
            {
                if(Performance.locked)
                {
                    Gesture.t=(Performance.age-Performance.start)/Performance.dance;
                    Gesture.role=Part.order;Gesture.count=Performance.count;
                    Accent=Yard::Emotion::score(Performance.move,Gesture,&ExpressionSteps);
                }
            }
            else if(Part.reaction>=0)
            {
                Gesture.t=(M.ReactAge-Part.delay)/Part.duration;
                Accent=Yard::Emotion::reaction(Part.reaction,Gesture);
                ExpressionSteps=Yard::Emotion::Capture::perform(Accent,Yard::Emotion::Capture::Family::Reaction,Part.reaction,Gesture);
                // Keep a quieter attitude on the walk-off, even after the
                // scripted accent has finished. Yield to the next huddle.
                const float WalkOff=Ease(.67f,1.f,Gesture.t)*(1-Ease(1.42f,2.f,Gesture.t));
                const bool Loss=Part.reaction>=25;
                const float WalkBreath=FMath::Sin(M.ReactAge*4.4f+I);
                Lean+=WalkOff*((Loss?-5.f:1.6f)+WalkBreath);
                GazePitch+=WalkOff*((Loss?-12.f:3.f)-1.6f*WalkBreath);
                GazeYaw+=WalkOff*Gesture.look*.31f;
                Twist+=WalkOff*Part.sign*WalkBreath*3;

            }
            AccentMix=Ease(0,.09f,Gesture.t)*(1-Ease(.89f,1.f,Gesture.t));
            GazePitch+=Accent.headPitch*AccentMix;
            GazeYaw+=Accent.headYaw*AccentMix;
            Lean+=Accent.lean*AccentMix;
            Twist+=Accent.twist*AccentMix;
            Roll+=Accent.roll*AccentMix;
            if(Carry) GloveShow=AccentMix*Accent.arm[1].weight;
        }
