#include "YardMode.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"

using Duel=FDuelContest;

void AYardHUD::BeginSpecial(Duel::EStyle Style,int Runner,int Defender,int Helper)
{
    if(Seven) {SevenPair=true;ControlSeat=Game.side;}
    if(Physical.Actor[0]!=Runner || Physical.Actor[1]!=Defender)
        Physical.ResetOne(Runner,Defender,true);
    // OfferRun already qualified this Hit Stick. A crossing hit, counter
    // or double-team can start without the primary defender in a dive.
    Contest.StartRace(Game,Runner,Defender,Style,Helper);
    if(GameFlow && ControlSeat!=0 && ControlSeat!=1)ControlSeat=Yard::defense(Runner)==PlayCorner?0:1;
    Contest.BallStart=FVector(Game.ball.y*100,Game.ball.x*100,Game.z*100);
    DuelMoves[0]=DuelMoves[1]={};
    DuelRequests[0]=DuelRequests[1]=FDuelMove::Idle;
    SpinBuffer=0;
    BalanceDebt=0;
    HaveContactFrame=false;
    BigHit={};
    UE_LOG(LogTemp,Display,TEXT("Signature race style=%d carrier=%d opponent=%d help=%d"),int(Style),Runner,Defender,Helper);
}

bool AYardHUD::OfferRun(int Runner,int Defender,bool Dive)
{
    if(OneCheck || OneFrames || PassFilm || PassCheck || SevenCheck)return false;
    if(Contest.Racing || Contest.Beat>=0 || BigHit.Active() || Physical.Tick>=0 ||
        (PassLab && (!Coverage.active || Backfield.fumbled || Backfield.highlight>0 || Practice.downOnCatch())) ||
        (Seven && (Game.plays || Game.cpuPlays || Game.disputed)))return false;
    const auto& R=Game.m[Runner];
    const auto& D=Game.m[Defender];
    const auto Gap=D.p-R.p;
    if(Gap.length()>6.5f)Contest.RunRoll=false;
    if(Contest.RunRoll || Game.block[Defender].other>=0 || D.down>0 || R.down>0 || DuelMoves[0].Kind || R.v.length()<3.25f)return false;
    const auto V=Dive?DuelMoves[1].Axis*DuelMoves[1].Speed:D.v;
    if(V.length()<4.2f)return false;
    const float Time=Duel::Arrival(R,D,V);
    const float Angle=Yard::Drive::dot(V.unit(),R.v.unit());
    const bool Cross=Time>0 && Angle>-.84f && Angle<.38f;
    const bool Front=Dive && DuelMoves[1].Threat;
    int Helper=-1;
    float Closest=.19f;
    if(Time>0 && (Seven || (PassLab && (DeepCorner.active || HasPick()))))
    {
        for(int J=0;J<Yard::lineupSize();++J)
        {
            if(J==Defender || Game.block[J].other>=0 || (Yard::offense(J))!=(Yard::offense(Defender)))continue;
            if(PassLab && !PracticeActive(J))continue;
            const auto& Other=Game.m[J];
            if(Other.down>0 || Other.v.length()<3 || (Seven && (Game.stumble[J]>0 || Game.block[J].other>=0)))continue;
            if(Yard::Drive::dot((Other.p-R.p).unit(),Gap.unit())>-.24f)continue;
            float When=Duel::Arrival(R,Other,Other.v);
            const auto Intercept=R.p+R.v*Time-Other.p;
            if(When<0 && Intercept.length()<.86f+Time*10.4f &&
               Yard::Drive::dot(Other.v.unit(),Intercept.unit())>.35f)When=Time;
            if(When>0 && FMath::Abs(When-Time)<Closest)
            { Closest=FMath::Abs(When-Time); Helper=J; }
        }
    }
    if(Helper<0 && !Cross && !Front)return false;
    if(!Dive && Time>.30f)return false;
    Contest.RunRoll=true;
    // One draw per approach. Two synchronized lanes take priority.
    const float Roll=FMath::FRand();
    if(Roll>=.15f)return false;
    if(Helper>=0 && (!(Cross || Front) || Roll<.10f))BeginSpecial(Duel::Double,Runner,Defender,Helper);
    else
    {
        const bool Kick=Front && Roll<(Helper>=0?.1325f:.0975f);
        BeginSpecial(Kick?Duel::Classic:Duel::Clothesline,Runner,Defender);
    }
    return true;
}

bool AYardHUD::OfferMoss(int Runner,int Defender)
{
    if(OneCheck || OneFrames || PassFilm || PassCheck || SevenCheck)return false;
    if(Contest.AirRoll || Contest.Racing || Contest.Beat>=0 || Physical.Tick>=0 ||
        Game.m[Runner].down>0 || Game.m[Defender].down>0)return false;
    if(PassLab)
    {
        if(!Coverage.active || Practice.loose || Practice.hops || Practice.tipped || Practice.intent==Yard::PassPractice::LayoutCatch ||
            Practice.left(Game)>.14f || Game.z<1.73f || Game.z>2.85f)return false;
        if((Game.ball-Game.m[Runner].p).length()>1.25f || (Game.ball-Game.m[Defender].p).length()>1.35f)return false;
    }
    else if(!Seven || Game.duel.kind!=Yard::Drive::HighBall)return false;
    Contest.AirRoll=true;
    if(FMath::FRand()>=.15f)return false;
    Game.duel={};
    BeginSpecial(Duel::Moss,Runner,Defender);
    return true;
}

// All three root tracks share the impact clock. Freeze ordinary pursuit
// until the cut is over, including the second check of a split result.
bool AYardHUD::SpecialStep(float H)
{
    if(!Contest.Special())return false;
    auto& C=Contest;
    const int R=C.Actors[0],D=C.Actors[1],J=C.Actors[2];
    const bool Air=C.Style==Duel::Moss;
    const bool Pair=C.Style==Duel::Double;
    const bool Escape=Pair && !C.DefenderWins;
    const bool StepThrough=C.StepThrough();
    const int W=C.DefenderWins?D:R, L=C.DefenderWins?R:D;
    if(HaveContactFrame)DrawContact(1);
    ++C.Beat;
    Game.clock+=H;
    if(C.Beat==1)
    {
        Game.passing=false;
        Game.committed=true;
        Game.carrier=R;
        if(Air && PassLab)
        {
            Practice.airborne=Practice.charging=false;
            Practice.phase=Yard::PassPractice::Complete;
            Practice.intent=Yard::PassPractice::AutoCatch;
            Practice.since=0;
            for(int K:Yard::Scrimmage::Defense)CoverFor(K).wave=0;
            RepStarted=true;
        }
        UE_LOG(LogTemp,Display,TEXT("Signature result style=%d defense=%d high=%d low=%d"),int(C.Style),int(C.DefenderWins),int(C.HighWon),int(C.LowWon));
    }
    const int End=C.EndBeat();
    if(StepThrough && C.Beat>End)
    {
        const auto Exit=C.Entry.length()>.25f?C.Entry.unit():C.Line;
        Game.patient=D;Game.injury=2;
        Game.m[D].down=3.8f; Game.m[D].v={};
        Game.m[R].v=Exit*6.3f; Game.ball=Game.m[R].p;
        {
            Physical.ResetOne(R,D,true);
            Contest={};Contest.RunRoll=true;BigHit={};
            RepStarted=true;
            if(PassLab) { Practice.intent=Yard::PassPractice::AutoCatch;Practice.since=0; }
        }
        HaveContactFrame=false;
        UE_LOG(LogTemp,Display,TEXT("Step through exit carrier=%d injured=%d speed=%.2f"),R,D,Game.m[R].v.length());
        return true;
    }
    if(C.Beat>End && (Air || Escape))
    {
        HaveContactFrame=false;
        C.Released=true;
        UE_LOG(LogTemp,Display,TEXT("Signature release style=%d beat=%d"),int(C.Style),C.Beat);
        {
            const auto Dir=Escape?C.Entry.unit():Yard::V{0.f,Game.dir()*(C.DefenderWins?-1.f:1.f)};
            const int BallOwner=Escape?R:W;
            Game.m[Escape?D:L].down=1.42f;
            Movers[Escape?D:L].Fall=1;
            if(Escape){Game.m[J].down=1.27f;Movers[J].Fall=1;}
            Game.m[BallOwner].v=Dir*(Escape?6.3f:3.8f);
            {
                if(Air)
                {
                    if(BallOwner==D)
                    {
                        CoverFor(D).pick(Game,Practice);
                        LiveRun(D,true);
                    }
                    else
                    {
                        Practice.secure(Game);
                        Game.ctrl=UserSlot();
                        Physical.ResetOne(R,D,true);
                    }
                }
                Contest={};BigHit={};
                Contest.RunRoll=true;
                if(PassLab && Escape){Practice.intent=Yard::PassPractice::AutoCatch;Practice.since=0;}
                Game.ball=Game.m[BallOwner].p;
            }
            return true;
        }
    }
    auto Place=[&](int I,Yard::V From,Yard::V Goal,float T){
        auto& P=Game.m[I];
        const auto Next=From+(Goal-From)*T;
        P.v=(Next-P.p)*60.f; P.p=Next;
    };
    const auto N=C.Line;
    const auto Side=Yard::V{N.y,-N.x};
    if(StepThrough && C.Beat>Duel::Impact)
    {
        const auto Exit=C.Entry.length()>.25f?C.Entry.unit():N;
        const float Fall=C.Stage(Duel::Impact,Duel::FallEnd), Plant=C.Stage(47,55), PushOff=C.Stage(54,64);
        const float Run=FMath::Max(0.f,(C.Beat-61.f)/60.f);
        const auto Drive=C.Spot+N*(-.54f+1.6f*Fall+.52f*Plant+.64f*PushOff)+Side*(.16f*Plant)+Exit*(6.3f*Run);
        Place(R,Drive,Drive,0);
        if(!Physical.Recovery[D].Active())Place(D,C.Spot+N*.54f,C.Spot+N*1.03f,Fall);
    }
    else if(Air)
    {
        const auto Dir=C.DefenderWins?N*(-1.f):N;
        const float Lift=C.Stage(0,25),Land=C.Stage(25,48),Kick=C.Stage(81,94);
        Place(W,C.DefenderWins?C.Start[1]:C.Start[0],C.Spot-Dir*(.28f+.34f*Land-.26f*Kick),Lift);
        Place(L,C.DefenderWins?C.Start[0]:C.Start[1],C.Spot+Dir*(.35f+.54f*Land+1.18f*C.Stage(91,110))+Side*.16f,Lift);
    }
    else
    {
        const float Load=(!Escape && !C.DefenderWins)?C.KickTravel():C.Stage(0,17),Snap=C.Stage(17,33);
        const float Reach=Escape?.49f:C.DefenderWins?(Pair && C.HighWon && !C.LowWon?.345f:.39f):.54f;
        const auto Travel=Escape?C.Entry.unit()*C.Stage(15,50)*3.2f:Yard::V{};
        Place(R,C.Start[0],C.Spot-N*Reach+Travel,Load);
        Place(D,C.Start[1],C.Spot+N*(Reach+(Escape?1.f*C.Stage(20,38):0.f))+Side*(C.DefenderWins || Escape?.43f-.70f*Snap:0.f),Load);
        if(Pair)Place(J,C.ThirdStart,C.Spot-N*(C.LowWon?1.47f:.96f-1.38f*Snap)-Side*(C.LowWon?.11f:.27f+.49f*Snap),Load);
    }
    const auto StartHighlight=[&](){BigHit.Fire(Air?FHitStick::Sky:Escape?FHitStick::VaultEscape:Pair && C.HighWon && C.LowWon?FHitStick::Twin:
            !C.DefenderWins?FHitStick::ReturnKick:C.HitHigh()?FHitStick::LineHit:FHitStick::Clip);};
    if(C.Beat==C.Cue()-4)StartHighlight();
    if(Air && C.Beat==86){BigHit={};BigHit.Fire(FHitStick::Sky);}
    Game.ball=Game.m[Air?W:R].p;
    AnimatePlayers(H);
    if(StepThrough)
    {
        // Release two beats after contact. The defender coasts from these last
        // two poses while the carrier finishes the step and keeps the ball.
        if(C.Beat==Duel::FallRelease)
            Physical.Detach(D,100+End-Duel::FallRelease,true);
        const auto& Fall=Physical.Recovery[D];
        if(C.Beat==Duel::FallRelease || C.Beat==Duel::FallRelease+1 || C.Beat==48 || C.Beat==53 || C.Beat==End)
            UE_LOG(LogTemp,Display,TEXT("Step ragdoll beat=%d age=%d weight=%.2f hip=%.1f ground=%d helmet=%.1f"),
                C.Beat,Fall.Age,Fall.Weight,Landmarks[D][14].Z,Fall.Ground,Crown[D].Z);
        if(C.Beat==Duel::Impact || C.Beat==53)
        {
            const FVector Sole=(Landmarks[R][16]+Landmarks[R][18])*.5;
            UE_LOG(LogTemp,Display,TEXT("Step through beat=%d boot to helmet=%.1f hip=%.1f target=%.1f trail=%.1f"),
                C.Beat,FVector::Distance(Sole,Crown[D]),Landmarks[R][14].Z,Landmarks[D][14].Z,FVector::Distance((Landmarks[R][17]+Landmarks[R][19])*.5,Crown[D]));
        }
        if(BigHit.Active())CaptureContact();
        return true;
    }
    if(!Air && !Escape)
    {
        double Upper=0,Lower=0;
        const FVector Face=Crown[D]-FVector(N.y,N.x,0)*16+FVector(0,0,-3);
        if(!C.DefenderWins)
        {
            for(int K=0;K<2;++K)
                Upper=FMath::Max(Upper,FVector::Distance((Landmarks[R][16+K]+Landmarks[R][18+K])*.5,Face));
        }
        else if(C.HitHigh())
        {
            Upper=FVector::Distance(Crown[R],FMath::ClosestPointOnSegment(Crown[R],Landmarks[D][12],Landmarks[D][13]));
        }
        if(Pair && C.LowWon)
        {
            Lower=1.e6;
            for(int K=0;K<2;++K)for(int T=0;T<2;++T)
            {
                FVector A,B;
                FMath::SegmentDistToSegmentSafe(Landmarks[R][8+K],Landmarks[R][10+K],Landmarks[J][8+T],Landmarks[J][18+T],A,B);
                Lower=FMath::Min(Lower,FVector::Distance(A,B));
            }
        }
        const bool Touch=(!C.DefenderWins?Upper<=8:C.HitHigh() && Upper<=22) || (Pair && C.LowWon && Lower<=15);
        if(!Touch && C.Beat<End)
        {
            if(BigHit.Active())CaptureContact();
            return true;
        }
        if(!BigHit.Fired)StartHighlight();
        C.Released=true;
        HaveContactFrame=false;
        // Hand off the last two real body samples and their velocities.
        const bool Reverse=!C.DefenderWins;
        const int Target=Pair && !C.HighWon ? J:D;
        if(Target!=D)Physical.ResetOne(R,Target,true);
        if(Pair && C.HighWon && C.LowWon) { Physical.Helper=J;Game.m[J].v=N*6.f; }
        else if(Pair)Game.m[Target==D?J:D].down=1.25f;
        const auto Axis=C.Line;
        Game.m[R].v=Axis*(Reverse?2.6f:C.HitHigh()?-4.5f:4.1f);
        Game.m[Target].v=Axis*(Reverse?11.8f:C.HitHigh()?-4.3f:3.4f);
        Physical.FinishType=Reverse?2:C.HitHigh()?1:3;
        Physical.Kick=true;
        Physical.HeavyMask=Reverse?2:1;
        if(C.HitHigh()) { Game.patient=R;Game.injury=2; }
        // Consume the just-sampled strike without advancing the pose clock.
        AnimatePlayers(0.f);
        UE_LOG(LogTemp,Display,TEXT("Signature release style=%d beat=%d distances=%.1f/%.1f tick=%d blend=%.2f/%.2f helper=%d"),
            int(C.Style),C.Beat,Upper,Lower,Physical.Tick,Physical.Weight,Physical.OtherWeight,Physical.Helper);
        if(BigHit.Active())CaptureContact();
        Physical.FinishType=0;
        if(PassLab)SpillCheck(H);
        if(Physical.Tick<0)
        {
            Game.m[R].down=Game.m[Target].down=1;
            if(Seven) Game.physicalDown(Target,C.HitHigh()?R:-1,Yard::Drive::Spine);
            else {RepCall=Yard::Tackle;Practice.ended=PassLab;}
        }
        return true;
    }
    if(BigHit.Active())CaptureContact();
    return true;
}


void AYardHUD::SignatureCamera(FVector& Eye,FVector& Aim) const
{
    if(Contest.Racing)
    {
        // Start the close shot on the first tap prompt. Use the same angle
        // on beat zero so resolving the contest never cuts back to the QB.
        const FVector A=Landmarks[Contest.Actors[0]][14],B=Landmarks[Contest.Actors[1]][14];
        FBox Group(ForceInit);Group+=A;Group+=B;
        if(Contest.Style==Duel::Double && Contest.Actors[2]>=0)Group+=Landmarks[Contest.Actors[2]][14];
        if(Contest.Style==Duel::Moss)Group+=Contest.BallStart;
        const FVector Axis(Contest.Line.y,Contest.Line.x,0);
        Aim=Group.GetCenter()+FVector(0,0,18);
        const double Distance=FMath::Max(510.,Group.GetSize().Size2D()*1.18+245.);
        Eye=Aim-Axis.RotateAngleAxis(66,FVector::UpVector)*Distance+FVector(0,0,123);
        return;
    }
    const bool Classic=Contest.Style==Duel::Classic && Contest.Beat>=0;
    const bool FollowHit=(Contest.Released || Classic) && Physical.Tick>=0 && Physical.Tick<62;
    if(!Contest.Special() && !(Classic && Contest.Striking()) && !FollowHit)return;
    const bool Air=Contest.Style==Duel::Moss;
    const FVector A=Landmarks[Contest.Actors[0]][14];
    const FVector B=Landmarks[FollowHit?Physical.Actor[1]:Contest.Actors[1]][14];
    const FVector Forward(Contest.Line.y,Contest.Line.x,0);
    const float MixIn=GameFlow?1.f:Contest.Stage(0,Classic?19:12);
    const float MixOut=Contest.StepThrough()?1-Contest.Stage(52,69):FollowHit?1-FMath::SmoothStep(28.f,62.f,float(Physical.Tick)):Air?1-Contest.Stage(100,112):
        Contest.Style==Duel::Double && !Contest.DefenderWins?1-Contest.Stage(38,51):1;
    const float Pan=Air?Contest.Stage(0,110):Contest.Stage(0,37);
    const auto LensDir=Forward.RotateAngleAxis(66+40*Pan,FVector::UpVector);
    const FVector Center=(A+B)*.5+FVector(0,0,Air?26+36*Contest.Stage(0,22)*(1-Contest.Stage(26,44)):18);
    const float Span=Contest.Style==Duel::Double?460:Air?414:Classic?334:398;
    // Keep the whole follow-through in frame as the two bodies separate.
    // A straight eye lerp would cut inside the orbit and crop the landings.
    const double Gap=FVector::Dist2D(A,B);
    const double Range=FMath::Max(Span+.37*Gap,1.06*Gap+227.);
    const auto Offset=-LensDir*Range+FVector(0,0,85+58*Pan);
    const auto Original=Eye-Aim;
    const float Alpha=MixIn*MixOut;
    const auto CameraArc=FQuat::Slerp(FQuat::Identity,FQuat::FindBetweenNormals(Original.GetSafeNormal(),Offset.GetSafeNormal()),Alpha);
    Aim=FMath::Lerp(Aim,Center,Alpha);
    Eye=Aim+CameraArc.RotateVector(Original.GetSafeNormal())*FMath::Lerp(Original.Size(),Offset.Size(),Alpha);
}

// Replayable test fixture. Ordinary launches never read these switches.
bool AYardHUD::SignatureReview()
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("SignatureReel")))return false;
    const int Span=PassFilm?275:410;
    if(PassFilm && !PassFrame)
    {
        const FString Dir=FPaths::ProjectSavedDir()/TEXT("SignatureReview");
        IFileManager::Get().MakeDirectory(*Dir,true);
        UGameViewportClient::OnScreenshotCaptured().AddWeakLambda(this,
            [this,Dir,Span](int32 W,int32 H,const TArray<FColor>& Pixels){
                const FString Out=Dir/FString::Printf(TEXT("Take-%d-%03d.bgra"),SignatureTake,(PassFrame-1)%Span);
                TArrayView64<const uint8> Raw(reinterpret_cast<const uint8*>(Pixels.GetData()),int64(W)*H*4);
                if(!FFileHelper::SaveArrayToFile(Raw,*Out))UE_LOG(LogTemp,Error,TEXT("Cannot save %s"),*Out);
            });
    }
    const int Frame=PassFrame%Span;
    int Select=-1;
    FParse::Value(FCommandLine::Get(),TEXT("SignatureIndex="),Select);
    SignatureTake=Select<0?PassFrame/Span:Select;
    const int Id=SignatureTake;
    if(Id>=10 || (Select>=0 && PassFrame>=Span))
    {
        UE_LOG(LogTemp,Display,TEXT("Signature suite complete"));
        FPlatformMisc::RequestExit(false);return true;
    }
    ++PassFrame;
    if(!Frame)
    {
        PlayCorner=false;CoverageMode=1;TwoDeep=true;
        Practice.pattern=Yard::PassPractice::Go;Practice.side=1;PassReset(true);
        DeepCorner.reset(Game,Id>=4 && Id<=7?3:0,9);
        Practice.snap(Game);
        Game.m[1].p={0,29}; Game.m[1].v={0,6.2f};
        Game.m[8].p={.54f,Id==2 || Id==3?29.58f:32.f};Game.m[8].v={0,-6.f};
        Game.m[9].p={-.6f,26.f}; Game.m[9].v={0,8.3f};
        if(!DrillTick)DrillTick=1;
        LiveRun(1);Physical.ResetOne(1,8,true);
        LastSide=-1;AnimatePlayers(1.f/60);LastSide=Game.side;
        Game.ball={.21f,29.29f}; Game.z=2.52f;
        const auto Style=Id>=8?Duel::Classic:Id<2?Duel::Clothesline:Id<4?Duel::Moss:Duel::Double;
        BeginSpecial(Style,1,8,Style==Duel::Double?9:-1);
        UE_LOG(LogTemp,Display,TEXT("Signature test case=%d"),Id);
    }
    MoveHeld=0;
    if(Contest.Racing)
    {
        const bool Win=Id==9 || Id==0 || Id==3 || Id==4 || (Id==5 && !Contest.Round) || (Id==6 && Contest.Round);
        Contest.Tap(.033333f,2,!Win && Frame%4==0,Win && Frame%4==0);
        if(!Contest.Racing)BalanceDebt=0;
    }
    if(Frame==390)
        UE_LOG(LogTemp,Display,TEXT("Signature end id=%d owner=%d down=%d flags=%d solver=%d"),Id,Game.carrier,RepCall,Game.injury,Physical.Socket);
    if(PassFilm && Frame<270)FScreenshotRequest::RequestScreenshot(false);
    return true;
}

