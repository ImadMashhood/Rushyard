    if (!Fourth && !Portrait && Game.phase==Yard::Live)
    {
        if (Game.passing && PassLab) { /* Fixed launch trajectory, independent of receiver pose. */ }
        else if (Game.passing)
        {
            // Restore the unassisted trajectory on a missed grab. The default
            // catch transition otherwise draws a miss toward the target.
            const RushAir::Catch Arrival = RushAir::ReadCatch(Game);
            const float Left = Game.duration-Game.travel;
            if (Left<.23f)
            {
                const float Away = Ease(0,.11f,.11f-Left/Game.duration);
                const FVector Loose = Field(Game.ball,Game.z*100);
                Ball = FMath::Lerp(Ball,Loose,double(Away*Arrival.missed));
            }
            if (ThrowTime<=Release)
            {
                // The hand can still move and turn while the ball is gripped.
                Ball = Palm[0] + FVector(0,0,5);
                Spin = FRotator(9+35*Ease(0,.55f*Release,ThrowTime),Movers[0].Yaw,10);
            }
        }
        else if (Holder==0 && !Game.committed && Game.vault<=0)
            Ball = CatchPoint(0)-FVector(0,0,3);
        else if (Movers[Holder].Reach>.01f && !Movers[Holder].AirCatch.IsNearlyZero())
        {
            const float Keep = Ease(.015f,.37f,Movers[Holder].Reach);
            Ball = FMath::Lerp(Ball,CatchPoint(Holder),double(Keep));
            // Dampen the remaining spiral into the carry angle over the
            // gather. Zero elapsed time must leave the ball still.
            const float SpinEase=Dt<=0 ? 0 : 1-Keep*FMath::Exp(-17.f*Dt);
            Spin=FQuat::Slerp(BallMesh->GetComponentQuat(),Spin.Quaternion(),SpinEase).Rotator();
        }
        if (!Balance && !PassLab && !Game.returned && Game.clock<.13f)
        {
            // Preserve immediate throws and handoffs. Shorten the snap if
            // the quarterback begins winding up before the ball arrives.
            const float SnapTime = Game.passing ? FMath::Min(.13f,Release*.65f) : .13f;
            Ball = FMath::Lerp(Field({0,Game.spot-.45f*Game.dir()},26),Ball,double(Ease(0,SnapTime,Game.clock)));
        }
    }
    if (!Fourth && Ready && !Portrait)
        Ball = Field({0,Game.spot-.45f*Game.dir()},26);
    // Capture the solved world-space palm proxies and the visible ball, on
    // the same simulation tick. Retain both wrists for projection checks.
    if ((LabAudit || LabFilm) && LabFrame>=0 && (LabDrill==2 || LabDrill==3))
    {
        const int Actor = LabDrill==2 ? 0 : 2;
        const auto* Points = Landmarks[Actor];
        FString Record = FString::Printf(TEXT("LabAir,%d,%d,%d,%d,%d,%.6f,%.6f,%.6f"),
            LabDrill+1,LabFrame,int(Game.phase),int(Game.passing),Game.carrier,
            Game.passing ? Game.travel : 0.f,Release,Game.passing ? Game.duration : 0.f);
        const FVector Samples[] = {Ball,Other[Actor],Palm[Actor],Points[0],Points[1],Points[4],Points[5]};
        for (const auto& Point : Samples)
            Record += FString::Printf(TEXT(",%.4f,%.4f,%.4f"),Point.X,Point.Y,Point.Z);
        UE_LOG(LogTemp,Display,TEXT("%s"),*Record);
    }
