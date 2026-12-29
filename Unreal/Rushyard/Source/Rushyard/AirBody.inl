        const float AirReach = AirLive && (Receiving || (Carry && !M.AirCatch.IsNearlyZero())) ? M.Reach : 0.f;
        const float AirTurn = AirReach*FMath::Clamp(FMath::FindDeltaAngleDegrees(M.Yaw,M.CatchYaw),-43.f,43.f);
        if (AirRoute && AirReach<.25f)
        {
            const float Start = 1-Ease(.03f,.37f,Game.clock);
            const float Braking = FMath::Abs(M.Cut)*Ease(3,7,Speed);
            Lean -= 13*Start;
            High -= 6*Start + 5*Braking;
            Twist += 12*M.Cut;
            // Anticipate the route break from actual stem geometry. The
            // shoulders start to turn and the hips load over the plant.
            const auto Tangent = PassLab && I==Game.receiver ? Practice.path(Game.clock+.17f)-Practice.path(Game.clock+.02f) :
                Game.route(I,Game.clock+.17f)-Game.route(I,Game.clock+.02f);
            if (Speed>2 && Tangent.length()>.03f)
            {
                const float Break = FMath::Clamp(
                    FMath::FindDeltaAngleDegrees(Bearing(P.v),Bearing(Tangent))/74.f,-1.f,1.f);
                const float Load = FMath::Abs(Break)*(1-4*AirReach);
                High -= 7*Load;
                Roll -= 8*Break*Load;
                Twist += 18*Break*Load;
            }
        }
        if (AirQB && !Vault)
        {
            const float LaunchLoad = PassCue.cock*(1-PassCue.extend);
            const float Short = 1-PassCue.depth;
            Twist += M.Launch*(PassCue.roll*11 - Short*14*LaunchLoad - 12*PassCue.crowded);
            Lean += PassCue.rush*(8+7*PassCue.retreat) - 4*LaunchLoad*PassCue.depth;
            Roll += 13*PassCue.rush*PassCue.side + 7*PassCue.roll - 14*M.Launch*PassCue.sidearm;
            High -= PassCue.rush*5 + 3*LaunchLoad;
            if (!Game.passing)
            {
                const float Bounce = FMath::Sin(16*Game.clock)*(1-Run);
                High -= 1.5f + 1.4f*Bounce;
                Twist += (1-Run)*6*FMath::Sin(4.f*Game.clock-.3f);
            }
        }
        if (AirReach>.001f)
        {
            Twist += AirTurn;
            const float Above = WindowCatch ? 0.f : Receiving ? CatchCue.lift : Ease(12,35,float(M.AirCatch.Z))*M.Reach;
            const float Scoop = Ease(2,20,Receiving ? -CatchCue.height : -float(M.AirCatch.Z));
            // Undo the default 13 cm rise on ordinary chest-height catches.
            High += 13*Above - AirReach*(12+8*Scoop);
            Lean -= AirReach*(9+16*Scoop);
            Roll -= .17f*AirTurn + 6*CatchCue.lateral*AirReach;
        }
        if (PassLab && I==Game.receiver && Practice.airborne)
        {
            const float Age=Receiving ? -Practice.left(Game) : Practice.since;
            if (DiveCatch && Age>0) High+=10*(1-Ease(.0f,.18f,Age));
        }
        if (Contend>0)
        {
            High += 9*Contend;
            Lean += 8*Contend;
        }
