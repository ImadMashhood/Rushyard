#include "YardMode.h"
#include "KickMotion.h"
#include "RunTrial.h"
#include "MotionAdapt.h"
#include "PadFilm.h"
#include "FieldGaits.h"
#include "StrideDynamics.h"
#include "FieldSequence.h"
#include "CleatSchedule.h"
#include "FlourishMoves.h"
#include "ReactionMoves.h"
#include "ScoreMoves.h"
#include "ExpressionCapture.h"
#include "SignaturePose.h"
#include "HurdleData.h"
#include "AirMotion.h"
#include "ReceiverMotion.h"
#include "GloveWrist.h"
#include "Components/PoseableMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/CameraActor.h"
#include "Engine/Texture2D.h"

// The athlete faces X. Y is the throwing side. All pose targets are in centimetres.
namespace
{
float Ease(float A, float B, float V)
{
    return FMath::SmoothStep(A, B, V);
}
float Mix(float A, float B, float W)
{
    return A + (B - A) * W;
}
float Damp(float A, float B, float Rate, float Dt)
{
    return Mix(A, B, 1 - FMath::Exp(-Rate * Dt));
}
float Bearing(Yard::V V)
{
    return FMath::RadiansToDegrees(FMath::Atan2(V.x, V.y));
}
FVector Field(Yard::V P, float Z)
{
    return FVector(P.y * 100, P.x * 100, Z);
}
struct FStrideKey
{
    float Phase, X, Lift, Toe;
};
// Heel strike, loaded support, toe-off, heel recovery, knee drive, extension.
// Stance X moves backwards at the player's ground speed, with one period per two steps.
FVector StrideAt(float Phase)
{
    static constexpr FStrideKey Keys[] = {
        {-.10f, .17f, 20, -9},  {0, .087f, 0, 0},        {.094f, -.007f, 0, 0},   {.157f, -.070f, 4, -13},
        {.23f, -.14f, 17, -46}, {.32f, -.167f, 41, -71}, {.43f, -.121f, 61, -83}, {.54f, -.028f, 59, -62},
        {.66f, .078f, 44, -37}, {.79f, .16f, 29, -14},   {.88f, .177f, 17, 1},    {.945f, .142f, 6, 7},
        {1, .087f, 0, 0},       {1.094f, -.007f, 0, 0}};
    int J = 1;
    while (Phase > Keys[J + 1].Phase && J < 12)
        ++J;
    auto Point = [](FStrideKey K) { return FVector(K.X, K.Lift, K.Toe); };
    const float H = Keys[J + 1].Phase - Keys[J].Phase;
    const float T = (Phase - Keys[J].Phase) / H;
    auto Slope = [&](int K) {
        return (Point(Keys[K + 1]) - Point(Keys[K - 1])) * (H / (Keys[K + 1].Phase - Keys[K - 1].Phase));
    };
    return FMath::CubicInterp(Point(Keys[J]), Slope(J), Point(Keys[J + 1]), Slope(J + 1), double(T));
}
// Continuous cyclic interpolation between measured samples. Phase zero
// is initial foot support. The two arms and legs share one ground clock.
StrideData::Sample SprintAt(float Phase,const StrideData::Sample* Clip)
{
    constexpr int N = UE_ARRAY_COUNT(StrideData::Curve);
    const float Index = Phase*N;
    const int I = int(Index)%N;
    const auto &A = Clip[I], &B = Clip[(I+1)%N];
    auto L = [&](float X, float Y){return Mix(X,Y,FMath::Frac(Index));};
    return {L(A.X,B.X),L(A.Lift,B.Lift),L(A.Toe,B.Toe),L(A.Hip,B.Hip),L(A.Lean,B.Lean),
            L(A.Shoulder,B.Shoulder),L(A.Elbow,B.Elbow)};
}
// Keep all variations on a single foot-contact phase so a transition
// never resets the stance leg or triggers a second footstep.
StrideData::Sample BlendStride(StrideData::Sample A,StrideData::Sample B,float W)
{
    return {Mix(A.X,B.X,W),Mix(A.Lift,B.Lift,W),Mix(A.Toe,B.Toe,W),
            Mix(A.Hip,B.Hip,W),Mix(A.Lean,B.Lean,W),Mix(A.Shoulder,B.Shoulder,W),Mix(A.Elbow,B.Elbow,W)};
}
struct FArmCue
{
    float Shoulder, Spread, Elbow, Inward;
    void Blend(FArmCue B, float T)
    {
        Shoulder = Mix(Shoulder, B.Shoulder, T);
        Spread = Mix(Spread, B.Spread, T);
        Elbow = Mix(Elbow, B.Elbow, T);
        Inward = Mix(Inward, B.Inward, T);
    }
};
} // namespace

static FRunTrial& MotionTrial()
{
    static FRunTrial State;
    return State;
}

// Keep the per-athlete pose solver optimized in packaged Windows builds.
void AYardHUD::AnimatePlayers(float Dt,bool Defer)
{
    if(Physical.CpuLocal)
    {
        Physical.ProtectedUser=UserSlot();
        Physical.ProtectedOpponent=MatchNet.Active()?UserCorner:-1;
        Physical.ProtectLoose=Backfield.fumbled || (PassLab && Practice.loose);
    }
    for(int I=0;I<16;++I)
    {
        auto& S=Equipment.Suit[I];
        Physical.MissingKit[I]=Game.phase!=Yard::Huddle && S.Seen && S.Serial==Game.serial && S.Id==AthleteID[I] ?
            int(S.Loose[1].Free)+2*int(S.Loose[0].Free):0;
        S.Seen=false;
    }
    for(auto& Row:Physical.KitLoad)for(auto& Load:Row)Load=FVector::ZeroVector;
    const bool Ready = Game.phase == Yard::Huddle, Dead = Game.phase == Yard::Dead && !(PassLab && Practice.phase==Yard::PassPractice::Miss);
    const bool Huddling=Ready && Gathering();
    const bool Reset = MotionSerial == -1 || LastSide != Game.side || (Ready && MotionSerial >= 0);
    Rhythm += Dt;
    auto& Trial=MotionTrial();
    Trial.Update(Game,Dt);
    if (OneHit || SevenPair)
    {
        const bool Playable=FieldControl || SevenPair;
        Physical.DiveMask=Physical.HurdleMask=0;
        for (int K=0;K<2;++K)
        {
            const auto& Move=DuelMoves[K];
            Physical.Flight[K]=Playable && Physical.Tick<0 ? Move.AirTick() : 0;
            if (Playable && Move.Hurdling()) Physical.HurdleMask|=1<<K;
            if (Playable && Move.Diving() && !Move.Landed()) Physical.DiveMask|=1<<K;
        }
        // A missed dive must finish even if another player becomes the
        // primary pursuer. Feed the solved pose back into the contact sweep.
        if((FieldControl || SevenPair) && Dt>0)
        {
            auto Launch=[&](int Slot,const FDuelMove& Move)
            {
                if(Slot<0 || Physical.Socket<0 || Move.AirTick()!=1 || Physical.Recovery[Slot].Active() ||
                   (Physical.Tick>=0 && Slot==Physical.Actor[1])) return;
                Physical.Recovery[Slot].Mode=1;
                Physical.Recovery[Slot].Hold=42;
            };
            if(!PassLab || PassDuel()) Launch(Physical.Actor[1],DuelMoves[1]);
            if(PassLab && (ControlSeat==1 || MatchNet.Active())) Launch(CoverSlot(),CoverMove);
            Physical.AdvanceRecoveries(Game);
            const int Stop=Physical.Actor[1];
            if(Stop>=0 && Physical.Recovery[Stop].Active())
            {
                Physical.Flight[1]=0;
                if(Game.m[Stop].down>0) DuelMoves[1]={};
            }
            if(PassLab && CoverMove.Kind && Game.m[CoverSlot()].down>0) CoverMove={};
        }
        Physical.SoloRise=DuelMoves[0].Diving() && DuelMoves[0].SoloRise && Physical.Tick<0;
        Physical.Flying=false;
        Physical.Event=0;
        Physical.NoProbe=Playable && !SevenPair && Physical.Tick<0 &&
            (RepCall || (PassLab && PassDuel() && Physical.Actor[1]>=0 &&
             (Game.block[Physical.Actor[1]].other>=0 || (Game.m[Physical.Actor[1]].down>0 && !DuelMoves[0].Diving()))));
        const bool ContactLive=SevenPair ? !Dead || Physical.Tick>=0 : !RepCall || Physical.Tick>=0 || Physical.Flight[0] || Physical.Flight[1];
        // Ordinary coverage uses Traffic. Only a real play on the ball may
        // enlist the tackle solver before possession.
        const bool Contesting=PassLab && Coverage.active && Practice.phase==Yard::PassPractice::Flight &&
            Practice.airborne && (Practice.loose || (Practice.left(Game)<=.16f &&
            (Game.ball-Game.m[Game.receiver].p).length()<2.4f));
        // A quarterback move belongs to the passer, never to the off-ball pair.
        if (Contesting)
        {
            Physical.Flight[0]=Physical.Flight[1]=0;
            Physical.DiveMask=Physical.HurdleMask=0;
        }
        if(Contesting && Physical.Tick<0)
        {
            int Challenger=Game.receiver;
            if(Practice.loose)
            {
                // Lock to the nearest real contest, including a back or the
                // passer chasing a tip. Never switch during a live impact.
                float Best=1000.f;
                for(int J:Yard::Scrimmage::Offense)
                {
                    if(!PracticeActive(J))continue;
                    const auto& A=Game.m[J];
                    const int OtherSlot=Backfield.nearest(Game,J,DeepCorner.active);
                    const float Score=(A.p-Game.ball).length()+.72f*(A.p-Game.m[OtherSlot].p).length()
                        -(J==Physical.Actor[0]?.22f:0.f);
                    if(A.down<=0 && Score<Best){Best=Score;Challenger=J;}
                }
            }
            const int Near=Backfield.nearest(Game,Challenger,DeepCorner.active,Physical.Actor[1]);
            if(Physical.Actor[0]!=Challenger || Physical.Actor[1]!=Near) Physical.ResetOne(Challenger,Near,true);
        }
        // The flight worker expects two complete poses even in solo mode.
        // Keep its idle slot well outside the flight, with probes disabled.
        if(PassLab && !Coverage.active && Physical.Flight[0] && Physical.Actor[1]>=8)
        {
            Physical.NoProbe=true;
            auto& IdleSample=Physical.Samples[Physical.Actor[1]];
            IdleSample=Physical.Samples[Physical.Actor[0]];
            IdleSample.Older.Hip[1]+=32;IdleSample.Last.Hip[1]+=32;
        }
        const bool Probe=(Contesting || PassImpact() || (PassLab && Physical.Tick>=0 && !Physical.Securing)) && Physical.Tick<440;
        // A finished play can sit on screen indefinitely. Retire the
        // settled pair without closing the channel used by the next snap.
        if(PassLab && RepCall && Physical.Tick>=440 && !Physical.Securing)
        {
            const float Alpha=FMath::Min(1.f,Dt*4.f);
            Physical.Weight=FMath::Max(0.f,Physical.Weight-Alpha);
            Physical.OtherWeight=FMath::Max(0.f,Physical.OtherWeight-Alpha);
            if(Physical.Weight<=0 && Physical.OtherWeight<=0)
                Physical.ResetOne(Physical.Actor[0],Physical.Actor[1],true);
        }
        const bool WasHit=PassImpact();
        if (!(PassLab && RepCall && Physical.Tick>=440) && (!PassLab || PassDuel() || Probe) && !(PassLab && Backfield.fumbled && Physical.Tick<0) && (!Playable || (ContactLive && !Contest.Striking() && !Contest.Racing)))
        {
            Physical.DriveHit=Playable && !Contesting && (DuelMoves[1].PowerHit() ||
                (Physical.Tick>=0 && Physical.Tick<12 && Physical.DriveHit));
            Physical.OneStep(Game,Playable,Contesting && !Practice.loose,Defer);
            if(Physical.Contact.Pending)
            {
                auto& D=DeferredDuel;
                D.Playable=Playable;D.Contesting=Contesting;D.WasHit=WasHit;
                D.Ready=Ready;D.Dead=Dead;D.Reset=Reset;D.Huddling=Huddling;D.TrialActive=!!Trial.Frames;
                return;
            }
            if(Physical.Tick>=0)
                for(int J:Physical.Actor) if(J>=0) Physical.Recovery[J]={};
        }
        FinishPairMotion(Playable,Contesting,WasHit);
    }
    else
    {
        Physical.Step(Game,Dt,Reset || Ready,Fourth || Portrait || Lab || Game.replayLock || Game.disableResponse);
        if(Seven && Ready) Physical.ClearRecoveries();
        else if(Seven && Dt>0) Physical.AdvanceRecoveries(Game);
    }
    PosePlayers(Dt,Ready,Dead,Reset,Huddling,!!Trial.Frames);
}

void AYardHUD::FinishPairMotion(bool Playable,bool Contesting,bool WasHit)
{
    if(Contesting && !WasHit && PassImpact() && Game.passing && Practice.airborne && !Practice.loose && Practice.left(Game)>.065f)
        Backfield.flag=true;
    if(Contesting && Practice.loose && Physical.Tick==1)
        UE_LOG(LogTemp,Display,TEXT("Loose collision pair=%d/%d"),Physical.Actor[0],Physical.Actor[1]);
    if(Contesting && !WasHit && PassImpact())
        UE_LOG(LogTemp,Display,TEXT("Air collision frame=%d until=%.3f"),PassFrame,Practice.left(Game));
    Physical.Kick=Physical.Slam=false;
    // Preserve the entry pose through the first three physics blend ticks.
    if (Playable && !Contesting && Physical.Tick==3) DuelMoves[0]=DuelMoves[1]=FDuelMove{};
    if (Playable && Physical.Resumed && DefenderReady>=FPhysicalPair::PlayBalance)
        Physical.OtherWeight=1.f-FMath::SmoothStep(0.f,float(FPhysicalPair::PlayBlend),
            float(DefenderReady-FPhysicalPair::PlayBalance+1));
}

void AYardHUD::PosePlayers(float Dt,bool Ready,bool Dead,bool Reset,bool Huddling,bool TrialActive)
{
    // The deferred pair may have changed possession since its request.
    if(Physical.CpuLocal)
    {
        Physical.ProtectedUser=UserSlot();
        Physical.ProtectedOpponent=MatchNet.Active()?UserCorner:-1;
        Physical.ProtectLoose=Backfield.fumbled || (PassLab && Practice.loose);
    }
    auto& Trial=MotionTrial();
    const auto& Performance=Personality.now;
    float GloveShow=0;
    const bool Whistled=PassLab && Practice.ended && !Ready;
    static const bool DynamicMotion=FParse::Param(FCommandLine::Get(),TEXT("DynamicMotion"));
    if(!KickActive && PassLab && Dt>0 && !Ready && !Contest.Striking() && !Contest.Racing)
    {
        Traffic(Dt);
        for(int J=0;J<Yard::lineupSize();++J)if(AirMoves[J].Diving())
        {
            auto& M=AirMoves[J];
            if(Physical.Recovery[J].Active() || (Physical.Tick>=0 && (Physical.Actor[0]==J || Physical.Actor[1]==J)) || Game.m[J].down>0)
                M={};
            else if(!Game.passing)
            {
                // An unsuccessful diver must finish landing while somebody
                // else starts their return or the dead-ball runout.
                if(M.Frame>M.Windup)
                {
                    Physical.Detach(J,36);
                    Game.m[J].down=.62f;
                }
                M={};
            }
            else Gloves.diver[J].plan.lastRoot=Game.m[J].p;
        }
    }
    // Established independent recoveries no longer need launch samples.
    // Overlap their next step with skinning. The pending mask prevents
    // double submission at the end of the frame. Keep live pairs ordered.
    if(Dt>0 && !Ready && Seven && Physical.Tick>=0 && !Physical.Securing && !MatchNet.Active())
        Physical.AdvanceRecoveries(Game,true);
    using PassDrill=Yard::PassPractice;
    const float Release = PassLab ? PassDrill::Release : RushAir::ReleaseTime(Game, Fourth);
    const float ThrowTime = Game.passing ? Game.travel : 0;
    FVector FarElbows[16]{}, NearWrists[16]{}, FarWrists[16]{};
    FVector Palm[16]{}, Other[16]{}, Elbows[16]{}, Chests[16]{};
    // Replay time holds at contact while the cutaway is on screen.
    // Retiming keeps all the joint keys on one clock through the contact insert.
    const int Beat = ActionFrame();
    const float Frame = Beat < 174 ? Beat + 54.f
                      : Beat < 188 ? 228 + (Beat - 174) * 2.f
                      : Beat < 210 ? 256 + (Beat - 188) * (38.f / 22)
                      : Beat < 227 ? 294 + (Beat - 210) * 1.75f
                      // Ease the foot into contact, then keep it moving at impact speed
                      // through the last unblurred frames and the camera push.
                      : Beat < ScanStart ? 330.f - 6.25f * FMath::Pow((ScanStart - Beat) / 19.f, 4.f)
                                   : 330 + (Beat - ScanStart) * (.36f + .96f * Ease(250, 262, Beat));
    const bool After = Fourth && Dead && Game.hit >= 7;
    const bool Kick = After && Presses == 6;
    const float Up = Ease(225, 256, Frame);
    const float Wind = Kick ? Ease(294, 309, Frame) : 0;
    // Slow the last few centimetres before contact and accelerate through the recovery.
    float LegTime = Frame + 3.4f * Ease(308, 325, Frame);
    if (Frame > 329)
        LegTime = 332.4f + (Frame - 329.f) * Mix(.35f, 1.f, Ease(329, 344, Frame)) + 1.6f * Ease(330, 338, Frame);
    const float Drive = Kick ? Ease(307, 339, LegTime) : 0;
    const float Extension = Kick ? Ease(311, 342, LegTime) : 0;
    const float ResetLeg = Kick ? Ease(344, 361, LegTime) : 0;
    // Start the response on the visible touch. Hold the small deflection
    // under the scan, then let the rest of the follow-through carry it away.
    const float Deflect = .055f * Ease(234, 241, Beat);
    const float Recoil = Kick ? Mix(Deflect, 1.f, Ease(330, 343, Frame)) : 0;
    const float Settle = Kick ? Ease(345, 368, Frame) : 0;
    const float Wince = Recoil * (1 - Settle);
    // Solve the target helmet before the boots, independent of roster order.
    const int KickActor=Contest.Actors[Contest.DefenderWins?1:0], Marked=Contest.Actors[Contest.DefenderWins?0:1];
    const bool SwapSolve=Contest.Striking() && KickActor>=0 && KickActor<Marked &&
        ((Contest.Style==FDuelContest::Clothesline && !Contest.DefenderWins) ||
         (Contest.Style==FDuelContest::Classic && Contest.DefenderWins));
    for (int SlotIndex=0;SlotIndex<Yard::lineupSize();++SlotIndex)
    {
        const int I=!SwapSolve?SlotIndex:SlotIndex==KickActor?Marked:SlotIndex==Marked?KickActor:SlotIndex;
        const auto &P = Game.m[I];
        // Only solve the athletes on the field. The rest used to run the
        // entire fourteen-player rig, hand IK and pose history every tick.
        if(OneHit && !SevenPair && !TackleReview &&
           (PassLab ? !PracticeActive(I)
                    : I!=3 && I!=10))
        {
            if(Bodies[I]->IsVisible())Bodies[I]->SetVisibility(false,true);
            Movers[I].Valid=false;
            continue;
        }
#if !UE_BUILD_SHIPPING
        static const bool FarTest=FParse::Param(FCommandLine::Get(),TEXT("BenchDistant"));
        if(FarTest && PassCheck && !Ready && !Reset && Dt>0 && ((I+DrillTick)&1) && Movers[I].Valid &&
           I!=Game.carrier && I!=Game.receiver && I!=Physical.Actor[0] && I!=Physical.Actor[1] &&
           I!=Physical.Helper && !Physical.Recovery[I].Active() && Game.block[I].other<0 &&
           (P.p-Game.m[Game.carrier].p).length()>12.f)continue;
#endif
        if (LastSide != Game.side || KitIDs[I] != P.id)
            UpdateKit(I);
        auto *Body = Bodies[I];
        auto &Local = Body->BoneSpaceTransforms;
        auto Joint = [&](int Index, FQuat Delta) {
            const FQuat R = ParentBind[Index].GetRotation();
            FTransform PoseLocal = RefLocal[Index];
            PoseLocal.SetRotation((R.Inverse() * Delta * R * PoseLocal.GetRotation()).GetNormalized());
            Local[JointIndex[Index]] = PoseLocal;
        };
        auto &M = Movers[I];
        const bool Line = Yard::Scrimmage::line(I);
        const bool ScoringGesture=Whistled && Performance.locked && Performance.scorer==I;
        const bool Carry = !(ScoringGesture && Performance.prop.released) && !KickActive && !(PassLab && Practice.phase==Yard::PassPractice::Miss) && I == Game.carrier && !Game.passing && !(PassLab && Backfield.fumbled);
        const auto &ImpactPass=Game.releaseHit;
        const bool ReleasePair=!Fourth && ImpactPass.active() && (I==0 || I==ImpactPass.grip.lead);
        const bool ThrowHit=ReleasePair && I==0;
        const float Trauma=ReleasePair ? ImpactPass.force01 * Ease(-.035f,.09f,ImpactPass.elapsed) *
            (1-Ease(.22f,.61f,ImpactPass.elapsed)) : 0.f;
        const bool Swinging = I == Game.attacker && Game.swing > 0;
        const bool Punting=Swinging && Game.clash.kicking;
        const float StrikeTime=.68f-Game.swing;
        const float PuntCock=Ease(.01f,.28f,StrikeTime);
        const float PuntFire=Ease(.28f,.51f,StrikeTime);
        const float PuntRecover=Ease(.51f,.68f,StrikeTime);
        const bool Elbow = Swinging && Game.secondHit;
        const bool Vault = Carry && Game.vault > 0 && !Dead;
        const auto& CoverState=CoverFor(I);
        auto& CoverMotion=I==9?ZonePose:I==8?CornerPose:ExtraPose[I];
        const bool ShowCorner=PassLab && !Yard::Scrimmage::line(I) && CoverState.active && I==CoverState.slot;
        const bool ManualDB=PassLab && !Whistled && (ControlSeat==1 || MatchNet.Active()) && I==CoverSlot() && !Ready && !Dead;
        const bool DivingForBall=AirMoves[I].Diving();
        const bool ManualAction=ManualDB && CoverMove.Kind;
        const bool WalkingSet=Ready && (Huddling || P.v.length()>.05f);
        const bool CornerActor=!KickActive && !WalkingSet && !DivingForBall && ShowCorner && !Whistled && !Backfield.fumbled && !PassDuel() && !ManualAction && (!ManualDB || CoverState.playingBall());
        if (CornerActor) CoverMotion.tick(CoverState,Dt);
        const auto& CoverKey=CoverMotion.pose;
        const bool Receiving = !DivingForBall && Game.passing && I == Game.receiver;
        const bool LoosePlay=PassLab && ((Game.passing && Practice.airborne && Practice.loose) || Backfield.fumbled);
        const float GatherReach=PassLab && I==Backfield.recovered?Ease(0,.32f,Backfield.gather):0;
        const float ScrambleReach=LoosePlay && (Backfield.fumbled || Yard::offense(I))?Backfield.seek[I]:GatherReach;
        const bool QB = !KickActive && !DivingForBall && !Whistled && !LoosePlay && I == 0 && !Game.committed && !(PassLab && DuelMoves[0].Kind);
        const float Dir = (Yard::offense(I)) == (Game.side == 0) ? 0 : 180;
        // Body shape is part of the fitted mesh. Scale would also widen the helmet and hand targets.
        constexpr float Width=1.f;
        bool Lost = Reset || !M.Valid || (P.p - M.Last).length() > 3 || (Ready && M.Fall > .01f);
        if (Lost)
        {
            M = {};
            M.Step = FMath::Frac(.14f + I * .381966f);
            M.Last = P.p;
            M.Yaw = Dir;
            M.Set = Ready && !WalkingSet ? 1 : 0;
            M.Valid = true;
        }
        // The safety peels away from the tackle instead of vanishing behind the pile.
        const bool Clear = After && I == 7;
        const float Coast = Clear ? 1.f - Ease(151, 170, Beat) : 0.f;
        const float Speed = Clear ? 6.2f * Coast : (Dead && !Whistled) || (Ready && !WalkingSet) || P.down > 0 ? 0 : P.v.length();
        const bool Hitter = Dead && Game.hit == I && Game.m[Game.carrier].down > 0 && !Game.late;
        const auto Gap = Game.m[Game.carrier].p - P.p;
        const bool Pursuing =
            !FieldControl && (!Game.arcade || Game.replayLock || Game.engaged(I)) &&
            Yard::defense(I) && Game.phase == Yard::Live && P.down <= 0 && !Game.passing && P.contact <= 0;
        float Close = Hitter     ? 1 - Ease(.10f, .29f, Game.after)
                      : Pursuing ? 1 - Ease(1.12f, 3.6f, Gap.length())
                                 : 0;
        if ((Yard::defense(I) || (PassLab && HasPick() && Yard::offense(I))) && (FieldControl || (Game.arcade && !Game.replayLock)) && !Dead &&
            !Game.passing && !Game.engaged(I) && !P.down && !P.dodge && !P.contact)
        {
            const bool Eligible=Game.block[I].other<0 && (!FieldControl || ((!PassLab || PassDuel()) && I==Physical.Actor[1] && !DuelMoves[1].Kind && Physical.Tick<0 && !RepCall));
            const float Eta=Eligible ? Yard::wrapTime(Game.m[Game.carrier],P,PassLab && HasPick()?-1:Game.dir()) : 99.f;
            Close=Eta<=.5f ? .27f+.70f*(1-Ease(.04f,.50f,Eta)) : 0;
            // Stay tall for a jumping carrier instead of ducking under him.
            if (FieldControl && DuelMoves[0].Hurdling()) Close*=.32f;
            if (OneCheck && I==10 && DrillTick%5==0)
                UE_LOG(LogTemp,Display,TEXT("WrapCheck frame=%d eta=%.3f load=%.2f"),DrillTick,Eta,Close);
        }
        M.Drive = Damp(M.Drive, Close, 24, Dt);
        const float Dist = Clear ? Speed * 100 * Dt : (Dead && !Whistled) || Vault || P.down > 0 ? 0 : (P.p - M.Last).length() * 100;
        M.Last = P.p;
        M.Pace = Damp(M.Pace, Speed, Speed > M.Pace ? 24 : 16, Dt);
        const float Run = Ease(.2f,4.3f,M.Pace);
        const float Sprint = Ease(3.25f,8.1f,M.Pace);
        const float GaitSide=FMath::Max(M.BackStep,FMath::Abs(M.SideStep));
        const float Build=Ease(.04f,.74f,Speed-M.Pace);
        // Sustained drive through the first few plants, including re-acceleration
        // after a cut. Gait selection changes cadence, never top speed.
        const float Quickness=FMath::Clamp(.23f+.11f*((P.id*7+I*3)%6)+(Line?-.21f:Carry?.14f:0.f),0.f,1.f);
        // Rise out of the drive over the first several strides, even after
        // reaching the arcade speed cap. Braking reloads the next push-off.
        if(Dt>0)
        {
            if(Speed<1.45f || P.down>0)
                M.DriveMetres=Damp(M.DriveMetres,0,11.f,Dt);
            else
                M.DriveMetres=FMath::Min(12.f,M.DriveMetres+Dist*.01f*(1-GaitSide));
        }
        const float LaunchStride=.82f*(1-Ease(1.f,12.f,M.DriveMetres))*Ease(1.45f,4.5f,Speed);
        const float Burst=FMath::Max3(Build,M.Load,LaunchStride)*(1-GaitSide)*Run;
        const float Track=Ease(1.55f,5.4f,M.Pace);
        const float BrakeLoad=Ease(.08f,1.f,M.Pace-Speed);
        const float FullPeriod=Mix(FieldGaits::LongPeriod,FieldGaits::QuickPeriod,Quickness);
        const float FastPeriod=Mix(FullPeriod,FieldGaits::BurstPeriod,Burst);
        const float BasePeriod=Mix(Mix(1.03f,.66f,Ease(.1f,3.4f,M.Pace)),FastPeriod,Sprint);
        const unsigned int StrideSeed=unsigned(I)*11u+unsigned(P.id)*3u;
        const float Freedom=Track*(1-.78f*GaitSide);
        FieldSequence::Cursor Sequence{M.Sequence,M.SequenceCycle,M.PriorSequence,M.PriorCycle};
        auto MatchStride=[&](){
            Sequence.choose(FastPeriod,11.f+Burst*12.f,StrideSeed+M.StrideIndex);
            M.Sequence=Sequence.take;M.SequenceCycle=Sequence.cycle;
            M.PriorSequence=Sequence.previous;M.PriorCycle=Sequence.lastCycle;
        };
        if(Sequence.take<0) MatchStride();
        const float Period=Mix(BasePeriod,Sequence.period(),.85f*Sprint*Freedom);
        const float Personal=StrideDynamics::Rhythm(M.StrideIndex,M.Step,StrideSeed).LengthScale;
        const float Length=FMath::Clamp(M.Pace*100*Period*(1+.058f*float(Line)-.09f*BrakeLoad-.10f*GaitSide)
                                        *Mix(1,Personal,Freedom),85.f,443.f);
        if(Dt>0 && Dist>0)
        {
            const float Advance=M.Step+FMath::Min(Dist/Length,.16f);
            M.StrideIndex+=uint32(Advance);
            if(Advance>=1) MatchStride();
            M.Step=FMath::Frac(Advance);
        }
        const StrideDynamics::Rhythm StrideRhythm(M.StrideIndex,M.Step,StrideSeed);
        const auto RunFrame=Sequence.at(M.Step);
        M.SourceWeight=Freedom;
        M.SourceTake=Freedom>.001f?FieldSequence::Runs[Sequence.take].id:-1;
        M.SourceFrame=Freedom>.001f?FieldSequence::Runs[Sequence.take].start+FMath::RoundToInt(RunFrame.clock):-1;
        auto Cycle=[&](float U,int Leg){
            auto Cruise=BlendStride(SprintAt(U,FieldGaits::Long),SprintAt(U,FieldGaits::Quick),Quickness);
            auto C=BlendStride(Cruise,SprintAt(U,FieldGaits::Burst),Burst);
            // Proportionally shorten the airborne backswing under pads. Keep
            // the support sweep metrically matched to the distance travelled.
            const float Fold=Ease(.15f,.38f,U)*(1-Ease(.80f,.98f,U));
            C.X*=1-Fold*(.10f*float(Line)+.08f*Burst);
            C.Lift*=1+(.13f*Quickness-.15f*float(Line)-.11f*BrakeLoad);
            C.Lean+=3.f*float(Line)+2.f*float(Carry)+3.f*Burst;
            C.Shoulder*=.9f+.20f*Quickness+.08f*Burst;
            StrideRhythm.Shape(C,U,Length,Freedom*(1-.82f*Track));
            RunFrame.apply(C,Leg,U,Freedom,Burst);
            return C;
        };
        const auto Stride=Cycle(M.Step,0);
        const auto OtherStride=Cycle(FMath::Frac(M.Step+.5f),1);
        const float Wave=FMath::Cos(2*PI*(M.Step+.094f))*Run;
        const float Breath = FMath::Sin(Rhythm * 3.7f + I * 2.16f);
        M.Set = Damp(M.Set, Ready && !WalkingSet && !Portrait ? 1 : 0, 20, Dt);
        const float Lunge=PassLab && PassDuel() && !RepCall && I!=Game.carrier && Game.block[I].other<0 ?
            Ease(.0f,.14f,Backfield.lunge[I]) : 0.f;
        M.Block = Damp(M.Block, P.contact > 0 && !Dead ? 1.f : Lunge*.83f, 24, Dt);
        if (Yard::defense(I) && P.down>0 && !Dead && M.Dive>.45f) M.DiveLanding=true;
        if (!P.down && M.Fall<=.001f) M.DiveLanding=false;
        M.Dive = Damp(M.Dive, Yard::defense(I) && !Dead && (P.dodge>0 || (M.DiveLanding && P.down>0 && M.Fall<.72f)) ? 1 : 0,17,Dt);
        const float Juke =
            Carry && !Vault && !Dead ? Ease(0, .12f, P.dodge) * Ease(0, .09f, .38f - P.dodge) : 0;
        const float Air = Vault ? 1 - Game.vault / Yard::VaultSeconds : 0;
        const float Pop = Vault ? FMath::Sin(PI * Air) : 0;
        const float Plant = Vault ? Ease(.14f, .40f, Air) * (1 - Ease(.42f, .72f, Air)) : 0;
        const float WallSide = Game.launchX >= 0 ? 1 : -1;
        float Heading = M.Yaw;
        if (Ready)
            Heading = Dir;
        else if (Speed > .55f)
            Heading = Bearing(P.v);
        if (QB && !Ready && !Dead && !Game.passing && Speed < 3.8f)
            Heading = Dir + 24;
        if (I == 0 && Game.passing)
        {
            Heading = Bearing(Game.aim - Game.from);
            M.Launch = 1 - Ease(Release + .07f, Release + .34f, ThrowTime);
        }
        else
            M.Launch = Damp(M.Launch, 0, 13, Dt);
        if (Receiving && ((PassLab && Practice.chasing) || Game.duration - Game.travel < .32f))
        {
            M.CatchYaw = Bearing(Game.ball - P.p);
            M.Reach = Ease(.0f, .21f, .32f - (Game.duration - Game.travel));
        }
        else if (!Fourth && Carry && !Dead && !M.AirCatch.IsNearlyZero() && !Vault)
        {
            // Advance on the animation clock. A stopped frame holds its grasp.
            M.Reach = FMath::Max(0.f,M.Reach-Dt/RushAir::SecureTime(float(M.AirCatch.Z)));
        }
        else
            M.Reach = Damp(M.Reach, 0, Carry ? 12 : 18, Dt);
        if (ReleasePair && Yard::defense(I) && ImpactPass.elapsed<.42f)
            Heading=Bearing(ImpactPass.grip.normal*-1.f);
        if (M.Reach > .005f)
            Heading += FMath::FindDeltaAngleDegrees(Heading, M.CatchYaw) * M.Reach;
        if (Vault)
            Heading = Dir + WallSide * Mix(38, -45, Ease(.29f, .66f, Air));
        if (M.Dive>.32f && Yard::defense(I) && P.v.length()>1.f && !Dead)
            Heading=Bearing(P.v);
        else if (M.Drive > .01f && Gap.length() > .01f && (!Dead || Game.after < .06f))
            Heading += FMath::FindDeltaAngleDegrees(Heading, Bearing(Gap)) * Ease(0, .52f, M.Drive);
        const bool Striker=Game.late && !Fourth && I==Game.attacker;
        if (Striker)
        {
            Heading=Bearing(Game.m[Game.victim].p-P.p);
            // Approach across the grounded player's shoulders. Keep the supporting
            // cleat anchored through the follow-through, even as the target recoils.
            if (Game.side)
            {
                const FVector TargetNow=Crown[Game.victim];
                if (Game.clash.age<=.09f)
                {
                    const FVector Torso=TargetNow-Field(Game.m[Game.victim].p,0);
                    StrikeHeading=(Torso.Size2D()>20?Torso.Rotation().Yaw:Heading)+79.f;
                }
                if (Game.clash.blows==0 || (!Game.clash.landed && !Game.secondHit))
                    StrikeTarget=TargetNow;
                Heading=StrikeHeading;
            }
        }
        if (M.Block > .15f && !Dead)
        {
            int Opp = -1;
            float Best = 1.4f;
            for (int J=0;J<Yard::lineupSize();++J)
            {
                if(Yard::offense(I)==Yard::offense(J))continue;
                float OpponentDistance = (Game.m[J].p - P.p).length();
                if (OpponentDistance < Best && Game.m[J].contact > 0)
                {
                    Best = OpponentDistance;
                    Opp = J;
                }
            }
            if (Opp >= 0)
                Heading = Bearing(Game.m[Opp].p - P.p);
        }
#include "AirHeading.inl"
        const bool PairMode=FieldControl || SevenPair;
        const bool IsRunner=I==(PassLab?Game.carrier:Physical.Actor[0]);
        const bool DuelActor=ManualAction || Physical.Recovery[I].Active() || (PairMode && (IsRunner || ((!PassLab || PassDuel()) && I==Physical.Actor[1])));
        const bool Controlled=ManualDB || (!Whistled && FieldControl && DuelActor && (PassLab ?
            (Game.ctrl==I && !Game.passing && !Dead && (I==0 || Practice.since>.32f)) :
            (ControlSeat==2 || ControlSeat==(!IsRunner))));
        const FDuelMove NoMove{};
        const auto& Skill=DivingForBall ? AirMoves[I] : ManualAction ? CoverMove : DuelActor && (IsRunner || I==Physical.Actor[1]) ? DuelMoves[!IsRunner] : NoMove;
        // Let forward diagonals open into a sprint. Pure lateral input
        // shuffles, and rear input backpedals without spinning the torso.
        const float HomeYaw=Controlled && ControlSeat!=2 ? ViewYaw : Dir;
        const auto ViewForward=Controlled ? ViewToField({0,1}) : Yard::V{0,1};
        const float ForwardSpeed=ControlSeat==2 ? P.v.y*(!IsRunner?-1.f:1.f) : P.v.x*ViewForward.x+P.v.y*ViewForward.y;
        if (Skill.Kind || (Controlled && ForwardSpeed<=Speed*.50f && FieldView()!=FieldViews::Broadcast)) Heading=HomeYaw;
        if (Skill.Hurdling() || Skill.Driving()) Heading=Bearing(Skill.Axis);
        if (Skill.Spinning())
        {
            const float ExitYaw=ForwardSpeed>Speed*.5f ? Bearing(P.v) : HomeYaw;
            Heading=Skill.EntryYaw+FMath::FindDeltaAngleDegrees(Skill.EntryYaw,ExitYaw)*Ease(.62f,1.f,Skill.SpinPhase());
        }
        if (Skill.Diving())
        {
            const float Pivot=Ease(0,Skill.Windup,float(Skill.Frame))*(1-Skill.Rise());
            const float Start=Skill.EntryYaw+FMath::FindDeltaAngleDegrees(Skill.EntryYaw,HomeYaw)*Skill.Rise();
            Heading=Start+FMath::FindDeltaAngleDegrees(Start,Bearing(Skill.Axis))*Pivot;
        }
        const FSignaturePose Special(Contest,I);
        const bool StrikePose=DuelActor && Contest.Striking();
        const bool Slamming=DuelActor && Contest.SlamWon() &&
            Contest.Beat<=FDuelContest::Release+(IsRunner?18:0);
        if (StrikePose || Slamming) Heading=Bearing(Contest.Line*(!IsRunner?-1.f:1.f));
        const int TrackID=PassLab && I==Game.receiver ? Practice.receiverTrack() : -1;
        const float WindowAge=Game.passing ? -Practice.left(Game) : Practice.since;
        const auto Technique=RushCatch::SampleReceiver(TrackID,WindowAge,Practice.phase==PassDrill::Miss);
        // Use one observed delivery through release. Do not switch source
        // just because a pass changes from a tap to a held bullet.
        const auto Delivery=AirQB && Game.passing ?
            RushFilm::at(6+int((unsigned(Game.serial)+unsigned(P.id))%4u),ThrowTime-Release) :
            RushFilm::Sample{};
        const float DeliveryMix=Delivery.weight*M.Launch*Ease(0.f,.11f,ThrowTime)*(1-Trauma);
        const auto& CatchPose=Technique.pose;
        // A running receiver has to open his plant foot as the ball comes
        // over his shoulder. Reserve full turns for a real gather window.
        const float PivotBack=TrackID>=0 && Practice.window.sector==4 ?
            Ease(.185f,.325f,Practice.preparation)*Ease(-.38f,-.095f,WindowAge)*
            (1-Ease(.03f,.24f,WindowAge)) : 0.f;
        const bool WindowCatch=TrackID>=0;
        const float JumpTime=WindowCatch ? FMath::Sqrt(2*Practice.jump/9.81f) : 0;
        const float Elevation=JumpTime>0 ? FMath::Max(0.f,Practice.jump-4.905f*WindowAge*WindowAge) : 0.f;
        if (PassLab && I==Game.receiver && Practice.airborne && AirLive && (Receiving || Carry) && M.Reach>.001f)
        {
            // The pelvis only partially opens. Preserve the running line and
            // let the ribs and neck finish the turn toward the near shoulder.
            const float Lane=Speed>.55f ? Bearing(P.v) : Bearing(Practice.approach);
            const float Arc=FMath::FindDeltaAngleDegrees(Lane,Bearing(Practice.approach));
            const float Open=TrackID>=0 ? FMath::Max(PivotBack,Technique.turn) :
                Receiving ? 1-Ease(.08f,.45f,Practice.left(Game)) : M.Reach;
            const auto& Window=Practice.window;
            // Keep the chosen side through a full reversal, but account for
            // how far the feet have already turned on the braking step.
            const float Pivot=FMath::Abs(Arc)>157.f && FMath::Abs(Window.turn)>150.f ?
                FMath::CopySign(FMath::Abs(Arc),Window.turn) : Arc;
            const float HipOpen=FMath::Min(.91f,Window.open+.13f*Practice.read.trailing);
            Heading=Lane+FMath::Clamp(Pivot*HipOpen,-138.f,138.f)*Open;
            M.CatchYaw=Bearing(Practice.approach);
        }
        const bool DiveCatch=PassLab && I==(Game.passing?Game.receiver:Game.carrier) && Practice.landsDown();
        if (DiveCatch && Practice.airborne && !Skill.Diving())
        {
            const float Age=Game.passing ? -Practice.left(Game) : Practice.since;
            const float Launch=Practice.diveStart>0 && Game.passing ?
                Ease(Practice.diveStart,Practice.diveStart+.085f,Game.travel) : 1.f;
            M.Dive=Launch*Ease(-.25f,.13f,Age)*(1-Ease(.15f,.50f,Age));
        }
        if(!DivingForBall && LoosePlay && ScrambleReach>.04f)Heading=Bearing(Backfield.intercept[I]-P.p);
        if(CornerActor && CoverState.face.length()>.1f) Heading=Bearing(CoverState.face);
        if(PassLab && I==Game.receiver && Receiving && Speed>2.f && !Skill.Kind)
        {
            const float TravelYaw=Bearing(P.v);
            const float LimitTurn=FMath::Lerp(79.f+Practice.read.trailing*36.f*
                (1-Ease(2.f,5.f,Speed)),136.f,PivotBack);
            Heading=TravelYaw+FMath::Clamp(FMath::FindDeltaAngleDegrees(TravelYaw,Heading),-LimitTurn,LimitTurn);
        }
        if(PassLab && Game.block[I].other>=0)
            Heading=Bearing(Game.m[Game.block[I].other].p-P.p);
        else if(Lunge>0 && Backfield.escortTarget[I]>=0)
            Heading=Bearing(Game.m[Backfield.escortTarget[I]].p-P.p);
        // On defense and returns, the stick owns facing. Neutral keeps the
        // last heading instead of turning the defender toward the camera.
        if(PassLab && GameFlow && !Whistled && !Ready && !WalkingSet && !Huddling &&
           (ManualDB || ((PlayCorner || HasPick()) && I==UserSlot())) && !Skill.Kind && !DivingForBall &&
           !StrikePose && !Slamming && !CornerActor && Game.block[I].other<0 && !LoosePlay)
            Heading=Speed>.18f?Bearing(P.v):M.Yaw;
        if(Special.Weight>0) Heading=Bearing(Special.Face);
        if(Huddling && CallingPlay)
        {
            const Yard::V Toward=HuddleCenter[int(Yard::defense(I))]-P.p;
            if(Toward.length()>.03f) Heading=Bearing(Toward);
            if(Lost) M.Yaw=Heading;
        }
        else if(WalkingSet) Heading=Speed>.08f ? Bearing(P.v) : Dir;
        const auto BootPose=KickActive?Yard::KickMotion::sample(Kicks,Game,I):Yard::KickMotion::Pose{};
        if(KickActive)
        {
            Heading=Speed>.2f ? Bearing(P.v) : Yard::offense(I)?0.f:180.f;
            if(I==Kicks.kicker && BootPose.body>0)Heading=Bearing(Kicks.axis());
            if(I==Kicks.holder && Kicks.goal() && BootPose.body>.5f)Heading=-74;
            if(I==Kicks.returner && Kicks.stage==Yard::SpecialTeams::Flight && (Game.ball-P.p).length()<4)
                Heading=Bearing(Kicks.velocity*(-1.f));
            if(Lost)M.Yaw=Heading;
        }
        const auto& RoleCue=Performance.cast[I];
        const bool Joining=Whistled && RoleCue.role>=0 && !Physical.Recovery[I].Active() &&
                           P.down<=0 && M.Fall<.03f && !Skill.Kind;
        if(Joining)
        {
            const auto Face=RoleCue.role?Performance.anchor-P.p:Performance.axis;
            Heading=Bearing(Speed>1.22f?P.v:Face);
            if(Lost)M.Yaw=Heading;
        }
        float Turn = FMath::FindDeltaAngleDegrees(M.Yaw, Heading);
        float Limit = (M.Drive > .18f || Swinging || (I == 0 && Game.passing) ? 1250.f : 790.f) * Dt;
        if(Joining) Limit=Dt*(Speed>1.22f?328.f:238.f);
        M.Yaw = FRotator::NormalizeAxis(M.Yaw + FMath::Clamp(Turn, -Limit, Limit));
        if (OneCheck && Controlled && DrillTick%10==0)
            UE_LOG(LogTemp,Display,TEXT("DuelFacing frame=%d actor=%d yaw=%.2f"),DrillTick,I,M.Yaw);
        M.Cut = Damp(M.Cut, FMath::Clamp(Turn / 55, -1.f, 1.f) * Run, 13, Dt);
        bool Down = !Physical.Recovery[I].Active() && P.down > 0 && !Swinging && !(Game.late && I == Game.attacker);
        if (DiveCatch && !Game.passing && Practice.since>.02f && !Skill.Diving() && Practice.since<.65f) Down=true;
        const bool PadFall = Carry && Dead && !Fourth && !Game.late && Game.collision.confirmed;
        const bool Unresponsive = PadFall && Game.collision.outCold();
        const float BraceLoss = PadFall && !Game.treated ?
            FMath::Clamp((72.f-Game.collision.awareness)/52.f,0.f,1.f) : 0.f;
        const bool CanRise = Game.injury==0 || I!=Game.patient || Game.treated ||
                             (PadFall && Game.injury==1);
        if (!Fourth && Dead && Down && !Game.late && CanRise &&
            Game.after > (Yard::defense(I) ? 1.06f : 1.31f + BraceLoss*1.78f))
            Down = false;
        const auto &Reaction=Game.response[I];
        const bool PhysicalHit=!Fourth && !Game.replayLock && !Game.late && Game.wrap.lead>=7 &&
            (Carry || I==Game.wrap.lead || I==Game.wrap.help) && !Game.wrap.stopped;
        const float FallSpeedScale=PhysicalHit ? FMath::Clamp(.76f+.026f*Game.wrap.hitSpeed+
            .16f*Game.wrap.lostSupport+(I==Game.wrap.help ? .13f : 0.f),.82f,1.46f) : 1.f;
        const float FallRate = (Yard::defense(I) ? 3.14f : 2.68f)*FallSpeedScale*(1.f+.17f*BraceLoss);
        M.Rise = !Down && M.Fall>.001f ? 1 : 0;
        if(Down || !M.Rise) M.RiseDepth=0;
        else if(M.RiseDepth==0) M.RiseDepth=M.Fall;
        // A brush should release quickly. A full fall needs room to roll,
        // find the ground with a hand and load one knee before the drive up.
        const float RiseRate=Fourth || Swinging ? 5.4f : PassLab ?
            Mix(2.75f,1.08f,Ease(.26f,.9f,M.RiseDepth)*(1-Ease(.55f,2.6f,Speed))) : 2.75f;
        M.Fall = FMath::Clamp(M.Fall + Dt * (Down ? FallRate : -RiseRate), 0.f, 1.f);
        const float Fall = Ease(0, 1, M.Fall);
        const float Crash = FMath::Sin(PI * M.Fall);
        const float Strike = Swinging ? 1 - Game.swing / .58f : 0;
        M.Strike = Damp(M.Strike, Swinging ? 1 : 0, 24, Dt);
        const float Smash = Ease(.30f, .60f, Strike) * (1 - Ease(.68f, 1, Strike));
        const float Pocket = QB && !Portrait ? (1 - M.Launch) * (1 - Run) * (1 - Fall) : 0;
        const float Stance = Line ? 1 : .37f;
        float Lean = -4 - Stance * 39 * M.Set - Run * (9 + Sprint * 6) - M.Block * 22 - Juke * 16 - 6 * Pop +
                     M.Reach * 12;
        Lean -= M.Drive * 24;
        const float FreeRun = Track * (1 - M.Drive) * (1 - M.Reach) * (1 - M.Block) *
            (1 - M.Dive) * (1 - M.Launch) * (1 - M.Set) * (1 - Pop);
        Lean = Mix(Lean, -Stride.Lean - Juke*16 - 6*FMath::Max(0.f,Speed-M.Pace)/5.f, FreeRun);
        Lean-=Lunge*17.f;
        if(PassLab && Backfield.afterWhistle>0 && !Carry && !Down)
            Lean+=FMath::Min(8.f,Speed*1.6f)*(1-Ease(.25f,.85f,Backfield.afterWhistle));
        float Twist = Wave * Mix(-6,-14,FreeRun)*(Carry?.68f:1.f)*(1-.56f*GaitSide) + M.Block * Breath * 4 + M.Drive * 13;
        float Roll = M.Cut * 15 + Wave * 2 + WallSide * Pop * (-28) + Juke * (P.v.x > 0 ? 14 : -14);
        if (Fourth && I == 6 && !Dead && Carry)
        {
            const float Strain = Ease(FourthPace::Wrap - 2, FourthPace::Wrap + 4, Reel) *
                                 (1 - Ease(FourthPace::Escape, FourthPace::Escape + 7, Reel));
            Lean -= 19 * Strain;
            Roll += 12 * Strain;
            Twist += Strain * 18 * FMath::Sin(Reel * .52f);
        }
        if (I == 0 && Game.passing)
        {
            const float Fire = Ease(.38f * Release, Release + .07f, ThrowTime);
            Twist += M.Launch * Mix(42 * Ease(0, Release * .42f, ThrowTime), -38, Fire);
            Lean += M.Launch * Mix(12 * Ease(0, Release * .42f, ThrowTime), -21, Fire);
        }
        float High = 97 + Breath * .8f - M.Set * (Line ? 23 : 6) - M.Block * 10;
        High = Mix(High, 96 - 5 * FMath::Cos(4 * PI * (M.Step - .094f)), Run);
        High = Mix(High, Stride.Hip - FMath::Abs(M.Cut)*4, FreeRun);
        // Independent capture from a runner in pads. Preserve the long
        // multi-stride timing of the legs and layer only the load of the ball.
        const auto InPads=(M.StrideIndex%2==0) ? PadFilm::at(PadFilm::RunA,M.Step) : PadFilm::at(PadFilm::RunB,M.Step);
        const float CarryDrive=Carry && !Whistled ? FMath::Clamp(FreeRun*(1-M.Protect*.48f),0.f,1.f):0.f;
        Lean-=CarryDrive*.36f*InPads.bend;
        Roll+=CarryDrive*.47f*InPads.bank;
        Twist+=CarryDrive*.42f*InPads.shoulders;
        const auto& Tie=Game.block[I];
        if(Tie.other>=0 && !Down && M.Block>.001f)
        {
            const float LoadTime=FMath::Min(1.f,Tie.age/.52f);
            const auto Press=PadFilm::at(PadFilm::Drive,LoadTime);
            const float PushWeight=M.Block*(1-Fall);
            const float OutsideForce=FMath::Clamp(Tie.lateral,-1.f,1.f);
            Lean=Mix(Lean,-Press.bend,.48f*PushWeight);
            High-=FMath::Clamp((Press.knee-64)*.21f,0.f,6.f)*PushWeight;
            Roll+=FMath::Clamp(Press.bank,-13.f,13.f)*PushWeight*OutsideForce;
            Twist+=Press.shoulders*PushWeight*(I>Tie.other?-.65f:.65f);
        }
        High += Pop * 71 - Plant * 24 - Juke * 17 + M.Reach * 13 - M.Drive * 17;
        Lean = Mix(Lean, -68, M.Dive);
        High -= M.Dive * 42;
        // The runner folds onto one hip. The defender drives through and lands chest first.
        bool Forward = DiveCatch || (Yard::defense(I) && (!(P.down > 0 && !Dead) || M.DiveLanding));
        if (PhysicalHit && Carry) Forward=Game.wrap.fallForward>.10f;
        if (ThrowHit) Forward=ImpactPass.axial<-.3f;
        else if (ReleasePair && ImpactPass.falling) Forward=true;
        if(Down) M.RiseProne=Forward;
        else if(PassLab && M.Rise>0) Forward=M.RiseProne;
        const float FallBank=PhysicalHit ? Game.wrap.fallSide*(Carry ? 1.f : -.48f) : 0.f;
        Lean = Mix(Lean, Forward ? -86 : 83, Fall) - Crash * 18;
        if (ThrowHit) Lean+=Trauma*(1-Fall)*ImpactPass.axial*19;
        Twist = Mix(Twist, Forward ? 10 : -13, Fall);
        Roll = Mix(Roll, (Forward ? 10 : -26)+FallBank*31, Fall)+Crash*FallBank*22;
        Twist += (Fall*23 + Crash*13)*FallBank;
        High = Mix(High, Forward ? 23 : 21, Fall) - Crash * 6;
        if (Game.clash.wind>0 && Game.clash.actor==I)
        {
            const float Dip=Ease(0,.16f,.46f-Game.clash.wind)*Ease(0,.12f,Game.clash.wind);
            Lean-=Dip*26; Roll+=Dip*17; Twist-=Dip*23; High-=Dip*14;
        }
        if (Punting)
        {
            Lean=-7-18*PuntCock+37*PuntFire-16*PuntRecover;
            Twist=22*PuntCock-46*PuntFire+24*PuntRecover;
            High=88-8*PuntCock+7*PuntFire;
            Roll=12*PuntCock-6*PuntFire;
        }
        else if (Swinging || M.Strike > .01f)
        {
            Lean = Mix(Lean, Elbow ? -20 - 54 * Smash : -16 - 48 * Smash, M.Strike);
            High = Mix(High, Elbow ? 91 - 43 * Smash : 84 - 14 * Smash, M.Strike);
            Twist = Mix(Twist, Elbow ? -37 + 68 * Smash : 24 - 49 * Smash, M.Strike);
        }
        if (!GameFlow && Dead && Game.call == Yard::Touchdown && Carry)
        {
            High += FMath::Max(0.f, FMath::Sin(Game.after * 10)) * 16 * (1 - Ease(.5f, 1.3f, Game.after));
        }
        if (Game.late && I == Game.victim && Game.swing > 0)
        {
            float Flinch = Ease(0,.19f,Game.clash.shock)*Ease(0,.085f,.24f-Game.clash.shock);
            Roll += Flinch * 24;
            High += Flinch * 10;
        }
        const bool Kicker = After && I == Game.hit;
        const bool Runner = After && Carry;
        const float GetUp = Kicker ? Up : 0;
        const float Brace = Runner ? Ease(212, 230, Frame) : 0;
        if (Kicker)
        {
            M.Yaw = -90 - 75 * Ease(205, 216, Frame) * (1 - Ease(220, 246, Frame));
            Lean = Mix(Lean, -13 + 4 * Breath - 27 * Wind + 50 * Drive - 28 * ResetLeg, Up);
            Roll = Mix(Roll, -6 - 10 * Drive + 12 * ResetLeg, Up);
            Twist = Mix(Twist, 4 + 25 * Wind - 53 * Drive + 21 * ResetLeg, Up);
            High = Mix(High + 14 * Crash, 92 - 7 * Wind + 7 * Drive + Breath, Up);
        }
        if (Runner)
        {
            M.Yaw = 0;
            Lean = Mix(Lean, 70 + 19 * Recoil - 4 * Settle, Brace);
            Roll = Mix(Roll, -10 + 33 * Recoil, Brace);
            Twist = Mix(Twist, 3 + 24 * Recoil - 9 * Settle, Brace);
            High = Mix(High, 22 + 7 * Wince, Brace);
        }
#include "AirBody.inl"
        if(DeliveryMix>0)
        {
            // Keep the live throwing target, restore the captured hips,
            // shoulder slope and changing weight over the plant foot.
            High+=DeliveryMix*.42f*Delivery.load;
            Twist+=DeliveryMix*.49f*Delivery.sway;
            Roll+=DeliveryMix*.55f*Delivery.bank;
        }
        if (CatchPose.Weight>0)
        {
            const float W=CatchPose.Weight;
            // Takeoff, apex and return to turf share one trajectory.
            // Suppress measured vertical jitter during glove closure.
            const float Crouch=JumpTime>0 ? Ease(-JumpTime-.13f,-JumpTime,WindowAge)*
                (1-Ease(-JumpTime,-JumpTime+.09f,WindowAge)) : 0.f;
            High+=100*Elevation-6*Crouch+Technique.load*(1-Ease(-.08f,-.01f,WindowAge)+Ease(.02f,.16f,WindowAge));
            Lean=Mix(Lean,-CatchPose.V[1],.54f*W);
            Twist+=W*CatchPose.V[2]*.35f;
            Roll+=W*CatchPose.V[3]*.6f;
        }
#include "ContactPose.inl"
        if (ThrowHit)
        {
            // Preserve the lane for the wrist. The pads rotate away from the
            // defender, with independent hip drop and off-arm protection.
            Roll-=ImpactPass.lateral*(32*Trauma+19*Crash);
            Twist+=ImpactPass.lateral*(21*Trauma+13*Crash);
            High-=Trauma*(1-Fall)*13;
        }
#include "Locomotion.inl"
#include "AfterPlay.inl"
        // Subtract the unperturbed pose in training. Blend that residual in
        // the original hit frame, not the defender's changing pursuit frame.
        const float BodyLoad = !Fourth && !Portrait && !Ready && Reaction.age<.8f ?
            (1-Ease(.09f,.77f,Fall))*(1-Ease(.54f,.80f,Reaction.age)) : 0.f;
        const float PadAngle=BodyLoad>0 ?
            FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(M.Yaw,Bearing(Reaction.heading))) : 0.f;
        const float Fx=BodyLoad*FMath::Cos(PadAngle), Fy=BodyLoad*FMath::Sin(PadAngle);
        const auto &Offsets=Reaction.cm;
        const float PadForward=Fx*Offsets[0]-Fy*Offsets[1];
        const float PadRight=Fy*Offsets[0]+Fx*Offsets[1];
        Lean-=FMath::Clamp(PadForward*1.11f,-19.f,19.f);
        Roll+=FMath::Clamp(PadRight*1.16f,-22.f,22.f);
        High+=FMath::Clamp(BodyLoad*Offsets[2],-14.f,5.f);
        Twist+=PadRight*.56f;
        // A glancing blow carries through the next steps even when the
        // original obstacle is gone. The live physics pose takes precedence.
        const auto& Footing=Backfield.stability[I];
        const float Rebalance=PassLab && !Ready && !Whistled && !KickActive ?
            (1-Fall)*(1-M.Dive)*(1-FMath::Clamp(Physical.Recovery[I].Weight,0.f,1.f)):0.f;
        const float Relief=Rebalance*Footing.load;
        const float HeadingRad=FMath::DegreesToRadians(M.Yaw);
        const float Tip=Rebalance*(Footing.lean.x*FMath::Cos(HeadingRad)-Footing.lean.y*FMath::Sin(HeadingRad));
        Roll+=Tip*21.f;
        Lean-=Rebalance*(Footing.lean.x*FMath::Sin(HeadingRad)+Footing.lean.y*FMath::Cos(HeadingRad))*16.f;
        High-=Relief*10.f;
        Twist-=Tip*13.f;
        // Keep a little of the learned shoulder/neck response through the
        // descent. Settle before ground contact so it cannot pry the body up.
        const float PadBlend = !Fourth && !Ready && !Portrait && !Game.late ?
            (1-Ease(.24f,.98f,Fall))*(1-Ease(.50f,.79f,Reaction.age)) : 0.f;
        const auto &HitCM = Reaction.extra;
        const float NeckPitch = -PadBlend*FMath::Clamp(HitCM[2]*2.1f,-14.f,14.f);
        const float NeckRoll = PadBlend*FMath::Clamp(HitCM[3]*2.2f,-15.f,15.f);
        Twist += PadBlend*FMath::Clamp(HitCM[7]*1.06f,-15.f,15.f);
        Roll += Crash*BraceLoss*(FallBank<0 ? -9.f : 9.f);
#include "AgilityPose.inl"
        const float BeatT=Contest.Phase();
        const float KickLoad=StrikePose && Contest.Style==FDuelContest::Classic && !IsRunner && Contest.DefenderWins ? Ease(0,.17f,BeatT) : 0;
        const float Extend=Contest.DefenderWins ? Ease(.53f,1,BeatT) : 0;
        if (KickLoad)
        {
            High=Mix(High,Contest.KickHeight(),KickLoad);
            Lean=Mix(Lean,Contest.KickSample(3),KickLoad);
        }
        const float Slam=Slamming ? Contest.Stage(0,9)*(1-Contest.Stage(FDuelContest::Release+3,FDuelContest::Release+18)) : 0;
        const float CatchLoad=Slam ? Contest.Stage(3,11) : 0;
        const float DriveDown=Slam ? Contest.DriveDown() : 0;
        const float Sidestep=Slam ? Contest.Stage(2,8)*(1-Contest.Stage(9,20)) : 0;
        if (Slam)
        {
            const bool Base=IsRunner;
            const float Seat=Base ? 83-14*CatchLoad-19*DriveDown : Contest.BeltHeight();
            High=Mix(High,Seat,Slam);
            Lean=Mix(Lean,Base ? -25-15*CatchLoad-24*DriveDown : 5+14*Sidestep+82*DriveDown,Slam);
            Twist=Mix(Twist,(Base?-13:19)*Sidestep,Slam);
            Roll=Mix(Roll,(Base?12:-15)*Sidestep,Slam);
        }
        RushAdapt::Reach ReachCue;
        if ((WindowCatch || DiveCatch) && AirReach>0)
        {
            // Square the pads to the anticipated reach, leaving the feet
            // free to run through the catch.
            const float TargetTime=FMath::Max(0.f,Practice.left(Game));
            const auto Future=Practice.handTravel(Game,TargetTime);
            const auto Reach=Receiving ? (TargetTime>0?Practice.meet:Game.ball)-Future-P.p : Practice.approach;
            if (Reach.length()>.06f)
            {
                const float Need=FMath::FindDeltaAngleDegrees(M.Yaw,Bearing(Reach));
                const auto& Win=Practice.window;
                const float Protect=AirReach*(1-Ease(.015f,.22f,WindowAge));
                // A diving receiver stays airborne through a high catch.
                // Delay the hip drop until the hands have met the pass.
                const float FloatCm=DiveCatch ? 32.f*Win.high*M.Dive : 0.f;
                High+=(FloatCm-Win.load)*Protect;
                Lean=Mix(Lean,-5.f+9.f*Ease(0.f,.21f,Elevation)-Win.low*42.f,AirReach);
                Roll=Mix(Roll,-.08f*Need+Win.bank,AirReach);
                Twist=Mix(Twist,FMath::Clamp(Need,-59.f,59.f),AirReach);
                if(DynamicMotion && WindowCatch && !Hurt && !OnPads && !TiedUp && !Skill.Kind &&
                   !PhysicalHit && (Receiving || Carry) && !Whistled)
                {
                    // Keep the last predicted distance through the tuck.
                    if(Receiving) M.ReachDistance=100*Reach.length();
                    ReachCue=RushAdapt::Reach::predict(WindowAge,M.ReachDistance,Win.lateral,Win.low,Win.high);
                }
            }
        }
        if(WindowCatch && Practice.grid<0 && !DivingForBall && !Hurt)
        {
            const auto& ReadBall=Practice.read;
            const float Collect=Ease(-.25f,-.03f,WindowAge)*(1-Ease(.04f,.28f,WindowAge));
            const float BraceTime=WindowAge-JumpTime;
            const float SettleLeg=Ease(-.06f,.05f,BraceTime)*(1-Ease(.06f,.31f,BraceTime));
            const float Sink=ReadBall.trailing*4.f+ReadBall.pressure*4.f+Practice.jump*18.f;
            // Absorb the drop on the lead leg. An outside toe-tap leans
            // over the stripe with the trailing knee lifted toward the field.
            High-=Sink*SettleLeg;
            Roll-=ReadBall.boundary*ReadBall.side*Collect*7.f;
            Lean-=ReadBall.pressure*Collect*3.f;
        }
        if(TrackID>=0 && Practice.read.pressure>.01f && WindowAge>-.55f && WindowAge<.49f)
        {
            // Time a contested reception by arrival. Keep the actual
            // ball and physical takeover authoritative for the hands.
            const float W=Practice.read.pressure*Ease(-.55f,-.14f,WindowAge)*(1-Ease(.06f,.49f,WindowAge));
            const auto CrowdPose=PadFilm::at(PadFilm::Reach,(WindowAge+.67f)*.9375f);
            Roll+=W*Practice.side*CrowdPose.bank*.52f;
            Twist+=W*Practice.side*CrowdPose.shoulders*.61f;
            High-=W*FMath::Clamp((CrowdPose.knee-39.f)*.24f,0.f,7.f);
        }
        if(CornerActor)
        {
            const float Watch=CoverState.playingBall()?CoverState.wave:0.f;
            High+=100*CoverState.leap-CoverKey.load-9*Contend;
            Lean=Mix(Lean,CoverKey.pitch,.64f+.34f*Watch);
            Twist=Mix(Twist,CoverKey.yaw*CoverMotion.side,.84f);
            Roll=Mix(Roll,CoverKey.bank*CoverMotion.side,.72f);
        }
        // Attack low passes with the whole stance. Plant one foot, drop
        // the other knee, drive the chest out, or spring to a high rebound.
        const float RecoveryReach=LoosePlay && CornerActor?CoverState.wave:ScrambleReach;
        const float ReachHeight=LoosePlay && CornerActor?CoverState.meetZ:
            ScrambleReach>0?Backfield.reachZ[I]:1.5f;
        const float Scoop=RecoveryReach*(1-Ease(.45f,1.26f,ReachHeight));
        if(RecoveryReach>0)
        {
            High=Mix(High,36+22*ReachHeight,Scoop);
            Lean=Mix(Lean,-58.f,Scoop);
            Roll=Mix(Roll,Practice.side*11,Scoop);
            if(!CornerActor)High+=ScrambleReach*FMath::Clamp((ReachHeight-1.78f)*87,0.f,43.f);
        }
        if(PassLab && (Receiving || CornerActor || ScrambleReach>.01f) && Practice.grid<0)
        {
            M.CatchTwist=FMath::FInterpConstantTo(M.CatchTwist,FMath::Clamp(Twist,-48.f,48.f),Dt,485.f);
            Twist=M.CatchTwist;
        }
        else M.CatchTwist=FMath::Clamp(Twist,-48.f,48.f);
        if(ReachCue.drive>0)
        {
            // The shoulders already turn into the pass. Resolve the remaining
            // tilt in that frame, keeping the hips on the route.
            const float Angle=FMath::DegreesToRadians(
                FMath::FindDeltaAngleDegrees(M.Yaw+Twist,Bearing(Practice.approach)));
            Lean-=ReachCue.drive*FMath::Cos(Angle);
            Roll+=ReachCue.drive*FMath::Sin(Angle);
        }
#include "RunnerExpression.inl"
        // A side view resolves changing shoulder width and helmet travel.
        // Small rotation limits protect against foreshortening on the far side.
        const float FilmDrive=Freedom*ArmDrive*(1-Open)*(1-AccentMix);
        const float RunWarp=DynamicMotion && !KickActive && !TrialActive && !PhysicalHit ?
            FilmDrive*Sprint*(1-Brake)*(1-Ease(.05f,.55f,CutLoad)) : 0.f;
        Lean-=RunWarp*(4+3*Burst);
        Twist=Mix(Twist,FMath::Clamp(.81f*RunFrame.v[2],-23.f,23.f),FilmDrive*.46f);
        Roll+=FilmDrive*FMath::Clamp(RunFrame.v[4]*.54f,-5.f,5.f);
        GazePitch-=FilmDrive*FMath::Clamp(RunFrame.v[1]*.39f,-7.f,7.f);
        GazePitch-=BreakForm.weight*FMath::Clamp(BreakForm.v[3]*.28f,-9.f,9.f);
        if(BootPose.body>0)
        {
            Lean=Mix(Lean,BootPose.lean,BootPose.body);
            Twist=Mix(Twist,BootPose.twist,BootPose.body);
            Roll=Mix(Roll,BootPose.roll,BootPose.body);
            High=Mix(High,BootPose.hip,BootPose.body);
            GazePitch=Mix(GazePitch,BootPose.gaze,BootPose.body);
        }
        if(WindowCatch && Receiving && Practice.grid<0 && !Hurt && !DivingForBall)
        {
            const auto Sight=Game.ball-P.p;
            const float TrackBall=1-Ease(.17f,.62f,Practice.left(Game));
            const float EyeYaw=FMath::FindDeltaAngleDegrees(M.Yaw+Twist*.26f,Bearing(Sight));
            const float EyePitch=FMath::RadiansToDegrees(FMath::Atan2(Game.z-1.69f-Elevation,FMath::Max(.36f,Sight.length())));
            GazeYaw=Mix(GazeYaw,FMath::Clamp(EyeYaw,-48.f,48.f),TrackBall);
            GazePitch=Mix(GazePitch,FMath::Clamp(EyePitch,-24.f,29.f),TrackBall);
        }
        if(Special.Weight>0)
        {
            Lean=Mix(Lean,Special.Pitch,Special.Weight);
            Roll=Mix(Roll,Special.Bank,Special.Weight);
            High=Mix(High,Special.Height,Special.Weight);
            Twist=Mix(Twist,Special.Turn,Special.Weight);
        }
        FQuat Root = FRotator(Lean, M.Yaw + Twist + SpinYaw, Roll).Quaternion();
        const FQuat Facing = FRotator(0, M.Yaw + SpinYaw, 0).Quaternion();
        // Move the pads independently from the pelvis. Spread flexion
        // across the lumbar and chest links without changing net chest pitch.
        const float Upright = (1-Special.Weight)*(1-Flat)*(1-Fall)*(1-M.Dive)*(After ? 0.f : 1.f);
        const float HipLead=ArmDrive*Upright*Freedom*Wave*(4.f+1.4f*StrideRhythm.Effort)+FilmDrive*FMath::Clamp(.5f*RunFrame.v[3],-6.f,6.f);
        const FQuat Belt = FRotator(-Lean*.66f*Upright, -Twist*.88f*Upright+HipLead, -Roll*.5f*Upright).Quaternion();
        const auto Lumbar = FRotator(Lean*.36f*Upright, Twist*.44f*Upright, Roll*.25f*Upright).Quaternion();
        Joint(12,Belt);
        Joint(13,Lumbar);
        Joint(14,(Belt*Lumbar).Inverse());
        const FQuat Neck = FRotator(-Lean*.36f*Upright,-Twist*.31f*Upright,-Roll*.25f*Upright).Quaternion();
        Joint(15,Neck);
        const FQuat ToBody = (Root*Belt).Inverse() * Facing;
        const FVector Hip(0, 0, 102);
        const bool Hide = (OneHit && (PassLab ? !PracticeActive(I) : (I!=3 && I!=10))) ||
            (Portrait && I != Subject) || (!PassLab && !Fourth && Dead && Game.hit >= 7 && Game.after > .16f && I != Game.hit &&
                                           I != Game.carrier && I != Game.wrap.help && (P.p - Game.ball).length() < 5.25f);
        if (Body->IsVisible() == Hide)
            Body->SetVisibility(!Hide, true);
        const FTransform BeforePivot=Body->GetComponentTransform();
        Body->SetWorldScale3D(FVector(Width, Width, 1));
        // Pose drops already fold the supporting leg. Keep them out of the
        // ordinary locomotion knee solver and let the sole constraints finish.
        FVector Center = Field(P.p, High);
        Center+=Facing.RotateVector(FVector(Accent.forward,Accent.side,Accent.height))*AccentMix;
        if (Clear)
        {
            float Progress = FMath::Clamp((Beat - 150.f) / 20.f, 0.f, 1.f);
            Center += FVector(-46, 215, 0) * (Progress * (2 - Progress));
        }
        if (Hitter && Game.wrap.lead < 0)
        {
            const FVector RunnerPoint = Field(Game.m[Game.carrier].p, High);
            // Carry the pads through contact, offsetting the head from the ball side.
            const float Land = Ease(.08f, .38f, Game.after);
            const FVector Wrap =
                RunnerPoint + Facing.RotateVector(FVector(-75 + Land * 19, -19 - Land * 47, 0));
            Center = FMath::Lerp(Center, Wrap, Ease(0, .065f, Game.after));
        }
        if (Kicker)
        {
            FVector Base = Field(Game.m[Game.carrier].p, High);
            FVector Kneel = Base + FVector(-28, 106, 0);
            FVector PlantPoint =
                Base + FVector(-57 + 3 * Breath, 139 - 15 * Wind - 38 * Drive - 8 * ResetLeg, 0);
            FVector TackleOffset =
                Base + FVector(14 - 36 * Ease(208, 229, Frame), 82 + 21 * Ease(206, 224, Frame), 0);
            Center = FMath::Lerp(Field(P.p, High), TackleOffset, Ease(204, 209, Frame));
            Center = FMath::Lerp(Center, Kneel, Ease(217, 239, Frame));
            Center = FMath::Lerp(Center, PlantPoint, Ease(237, 257, Frame));
        }
        if (Runner)
            Center += FVector(7, -27, 0) * Recoil;
        if (Striker && Game.side)
        {
            const float ReadyKick=Ease(.46f,.94f,Game.clash.age);
            const FVector Offset=Game.secondHit?FVector(50,2,0):FMath::Lerp(FVector(75,16,0),FVector(63,-20,0),ReadyKick);
            const FVector StancePoint=StrikeTarget - FRotator(0,StrikeHeading,0).RotateVector(Offset);
            Center=FMath::Lerp(Center,FVector(StancePoint.X,StancePoint.Y,Center.Z),Ease(0,.32f,Game.clash.age));
            StrikeOrigin=FVector(Center.X,Center.Y,0);
        }
        Body->SetWorldLocationAndRotation(Center - Root.RotateVector(Hip), Root);
        Joint(0, Neck.Inverse() * FRotator(-Lean * (.72f-.47f*Flat) * (1 - Fall) + Breath * 1.4f + NeckPitch + GazePitch,
                     -Twist * .74f + M.Cut * 13 + GazeYaw, -Roll * .55f + NeckRoll)
                     .Quaternion());
        if (Runner)
            Joint(0, FRotator(-17 * Brace + 20 * Recoil - 12 * Settle, -12 * Brace + 46 * Recoil, -10 * Wince)
                         .Quaternion());
        for (int K = 0; K < 2; K++)
        {
            float Sign = K ? 1.f : -1.f;
            const float Phase = FMath::Frac(M.Step + K * .5f);
            const auto Sample = K?OtherStride:Stride;
            const FVector Key = FMath::Lerp(StrideAt(Phase),FVector(Sample.X,Sample.Lift,Sample.Toe),double(Track));
            // Solve the two leg links in the sagittal plane. Counter-rotate through the
            // belt so the shoulders can turn while the cleats keep their heading.
            const float Gait = Ease(.05f,2.25f,M.Pace) * (1 - M.Dive) * (1 - M.Block * .78f);
            const float Spread = (Line ? 17.f : 8.f) * M.Set + M.Block * 9;
            float X = Mix(3 + Sign * (10 - 29 * Pocket + M.Block * 6), Key.X * Length, Gait);
            float Z = 8 + Gait * FMath::Max(0., Key.Y) * (.38f + .62f * Sprint);
            // Extend walking stance and shorten the recovery arc of the
            // trailing cleat. Fast running has a real airborne interval.
            const float Walk=1-Ease(1.65f,3.8f,M.Pace);
            const float Contact=Mix(.156f,.46f,Walk);
            const float LiftPhase=Ease(Contact-.04f,Contact+.12f,Phase)*(1-Ease(.9f,1.f,Phase));
            const float WalkSupport=1-Ease(.35f,.64f,Phase)+Ease(.84f,1.f,Phase);
            X=Mix(X,Length*(.206f-Phase+(Phase>.75f?1.f:0.f)),Gait*Walk*WalkSupport);
            Z=8+(Z-8)*Mix(1,LiftPhase,Walk);
            float Toe = Key.Z * Gait;
            if (GroundMove)
            {
                // Reverse the foot sweep during a backpedal. Keep strides short
                // on lateral steps and leave the torso free to track the ball.
                X *= (1 - 1.94f*M.BackStep) * (1-.90f*Shuffle) * (1-.54f*TwistAway);
                // Backpedal lands under a flexed knee. The opening leg
                // clears first, the trailing leg follows on a shorter arc.
                const float Outside=FMath::Max(0.f,Sign*M.SideStep);
                X+=Gait*(M.BackStep*5.f+GaitSide*Sign*3.f);
                Z+=Gait*LiftPhase*(Outside*9+M.BackStep*6);
                Z = Mix(Z,8+Gait*(.31f*float(Key.Y)+LiftPhase*(Outside*8+M.BackStep*5)),Open);
                Toe *= (1-.74f*Open);
                X += Brake * (Sign*13+9) + 7*CutLoad*Sign;
                if (M.Pace<3.6f)
                {
                    const float Slow = 1-Ease(1.5f,3.6f,M.Pace);
                    X *= 1-.10f*Slow;
                    Z = Mix(Z,8+float(Key.Y)*.20f*Gait*LiftPhase,Slow);
                    Toe *= 1-.70f*Slow;
                }
            }
            if (I == 0 && Game.passing)
            {
                float Shift = Ease(.01f, Release + .04f, ThrowTime);
                X = Mix(X, K ? -16.f : 21 + 11 * Shift, M.Launch);
                Z += M.Launch * (K ? 6 * Shift : 5 * FMath::Sin(PI * Shift));
                Toe -= K ? 14 * Shift * M.Launch : 0;
            }
            const float FootX=Fx*Offsets[3+3*K]-Fy*Offsets[4+3*K];
            const float FootSide=Fy*Offsets[3+3*K]+Fx*Offsets[4+3*K];
            X+=FMath::Clamp(FootX,-24.f,24.f);
            Z+=FMath::Clamp(BodyLoad*Offsets[5+3*K],-12.f,15.f);
            if (Skill.Spinning())
            {
                const bool Pivot=K==int(Skill.SideSign>0);
                // Sweep the off leg back, then step through as the pivot
                // heel lifts. Mirror the leg work with the requested side.
                const float Sweep=Pivot ? SpinUnwind : SpinCoil;
                const float Gather=Pivot ? SpinCoil : SpinUnwind;
                const float Amount=FMath::Min(1.f,Sweep+Gather);
                X=Mix(X,9.f*Gather-(18.f+6*Skill.Momentum)*Sweep,Amount);
                Z=Mix(Z,8+(12+6*Skill.Momentum)*Sweep,Amount);
                Toe=Mix(Toe,-24*Sweep,Amount);
            }
            float TrackWidth=0;
            RushAdapt::stride(Phase,RunWarp,X,Z,TrackWidth);
            if(RunWarp>0)
            {
                // Blend out noisy ankle observations near touchdown. The
                // base gait has a measured flat support and a smooth toe-off.
                const float ContactBand=1-Ease(.16f,.33f,Phase)+Ease(.73f,.94f,Phase);
                const auto Base=BlendStride(BlendStride(SprintAt(Phase,FieldGaits::Long),
                    SprintAt(Phase,FieldGaits::Quick),Quickness),SprintAt(Phase,FieldGaits::Burst),Burst);
                const float Blend=RunWarp*ContactBand;
                X=Mix(X,Base.X*Length,Blend);
                Z=Mix(Z,8+Base.Lift,Blend);
                Toe=Mix(Toe,Base.Toe,Blend);
            }
            const float PitchRad = FMath::DegreesToRadians(Toe);
            const float ShoeFloor = 8.f*FMath::Cos(PitchRad) +
                FMath::Max(-20.f*FMath::Sin(PitchRad),8.f*FMath::Sin(PitchRad));
            Z = .13f + FMath::Max(Z, ShoeFloor); // Stud clearance measured on the weighted mesh.
            const float Lift = Pop * (K ? 1 : .65f);
            X = Mix(X, Sign * WallSide > 0 ? 28 : -44, Lift);
            // A deep cut can lower the hip below the sprint foot target.
            // Keep the folding knee on its anatomical side of the pivot.
            const float RawDrop = High - 71 * Pop + 24 * Plant - Z - Lift * 32;
            const float Drop = MixPoses && GroundMove ? FMath::Max(24.f,RawDrop) : RawDrop;
            const float Span = FMath::Clamp(FMath::Sqrt(X * X + Drop * Drop), 16.f, 94.f);
            constexpr float Upper = 44.9f, Lower = 49.2f;
            const float Flex = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
                (Span * Span - Upper * Upper - Lower * Lower) / (2 * Upper * Lower), -1.f, 1.f)));
            float Thigh = FMath::RadiansToDegrees(
                              FMath::Atan2(X, Drop) +
                              FMath::Atan2(Lower * FMath::Sin(FMath::DegreesToRadians(Flex)),
                                           Upper + Lower * FMath::Cos(FMath::DegreesToRadians(Flex)))) -
                          4.7f;
            float Shin = 6.4f - Flex;
            // Knee observation contributes to the swing. Let IK preserve
            // ground travel during the stance interval.
            if(!Skill.Kind && FilmDrive>0)
            {
                const float AirSwing=Ease(.16f,.35f,Phase)*(1-Ease(.77f,.965f,Phase));
                const float Residual=FMath::Clamp(RunFrame.v[7+6*K]-Flex,-24.f,24.f)*.59f*AirSwing*FilmDrive;
                Shin-=Residual;
                Thigh+=.49f*Residual;
            }
            float Out = TrackWidth + Spread * .56f + Plant * (Sign * WallSide > 0 ? 33 : 7) + Juke * 10;
            if (GroundMove)
            {
                const float PlantWidth=FMath::Clamp(float(Key.X)*Length,-30.f,30.f);
                Out+=M.SideStep*Sign*PlantWidth*.62f+Shuffle*9.f+M.BackStep*3.f;
                Out += CutLoad*(M.PlantSide*Sign>0 ? 9 : -3);
                if (Skill.Hurdling())
                {
                    // Phase-match three hurdle clearances to the longer
                    // flight of a football jump. Tuck the back leg for pads.
                    const bool Lead=K==int(Skill.SideSign>0);
                    const float PhaseKey=Skill.AirPhase()*16;
                    const int KeyIndex=FMath::Min(15,int(PhaseKey));
                    auto Angle=[&](int Offset) {
                        const int Column=(Lead?0:2)+Offset;
                        return Mix(RushHurdle::Leg[KeyIndex][Column],
                                   RushHurdle::Leg[KeyIndex+1][Column],PhaseKey-KeyIndex);
                    };
                    const float PoseLoad=Ease(1,12,float(Skill.Frame))*(1-Ease(37,50,float(Skill.Frame)));
                    const float Sweep=Ease(.46f,.95f,HurdleTime);
                    Thigh=Mix(Thigh,Lead?Angle(0)+23*Hop:Angle(0)*.46f+65*Sweep+24*Hop,PoseLoad);
                    Shin=Mix(Shin,6.4f-FMath::Clamp(Angle(1)+(Lead?6:48)*Hop,12.f,139.f),PoseLoad);
                    Toe=Mix(Toe,Lead?-10.f:-64.f,PoseLoad);
                    Out=Mix(Out,Lead?6.f:27.f,PoseLoad);
                }
                else
                {
                    const float KneeLead = K ? -29.f : 99.f;
                    Thigh = Mix(Thigh, KneeLead, Hop);
                    Shin = Mix(Shin,K ? -67 : -83,Hop);
                    Toe = Mix(Toe,K ? -76 : -12,Hop);
                }
                if (!Skill.Spinning())
                {
                    Thigh += TwistAway*(K ? 12 : 33);
                    Shin -= TwistAway*(K ? 14 : 39);
                }
            }
            Thigh = Mix(Thigh, -64 + Sign * 11, M.Dive);
            Shin = Mix(Shin, -23 - 16 * Sign, M.Dive);
            Toe = Mix(Toe, -69, M.Dive);
            Toe = Mix(Toe, -36, Lift);
            Thigh = Mix(Thigh, Forward ? -81 + Sign * 9 : 87 + Sign * 12, Fall) + Crash * (Forward ? 21 : 44);
            Shin = Mix(Shin, Forward ? -17 - 11 * Sign : -24 - 15 * Sign, Fall) - Crash * 46;
            Toe = Mix(Toe, Forward ? -88 : 61, Fall);
            Out += Fall * 9 + Sign*FootSide*.52f + Crash*Sign*FallBank*15.f;
            Thigh+=Crash*Sign*FallBank*24.f;
            if (Kicker)
            {
                // The right cleat plants as the left knee leads and the shin whips through.
                float Raise = Ease(220, 244, Frame);
                float KickThigh = 15 - 37 * Wind + 112 * Drive - 71 * ResetLeg;
                float KickShin = -26 - 59 * Wind + 77 * Extension - 17 * ResetLeg;
                float Flexion = FMath::Sin(PI * Raise);
                Thigh = Mix(Thigh, -97 + Sign * 10, Fall);
                Shin = Mix(Shin, -38, Fall);
                Thigh = Mix(Thigh, !K ? KickThigh : 26 + 4 * Wind - 16 * Drive + 9 * ResetLeg, GetUp) +
                        62 * Flexion;
                Shin = Mix(Shin, !K ? KickShin : -34 - 5 * Wind + 6 * Drive + 2 * ResetLeg, GetUp) -
                       68 * Flexion;
                Toe = Mix(Toe, !K ? -6 - 59 * Wind + 67 * Drive - 7 * ResetLeg : 0, GetUp);
                Out = Mix(Out, !K ? 4 - 7 * Ease(302, 325, Frame) * (1 - ResetLeg) : 9, GetUp);
            }
            if (Punting)
            {
                const FPuntArc Arc(StrikeTime);
                Thigh=Arc.Thigh(K);Shin=Arc.Shin(K);Toe=Arc.Toe(K);
                Out=K ? 9 : 4;
            }
            if (Runner)
            {
                Thigh = Mix(Thigh, (K ? 105 : 85) + (K ? 21 : 10) * Wince - 7 * Settle, Brace);
                Shin = Mix(Shin, K ? -48 - 9 * Wince + 19 * Settle : -18, Brace);
                Toe = Mix(Toe, 65 + 18 * Wince, Brace);
            }
            if (!Fourth)
            {
                Thigh += GettingUp*(K ? 34.f : 66.f);
                Shin -= GettingUp*(K ? 57.f : 81.f);
                if(BraceUp>0)
                {
                    const bool SupportFoot=K==(P.id&1);
                    Thigh=Mix(Thigh,SupportFoot?78.f:8.f,BraceUp);
                    Shin=Mix(Shin,SupportFoot?-102.f:-111.f,BraceUp);
                    Toe=Mix(Toe,SupportFoot?-5.f:-64.f,BraceUp);
                    Out=Mix(Out,SupportFoot?14.f:8.f,BraceUp);
                }
                if (InjuryGuard>0 && (K==(P.id%2)))
                {
                    Thigh += Pain*(Region==2 ? 38 : 12);
                    Shin -= Pain*(Region==2 ? 76 : 22);
                    if (Region==3) Toe -= 31*Pain;
                }
            }
            const int TrackedSide=MirrorAction<0 ? 1-K : K;
            const float* ActionChain=BreakForm.v+4+7*TrackedSide;
            if (Layout)
            {
                const float Fold=Ease(.72f,1,FlightT);
                const float T=float(Skill.Frame-Skill.Windup);
                const float Knee=Ease(36,51,T)*(1-Ease(55,70,T));
                Thigh=Mix(Thigh,-78+Sign*7+Fold*6+Sign*17*FMath::Sin(PI*FlightT),Flat);
                Shin=Mix(Shin,-Mix(32+(K?12:36)*FMath::Sin(PI*FlightT),23+Sign*10,Fold),Flat);
                Toe=Mix(Toe,-73,Flat);
                Out=Mix(Out,9+Sign*4,Flat);
                Thigh=Mix(Thigh,K?64.f:-19.f,Knee);
                Shin=Mix(Shin,K?-105.f:-94.f,Knee);
                Toe=Mix(Toe,K?-16.f:-63.f,Knee);
                Out=Mix(Out,K?18.f:8.f,Knee);
            }
            if (BreakForm.weight>0)
            {
                const float BlendAction=BreakForm.weight*(1-Fall);
                const float SupportMix=Skill.Hurdling()?.58f:Layout?.64f:.78f;
                Thigh=Mix(Thigh,ActionChain[0]-4.7f,BlendAction*SupportMix);
                Shin=Mix(Shin,6.4f-ActionChain[1],BlendAction*SupportMix);
                Out=Mix(Out,ActionChain[2],BlendAction*.70f);
                Toe=Mix(Toe,ActionChain[3],BlendAction*.55f);
            }
            if (KickLoad)
            {
                Thigh=Mix(Thigh,Contest.KickSample(4+2*K),KickLoad);
                Shin=Mix(Shin,Contest.KickSample(5+2*K),KickLoad);
                Toe=Mix(Toe,Contest.KickSample(12+K),KickLoad);
                Out=Mix(Out,1,KickLoad);
            }
            if (Slam)
            {
                const bool Base=IsRunner;
                const float Bend=Contest.Flex((Base?0:4)+K);
                const float StrideCue=Sign*FMath::Sin(Contest.Beat*.18f);
                Thigh=Mix(Thigh,Base ? Bend*.6f+10*StrideCue :
                    96+Sign*9+Sidestep*23+CatchLoad*7+DriveDown*11,Slam);
                Shin=Mix(Shin,Base ? -Bend : -Bend-13+Sidestep*42,Slam);
                Out=Mix(Out,Base ? 17 : 27+Sidestep*16-DriveDown*12,Slam);
                Toe=Mix(Toe,Base ? -6 : 23+Sidestep*36,Slam);
            }
            if (CatchPose.Weight>0)
            {
                // Let the measured knee and heel motion take over in the air.
                // Keep the planted cleat in the run cycle while the free
                // leg follows the take. Release both feet for a jump.
                const float SupportEnd=Mix(.16f,.39f,1-Ease(1.65f,3.8f,M.Pace));
                const float Swing=Ease(SupportEnd-.03f,SupportEnd+.11f,Phase)*(1-Ease(.79f,.96f,Phase));
                const float FreeLeg=GroundMove ? Mix(Swing,1.f,Ease(.0f,.10f,Elevation)) : 1.f;
                const float W=CatchPose.Weight*Technique.film.limb[K].legQuality*
                    FMath::Lerp(Practice.striding()?.22f:.41f,.89f,Ease(.0f,.13f,Elevation))*FreeLeg;
                if (WindowCatch)
                {
                    const float StepLead=Practice.window.lead*Sign*AirReach*FreeLeg;
                    Thigh+=StepLead*(7+9*Practice.window.high);
                    Shin-=FMath::Max(0.f,StepLead)*13;
                    const float StepContact=Ease(-.15f,-.01f,WindowAge)*(1-Ease(.06f,.29f,WindowAge))*FreeLeg;
                    const float TrailKnee=StepContact*Practice.read.boundary*(Practice.read.side*Sign>0?1.f:.16f);
                    Shin-=TrailKnee*26;
                    Toe-=TrailKnee*17;
                    Out-=StepContact*Practice.read.boundary*6.f;
                    Thigh+=StepContact*(Practice.read.trailing*9.f+Practice.window.low*13.f);
                }
                const float* KeyLeg=CatchPose.V+5+K*4;
                Thigh=Mix(Thigh,KeyLeg[0],W);
                Shin=Mix(Shin,-KeyLeg[1],W);
                Toe=Mix(Toe,KeyLeg[2],W);
                Out=Mix(Out,KeyLeg[3],W);
            }
            if (DeliveryMix>0)
            {
                const auto& LegTake=Delivery.limb[K];
                const float WeightShiftFilm=DeliveryMix*LegTake.legQuality*(1-Run)*.54f;
                Thigh=Mix(Thigh,FMath::Clamp((LegTake.thigh+46.f)*1.9f,2.f,49.f),WeightShiftFilm);
                Shin=Mix(Shin,-FMath::Clamp(LegTake.knee,3.f,74.f),WeightShiftFilm);
                Toe=Mix(Toe,-LegTake.pitch*1.7f,WeightShiftFilm);
            }
            if(CornerActor)
            {
                const float NearSide=.5f+.5f*Sign*CoverMotion.side;
                Thigh+=CoverKey.knee*(.26f+.74f*NearSide);
                Shin-=CoverKey.fold*(.56f+.44f*NearSide);
                Out+=CoverMotion.load*(5+9*NearSide);
                Toe-=Ease(.03f,.31f,CoverState.leap)*(16+17*(1-NearSide));
            }
            if(Special.Weight>0)
            {
                const auto& Boot=Special.Leg[K];
                Thigh=Mix(Thigh,Boot.Hip,Special.Weight);
                Shin=Mix(Shin,Boot.Knee,Special.Weight);
                Toe=Mix(Toe,Boot.Toe,Special.Weight);
                Out=Mix(Out,Boot.Out,Special.Weight);
            }
            // Widen the free step toward the displacement, leave the support planted.
            if(!M.Planted[K] && !M.Supporting[K] && Relief>.001f)
            {
                Out+=Gait*FMath::Clamp(Relief*7.f+Sign*Tip*10.f,0.f,12.f);
                Shin-=Gait*Relief*7.f;
            }
            const float ToeFlex = FMath::Clamp(-Toe*.30f - (Z-8)*.45f, 0.f, 18.f) * Gait * (1-Fall);
            Joint(22+K,FRotator(ToeFlex,0,0).Quaternion());
            // Bring the boots together through extension. Roll alone splays
            // the feet on either side of the helmet at this hip angle.
            if(Scoop>0)
            {
                const bool PlantSide=(Sign==Practice.side);
                Thigh=Mix(Thigh,PlantSide?79.f:-16.f,Scoop);
                Shin=Mix(Shin,PlantSide?-112.f:-88.f,Scoop);
                Toe=Mix(Toe,PlantSide?0.f:-67.f,Scoop);
            }
            if(BootPose.legs>0)
            {
                const auto& Cue=BootPose.leg[K];
                Thigh=Mix(Thigh,Cue.thigh,BootPose.legs);
                Shin=Mix(Shin,Cue.shin,BootPose.legs);
                Out=Mix(Out,Cue.out,BootPose.legs);
                Toe=Mix(Toe,Cue.toe,BootPose.legs);
            }
            if(AccentMix>0)
            {
                const auto& LegCue=Accent.leg[K];
                Thigh+=LegCue.thigh*AccentMix; Shin+=LegCue.shin*AccentMix;
                Toe+=LegCue.toe*AccentMix; Out+=LegCue.out*AccentMix;
            }
            const FQuat Femur = FRotator(Thigh, -Sign*4*KickLoad*Extend, -Sign * Out).Quaternion();
            const FQuat Calf = FRotator(Shin, 0, 0).Quaternion();
            Joint(K + 6, ToBody * Femur);
            Joint(K + 8, Calf);
            Joint(K + 10,
                  (Femur * Calf).Inverse() * FRotator(Toe, Sign * (5 + Spread * .3f), 0).Quaternion());

            // Counter-swing, pump and tucked elbow. Wind-up and follow-through use
            // separate timing so the ball leaves at extension rather than on input.
            FArmCue A{5 + Breath * 2 + Wave * Sign * 51, 3 + Run * 5, 30 + Run * 51 + Wave * Sign * 10,
                      8 + Run * 11};
            const float Swing=FMath::Cos(2*PI*(Phase+.10f));
            const float Bend=Ease(.4f,3.65f,M.Pace);
            A.Blend({5-Swing*Mix(14,39,Bend)*Gait,4+4*Bend,26+Bend*(54-12*Swing),10+8*Bend},1-Track);
            A.Blend({Sample.Shoulder-Lean,6+4*Burst,Sample.Elbow,17+5*Burst},Track);
            A.Blend({16+Swing*20,13,77+Swing*14,16},Open*Gait);
            A.Blend({21+Swing*9,21,69,12},Brake*Run);
            A.Blend({Line ? 33.f : 17.f, Line ? 9.f : 5.f, Line ? 35.f : 44.f, 15}, M.Set);
            A.Blend({62, 8, 41, 14}, M.Block);
            A.Blend({104, 7, 8, 18}, M.Dive);
            A.Blend({78, 8, 23, 39}, M.Drive);
            A.Blend({78, -5, 28, 47}, M.Reach);
            A.Blend({87, 19, 33, 36},WrapReach);
            if (Carry || (I == 0 && Game.passing))
            {
                if (K)
                {
                    A.Blend({-10-7*Run+Wave*3,4+4*Run,Mix(94,FieldGaits::Tuck,Run),19+6*Run}, Carry ? 1 - M.Reach : 0);
                    A.Shoulder+=CarryDrive*FMath::Clamp(.35f*InPads.inside,-6.f,6.f);
                    A.Elbow+=CarryDrive*FMath::Clamp(.43f*InPads.inside,-8.f,8.f);
                    A.Spread+=CarryDrive*InPads.bank*.24f;
                    A.Blend({4, 3, 98, 32}, Pocket);
                }
                else
                {
                    A.Elbow+=CarryDrive*InPads.freeArm*.42f;
                    A.Spread-=CarryDrive*InPads.bank*.32f;
                    A.Blend({19, 2, 75, 59}, Pocket);
                    if (!Dead && Carry && Game.signal==Yard::Drive::Showboat && !PhysicalHit)
                        A.Blend({121,36,19,5},Ease(.28f,.55f,Game.signalTime)*Ease(0,.2f,1.18f-Game.signalTime));
                    A.Blend({75, 32, 12, 6}, FMath::Max(Plant, Juke));

                }
                if (I == 0 && Game.passing)
                {
                    float Coil = Ease(0, Release * .44f, ThrowTime);
                    float Fire = Ease(Release * .44f, Release + .006f, ThrowTime);
                    float FollowThrough = Ease(Release, Release + .16f, ThrowTime);
                    FArmCue Throw = K ? FArmCue{4, 3, 98, 32} : FArmCue{19, 2, 75, 59};
                    Throw.Blend(K ? FArmCue{-32, 67, 136, 12} : FArmCue{81, 10, 30, 8}, Coil);
                    Throw.Blend(K ? FArmCue{104, 12, 36, 7} : FArmCue{12, 12, 78, 29}, Fire);
                    Throw.Blend(K ? FArmCue{56, 1, 28, 69} : FArmCue{-22, 9, 66, 20}, FollowThrough);
                    A.Blend(Throw, M.Launch);
                }
                if (!GameFlow && Dead && Game.call == Yard::Touchdown)
                    A.Blend(K ? FArmCue{151, 12, 14, 0} : FArmCue{104, 38, 13, 2},
                            Ease(.12f, .54f, Game.after));
            }
            if (ThrowHit && !K)
                A.Blend({61,44,63,15},Trauma);
            if (Down || M.Fall > 0)
            {
                const float BraceArm=ThrowHit && K && Game.passing ? Ease(Release,Release+.12f,ThrowTime) : 1.f;
                A.Blend(Forward ? FArmCue{74, 15, 40, 17} : FArmCue{34, 18, 55, 32}, Crash*BraceArm);
                A.Blend(Forward ? FArmCue{137, 20, 47, 47}
                        : K     ? FArmCue{3, 3, 98, 53}
                                : FArmCue{2, 37, 18, 14},
                        Fall*BraceArm);
            }
            if (Punting)
                A.Blend(K ? FArmCue{73*PuntCock-108*PuntFire,39,44,12} : FArmCue{-48*PuntCock+110*PuntFire,52,28,14},1-PuntRecover);
            else if (Elbow)
                A.Blend(K ? FArmCue{-25, 28, 45, 22} : FArmCue{Mix(125, 38, Smash), 15, 109, 55}, M.Strike);
            else if (Swinging)
                A.Blend(K ? FArmCue{Mix(157, 43, Smash), 8, Mix(28, 14, Smash), 8} : FArmCue{-14, 23, 39, 5},
                        M.Strike);
            if (Kicker)
            {
                A.Blend({12, 16, 26, 12}, FMath::Sin(PI * Up));
                A.Blend(!K ? FArmCue{14 - 70 * Wind + 107 * Drive - 54 * ResetLeg, 12 + 30 * Wind,
                                     53 - 25 * Wind, 17}
                           : FArmCue{21 + 48 * Wind - 99 * Drive + 37 * ResetLeg,
                                     17 + 39 * (Drive - ResetLeg), 49, 30},
                        Up);
            }
            if (Runner)
                A.Blend(K ? FArmCue{-13, 8 + 29 * Recoil, 75 - 55 * Recoil, 11}
                          : FArmCue{10 * Wince, 56 + 14 * Recoil, 23 * Wince, 8},
                        Brace);
#include "AthleticArms.inl"
            if(ExpressionMix[K]>0) A.Blend(Expression[K],ExpressionMix[K]);
            if(BraceUp>0 && !(K && Carry))
                A.Blend({Mix(Forward?72.f:-24.f,23.f,WeightShift),K==(P.id&1)?22.f:37.f,
                         Mix(48.f,20.f,WeightShift),11},BraceUp);
            if (CatchPose.Weight>0)
            {
                const float* KeyArm=CatchPose.V+13+K*4;
                A.Blend({KeyArm[0],KeyArm[1],KeyArm[2],-KeyArm[3]},CatchPose.Weight*Technique.film.limb[K].armQuality*.88f);
            }
            if(CornerActor && !(Carry && K))
            {
                const bool Weak=CoverState.playingBall() && !CoverState.two && Sign!=CoverState.hand;
                if(Weak) A.Blend({-25,49,39,7},Contend);
                else A.Blend({CoverKey.shoulder,CoverKey.width,CoverKey.elbow,19},CoverKey.weight);
            }
            if(PassLab && Backfield.exchange && (I==0 || I==3))
                A.Blend({47,13,78,26},Ease(0,.14f,Backfield.mesh));
            const float Pump = FMath::Sin(FMath::DegreesToRadians(A.Shoulder + Lean));
            const float Stretch = FMath::Max3(M.Reach,M.Drive,M.Block);
            const float HoldBall = (Carry && K ? 1.f : Pocket) * (1-M.Reach);
            const float LiftPad=ArmDrive*(1-HoldBall)*Freedom*(1-Fall);
            Joint(16+K,FRotator(0,-Sign*((5+4*LiftPad)*Pump+10*Stretch),
                                -Sign*(3*Stretch+M.Launch*3+LiftPad*(2+3*Pump))).Quaternion());
            Joint(18+K,FRotator(0,Sign*(4*Pump+8*HoldBall),0).Quaternion());
            Joint(20+K,FRotator(-6+4*Pump+13*Stretch+LiftPad*Swing*6, -Sign*6*HoldBall, Sign*4*Stretch).Quaternion());
            // Open on approach, close on possession. Flex all three links of
            // each digit, using a separate axis for thumb opposition.
            float GripWeight = (1-.86f*M.Reach)*(1-.65f*M.Block)*(1-.38f*M.Drive);
            if(K && ScoringGesture)
            {
                const float OpenAt=Yard::Emotion::releaseAt(Yard::Emotion::scoreProp(Performance.move));
                const float SinceOpen=(Performance.age-Performance.start)/Performance.dance-OpenAt;
                if(OpenAt<=1)GripWeight*=1-.95f*Ease(-.031f,.003f,SinceOpen)*(1-Ease(.055f,.16f,SinceOpen));
            }
            if (Unresponsive && !K) GripWeight *= 1.f-Fall;
            GripWeight *= .72f + .26f*Run + .14f*Pump + .66f*HoldBall;
            for (int Finger=0; Finger<5; ++Finger)
                for (int Link=0; Link<3; ++Link)
                {
                    const float Curl = GripWeight*(Link==0 ? 18.f : Link==1 ? 23.f : 14.f);
                    Joint(24+K*15+Finger*3+Link, FQuat(Finger ? FVector(-Sign,0,0) : FVector(0,-1,0),
                        FMath::DegreesToRadians(Curl)));
                }
            if (!(K && Carry) && !Receiving && !Swinging && !OnPads && !(I==0 && Game.passing))
            {
                A.Spread += BodyLoad*FMath::Clamp(Offsets[9+K]*.84f,-8.f,30.f);
                A.Shoulder -= PadForward*.7f;
                A.Elbow += PadRight*Sign*.72f;
                if (Carry && !K && PhysicalHit)
                    A.Blend({96,24,18,12}, Crash*(Forward?.95f:.40f)*(1-BraceLoss));
                A.Shoulder += PadBlend*FMath::Clamp(HitCM[5+K]*.92f,-19.f,19.f);
                if (PadFall && !K)
                    A.Blend({14,31,12,6}, BraceLoss*FMath::Min(1.f,Crash+.87f*Fall));
            }
            if (!(Carry && K))
            {

                if (Layout)
                {
                    const float BraceHands=Ease(.61f,.98f,FlightT);
                    const float Reach=Ease(.02f,.38f,FlightT);
                    const float Wrap=Ease(.26f,.68f,FlightT);
                    A.Blend({Mix(122+Reach*38+Sign*8,97,BraceHands),33-19*Wrap,
                        Mix(59-42*Reach+24*Wrap,70,BraceHands),9+27*Wrap},
                        Ease(.3f,1,LoadT)*(1-RiseT));
                    const float T=float(Skill.Frame-Skill.Windup);
                    A.Blend({K?49.f:72.f,K?22.f:33.f,K?66.f:29.f,7},
                            Ease(33.f,43.f,T)*(1-Ease(51.f,65.f,T)));
                }
                if(BreakForm.weight>0)
                {
                    const float BraceArm=Layout?.46f:1.f;
                    const float LiftArm=FMath::Clamp(ActionChain[4]-Lean,-74.f,161.f);
                    A.Blend({LiftArm,ActionChain[5],ActionChain[6],16},
                             BreakForm.weight*BraceArm*(1-Fall));
                }
            }
            if (KickLoad) A.Blend({Contest.KickSample(8+2*K),22+15*Extend,Contest.KickSample(9+2*K),8},KickLoad);
            if (Slam && !IsRunner) A.Blend({38+35*CatchLoad-45*DriveDown,32+38*DriveDown,
                Contest.Flex(6+K)*(1-.7f*DriveDown),12},Slam);
            if (Slam && IsRunner)
                A.Blend(K ? FArmCue{2,5,104,43} : FArmCue{52+18*CatchLoad+27*DriveDown,32-19*CatchLoad,Contest.Flex(2+K)*.68f,44},Slam);
            if(Special.Weight>0)
            {
                const auto& Arm=Special.Arm[K];
                A.Blend({Arm.Lift,Arm.Width,Arm.Elbow,Arm.In},Special.Weight);
            }
            if(BootPose.arms>0)
            {
                const auto& Cue=BootPose.arm[K];
                A.Blend({Cue.lift,Cue.width,Cue.elbow,Cue.inward},BootPose.arms);
            }
            if(KickActive && I==Kicks.returner && Kicks.stage==Yard::SpecialTeams::Flight && Kicks.fair && K)
                A.Blend({165+11*FMath::Sin(Rhythm*16),18,16,7},1-BootPose.arms);
            const auto& ArmCue=Accent.arm[K];
            if(ArmCue.weight>0)A.Blend({ArmCue.lift,ArmCue.spread,ArmCue.elbow,ArmCue.inward},AccentMix*ArmCue.weight);
            Joint(K + 2, FRotator(A.Shoulder, 0, -Sign * A.Spread).Quaternion());
            FQuat LowerArm = FRotator(A.Elbow, -Sign * A.Inward, 0).Quaternion();
            if (I == 0 && K && Game.passing)
            {
                // Rotate at the shoulder to bring the forearm upright behind the ear.
                float Cock =
                    Ease(0, Release * .44f, ThrowTime) * (1 - Ease(Release * .5f, Release, ThrowTime));
                const FQuat ArmUp = FRotator(A.Shoulder, 0, -Sign * A.Spread).Quaternion().Inverse() *
                                    FRotator(179, 0, -9).Quaternion();
                LowerArm = FQuat::Slerp(LowerArm, ArmUp, Cock);
            }
            Joint(K + 4, LowerArm);
        }
#include "AirPose.inl"
        // Build component-space matrices from the live hierarchy. Decals,
        // ball, and lab markers now follow the expanded skeleton exactly.
        Local[JointIndex[1]] = RefLocal[1];
        if(Equipment.Active)
        {
            // Strip the previous display offsets before entry-pose sampling.
            const auto& Bind=Body->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
            for(int B:Equipment.Indices)Local[B]=Bind[B];
        }
#include "PoseContinuity.inl"
        TArray<FTransform,TInlineAllocator<64>> CS;
        CS.SetNumUninitialized(BoneParents.Num());
        for (int B=0; B<BoneParents.Num(); ++B)
            CS[B] = BoneParents[B]<0 ? Local[B] : Local[B] * CS[BoneParents[B]];
        auto Rest = [&](int J){return RefLocal[J]*ParentBind[J];};
        auto Bone = [&](int J){return CS[JointIndex[J]];};
        auto Relative = [&](int J){return Rest(J).Inverse()*Bone(J);};
        auto GripPoint = [&](int K){
            return Bone(20+K).TransformPosition(Rest(20+K).InverseTransformVector(FVector(1, K?1:-1, -9)));
        };
        const auto &World = Body->GetComponentTransform();
        // Two sole points per cleat. Check the actual component pose after
        // shoulder lean, body scaling, toe roll, contact and get-up blends.
        auto Sole = [&](int K, bool Front) {
            const FVector Pos(Front ? 21.5 : -6., K ? 22. : -22., .3);
            return World.TransformPosition(Relative((Front ? 22 : 10)+K).TransformPosition(Pos));
        };
        auto PlaceFoot=[&](int K,const FVector& Adjust) {
            if (Adjust.IsNearlyZero()) return;
            // Solve toward a raised ankle in component space. Preserve the
            // original knee bend plane, link lengths and cleat orientation.
            const FVector H = Bone(6+K).GetLocation(), N = Bone(8+K).GetLocation();
            const FVector A = Bone(10+K).GetLocation();
            const FVector Aim = A + World.InverseTransformVector(Adjust) - H;
            const double U = (N-H).Size(), L = (A-N).Size();
            const double R = FMath::Clamp(Aim.Size(), FMath::Abs(U-L)+.001, U+L-.001);
            const FVector Axis = Aim.GetSafeNormal();
            const FVector Bend = FVector::VectorPlaneProject(N-H,(A-H).GetSafeNormal());
            FVector Pole = FVector::VectorPlaneProject(Bend,Axis).GetSafeNormal();
            if (Pole.IsNearlyZero())
                Pole = FVector::VectorPlaneProject(World.InverseTransformVector(
                    Facing.RotateVector(FVector::ForwardVector)),Axis).GetSafeNormal();
            if (Pole.IsNearlyZero() || Axis.IsNearlyZero()) return;
            const double Along = (U*U-L*L+R*R)/(2*R);
            const FVector Knee = H + Axis*Along + Pole*FMath::Sqrt(FMath::Max(0., U*U-Along*Along));
            auto Rotate = [&](int J, FQuat Target) {
                const int B = JointIndex[J], Parent = BoneParents[B];
                Local[B].SetRotation((CS[Parent].GetRotation().Inverse()*Target).GetNormalized());
                CS[B] = Local[B]*CS[Parent];
            };
            Rotate(6+K,FQuat::FindBetweenVectors(N-H,Knee-H)*Bone(6+K).GetRotation());
            Rotate(8+K,FQuat::FindBetweenVectors(A-N,H+Axis*R-Knee)*Bone(8+K).GetRotation());
            Rotate(10+K,Bone(10+K).GetRotation());
            CS[JointIndex[22+K]] = Local[JointIndex[22+K]] * Bone(10+K);
        };
        // One foot must be carrying weight during a planted struggle.
        // Lower the pelvis with the stance leg. Leave takeoffs and swings free.
        // Ground the loaded foot when braking, never flatten the flight
        // phase of the stride or a high catch.
        const bool BracePlant=Special.Weight==0 && PairMode && GroundMove && !Skill.Kind && !P.down &&
            !Receiving && !Game.passing && Physical.Influence(I)<.01f && M.Reach<.01f &&
            (Brake>.12f || (M.Pace<.45f && Speed<.15f));
        const bool NeedsSupport=(TiedUp || OnPads) && !Vault && Hop<.01f && !Swinging;
        auto LowestSole=[&](){return FMath::Min(FMath::Min(Sole(0,true).Z,Sole(0,false).Z),
                                                 FMath::Min(Sole(1,true).Z,Sole(1,false).Z));};
        if (BracePlant)
        {
            const double Weight=FMath::Max(double(Ease(.12f,.72f,Brake)),double(1-Ease(.05f,.45f,M.Pace)));
            Body->AddWorldOffset(FVector(0,0,-Weight*FMath::Clamp(LowestSole()-.15,0.,9.)));
        }
        if (NeedsSupport)
        {
            const float PlantWeight=1.f-Ease(.13f,.53f,Fall);
            const double DropToField=FMath::Clamp(LowestSole()-.13,0.,FMath::Max(0.,High-34.));
            if (DropToField>0) Body->AddWorldOffset(FVector(0,0,-PlantWeight*DropToField));
        }
        // Transfer support to the lower cleat on a pivot or a throw.
        // Snapshot both feet before solving either so leg order cannot bias it.
        const float PlantLoad=Special.Weight==0 && MixPoses && GroundMove && Airborne<.01f && Fall<.01f ?
            FMath::Max(Ease(.04f,.55f,TwistAway),I==0 && Game.passing ? M.Launch*Ease(0,.065f,ThrowTime):0.f) : 0.f;
        const double LowStud=PlantLoad>0?LowestSole():0.;
        for (int K=0; K<2; ++K)
        {
            // An evasion has its own contacts, independent of the normal
            // sprint clock. Place the supporting foot where the hip will
            // pass over it. The plant is fixed in field space through load.
            BreakFoot::Window ContactStep;
            if(GroundMove && !TiedUp && !OnPads && !StrikePose && !Slamming &&
               Fall<.01f && !Special.Weight && (DodgeT>0 || Skill.Spinning()))
            {
                const bool SpinMove=Skill.Spinning();
                const int First=SpinMove ? int(Skill.SideSign>0) : Retreat ? int(P.id&1) : int(SideCut<0);
                ContactStep=BreakFoot::evasion(SpinMove?SpinTime:CutT,
                    float(SpinMove?Skill.SpinFrames:Skill.CutFrames()),K,First,SpinMove,Retreat);
            }
            else if(Skill.Hurdling() && GroundMove && Fall<.01f && !TiedUp && !OnPads)
                ContactStep=BreakFoot::hurdle(Skill.Frame,K,int(Skill.SideSign>0));
            if(ContactStep.load>0.f)
            {
                // Remove pitch and roll before the final leg solve. Keep
                // the cleat heading free to turn about the stud cluster.
                const int Shoe=JointIndex[10+K];
                const auto Q=World.GetRotation();
                const auto SoleNormal=(Q*Relative(10+K).GetRotation()).RotateVector(FVector::UpVector);
                const auto Level=FQuat::Slerp(FQuat::Identity,FQuat::FindBetweenNormals(SoleNormal,FVector::UpVector),ContactStep.load);
                const auto Target=Q.Inverse()*Level*Q*Bone(10+K).GetRotation();
                Local[Shoe].SetRotation((CS[BoneParents[Shoe]].GetRotation().Inverse()*Target).GetNormalized());
                CS[Shoe]=Local[Shoe]*CS[BoneParents[Shoe]];
                const int Hinge=JointIndex[22+K];
                Local[Hinge].SetRotation(FQuat::Slerp(Local[Hinge].GetRotation(),RefLocal[22+K].GetRotation(),ContactStep.load));
                CS[Hinge]=Local[Hinge]*CS[Shoe];
            }
            const FVector Front = Sole(K,true), Rear = Sole(K,false);
            const double Depth = .05 - FMath::Min(Rear.Z,Front.Z);
            FVector Adjust(0,0,FMath::Max(0.,Depth));
            if (PlantLoad>0 && Depth<0)
            {
                const float Support=1-Ease(1.f,27.f,float(-Depth+.05-LowStud));
                // Avoid switching support by an entire shin length in one
                // tick when the two feet cross at the top of a spin.
                const double Desired=-Depth*(1-PlantLoad*Support);
                const double HeightNow=FMath::Clamp(Desired,M.Clearance[K]-520.*Dt,M.Clearance[K]+680.*Dt);
                Adjust.Z=FMath::Clamp(HeightNow+Depth,Depth,0.);
            }
            const float PhaseNow = FMath::Frac(M.Step + K*.5f);
            const float SupportEnd=Mix(.16f,.39f,1-Ease(1.65f,3.8f,M.Pace));
            const bool Pin = DodgeT==0 && !Skill.Hurdling() && Special.Weight==0 && !StrikePose && !Slamming && !Layout && !Skill.Spinning() && GroundMove && !TiedUp && !OnPads && Airborne<.01f &&
                TwistAway<.02f && M.Dive<.05f && (M.Reach<.05f ||
                (TrackID>=0 && Elevation<=.001f)) && Front.Z<2.4 &&
                (PhaseNow<SupportEnd || (M.Pace<.4f && !Carry));
            const bool LoadFoot=BracePlant && FMath::Min(Front.Z,Rear.Z)<3.5f;
            const FVector ToeMarker=World.TransformPosition(Bone(22+K).GetLocation());
            if ((!M.Planted[K] || M.Traction[K]) && (Pin || LoadFoot)) M.Anchor[K] = ToeMarker;
            M.Planted[K] = Pin || LoadFoot;
            if (M.Planted[K])
            {
                FVector Shift = M.Anchor[K]-ToeMarker;
                Shift.Z = 0;
                if (Shift.SizeSquared()>18*18) M.Planted[K]=false;
                else Adjust += Shift;
            }
#include "BreakFoot.inl"
            // Recorded post-play steps are relative to the player's mark,
            // not the swaying hip. Solve after the regular stance pin.
            if(ExpressionSteps.weight*AccentMix>0)
            {
                const auto& Shoe=ExpressionSteps.shoe[K];
                const FVector ToeMark=Field(P.p,0)+Facing.RotateVector(
                    FVector(Width*((K?32.9f:14.9f)+Shoe.forward),Width*((K?24.f:-24.f)+Shoe.side),0));
                const FVector Delta(ToeMark.X-Front.X,ToeMark.Y-Front.Y,Shoe.clearance+Depth);
                Adjust=FMath::Lerp(Adjust,Delta,double(ExpressionSteps.weight*AccentMix));
                Adjust.Z=FMath::Max(Adjust.Z,Depth);
                M.Planted[K]=false;
            }
            if(BootPose.foot[K].weight>0)
            {
                const auto& Stud=BootPose.foot[K];
                Adjust=FMath::Lerp(Adjust,Field(Stud.at,Stud.z)-Front,Stud.weight);
                Adjust.Z=FMath::Max(Adjust.Z,Depth);
                M.Planted[K]=false;
            }
            if (Punting && !K)
            {
                const float Meet=Ease(.32f,.438f,StrikeTime)*(1-Ease(.455f,.51f,StrikeTime));
                const float ToHelmet=Mix(47,15,Ease(.35f,.45f,StrikeTime));
                Adjust=FMath::Lerp(Adjust,StrikeTarget-Front-FRotator(0,M.Yaw,0).Vector()*ToHelmet,Meet);
            }
            // Align the two sole centres to a narrow pair of targets on
            // the mask. The ankles are solved independently at full length.
            const bool ReturnKick=Contest.Special() && Contest.Style==FDuelContest::Clothesline &&
                !Contest.DefenderWins && I==Contest.Actors[0];
            if((KickLoad && !ReturnKick) || (ReturnKick && K==0))
            {
                const int Opp=Contest.Actors[ReturnKick?1:0];
                const FVector Axis=FVector(Contest.Line.y,Contest.Line.x,0)*(ReturnKick?-1:1);
                const FVector BootSide(Axis.Y,-Axis.X,0);
                const float FollowBoot=ReturnKick?Contest.Stage(36,49):0;
                const float ReleaseFoot=ReturnKick?Contest.Stage(51,58):0;
                const float Meet=Contest.Stage(FDuelContest::Impact-9,FDuelContest::Impact-1)*(1-ReleaseFoot);
                const FVector Mask=Crown[Opp]+Axis*(16*(1-FollowBoot))+FVector(0,0,-3+17*FollowBoot);
                // Hold the leading boot clear until the trailing leg catches up.
                const float Clearance=18.f*(1-Contest.Stage(FDuelContest::Impact-6,FDuelContest::Impact-2));
                const FVector Target=Mask+BootSide*(ReturnKick?0.:(K?6.8:-6.8))+Axis*Clearance;
                Adjust=FMath::Lerp(Adjust,Target-(Rear+Front)*.5,Meet);
                PlaceFoot(K,Adjust);
                if((OneCheck || SignatureTake>=0) && Contest.Beat>=FDuelContest::Impact-6)
                    UE_LOG(LogTemp,Display,TEXT("Mask fit beat=%d foot=%d error=%.1f offset=%s"),Contest.Beat,K,
                        FVector::Distance(Target,(Sole(K,false)+Sole(K,true))*.5),*((Sole(K,false)+Sole(K,true))*.5-Mask).ToString());
                continue;
            }
            if(!K && Contest.Special())
            {
                const bool SpringOff=Contest.Style==FDuelContest::Double && !Contest.DefenderWins && I==Contest.Actors[0];
                const bool Punt=Contest.Style==FDuelContest::Moss && I==Contest.Actors[Contest.DefenderWins?1:0];
                if(SpringOff || Punt)
                {
                    const float Meet=SpringOff?Contest.Stage(14,20)*(1-Contest.Stage(21,27)):
                        Contest.Stage(81,89)*(1-Contest.Stage(91,97));
                    const auto At=Crown[Contest.Actors[SpringOff || !Contest.DefenderWins?1:0]]+FVector(0,0,SpringOff?11:0);
                    Adjust=FMath::Lerp(Adjust,(At-Front).GetClampedToMaxSize(65.),Meet);
                }
            }
            PlaceFoot(K,Adjust);
        }
        if (MixPoses && Dt>0)
            for (int K=0;K<2;++K) M.Clearance[K]=FMath::Max(0.,FMath::Min(Sole(K,true).Z,Sole(K,false).Z)-.05);
#include "RunTrial.inl"
#include "BodyContact.inl"
        if ((LabAudit || LabFilm || BalanceFilm) && NeedsSupport && Fall<.12f)
            UE_LOG(LogTemp,Display,TEXT("LoadFoot,%d,%d,%d,%.4f"),LabDrill+1,LabFrame,I,LowestSole());
        const float ExtendBall=DuelActor && IsRunner ? Skill.Extension() : 0;
        const float BeltGrip=Slamming && IsRunner ? Contest.Stage(3,10)*(1-Contest.Stage(19,25)) : 0;
#include "ContactGrip.inl"
        if(Special.Weight==0)
        {
#include "AirGrip.inl"
        }
        // A near-straight IK chain may choose the other bend plane in one
        // frame. Protect only the arms; rebuild the glove before sampling it.
        if (History.Valid)
        {
            bool Rebuild=false;
            for (int J : {2,3,4,5,18,19,20,21})
            {
                const int B=JointIndex[J];
                auto &Previous=History.Solved[J];
                const FQuat Target=Local[B].GetRotation();
                const FQuat Settled=ContinueArms?RushPose::Slew(Previous,Target,Dt,
                    (J==3 || J==5 || J==21) && AirQB && Game.passing ? 44. : 35.) : Target;
                Previous=Settled;
                if (!Settled.Equals(Target,1.e-6))
                {
                    Local[B].SetRotation(Settled);
                    Rebuild=true;
                }
            }
            if (Rebuild)
                for (int B=0;B<BoneParents.Num();++B)
                    CS[B]=BoneParents[B]<0?Local[B]:Local[B]*CS[BoneParents[B]];
        }
#include "PhysicalPose.inl"
        // Constrain a planted cleat on the retargeted skeleton, after
        // blending. Unlock on toe-off or when the leg runs out of reach.
        const bool RecoverFeet=PairMode && I==Physical.Actor[0] && !Physical.Grounded &&
            ((Physical.Recovering && !Physical.Resumed) || (PassLab && Backfield.recoverySteps>0));
        for (int K=0;K<2;++K)
        {
            if (!RecoverFeet) { M.Supporting[K]=false; continue; }
            const auto Toe=Sole(K,true), Heel=Sole(K,false);
            const float Phase=FMath::Frac(M.Step+K*.5f);
            const bool Load=M.Pace<.6f || Phase<.28f || (Phase>.92f && M.Pace>1.f);
            const bool CloseToTurf=FMath::Min(Toe.Z,Heel.Z)<(M.Supporting[K]?18.:13.);
            if (!Load || !CloseToTurf) { M.Supporting[K]=false; continue; }
            const FVector Mid=(Toe+Heel)*.5;
            if (!M.Supporting[K]) M.SupportPoint[K]=FVector(Mid.X,Mid.Y,.25);
            M.Supporting[K]=true;
            // Bring the heel down without pinning the trailing foot during push-off.
            const float Unload=M.Pace>.6f && Phase<.5f ? Ease(.19f,.28f,Phase) : 0.f;
            // Blend in behind the hips, and let the last plant go
            // gradually over the final four supported recovery steps.
            const float FootSupport=Backfield.recoverySteps>0 ?
                Ease(0,5,float(Backfield.recoverySteps)) : Ease(.015f,.126f,Game.clock-Physical.ReleaseClock);
            const float Alpha=FootSupport*(1-Unload);
            FVector Span=Toe-Heel;
            const FVector FlatSpan(Span.X,Span.Y,0.);
            if (FlatSpan.Size()>5. && FMath::Abs(Span.Z)<28.)
            {
                const auto Foot=JointIndex[10+K];
                const FQuat Flatten=FQuat::Slerp(FQuat::Identity,FQuat::FindBetweenVectors(Span,FlatSpan),Alpha);
                const auto WorldQ=World.GetRotation();
                const auto LocalQ=CS[BoneParents[Foot]].GetRotation().Inverse()*WorldQ.Inverse()*Flatten*WorldQ*Bone(10+K).GetRotation();
                Local[Foot].SetRotation(LocalQ.GetNormalized());
                CS[Foot]=Local[Foot]*CS[BoneParents[Foot]];
                CS[JointIndex[22+K]]=Local[JointIndex[22+K]]*CS[Foot];
            }
            const FVector Now=(Sole(K,true)+Sole(K,false))*.5;
            FVector Offset=M.SupportPoint[K]-Now;
            if (Offset.Size2D()>24.) { M.Supporting[K]=false; Offset.X=Offset.Y=0; }
            Offset.Z=.2-FMath::Min(Sole(K,true).Z,Sole(K,false).Z);
            PlaceFoot(K,Offset.GetClampedToMaxSize(24.)*Alpha);
        }
        if (OneCheck && DuelActor && (Physical.Tick>=0 || Skill.Spinning() || Skill.Hurdling()))
        {
            const auto L=Sole(0,true),R=Sole(1,true);
            UE_LOG(LogTemp,Display,TEXT("Stud frame=%d actor=%d spin=%.2f body=%.2f left=%.2f,%.2f,%.2f,%.2f right=%.2f,%.2f,%.2f,%.2f"),
                DrillTick,I,SpinYaw,Root.Rotator().Yaw,L.X,L.Y,L.Z,Sole(0,false).Z,R.X,R.Y,R.Z,Sole(1,false).Z);
        }
        static const bool PoseBench=FParse::Param(FCommandLine::Get(),TEXT("PoseBench"));
        static const bool ArchiveReceiver=FParse::Param(FCommandLine::Get(),TEXT("ReceiverArchive"));
        const bool ExportCatch=ArchiveReceiver && PassCheck && Practice.grid>=0 && I==1 && TrackID>=0;
        if (Dt>0 && (ExportCatch || (PoseBench && (PassCheck ? I<2 : OneCheck && (I==3 || I==10)))))
        {
            // Sample the rendered skeleton, in metres and right-handed field coordinates.
            FString Row=FString::Printf(TEXT("BenchRig,%d,%d,%d,%.4f"),ExportCatch?TrackID:PassLab?(PassFrame-1)/340:5,
                ExportCatch?FMath::RoundToInt(60*WindowAge):PassLab?(PassFrame-1)%340:DrillTick,I,Physical.Influence(I));
            for (const int J : FPhysicalPose::Joint)
            {
                const FVector Pos=World.TransformPosition(Bone(J).GetTranslation())*.01;
                const FQuat Q=World.GetRotation()*Bone(J).GetRotation()*Rest(J).GetRotation().Inverse();
                Row+=FString::Printf(TEXT(",%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%.5f"),Pos.X,-Pos.Y,Pos.Z,-Q.X,Q.Y,-Q.Z,Q.W);
            }
            for (auto Point : {World.TransformPosition(GripPoint(0)),World.TransformPosition(GripPoint(1)),Sole(0,false),Sole(1,false)})
                Row+=FString::Printf(TEXT(",%.4f,%.4f,%.4f"),Point.X*.01,-Point.Y*.01,Point.Z*.01);
            UE_LOG(LogTemp,Display,TEXT("%s"),*Row);
        }
        const FVector Held = GripPoint(1);
        Palm[I] = World.TransformPosition(Held);
        Elbows[I]=World.TransformPosition(Bone(5).GetLocation());
        FarElbows[I]=World.TransformPosition(Bone(4).GetLocation());
        NearWrists[I]=World.TransformPosition(Bone(21).GetLocation());
        FarWrists[I]=World.TransformPosition(Bone(20).GetLocation());
        Chests[I]=World.TransformPosition(Bone(14).GetLocation());
        Other[I] = World.TransformPosition(GripPoint(0));
        if(Tracks && Dt>0 && !Hide && !InMenu && !Portrait && !Lab && !KitCheck && !ArenaStudy)
        {
            SampleWear(I,CS,World,P.v.length(),Game.serial,Dt,
                Skill.Spinning() || (Skill.Kind>=FDuelMove::CutLeft && Skill.Kind<=FDuelMove::CutRight),
                Skill.Diving() || M.Dive>.45f || DiveCatch || Physical.Recovery[I].Active(),Skill.Hurdling());
        }
        if (Swinging && !Elbow && !Punting)
        {
            Local[JointIndex[1]].SetTranslation(Bone(0).InverseTransformPosition(Held));
            CS[JointIndex[1]] = Local[JointIndex[1]]*Bone(0);
        }
        Crown[I]=World.TransformPosition(Bone(1).GetTranslation());
        if(PassLab && !KickActive && Dt>0)
        {
            auto& Shape=PadShapes[I];
            EarlierPads[I]=Shape;
            Shape.count=0;
            Shape.root=P.p;
            auto Cap=[&](int J,float R)
            {
                const auto W=World.TransformPosition(Bone(J).GetTranslation())*.01;
                return Yard::Pads::Volume{{float(W.Y),float(W.X)},float(W.Z),R};
            };
            const auto ChestPad=Cap(14,.235f);
            Shape.add(Cap(1,(Physical.MissingKit[I]&2)?.113f:.183f));Shape.add(Cap(12,.205f));Shape.add(ChestPad);
            Shape.span(ChestPad,Cap(15,.15f),.223f);
            Shape.span(ChestPad,Cap(12,.2f),.196f);
            for(int L=0;L<2;++L)
            {
                Shape.add(Cap(2+L,.15f));
                Shape.span(Cap(2+L,0),Cap(4+L,0),.106f);
                Shape.add(Cap(20+L,.083f));
                Shape.add(Cap(10+L,.096f));
                Shape.span(Cap(10+L,0),Cap(22+L,0),.088f);
                Shape.span(Cap(6+L,0),Cap(8+L,0),.144f);
                Shape.add(Cap(8+L,.12f));
                Shape.span(Cap(8+L,0),Cap(10+L,0),.091f);
                Shape.add(Cap(4+L,.096f));
                Shape.span(Cap(4+L,0),Cap(20+L,0),.084f);
            }
        }
        if (OneHit || SevenPair || TackleReview) Landmarks[I][14]=World.TransformPosition(Bone(12).GetTranslation());
        if (DuelActor) for (int J : {4,5,8,9}) Landmarks[I][J]=World.TransformPosition(Bone(J).GetTranslation());
        if(PassLab && Backfield.fumbled){Landmarks[I][12]=Palm[I];Landmarks[I][13]=Other[I];}
        if (StrikePose && IsRunner) Landmarks[I][15]=Chests[I];
        if (StrikePose || Special.Weight>0)
        {
            Landmarks[I][12]=Palm[I];
            Landmarks[I][13]=World.TransformPosition(Bone(5).GetLocation());
            Landmarks[I][15]=Chests[I];
            for(int K=0;K<2;++K)
            {
                Landmarks[I][8+K]=World.TransformPosition(Bone(8+K).GetLocation());
                Landmarks[I][10+K]=World.TransformPosition(Bone(10+K).GetLocation());
            }
        }
        if (StrikePose || Special.Weight>0)
            for (int K=0;K<2;++K)
            {
                Landmarks[I][16+K]=Sole(K,false);
                Landmarks[I][18+K]=Sole(K,true);
            }
        if (OneHit || Seven)
        {
            SkinShirt(I,CS);
        }
        else Print[I]->SetRelativeTransform(Relative(14));
        if(Equipment.Active)
        {
            auto& S=Equipment.Suit[I];
            const bool Play=!Ready && !Hide && !Portrait && !Lab && !ArenaStudy && !Swinging && !InMenu;
            if(S.Id!=AthleteID[I] || Game.serial!=S.Serial || Ready || Lost || Swinging)
            {
                S=FImpactKit::FSuit{};
                S.Id=AthleteID[I];S.Serial=Game.serial;
            }
            S.Seen=true;
            S.Enabled=Play;
            S.Width=CapWidth[I];
            S.Shock=0;
            if(PassLab && PassDuel() && !Backfield.fumbled && I==Physical.Actor[0] && !RepCall)
            {
                // Torso tackles need not touch the helmet. Combine approach
                // speed with measured change of pace after actual contact.
                const float Change=(Backfield.entrySpeed-P.v).length();
                if(Physical.Tick>0 && Physical.Tick<=10 && Change>2.f)
                    S.Shock=FMath::Min(Backfield.closing*4.1f,Change*11.f);
                else if(Physical.Socket<0 && Physical.Actor[1]>=0 &&
                    (P.p-Game.m[Physical.Actor[1]].p).length()<.65f && Game.block[Physical.Actor[1]].other<0)
                    S.Shock=Backfield.closing*3.7f;
            }
            for(int K=0;K<5;++K)
            {
                const int B=Equipment.Indices[K];
                S.Mount[K]=CS[B]*World;
                if(K<3)S.Parent[K]=CS[BoneParents[B]]*World;
            }
            const auto Torso=Relative(14)*World;
            S.Up=Torso.GetUnitAxis(EAxis::Z);
            S.Forward=Torso.GetUnitAxis(EAxis::X);
            S.Across=Torso.GetUnitAxis(EAxis::Y);
            for(int K=0;K<2;++K)
            {
                // The upper shell rides the clavicle. The lower cuff blends
                // into the bicep, allowing the arm to move underneath it.
                auto& Mount=S.Mount[K];
                const auto Arm=Relative(2+K)*World;
                const auto Swing=Arm.GetRotation()*((Relative(16+K)*World).GetRotation().Inverse());
                Mount.SetRotation((FQuat::Slerp(FQuat::Identity,Swing,.23)*Mount.GetRotation()).GetNormalized());
                S.Now[K]=Mount.GetLocation()+S.Up*3.+S.Across*((K?1.:-1.)*(2.+12.*(S.Width-1.)));
                S.Now[FImpactKit::HandL+K]=World.TransformPosition(GripPoint(K));
                S.Now[FImpactKit::ElbowL+K]=World.TransformPosition(Bone(4+K).GetLocation());
                S.Now[FImpactKit::KneeL+K]=World.TransformPosition(Bone(8+K).GetLocation());
            }
            S.Now[FImpactKit::Shell]=Crown[I];
            S.Now[FImpactKit::Hip]=World.TransformPosition(Bone(12).GetLocation());
            S.Now[FImpactKit::Chest]=Chests[I]+S.Up*12.;
            for(int K=0;K<3;++K)S.Load[K]=Physical.KitLoad[I][K];
        }
        else
        {
            HelmetMark[I]->SetRelativeTransform(Relative(1));
            Body->RefreshBoneTransforms();
        }
        if (Lab && I == LabPlayer)
        {
            for (int L=0; L<JointCount; ++L)
                LabJoints[L] = World.TransformPosition(Bone(L).GetTranslation());
            auto *J = Landmarks[I];
            for (int K=0; K<2; ++K)
            {
                J[K] = LabJoints[2+K];
                J[2+K] = LabJoints[4+K];
                J[4+K] = LabJoints[20+K];
                J[6+K] = LabJoints[6+K];
                J[8+K] = LabJoints[8+K];
                J[10+K] = LabJoints[10+K];
                J[16+K] = Sole(K,false);
                J[18+K] = Sole(K,true);
            }
            J[12]=LabJoints[15]; J[13]=LabJoints[1]; J[14]=LabJoints[12]; J[15]=LabJoints[14];
        }
    }
    if(Equipment.Active)
    {
        Equipment.Step(Dt,!Ready && !Dead && !RepCall && !InMenu);
        Equipment.Draw(ImpactSpray,Stains,Follow->GetActorLocation());
        for(int I=0;I<Yard::lineupSize();++I)if(Equipment.Suit[I].Seen)PoseEquipment(I);
    }
    MotionSerial = Ready ? -2 : Game.serial;
    const int Holder = Game.call == Yard::Pick && Game.hit >= 7 ? Game.hit : Game.carrier;
    const FTransform Grip = Bodies[Holder]->GetComponentTransform();
    FVector Ball = Grip.TransformPosition(FVector(19, 25, 133));
    FRotator Spin = Grip.Rotator() + FRotator(12, 0, 0);
    auto CatchPoint = [&](int J) { return (Palm[J] + Other[J]) * .5 + FVector(0, 0, 3); };
    if (PassLab && Game.passing)
    {
        // Use one grip for both the wind-up and the physical launch. Keep
        // the centre clear of the glove as the wrist turns over.
        const FVector ThrowGrip=GameFlow ?
            Palm[0]+(Palm[0]-NearWrists[0]).GetSafeNormal()*8.4+FVector::UpVector*4. :
            Palm[0]+FVector(0,0,5);
        if (!Practice.airborne && Game.travel+.0001f>=Release)
        {
            const FVector LaunchHand=ThrowGrip;
            Practice.plant=FMath::Frac(Movers[Game.receiver].Step)<.5f?1.f:-1.f;
            const float Across=FMath::FRandRange(-1.f,1.f);
            const float Along=FMath::FRandRange(-1.f,1.f);
            Practice.launch(Game,{float(LaunchHand.Y*.01),float(LaunchHand.X*.01)},float(LaunchHand.Z*.01),Across,Along);
            Game.ctrl=UserSlot();
            UE_LOG(LogTemp,Display,TEXT("Throwing release type=%d flight=%.3f height=%.2f speed=%.2f grade=%.1f"),int(Practice.type),Game.duration-Release,Game.z,Practice.releaseSpeed,Practice.releaseGrade);
        }
        if (Practice.airborne)
        {
            Ball=Field(Game.ball,Game.z*100);
            Spin=FRotator(Practice.tumble,Practice.yaw,Practice.spiral);
        }
        else
        {
            Ball=ThrowGrip;
            Spin=FRotator(9+35*Ease(0,.55f*Release,ThrowTime),Movers[0].Yaw,10);
            if(DynamicMotion && !Game.releaseHit.active() && !Practice.discard)
            {
                // Roll the nose into the passing lane before separation.
                // Use the QB's current read only. The actual launch still
                // resolves from the final grip on the normal release tick.
                const float Range=(Game.aim-Game.from).length();
                const float Speed=Practice.type==PassDrill::Bullet?24.f:Practice.type==PassDrill::Touch?20.f:16.f;
                const float Pitch=FMath::RadiansToDegrees(FMath::Atan2(.5f*PassDrill::Gravity*Range,Speed*Speed));
                Spin.Pitch=Mix(Spin.Pitch,Pitch,Ease(Release-.13f,Release,ThrowTime));
            }
        }
    }
    else if (PassLab && Practice.phase==PassDrill::Miss && !HasPick())
    {
        Ball=Field(Game.ball,Game.z*100);
        Spin=FRotator(Practice.tumble,Practice.yaw,Practice.spiral);
    }
    else if (Game.passing)
    {
        const FVector HandPoint = Palm[0] + FVector(0, 0, 5);
        if (ThrowTime <= Release || ReleasePoint.IsZero())
            ReleasePoint = HandPoint;
        // This set play ends in a crossing catch. Lead the receiver to the actual
        // reception point so the ball never snaps sideways on the final frame.
        const auto Delta = (Fourth ? Yard::V{-1.5f, 31.4f} : Game.aim) - Game.from;
        // Rejoin the simulation at the wall so the visual bounce and style cue coincide.
        const float Join =
            Game.bankIntent && FMath::Abs(Delta.x) > .001f
                ? FMath::Clamp((Game.wall - Game.from.x) / Delta.x, Release / Game.duration + .02f, 1.f)
                : 1.f;
        const float T =
            ThrowTime >= Join * Game.duration
                ? ThrowTime / Game.duration
                : Join * FMath::Clamp((ThrowTime - Release) / (Join * Game.duration - Release), 0.f, 1.f);
        auto Projected = Game.from + Delta * T;
        const bool Bounced = Game.bankIntent && Yard::mag(Projected.x) >= Yard::Boards;
        if (Bounced)
            Projected.x = 2 * Game.wall - Projected.x;
        float Arc = FMath::Min(16.f, 4 + Game.duration * 6);
        Ball = Field(Projected, 155 + 100 * T * (1 - T) * Arc) +
               (ReleasePoint - Field(Game.from, 155)) * (1 - Ease(0, FMath::Min(.27f, Join), T));
        if (Fourth || Game.bankIntent)
            Ball = FMath::Lerp(Ball, CatchPoint(Game.receiver), Ease(.89f, 1, T));
        else
        {
            // Lead the moving hands while retaining forward flight. Correct
            // the endpoint offset instead of attracting the ball to the
            // current palms (which can arrest short throws before arrival).
            const float Left = Game.duration-ThrowTime;
            const float Window=FMath::Min(.145f,(Game.duration-Release)*.48f);
            if (Left<Window)
            {
                const auto V=Game.m[Game.receiver].v;
                const FVector Arrival=CatchPoint(Game.receiver)+Field(V*Left,0);
                const FVector Correction=(Arrival-Field(Game.aim,155)).GetClampedToMaxSize(210.);
                const float Weight=1-RushAir::ReadCatch(Game).missed;
                Ball+=Correction*(Weight*Ease(0,Window,Window-Left));
            }
        }
        Spin = Field({Bounced ? -Delta.x : Delta.x, Delta.y}, (1 - 2 * T) * Arc * 100).Rotation();
        Spin.Roll = T * 1260;
    }
    else
    {
        ReleasePoint = FVector::ZeroVector;
        if (Game.call == Yard::Incomplete)
        {
            Ball = Field(Game.ball,
                         11 + 144 * FMath::Max(0.f, 1 - Game.after * 3) +
                             22 * FMath::Abs(FMath::Sin(Game.after * 13)) * FMath::Exp(-Game.after * 2));
            Spin.Pitch = Game.after * 410;
        }
        else if (Game.call == Yard::Touchdown)
            Ball = FMath::Lerp(Ball, Palm[Holder] + FVector(0, 0, 6), Ease(.12f, .54f, Game.after));
        else
        {
            if (Holder == 0 && !Game.committed && !Portrait && !Dead && !(PassLab && DuelMoves[0].Kind))
                Ball = FMath::Lerp(Ball, CatchPoint(Holder) + FVector(0, 0, 6),
                                   1 - Ease(.25f, 5.5f, Movers[0].Pace));
            Ball = FMath::Lerp(Ball, CatchPoint(Holder), Movers[Holder].Reach);
        }
    }
#include "AirBall.inl"
    if(GameFlow && BallCover>0 && !Game.passing && !Dead && !Backfield.fumbled && Holder==UserSlot())
        Ball=FMath::Lerp(Ball,CatchPoint(Holder),double(BallCover));
    if (!Game.passing && Physical.Weight>0 && Holder==Physical.Actor[0])
    {
        FVector Tuck=FMath::Lerp(Palm[Holder],Elbows[Holder],.22);
        Tuck+=(Chests[Holder]-Tuck).GetSafeNormal()*5;
        Tuck.Z=FMath::Max(11.,Tuck.Z);
        Ball=FMath::Lerp(Ball,Tuck,double(Physical.Weight));
        Spin=FQuat::Slerp(Spin.Quaternion(),(Palm[Holder]-Elbows[Holder]).Rotation().Quaternion(),Physical.Weight).Rotator();
    }
    if (Game.pitchTime>0 && Game.phase==Yard::Live && Physical.Weight<=0)
    {
        const float ArcT=1-Game.pitchTime/.22f;
        Ball=FMath::Lerp(Field(Game.pitchStart,133),Ball,double(ArcT))+FVector(0,0,110*ArcT*(1-ArcT));
        Spin.Roll=ArcT*360;
    }
    if ((FieldControl || SevenPair) && Holder==(PassLab?Game.carrier:Physical.Actor[0]) && DuelMoves[0].Stretch)
    {
        const float ReachWeight=DuelMoves[0].Extension()*(1-Physical.Weight);
        const auto Axis=DuelMoves[0].Axis;
        Ball=FMath::Lerp(Ball,CatchPoint(Holder),double(ReachWeight));
        Spin=FQuat::Slerp(Spin.Quaternion(),FVector(Axis.y,Axis.x,0).Rotation().Quaternion(),ReachWeight).Rotator();
        if (OneCheck && ReachWeight>.95f)
            UE_LOG(LogTemp,Display,TEXT("BallReach frame=%d hands=%.1f/%.1f"),DrillTick,FVector::Dist(Palm[Holder],Ball),FVector::Dist(Other[Holder],Ball));
    }
    if (ReviewLens && Game.receiver>=1 && Game.receiver<=6)
    {
        const int R=Game.receiver;
        UE_LOG(LogTemp,Display,TEXT("LensGrip,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f"),
            TestFrame-31,Ball.X,Ball.Y,Ball.Z,FVector::Dist(Palm[R],Ball),FVector::Dist(Other[R],Ball),
            Movers[R].Reach,Movers[R].AirCatch.Z);
    }
    if (BlendTest && Game.passing && Game.travel<=Release)
        UE_LOG(LogTemp,Display,TEXT("BlendWindup,%d,%.4f,%.4f,%.3f,%.3f"),TestFrame-31,Game.travel,Release,Movers[0].Fall,FVector::Distance(Ball,Palm[0]));
    if (Fourth && Game.phase == Yard::Live && Game.clock < .15f)
        Ball = FMath::Lerp(Field({0, Game.spot - .45f}, 26), Ball, Ease(0, .15f, Game.clock));
    if (Fourth && Ready)
        Ball = Field({0, Game.spot - .45f}, 26);
    if (After)
    {
        const FVector Center = Field(Game.m[Game.carrier].p, 0);
        float Drop = Kick ? Ease(331, 356, Frame) : 0;
        Ball = FMath::Lerp(Ball, Center + FVector(2 + Drop * 75, 22 + Drop * 48, 38 - 28 * Drop + Wince * 15),
                           Ease(207, 230, Frame));
        Spin = FRotator(Mix(Spin.Pitch, 23 + Drop * 157, Ease(207, 230, Frame)), Spin.Yaw, Drop * 205);
    }
    if (PassLab && (Ready || (!Game.passing && Holder==0 && !Game.committed && !DuelMoves[0].Kind && Game.call!=Yard::Incomplete)))
        Ball=Ready ? Palm[0]+FVector(0,0,4) : CatchPoint(0);
    // Snap from the center through to the QB before the exchange window.
    if(PassLab && Backfield.spread && (Ready || Game.clock<.155f))
    {
        const FVector SnapSpot=Field({Game.m[6].p.x,Game.spot-.10f},16);
        const double T=Ready?0.:Ease(0,.155f,Game.clock);
        Ball=FMath::Lerp(SnapSpot,Ball,T)+FVector(0,0,54*T*(1-T));
        Spin.Pitch=FMath::Lerp(38.,Spin.Pitch,T);
    }
    if(PassLab && Backfield.exchange)
        Ball=FMath::Lerp(Ball,CatchPoint(Yard::Scrimmage::Back),double(Ease(.025f,.19f,Backfield.mesh)));
    if (PassLab && Practice.phase==PassDrill::Complete && Practice.intent==PassDrill::LayoutCatch)
    {
        FVector Secure=CatchPoint(Game.carrier);
        if (DuelMoves[0].Diving() && !Game.passing && !Backfield.fumbled)
        {
            // During the dive a free arm can swing wide to brace for the
            // ground. Keep the secured ball against the carrying glove.
            const FVector SecuredPalm=Palm[Game.carrier];
            Secure=SecuredPalm+(Secure-SecuredPalm).GetClampedToMaxSize(10.);
        }
        Ball=FMath::Lerp(Ball,Secure,double(Ease(.02f,.17f,Practice.since)));
    }
    if (PassLab && !Contest.Racing && !Contest.Special() && Practice.airborne && Game.passing && Dt>0 &&
        (AirMoves[Game.receiver].Diving() || AirMoves[Backfield.nearest(Game,Game.receiver,DeepCorner.active,Physical.Actor[1])].Diving() ||
        !OfferMoss(Game.receiver,Backfield.nearest(Game,Game.receiver,DeepCorner.active,Physical.Actor[1]))))
    {
        const int Slot=PassImpact()?Physical.Actor[1]:Backfield.nearest(Game,Game.receiver,DeepCorner.active,Physical.Actor[1]);
        auto& Opponent=CoverFor(Slot);
        if(Backfield.gloveSlot!=Slot) { Gloves.sampled=false;Backfield.gloveSlot=Slot; }
        const FVector Hands[4]={Other[Game.receiver],Palm[Game.receiver],Other[Slot],Palm[Slot]};
        Yard::V Points[4]{};float Heights[4]{};
        for(int J=0;J<4;++J)
        {
            Points[J]={float(Hands[J].Y*.01),float(Hands[J].X*.01)};
            Heights[J]=float(Hands[J].Z*.01);
        }
        Gloves.sample(Game,Points,Heights,Practice.surface());
        const auto DrawRoll=[&](){return PassCheck || PassFilm ? .50f : FMath::FRand();};
        const auto ArrivalVelocity=Game.m[Game.receiver].v;
        float LeftGap=Gloves.now[0].distance(), RightGap=Gloves.now[1].distance();
        const bool Layout=Practice.intent==PassDrill::LayoutCatch;
        const bool DiveGrip=!AirMoves[Game.receiver].Diving() && (Layout || Practice.loose) && (Practice.loose || Practice.left(Game)<.07f) && Gloves.dive(LeftGap,RightGap);
        const bool RunningGrip=!Layout && !Practice.loose && !AirMoves[Game.receiver].Diving() &&
            Practice.grid<0 && Practice.left(Game)<.036f &&
            Gloves.receive(LeftGap,RightGap);
        int Falling=0;
        if(PassImpact())
        {
            for(int K=0;K<2;++K)
            {
                const int J=Physical.Actor[K];
                const FVector Hip=Landmarks[J][14], SpineUp=Crown[J]-Hip;
                if (Physical.Recovering || (K?Physical.DefenderDown:Physical.Grounded) || Hip.Z<73 ||
                    SpineUp.Z<.78*SpineUp.Size())
                    Falling|=1<<K;
            }
        }
        // A regular two-handed layout uses its usual hands rating. When
        // the body is falling, a lone palm can still save a loose pass.
        if(!DiveGrip && Layout && Movers[Game.receiver].Dive>.42f) Falling|=1;
        // A recovering receiver can trap the ball even before the planned
        // route window. Use the actual swept palm, once per touch.
        if(PassImpact() && !Physical.Resumed && !DiveGrip && Physical.Weight>.25f) Falling|=1;
        if(Physical.Recovery[Game.receiver].Active())Falling|=1;
        if(Physical.Recovery[Slot].Active())Falling|=2;
        if(AirMoves[Game.receiver].Diving())Falling&=~1;
        if(AirMoves[Slot].Diving())Falling&=~2;
        const int PalmHit=Gloves.first(Falling);
        const auto BeforeResult=Opponent.result;
#include "AirDiveContact.inl"
        else if(PalmHit>=0)
        {
            const int J=PalmHit<2?Game.receiver:Slot;
            static const bool RareCheck=FParse::Param(FCommandLine::Get(),TEXT("RareCheck"));
            const bool Won=Gloves.contest(Game,Practice,Opponent,PalmHit,(PassFilm || PassCheck) && RareCheck?.05f:DrawRoll());
            UE_LOG(LogTemp,Display,TEXT("Falling palm player=%d glove=%d chance=%.3f caught=%d tick=%d height=%.3f"),
                J,PalmHit,Gloves.chance,int(Won),Physical.Tick,Game.z);
        }
        else
        {
            if(!AirMoves[Slot].Diving() && Opponent.active && !Opponent.stopped() && !(Falling&2) && !(Gloves.blocked&2) && Game.z>Practice.surface())
            {
                const Yard::V DBHands[2]={Points[2],Points[3]};
                const float DBHeight[2]={Heights[2],Heights[3]};
                Opponent.contact(Game,Practice,DBHands,DBHeight,DrawRoll(),(PlayCorner || MatchNet.Active()) && Slot==UserCorner && CoverMove.AirTick()>0 && !CoverMove.Landed());
                if(Opponent.result==Yard::Cornerback::Breakup) Gloves.blocked|=2;
            }
            for(int Index:Yard::Scrimmage::Defense)
            {
                auto& Extra=CoverFor(Index);
                if(Index==Slot || AirMoves[Index].Diving() || !Game.passing || !Extra.active || Extra.stopped() || Practice.loose || Game.z<=Practice.surface())continue;
                const int J=Extra.slot;
                const Yard::V Both[2]={{float(Other[J].Y*.01),float(Other[J].X*.01)},{float(Palm[J].Y*.01),float(Palm[J].X*.01)}};
                const float H[2]={float(Other[J].Z*.01),float(Palm[J].Z*.01)};
                Extra.contact(Game,Practice,Both,H,DrawRoll(),(PlayCorner || MatchNet.Active()) && J==UserCorner && CoverMove.AirTick()>0 && !CoverMove.Landed());
            }
            if(Game.passing && Practice.loose && Practice.lastImpact<Game.travel && DiveGrip && !(Falling&1))
            {
                Practice.loose=false;Practice.catchTime=Game.travel;
                Practice.resolve(Game,LeftGap,RightGap,DrawRoll(),true);
                if(Practice.dropped)Gloves.blocked|=1;
            }
            else if(!AirMoves[Game.receiver].Diving() && Game.passing && !Practice.loose && !(Falling&1) && !(Gloves.blocked&1) &&
               (Layout?DiveGrip:RunningGrip || (Practice.due(Game) && Game.z>Practice.surface())))
            {
                if(Layout || RunningGrip) Practice.catchTime=Game.travel;
                if(Practice.grid>=0)
                    UE_LOG(LogTemp,Display,TEXT("WindowTest %d %d %.4f %.4f %.4f %.4f"),
                        Practice.grid,Practice.receiverTrack(),LeftGap,RightGap,
                        FVector::Distance(Ball,Crown[Game.receiver])*.01f,FVector::Distance(Ball,Chests[Game.receiver])*.01f);
                Practice.resolve(Game,LeftGap,RightGap,DrawRoll(),true);
                if(Practice.dropped) Gloves.blocked|=1;
                if(Practice.phase==PassDrill::Complete) Opponent.result=Yard::Cornerback::Open;
            }
        }
        // The other zone defender has independent swept glove contact.
        // A loose ball is playable by the back and quarterback as well.
        if(!DiveTouch && Game.passing && Practice.loose && Game.z>Practice.surface())
        {
            for(int J:Yard::Scrimmage::Defense)
            {
                auto& Help=CoverFor(J);
                if(J==Slot || AirMoves[J].Diving() || !Game.passing || !Help.playingBall() || Help.stopped())continue;
                const Yard::V HelpHands[2]={{float(Other[J].Y*.01),float(Other[J].X*.01)},
                    {float(Palm[J].Y*.01),float(Palm[J].X*.01)}};
                const float HZ[2]={float(Other[J].Z*.01),float(Palm[J].Z*.01)};
                Help.contact(Game,Practice,HelpHands,HZ,DrawRoll());
            }
            for(int J : Yard::Scrimmage::Offense)if(J!=Game.receiver)
            {
                if(AirMoves[J].Diving() || !PracticeActive(J) || !Game.passing || Backfield.seek[J]<.48f || Backfield.cooldown[J]>Game.travel)continue;
                const float NearGrip=FVector::Dist(Palm[J],Ball),FarGrip=FVector::Dist(Other[J],Ball);
                if(FMath::Min(NearGrip,FarGrip)>14 || FMath::Max(NearGrip,FarGrip)>19)continue;
                Backfield.cooldown[J]=Game.travel+.26f;
                const bool OffBalance=Physical.Tick>=0 && Physical.Actor[0]==J &&
                    (Physical.Grounded || Landmarks[J][14].Z<73);
                Practice.chance=OffBalance?Yard::FlightGloves::odds(Game.ability(J),true):
                    PassDrill::secureChance(PassDrill::AutoCatch,Game.ability(J).hands,
                    FMath::Min(NearGrip,FarGrip)*.01f);
                Practice.chance=Practice.gripChance(Practice.chance);
                if(DrawRoll()<Practice.chance)
                {
                    LiveRun(J);Gloves.winner=-1;Practice.loose=false;
                    UE_LOG(LogTemp,Display,TEXT("Live rebound by player=%d"),J);
                }
            }
        }
        if(Gloves.winner>=0)
        {
            Backfield.catchBeat(Gloves.chance,true);
            UE_LOG(LogTemp,Display,TEXT("Palm win odds=%.3f superSlow=%d"),Gloves.chance,int(Backfield.rare));
        }
        else Backfield.catchBeat(Practice.chance,Practice.phase==PassDrill::Complete);
        if(!HasPick() && Practice.phase==PassDrill::Complete && !MatchClock.kickRun)
        {
            int Traffic=0;
            for(int J:Yard::Scrimmage::Defense)
                if(PracticeActive(J) && Game.m[J].down<=0 && (Game.m[J].p-Game.m[Game.carrier].p).length()<=2.35f)++Traffic;
            if(Traffic>=2){Backfield.crowded=true;Backfield.highlight=1.8f;}
        }
        if(HasPick())
        {
            const int Picked=Game.carrier;
            Movers[Picked].Reach=1.f;
            Movers[Picked].CatchYaw=Movers[Picked].Yaw;
            LiveRun(Picked,true);
        }
        if(DiveTouch && Practice.phase==PassDrill::Complete)
        {
            // Transfer the exact dive clock into the carrier role. The
            // landing must not begin at a predefined point in the flight.
            auto& Dive=DuelMoves[0];
            Dive=AirMoves[Game.carrier];
            Dive.Stretch=false; Dive.SoloRise=Physical.Socket>=0;
            AirMoves[Game.carrier]={};
            Practice.intent=PassDrill::LayoutCatch;
        }
        if(Opponent.stopped() && BeforeResult!=Opponent.result)
            UE_LOG(LogTemp,Display,TEXT("Coverage result=%d route=%d action=%d frame=%d"),int(Opponent.result),Practice.pattern,int(Opponent.action),PassFrame);
        // Glove decisions have priority. Sweep the remaining ball path
        // against helmets, pads and hips, including non-targeted defenders.
        if(Game.passing && Game.z>Practice.surface() && Game.travel-Practice.originTime>Dt &&
           Game.travel-Practice.lastImpact>.105f && Practice.grid<0)
        {
            const FVector Velocity(Practice.velocity.y,Practice.velocity.x,
                Practice.vz-PassDrill::Gravity*(Game.travel-Practice.originTime));
            double Earliest=2.;
            FVector Normal=FVector::ZeroVector;
            int Actor=-1;
            for(int J:Yard::Scrimmage::PlayersOnField)
            {
                if(!PracticeActive(J) || (J==0 && !Practice.loose)) continue;
                // Preserve the receiver's planned glove window.
                if(J==Game.receiver && !Practice.loose && Practice.left(Game)<.12f)continue;
                const auto V=Game.m[J].v;
                const FVector Travel=(Velocity-FVector(V.y,V.x,0))*Dt;
                auto Sweep=[&](FVector Center,double Radius)
                {
                    const FVector Start=(Ball-Center)*.01-Travel;
                    const double A=Travel.SizeSquared(),B=Start|Travel;
                    const double Disc=B*B-A*(Start.SizeSquared()-Radius*Radius);
                    if(A<1e-7 || B>=0 || Disc<0)return;
                    const double T=FMath::Max(0.,(-B-FMath::Sqrt(Disc))/A);
                    if(T>1 || T>=Earliest)return;
                    Earliest=T; Actor=J; Normal=(Start+Travel*T).GetSafeNormal();
                };
                Sweep(Crown[J],(Physical.MissingKit[J]&2)?.155:.225);Sweep(Chests[J],.268);Sweep(Landmarks[J][14],.237);
            }
            if(Actor>=0)
            {
                const auto V=Game.m[Actor].v;
                const FVector Impact=Ball*.01-Velocity*(Dt*(1.-Earliest));
                const auto Old=Game.ball;const float Z=Game.z;
                Game.ball={float(Impact.Y),float(Impact.X)};Game.z=float(Impact.Z);
                if(Practice.carom(Game,{float(Normal.Y),float(Normal.X)},float(Normal.Z),V))
                {
                    Ball=Impact*100;Gloves.sampled=false;
                    for(int K:Yard::Scrimmage::Defense)CoverFor(K).tracking=false;
                    UE_LOG(LogTemp,Display,TEXT("Pad rebound actor=%d speed=%.2f up=%.2f"),Actor,Practice.velocity.length(),Practice.vz);
                }
                else {Game.ball=Old;Game.z=Z;}
            }
        }
        if(Game.passing && Game.z<=Practice.surface())
        {
            Practice.bounce(Game);
            Gloves={};
            for(int K:Yard::Scrimmage::Defense) { auto& CB=CoverFor(K);CB.tracking=CB.readBall=false;CB.wave=0; }
            UE_LOG(LogTemp,Display,TEXT("Pass dead first turf hops=%d"),Practice.hops);
            Ball=Field(Game.ball,Game.z*100);
            Spin=FRotator(Practice.tumble,Practice.yaw,Practice.spiral);
        }
        if(Practice.phase==PassDrill::Complete && !HasPick() && Game.carrier==Game.receiver)
        {
            for(int K:Yard::Scrimmage::Defense)CoverFor(K).result=Yard::Cornerback::Open;
            if(PassDuel())
            {
                // Never restart a hit underway when a palm wins possession.
                if(!PassImpact()) Physical.ResetOne(Game.receiver,Slot,true);
                if(!PassImpact() && Layout && !DiveTouch)
                {
                    auto& Dive=DuelMoves[0];
                    Dive.Begin(FDuelMove::Dive,ArrivalVelocity.length()>1?ArrivalVelocity.unit():Practice.approach,ArrivalVelocity,0,Movers[Game.receiver].Yaw);
                    Dive.Speed=FMath::Clamp(ArrivalVelocity.length(),3.f,8.5f);
                    Dive.Frame=Dive.Windup+8;
                    Dive.Stretch=false; Dive.SoloRise=Physical.Socket>=0;
                }
                Game.ctrl=UserSlot();
                for(int K:Yard::Scrimmage::Defense)
                {
                    auto& State=CoverFor(K);
                    State.wave=State.leap=0;State.readBall=false;
                }
                RepStarted=true;
                LastBallEdge=Ball.X;
                UE_LOG(LogTemp,Display,TEXT("Live catch WR=%d CB=%d solver=%d tick=%d"),Physical.Actor[0],Physical.Actor[1],int(Physical.Socket>=0),Physical.Tick);
            }
        }
        if(!Game.passing && !HasPick())
            UE_LOG(LogTemp,Display,TEXT("Throwing result=%d route=%d type=%d catch=%d hands=%.3f,%.3f depth=%.2f clip=%d track=%d"),
                Practice.phase,Practice.pattern,int(Practice.type),int(Practice.intent),LeftGap,RightGap,Practice.depth,Practice.window.sector,Practice.receiverTrack());
    }
    if(PassLab && !Game.passing && Gloves.winner>=0)
    {
        const int J=Gloves.winner<2?Game.receiver:Game.carrier;
        const FVector SaveGrip=(Gloves.winner%2?Palm[J]:Other[J])+FVector(0,0,3);
        const float Hold=PassImpact() && !Physical.Resumed ? 1.f : 1-Ease(.04f,.29f,Practice.since);
        Ball=FMath::Lerp(Ball,SaveGrip,double(Hold));
        Ball.Z=FMath::Max(11.,Ball.Z);
    }
    static const bool ExportBank=FParse::Param(FCommandLine::Get(),TEXT("ReceiverArchive"));
    if (ExportBank && PassCheck && Practice.grid>=0 && Practice.airborne && Dt>0)
        UE_LOG(LogTemp,Display,TEXT("BenchBall,%d,%d,%.4f,%.4f,%.4f,%d"),Practice.receiverTrack(),
            FMath::RoundToInt(60*(Game.passing ? -Practice.left(Game) : Practice.since)),
            Ball.X*.01,-Ball.Y*.01,Ball.Z*.01,Practice.phase);
    static const bool RecordBench=FParse::Param(FCommandLine::Get(),TEXT("PoseBench"));
    if (RecordBench && Dt>0 && (PassCheck || OneCheck))
        UE_LOG(LogTemp,Display,TEXT("BenchBall,%d,%d,%.4f,%.4f,%.4f,%d"),PassLab?(PassFrame-1)/340:5,
            PassLab?(PassFrame-1)%340:DrillTick,Ball.X*.01,-Ball.Y*.01,Ball.Z*.01,PassLab?Practice.phase:Physical.Tick);
    if(Contest.Special() && Contest.Style==FDuelContest::Moss)
    {
        const int BallOwner=Contest.Actors[Contest.DefenderWins?1:0];
        const FVector Grab=Palm[BallOwner]+FVector(0,0,6);
        Ball=FMath::Lerp(Contest.BallStart,Grab,double(Contest.Stage(0,24)));
        Ball.Z+=12*FMath::Sin(PI*Contest.Stage(0,24));
        Spin=FRotator(32.f-Contest.Stage(24,36)*30,Movers[BallOwner].Yaw,24);
    }
    else if(Contest.Beat>=0 && !Game.passing && !Backfield.fumbled && Holder==Contest.Actors[0])
    {
        Ball=FMath::Lerp(Palm[Holder],Elbows[Holder],.22)+(Chests[Holder]-Palm[Holder]).GetSafeNormal()*5;
        Ball.Z=FMath::Max(Ball.Z,11.);
        Spin=(Palm[Holder]-Elbows[Holder]).Rotation();
    }
    if(PassLab && Backfield.gather>0 && Backfield.recovered==Holder)
    {
        const FVector Pocket=(Palm[Holder]+Other[Holder])*.5+FVector(0,0,3);
        const FVector From=Field(Backfield.pickupPoint,100*Backfield.pickupHeight);
        const float GatherTime=.32f-Backfield.gather;
        Ball=FMath::Lerp(FMath::Lerp(From,Pocket,double(Ease(0,.09f,GatherTime))),Ball,double(Ease(.10f,.32f,GatherTime)));
        Ball.Z=FMath::Max(11.,Ball.Z);
    }
    if(PassLab && Backfield.fumbled)
    {
        Ball=Field(Backfield.spill,100*Backfield.height);
        Spin=FRotator(Backfield.looseBall.tumble,Backfield.looseBall.yaw,Backfield.looseBall.spiral);
    }
#include "CarryBall.inl"
    if(KickActive){Ball=Field(Game.ball,Game.z*100);Spin=FRotator(Kicks.pitch,Kicks.yaw,Kicks.roll);}
    BallMesh->SetWorldScale3D(FVector(Fourth && Game.passing ? 1.f : .805f));
    BallMesh->SetWorldLocationAndRotation(Ball, Spin);
    BallMesh->SetVisibility(!Portrait || Game.carrier == Subject);
    // Samples are now final. Overlap the next independent recovery tick
    // with rendering. Live tackles always use this tick's fresh inputs.
    if(Dt>0 && ((OneHit && FieldControl) || SevenPair || (Seven && !Ready)))
        Physical.AdvanceRecoveries(Game,true);
}


void AYardHUD::PoseEquipment(int I)
{
    const auto& S=Equipment.Suit[I];
    auto* Mesh=Bodies[I];
    const auto Helmet=S.Result(FImpactKit::Shell);
    for(int K=0;K<FImpactKit::Parts;++K)
    {
        const auto& Parent=K>FImpactKit::Shell?Helmet:S.Parent[K];
        Mesh->BoneSpaceTransforms[Equipment.Indices[K]]=S.Result(K).GetRelativeTransform(Parent);
    }
    const bool Flying=S.Loose[0].Free || S.Loose[1].Free || S.Loose[2].Free;
    if(Mesh->BoundsScale!=(Flying?12.f:1.65f))Mesh->SetBoundsScale(Flying?12.f:1.65f);
    const auto Attachment=Helmet.GetRelativeTransform(Mesh->GetComponentTransform());
    HelmetMark[I]->SetRelativeTransform((RefLocal[1]*ParentBind[1]).Inverse()*Attachment);
    Mesh->RefreshBoneTransforms();
}

// Both locally animated players and received poses must skin the print
// against the same torso bones. No extra network data is required.
void AYardHUD::FlushShirts()
{
    TGuardValue<bool> Immediate(DeferShirts,false);
    // Use the final view after camera cuts, possession changes and guest snapshots.
    // Test the animated chest with room for both sleeves and a frame of motion.
    const FVector Eye=Follow->GetActorLocation(), Axis=Follow->GetActorForwardVector();
    int Updated=0,Behind=0;
    for(int I=0;I<Yard::lineupSize();++I)
    {
        const uint32 Bit=1u<<I;
        if(!(DirtyShirts&Bit))continue;
        const auto* Body=Bodies[I];
        if(!Body || !Body->IsVisible()){DirtyShirts&=~Bit;continue;}
        const auto& Bones=Body->GetComponentSpaceTransforms();
        if(!Bones.IsValidIndex(JointIndex[14]))continue;
        const FVector Chest=Body->GetComponentTransform().TransformPosition(Bones[JointIndex[14]].GetLocation());
        if(FVector::DotProduct(Chest-Eye,Axis)<-150.){++Behind;continue;}
        SkinShirt(I,Bones);
        ++Updated;
    }
    static const bool Study=FParse::Param(FCommandLine::Get(),TEXT("ShirtStudy"));
    if(Study)UE_LOG(LogTemp,Display,TEXT("Shirts updated=%d behind=%d"),Updated,Behind);
}

void AYardHUD::SkinShirt(int I,TConstArrayView<FTransform> PoseBones)
{
    if(DeferShirts){DirtyShirts|=1u<<I;return;}
    DirtyShirts&=~(1u<<I);
    const auto Relative=[&](int J)
    {
        return (RefLocal[J]*ParentBind[J]).Inverse()*PoseBones[JointIndex[J]];
    };
    // Match blender_pro.py's shirt skinning. Rigid chest lettering
    // cuts through the lower jersey when the spine folds.
    const FTransform Chest=Relative(14), Lower=Relative(13), PrintBelt=Relative(12), Collar=Relative(0);
    const FTransform Shoulder[]={Relative(16),Relative(17)};
    for (int Section=0;Section<6;++Section)
    {
        auto& Patch=Shirt[I][Section];
        for (int V=0;V<Patch.Bind.Num();++V)
        {
            const FVector Point=Patch.Bind[V];
            FVector Out=Chest.TransformPosition(Point);
            if (Point.Z<120) Out=FMath::Lerp(PrintBelt.TransformPosition(Point),Lower.TransformPosition(Point),Ease(104,120,Point.Z));
            else if (Point.Z<141) Out=FMath::Lerp(Lower.TransformPosition(Point),Out,Ease(120,141,Point.Z));
            else if (Point.Z>=156 && FMath::Abs(Point.Y)<=11)
                Out=FMath::Lerp(Out,Collar.TransformPosition(Point),Ease(157,164,Point.Z));
            else if (FMath::Abs(Point.Y)>11)
                Out=FMath::Lerp(Out,Shoulder[Point.Y>0].TransformPosition(Point),
                    .55f*Ease(137,157,Point.Z)*Ease(11,30,FMath::Abs(Point.Y)));
            Patch.Deformed[V]=Out;
        }
        Print[I]->UpdateMeshSection(Section,Patch.Deformed,{}, {}, {}, {});
    }
    Print[I]->SetRelativeTransform(FTransform::Identity);
}
