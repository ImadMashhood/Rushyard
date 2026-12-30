// Run after catch, reach and tackle blending. The forearm and hand anchors
// are from the final component-space bones, including physics and IK.
const bool PartyBall=Whistled && Performance.locked && Performance.scorer==Holder;
if((GameFlow || (PassLab && Practice.grid>=0)) && !KickActive && !Game.passing && !Backfield.fumbled && !Portrait &&
   !Contest.Special() && Game.call!=Yard::Incomplete && Game.pitchTime<=0 &&
   (!PassLab || ((Practice.phase!=PassDrill::Miss || HasPick()) && !Backfield.exchange &&
                 (!Backfield.spread || (!Ready && Game.clock>=.155f)))))
{
    const FVector AlongArm=(Palm[Holder]-Elbows[Holder]).GetSafeNormal();
    if(!AlongArm.IsNearlyZero() && !(PartyBall && Performance.prop.released))
    {
        const FVector Front=Grip.GetRotation().GetForwardVector();
        const FVector Outside=Grip.GetRotation().GetRightVector();
        // The carrying forearm sits OUTSIDE the ball. The previous
        // shelf displaced the ball toward the sideline and hid the hand
        // behind it. Seat the rear point toward the crook of the elbow
        // so the visible fingers can curl around the forward point.
        const double Show=FMath::Clamp(double(GloveShow),0.,1.);
        const FVector PocketShelf=Front*.12-Outside*.87+FVector::UpVector*.63;
        const FVector DisplayShelf=Front*.84+Outside*.30+FVector::UpVector*.77;
        const FVector Shelf=FMath::Lerp(PocketShelf,DisplayShelf,Show);
        FVector Normal=FVector::VectorPlaneProject(Shelf,AlongArm);
        Normal+=FVector::VectorPlaneProject(Front,AlongArm)*FMath::Max(0.,.44-Normal.Size());
        Normal=Normal.GetSafeNormal();
        FVector Cradle=Palm[Holder]+AlongArm*(-8.4+15.4*Show)+Normal*(12.5-3.*Show);
        // Prevent the inside panel sinking into the jersey on turns.
        // Check the nearest point on the body's long axis, not the tip.
        const FVector ToRibs=Cradle-Chests[Holder];
        const FVector PadNormal=ToRibs-AlongArm*FMath::Clamp(
            FVector::DotProduct(ToRibs,AlongArm),-6.77,6.77);
        Cradle+=PadNormal.GetSafeNormal()*FMath::Clamp(22.-PadNormal.Size(),0.,7.)*(1.-Show);
        float Tuck=1-Movers[Holder].Reach;
        if(Holder==0 && !Game.committed && !Whistled && !DuelMoves[0].Kind)
            Tuck*=Ease(.25f,5.5f,Movers[0].Pace);
        if(Holder==UserSlot() && !Whistled)Tuck*=1-BallCover;
        if(DuelMoves[0].Stretch)Tuck*=1-DuelMoves[0].Extension();
        if(Holder==Physical.Actor[0])Tuck=FMath::Max(Tuck,Physical.Weight);
        // The secondary hand remains on the other side of the football
        // throughout a protected descent. Do not peel it off into a sprint.
        const bool Protected=PassLab && Practice.phase==PassDrill::Complete &&
            Game.carrier==Game.receiver && Practice.downOnCatch();
        if(Protected)
        {
            const FVector Between=CatchPoint(Holder);
            const float TwoGloves=1-Ease(28.f,37.f,float((Palm[Holder]-Other[Holder]).Size()));
            const float Shield=Ease(.025f,.185f,Practice.since)*TwoGloves;
            Ball=FMath::Lerp(Ball,Between,double(Shield));
            Tuck*=1-Shield;
        }
        if(PartyBall)Tuck=1;
        const float Receive=PassLab && Practice.phase==PassDrill::Complete && !Whistled?
            Ease(.025f,.27f,Practice.since):1.f;
        const float Transfer=PassLab && Backfield.gather>0?Ease(.08f,.32f,.32f-Backfield.gather):1.f;
        const float Seat=FMath::Clamp(Tuck,0.f,1.f)*Receive*Transfer;
        Ball=FMath::Lerp(Ball,Cradle,double(Seat));
        Spin=FQuat::Slerp(Spin.Quaternion(),AlongArm.Rotation().Quaternion(),Seat).Rotator();

        if(PassLab && Practice.phase==PassDrill::Complete && Holder==Game.receiver &&
            Practice.since<.64f && Dt>0 && !PartyBall)
        {
            // Decelerate the same orientation that reached the gloves.
            // Keep roll through contact even when the player is turning.
            const FQuat Previous=BallMesh->GetComponentQuat();
            const FQuat Desired=Spin.Quaternion();
            const double Distance=Previous.AngularDistance(Desired);
            const double GripSettle=Ease(.26f,.635f,Practice.since);
            const double Response=1-FMath::Exp(-18.*Dt);
            const double Gain=FMath::Min(Response,17.*Dt/FMath::Max(.00001,Distance));
            Spin=FQuat::Slerp(Previous,Desired,FMath::Lerp(Gain,1.,GripSettle)).Rotator();
        }
        // Support radius of the ball along each contact normal. Checking
        // the nose as well as its short axis matters on tight two-hand grips.
        const FVector NoseAxis=Spin.Vector();
        const auto Radius=[&](const FVector& Direction)
        {
            const double D=FVector::DotProduct(NoseAxis,Direction);
            return FMath::Sqrt(8.85*8.85+(15.62*15.62-8.85*8.85)*D*D);
        };
        const auto ClearArm=[&](const FVector& Elbow,const FVector& Wrist,const FVector& Glove)
        {
            const FVector Closest=FMath::ClosestPointOnSegment(Ball,Elbow,Wrist);
            const FVector Gap=Ball-Closest;
            const FVector Away=Gap.SizeSquared()>1.?Gap.GetSafeNormal():Normal;
            Ball+=Away*FMath::Clamp(Radius(Away)+3.6-Gap.Size(),0.,12.)*Transfer;
            const FVector HandGap=Ball-Glove;
            const FVector Out=HandGap.SizeSquared()>1.?HandGap.GetSafeNormal():Normal;
            Ball+=Out*FMath::Clamp(Radius(Out)-1.1-HandGap.Size(),0.,8.)*Transfer;
        };
        const FVector PriorSeat=Ball;
        ClearArm(FarElbows[Holder],FarWrists[Holder],Other[Holder]);
        ClearArm(Elbows[Holder],NearWrists[Holder],Palm[Holder]);
        // The incoming ball stays continuous through the instant of contact.
        // Correct clearance as the forearms fold inward.
        if(PassLab && Practice.phase==PassDrill::Complete && Holder==Game.receiver && !PartyBall)
            Ball=FMath::Lerp(PriorSeat,Ball,double(Ease(0,.09f,Practice.since)));
        Ball.Z=FMath::Max(Ball.Z,Radius(FVector::UpVector));
    }
}
if(GameFlow && PartyBall && !KickActive && !Game.passing && !Backfield.fumbled)
{
    auto& Prop=Personality.now.prop;
    const float Progress=(Performance.age-Performance.start)/Performance.dance;
    if(Prop.step(Yard::Emotion::scoreProp(Performance.move),Progress,
                 {float(Ball.Y*.01),float(Ball.X*.01)},float(Ball.Z*.01),
                 float(Spin.Pitch),float(Spin.Yaw),float(Spin.Roll),Dt))
    {
        Ball=Field(Prop.position,Prop.height*100);
        Spin=FRotator(Prop.physics.tumble,Prop.physics.yaw,Prop.physics.spiral);
    }
}

#include "GloveContact.inl"
