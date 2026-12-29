        // Express velocity in the athlete's frame after coverage and pocket
        // orientation. A player facing a receiver can still cross or retreat.
        const bool GroundMove = !Fourth && !Portrait && (!Dead || Whistled) && (!Ready || WalkingSet) && !Down && !Vault;
        const float DriftYaw = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(M.Yaw,Bearing(P.v)));
        const float Active = GroundMove ? Ease(.3f,2,Speed) : 0.f;
        const float Lateral = FMath::Sin(DriftYaw);
        M.SideStep = Damp(M.SideStep,Lateral*Active,21,Dt);
        M.BackStep = Damp(M.BackStep,FMath::Max(0.f,-FMath::Cos(DriftYaw))*Active,24,Dt);
        const float Shuffle = FMath::Abs(M.SideStep);
        const float Open = FMath::Max(M.BackStep,Shuffle);
        const float Braking = GroundMove ? Ease(.24f,2.2f,M.Pace-Speed) : 0.f;
        M.Load = Damp(M.Load,Build,Build>M.Load?18.f:3.5f,Dt);
        M.Stop = Damp(M.Stop,Braking,Braking>M.Stop?25:8,Dt);
        const float Brake = M.Stop*(1-Fall);
        const float StartLean = M.Load*(1-Fall);
        const bool IsHome = (Yard::offense(I) ? Game.side : 1-Game.side)==0;
        const float PowerStep = GroundMove && (IsHome ? Game.plays : Game.cpuPlays) ? Run : 0.f;
        const float Bulk = FMath::Clamp((Game.force[IsHome?0:1][P.id]-1.f)*3.f,-.55f,1.f);
        if (GroundMove && FMath::Abs(Turn)>36 && M.Pace>3 && M.PlantTime<=0)
        {
            M.PlantTime = FieldGaits::Plant;
            M.PlantSide = Turn>0 ? -1.f : 1.f;
        }
        M.PlantTime = FMath::Max(0.f,M.PlantTime-Dt);
        const float CutLoad = GroundMove ? FMath::Max(FMath::Abs(M.Cut)*Run,FMath::Sin(PI*M.PlantTime/FieldGaits::Plant)) : 0.f;
        const bool LiveRunner = !Fourth && Carry && !Dead && !Ready && !Down;
        const float HurdleTime = Skill.Hurdling() ? Skill.AirPhase() : LiveRunner && Game.hurdle>0 ? 1-Game.hurdle/.62f : 0;
        const float Hop = 4*HurdleTime*(1-HurdleTime);
        const float SpinTime = Skill.Spinning() ? Skill.SpinPhase() : LiveRunner && Game.spin>0 ? 1-Game.spin/.54f : 0;
        const float TwistAway = FMath::Sin(PI*SpinTime);
        const float PushTime = LiveRunner && Game.shove>0 ? 1-Game.shove/.42f : 0;
        const float PalmOut = Ease(0,.23f,PushTime)*(1-Ease(.62f,1,PushTime));
        const float Airborne = FMath::Max(Hop,Pop);
        if (M.LastVault>.001f && Airborne<=.001f && GroundMove) M.Landing=.28f;
        M.LastVault = Airborne;
        M.Landing = FMath::Max(0.f,M.Landing-Dt);
        const float Absorb = FMath::Sin(PI*M.Landing/.28f)*(1-Fall);
        if (GroundMove && !TiedUp && !OnPads)
        {
            Lean += 12*CutLoad*Mix(-.9f,1.f,Ease(.039f,.177f,M.PlantTime)) + 10*Brake-7*StartLean+9*M.BackStep-6*PowerStep-3*Bulk*Run-10*Absorb;
            Roll += M.SideStep*7 + 5*M.Cut;
            High -= 9*Brake + 7*StartLean + 6*Open + 13.7f*CutLoad + 13*Absorb + Bulk*Run*2;
        }
        if (LiveRunner || Skill.Hurdling() || Skill.Spinning())
        {
            if (Skill.Spinning()) M.SpinSide=-Skill.SideSign;
            else if (Game.spin>=.51f) M.SpinSide = P.v.x>0 ? 1 : -1;
            High += (Skill.Hurdling()?65.f:52.f)*Game.ability(I).vertical()*Hop - 12*TwistAway - 6*PalmOut;
            Lean -= 14*Hop + 9*PalmOut;
            if (Skill.Hurdling())
            {
                const float Compress=FMath::Sin(PI*Ease(0,6,float(Skill.Frame)));
                High-=9*Compress;
                Twist+=Skill.SideSign*Hop*16;
                Roll+=Skill.SideSign*Hop*7;
            }
            Twist -= 26*PalmOut;
            Roll -= 6*Hop + 12*TwistAway*M.SpinSide;
        }
        // Start rotating on the first step. Let the pads lead the belt,
        // then unwind into the next stride as the free leg takes the load.
        const float SpinCoil=Skill.Spinning()?Ease(0,.17f,SpinTime)*(1-Ease(.32f,.61f,SpinTime)):0;
        const float SpinUnwind=Skill.Spinning()?Ease(.42f,.65f,SpinTime)*(1-Ease(.7f,1,SpinTime)):0;
        const float TurnFraction=Skill.Spinning() ?
            SpinTime*(.28f+SpinTime*(2.16f-1.44f*SpinTime)) : Ease(.015f,.985f,SpinTime);
        const float SpinYaw=M.SpinSide*360.f*TurnFraction;
        if (Skill.Spinning())
        {
            Twist+=M.SpinSide*((18+6*Skill.Momentum)*SpinCoil-12*SpinUnwind);
            Lean-=(7+6*Skill.Momentum)*SpinCoil+9*SpinUnwind;
            High-=6*SpinCoil+3*SpinUnwind;
            Roll+=M.SpinSide*(8*SpinUnwind-5*SpinCoil);
        }
