        const bool AirLive = !Fourth && !Portrait && !Dead && !Ready && P.down<=0;
        const bool AirQB = (AirLive || (ThrowHit && Game.passing && !Dead)) && QB && Game.carrier==0;
        const bool AirRoute = AirLive && Game.eligible(I) && !Game.committed;
        RushAir::Pass PassCue = AirQB ? RushAir::ReadPass(Game,false) : RushAir::Pass{};
        RushAir::Catch CatchCue = (AirLive && Game.passing && (Receiving || Yard::defense(I)))
                                       ? RushAir::ReadCatch(Game) : RushAir::Catch{};
        if (PassLab && Game.passing)
        {
            if (AirQB)
            {
                const float Load=Practice.type==PassDrill::Bullet?.50f:.43f;
                PassCue.cock=Ease(0,Release*Load,ThrowTime);
                PassCue.extend=Ease(Release*Load,Release,ThrowTime);
                PassCue.finish=Ease(Release,Release+.24f,ThrowTime);
                PassCue.depth=Practice.type==PassDrill::Lob?.94f:Practice.type==PassDrill::Touch?.55f:.2f;
                PassCue.sidearm=Practice.type==PassDrill::Bullet?.39f:0.f;
            }
            if (Receiving)
            {
                const float Left=Practice.airborne ? Practice.left(Game) : Game.duration-Game.travel;
                CatchCue.reach=1-Ease(.035f,.29f,Left);
                CatchCue.lift=0; // The measured reception uses its own ballistic rise.
                CatchCue.height=Practice.airborne ? Practice.heightAt(Practice.catchTime)*100-150 : 0;
                CatchCue.lateral=0;
            }
        }
        const float Contend = CornerActor ? CoverState.wave : !PassLab && I==CatchCue.defender && Yard::defense(I) ? CatchCue.challenge : 0.f;
        if (AirQB && !Game.passing && !Vault && !Game.engaged(I))
        {
            // Retreat and pocket slides keep the shoulders open to the field.
            const float ScanAngle = 18 + 10 * FMath::Sin(4.f*Game.clock);
            Heading = Dir + ScanAngle + 27*PassCue.roll;
        }
        if (AirLive && Receiving)
        {
            // Follow the incoming lane, avoiding a bearing reversal as the
            // ball changes sides at the catch. Let the upper spine finish
            // the turn while the legs continue along the route.
            auto Incoming = Game.from-Game.aim;
            if (Game.bankIntent) Incoming.x = -Incoming.x;
            const float PathYaw = Speed>.55f ? Bearing(P.v) : Dir;
            float DeltaYaw = FMath::FindDeltaAngleDegrees(PathYaw,Bearing(Incoming));
            if (FMath::Abs(DeltaYaw)>161.f)
                DeltaYaw = (FMath::Abs(M.AirCatch.Y)>1.f ? M.AirCatch.Y<0 : (I==2) != bool(Game.side))
                    ? -161.f : 161.f;
            M.CatchYaw = PathYaw + DeltaYaw;
            M.Reach = CatchCue.reach;
            Heading = PathYaw + FMath::Clamp(DeltaYaw,-41.f,41.f)*M.Reach;
        }
        else if (AirLive && Carry && M.Reach>.005f && !M.AirCatch.IsNearlyZero() && !Vault && !Game.engaged(I))
        {
            const float PathYaw = Speed>.55f ? Bearing(P.v) : M.Yaw;
            Heading = PathYaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(PathYaw,M.CatchYaw),-41.f,41.f)*M.Reach;
        }
