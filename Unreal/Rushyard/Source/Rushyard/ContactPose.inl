        // Contact state is advanced by the fixed-step game. Replaying a pose at
        // the same tick must not apply a second impulse or advance a hold.
        const bool SolvePairs = !Fourth && !Ready && !Portrait && !Game.replayLock;
        const bool Trailing=ReleasePair && ImpactPass.elapsed<.31f;
        const auto &Lock = Trailing ? ImpactPass.grip : Game.wrap;
        const int PairCarrier=Trailing ? 0 : Game.carrier;
        const auto &Pads = Game.block[I];
        const bool OnPads = SolvePairs && !Dead && Pads.other >= 0;
        const bool TiedUp = SolvePairs && Lock.lead >= 7 && !Game.late &&
            (Trailing || !Dead || (Game.hit == Lock.lead && (Game.m[Game.carrier].down > 0 || Lock.stopped))) &&
            (I == PairCarrier || I == Lock.lead || I == Lock.help);
        const bool Helping = TiedUp && I == Lock.help;
        const float CatchAge = (Trailing?ImpactPass.elapsed:0.f)+Lock.age - (Helping ? Lock.joined : 0.f);
        const float Unclasp = Trailing ? 1-Ease(.045f,.305f,ImpactPass.elapsed) : Dead && Lock.stopped ? 1 - Ease(0,.24f,Game.after) : 1.f;
        const float WrapWeight = TiedUp ? Unclasp * Ease(-.015f, .095f, CatchAge) *
            (1 - Ease(.14f, .84f, Fall)) : 0.f;
        // A converging defender leads with the near pad before the wrap.
        // Reject glancing trajectories that will miss or are already opening.
        float Fit=0.f, NearPad=0.f;
        if (SolvePairs && Pursuing && !Down && !OnPads && !Trailing && Gap.length()<3.6f)
        {
            const auto Velocity=P.v-Game.m[Game.carrier].v;
            const auto ToRunner=Gap.unit();
            const float Closing=Velocity.x*ToRunner.x+Velocity.y*ToRunner.y;
            const float Seconds=FMath::Clamp((Gap.length()-.75f)/FMath::Max(1.f,Closing),0.f,.23f);
            const auto Miss=Gap-Velocity*Seconds;
            NearPad=FMath::Clamp(FMath::Sin(FMath::DegreesToRadians(Bearing(Gap)-M.Yaw))*3.f,-1.f,1.f);
            Fit=Ease(.6f,5.f,Closing)*(1-Ease(.035f,.21f,Seconds))*
                (1-Ease(.82f,1.47f,Miss.length()))*(1-WrapWeight)*(1-M.Dive);
            High-=Fit*10;
            Lean-=Fit*12;
            Twist+=Fit*NearPad*13;
            Roll+=Fit*NearPad*8;
        }
        if (TiedUp)
        {
            const float SideLoad = Lock.flank;
            const float Sink = 1 - Lock.balance;
            const float ContactShock = (1-Ease(.025f,.17f,CatchAge))*Ease(-.01f,.035f,CatchAge);
            const float Churn = FMath::Sin(6.2831853f * (M.Step * 2 + .12f));
            const float Pressure = FMath::Min(1.f, Lock.hitSpeed / 20.f);
            const auto N = Helping ? Lock.support : Lock.normal;
            // Preserve facing when impact drives the runner backward.
            const float ContactYaw = I==PairCarrier ? (Trailing ? Heading : Bearing(Lock.approach))+Lock.rotation*32.f : Bearing(N * -1.f);
            const float TurnWeight = Ease(-.01f,.11f,CatchAge);
            M.Yaw += FMath::FindDeltaAngleDegrees(M.Yaw, ContactYaw) * TurnWeight;
            if (I==PairCarrier)
            {
                Lean += WrapWeight * (-13 - 8 * Sink + 19 * Pressure * ContactShock * Lock.facing);
                High -= WrapWeight * (8 + 9 * Sink + 2 * Churn + 3 * ContactShock);
                Twist += WrapWeight * (21 * SideLoad + Churn * 6);
                Roll += WrapWeight * (SideLoad * 16 - 4 * Churn);
                // Side entry rotates the hips toward the landed shoulder. A
                // trailing pull tips the torso forward as the knees give way.
                Roll += (Lock.fallForward>.1f ? 6.f : 12.f)*SideLoad*Fall;
                Twist += Lock.rotation * 22.f * WrapWeight;
                Lean -= (Lock.low ? 32 : 20) * FMath::Max(0.f,-Lock.facing) * Crash;
            }
            else
            {
                const bool LowGrip = Helping || Lock.low;
                Lean = Mix(Lean, (LowGrip ? -57 : -40) - 5 * Sink + 2 * Churn, WrapWeight);
                High = Mix(High, (LowGrip ? 61 : 78) - 6 * Sink + 1.8f * Churn, WrapWeight);
                Roll += WrapWeight * ((Helping ? -13 : 8) - 6 * SideLoad);
                Twist = Mix(Twist, (Helping ? -14 : 12) + Churn * 5, WrapWeight);
            }
        }
        else if (OnPads)
        {
            const float Load = Ease(0,.11f,Pads.age);
            const float ClearEdge = Ease(-.19f,0,Pads.age-Pads.duration);
            const float Punch = Load * (1-Ease(.09f,.26f,Pads.age));
            const float Give = FMath::Clamp(Game.leverage(Pads.other)-Game.leverage(I),-.42f,.42f);
            const float FacingPads = Bearing(Game.m[Pads.other].p - P.p);
            M.Yaw += FMath::FindDeltaAngleDegrees(M.Yaw,FacingPads) * Load;
            Lean += -10 * Punch + 22 * Give * Load;
            Twist += Pads.lateral * ClearEdge * (Yard::defense(I) ? -41 : 20);
            Roll += 12 * Pads.lateral * ClearEdge;
            High -= 5 * Punch + 4 * Load;
        }
        else if (SolvePairs && !Dead && !Down)
        {
            if (Yard::defense(I) && !Game.passing && !Game.committed)
            {
                const int CoverSlot = I - 7;
                const bool RushLane = CoverSlot == 4 || CoverSlot == 5 || (Game.side && Game.defense == 1 && CoverSlot == 3);
                if (RushLane)
                {
                    const float BurstOff = 1 - Ease(.04f,.34f,Game.clock);
                    Lean -= BurstOff * 18;
                    High -= BurstOff * 10;
                    Roll += M.Cut * 7;
                }
                else
                {
                    // Keep the chest facing the receiver through a short
                    // backpedal. Open the hips as the cushion disappears.
                    const auto Mark = Game.m[CoverSlot].p - P.p;
                    const float Space = -Mark.y * Game.dir();
                    const float Mirror = Ease(.6f,2.1f,Space) * (1 - Ease(7,9,Speed));
                    const float Square = Mix(Bearing(Mark), Dir, Ease(2,8,FMath::Abs(Mark.x)));
                    M.Yaw += FMath::FindDeltaAngleDegrees(M.Yaw,Square) * Mirror;
                    Lean = Mix(Lean, -8 + 5 * Run,Mirror);
                    Roll += Mirror * 7 * M.Cut;
                    High -= Mirror * 8;
                }
            }
            if (Pads.shed > 0)
            {
                const float ShedWeight = Ease(0,.36f,Pads.shed);
                Twist += ShedWeight * Pads.lateral * (Yard::defense(I) ? -41 : 20);
                Roll += 12 * Pads.lateral * ShedWeight;
            }
            if (Game.stumble[I] > 0)
            {
                const float Recover = FMath::Sin(PI * FMath::Min(1.f,Game.stumble[I] / .31f));
                Lean -= 19 * Recover;
                High -= 10 * Recover;
                Roll += 9 * Recover;
            }
        }
