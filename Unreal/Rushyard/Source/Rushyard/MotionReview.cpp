#include "YardMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"
#include "FlourishMoves.h"
#include "ReactionMoves.h"
#include "ScoreMoves.h"
#include "Components/PoseableMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Misc/FileHelper.h"

#if !UE_BUILD_SHIPPING
// Offline only. Record the same transforms used by the rendered athletes, after IK.
void AYardHUD::MotionReview()
{
    using namespace Yard::Emotion;
    constexpr float Dt=1.f/60.f;
    static int Clip=-1;
    static TArray<uint8> Bytes;
    static TArray<float> PadFrames;
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("Film");
    IFileManager::Get().MakeDirectory(*Dir,true);
    auto Record=[&](const int* Cast,int Count)
    {
        auto Add=[&](FVector P,FQuat Q)
        {
            const float Values[]={float(P.X*.01),float(-P.Y*.01),float(P.Z*.01),float(-Q.X),float(Q.Y),float(-Q.Z),float(Q.W)};
            Bytes.Append(reinterpret_cast<const uint8*>(Values),sizeof(Values));
        };
        Add(BallMesh->GetComponentLocation(),BallMesh->GetComponentQuat());
        for(int C=0;C<Count;++C)
        {
            const auto* Body=Bodies[Cast[C]];
            const auto& CS=Body->GetComponentSpaceTransforms();
            const auto W=Body->GetComponentTransform();
            // Keep the 21 drive bones, plus 30 articulating finger joints.
            for(int Index=0;Index<51;++Index)
            {
                const int J=Index<21?FPhysicalPose::Joint[Index]:Index+3;
                const auto& B=CS[JointIndex[J]];
                Add(W.TransformPosition(B.GetTranslation()),W.GetRotation()*B.GetRotation()*(RefLocal[J]*ParentBind[J]).GetRotation().Inverse());
            }
            const int Id=Cast[C];
            const auto& M=Movers[Id];
            if(Clip==147 && C==0)
                PadFrames.Add(DuelMoves[0].Kind || Game.m[Id].v.length()<2.f ? -1.f :
                    M.StrideIndex%2==0 ? 2087.f+38*M.Step : 2125.f+43*M.Step);
            const bool PairBody=Physical.Actor[0]==Id || Physical.Actor[1]==Id || Physical.Helper==Id;
            const float Influence=FMath::Max(Physical.Recovery[Id].Weight,PairBody?Physical.Influence(Id):0.f);
            const float TraceStats[]={Influence,float(M.Supporting[0]||M.Planted[0]),float(M.Supporting[1]||M.Planted[1]),
                float(M.SourceTake),float(M.SourceFrame),M.SourceWeight,Backfield.stability[Id].reserve};
            Bytes.Append(reinterpret_cast<const uint8*>(TraceStats),sizeof(TraceStats));
        }
    };
    auto Write=[&](const char* Group,const char* Name,int Count)
    {
        const FString Path=Dir/FString::Printf(TEXT("%03d"),Clip);
        if(Clip==147 && PadFrames.Num())
            FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(PadFrames.GetData()),PadFrames.Num()*sizeof(float)),*(Path+TEXT(".pad")));
        const FString Desc=FString::Printf(TEXT("%hs\t%hs\t%d"),Group,Name,Count);
        if(!FFileHelper::SaveArrayToFile(Bytes,*(Path+TEXT(".bin"))) ||
           !FFileHelper::SaveStringToFile(Desc,*(Path+TEXT(".txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            UE_LOG(LogTemp,Error,TEXT("MotionReview failed to save %s"),*Path);
        Bytes.Reset();
    };
    if(PassCheck && FParse::Param(FCommandLine::Get(),TEXT("FilmCatches")))
    {
        // Called on the following tick, after final glove IK, carry, and ball orientation.
        static int Trial=-1;
        static int IndexInTrial=0;
        static bool Secured=false;
        if(Practice.grid<0)return;
        if(Trial!=Practice.grid)
        {
            Bytes.Reset();Trial=Practice.grid;IndexInTrial=0;Secured=false;
        }
        if(!IndexInTrial)
        {
            if(!Practice.airborne || Practice.receiverTrack()<0 || !Game.passing ||
               FMath::RoundToInt(60*Practice.left(Game))!=37)return;
            Clip=1000+Practice.receiverTrack();
        }
        if(IndexInTrial>=82)return;
        constexpr int Receiver[]={1};
        Record(Receiver,1);
        Secured|=Practice.phase==Yard::PassPractice::Complete;
        if(++IndexInTrial==82)
        {
            Write("Receiver",Secured?"Secured":"Miss",1);
            UE_LOG(LogTemp,Display,TEXT("Film catch saved %d"),Clip);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("Tape")))
    {
        static int T=0;
        ++T;
        if(FParse::Param(FCommandLine::Get(),TEXT("BookCheck")))
        {
            if(T>=260 && T<=406)
            {
                constexpr int Group[]={3,9,10};
                Record(Group,3);
                if(T==406){Clip=931;Write("Contact","Two defenders and a runner",3);}
            }
            if(T>=426 && T<2125)
            {
                const int Id=(T-426)/142;
                constexpr int Roles[][3]={{0,3,6},{0,6,2},{0,3,1},{3,0,1},{6,0,1},{6,0,3},{3,0,4},{3,0,5},{3,0,4},{3,0,5},{0,3,1},{0,1,3}};
                if((T-426)%142<132)Record(Roles[Id],3);
                if((T-426)%142==131)
                {
                    constexpr int Calls[]={32,33,34,35,36,38,52,53,54,55,29,37};
                    Clip=910+Id;Write("Exchanges",Yard::Calls::Off[Calls[Id]].name,3);
                }
            }
            if(T>=2146 && T<=2250)
            {
                constexpr int Pair[]={0,10};
                Record(Pair,2);
                if(T==2250){Clip=930;Write("Contact","Interrupted throw and sack",2);}
            }
            return;
        }
        constexpr int Cast[]={0,1,8};
        if(T>=177 && T<=373)Record(Cast,3);
        if(T==373){Clip=900;Write("Game film","From snap to whistle",3);}
        return;
    }
    static int ReelFrame=0;
    int Requested=-1;
    // Existing IDs stay stable in bookmarked reviews. Retired routines
    // are skipped in both the renderer and the bulk recording.
    auto InSet=[](int I)
    {
        return (I>=0 && I<20) || (I>=41 && I<52) || (I>=66 && I<77) ||
               (I>=91 && I<101) || (I>=141 && I<=147);
    };
    const bool RenderReview=FParse::Value(FCommandLine::Get(),TEXT("FilmRender="),Requested);
    if(RenderReview)
    {
        if(!InSet(Requested) || (Requested>=141 && Requested<147))
        {
            UE_LOG(LogTemp,Error,TEXT("No renderable take %d"),Requested);
            FPlatformMisc::RequestExit(false);return;
        }
        Clip=Requested;
    }
    else { do { ++Clip; } while(Clip<148 && !InSet(Clip)); }
    if(Clip>=148)
    {
        UE_LOG(LogTemp,Display,TEXT("MotionReview complete"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(ReelFrame==0){
    LocalClub=MatchClock.openingReceiver;
    MatchClock.screen=Yard::MatchRules::Field;MatchClock.kickRun=MatchClock.tryPlay=false;
    PutUnit(LocalClub,24,true);
    CallingPlay=false;BreakTime=0;SetMenu(false);Practice.snap(Game);
    MotionSerial=-1;
    }
    if(Clip>=141 && Clip!=147)
    {
        using K=Yard::SpecialTeams;
        constexpr K::Kind Types[]={K::Kickoff,K::Punt,K::FieldGoal,K::ExtraPoint,K::FieldGoal,K::FieldGoal};
        const int Id=Clip-141;
        const char* Names[]={"Kickoff approach","Punt and release","Snap, hold and kick","Extra point","Low rush and block","Jump and missed block"};
        const int Cast[]={Id>=4?10:0,3,Id>=4?0:6};
        const int Count=Id<2?1:3;
        KickActive=true;
        Kicks.setup(Game,Types[Id],(Id==0?35:Id==1?30:Id==3?85:65)*Yard::YardMetres,17);
        // In the single-rusher demonstration keep unrelated linemen
        // from winning a block out of view. Strike and contact still have
        // to occur in SpecialTeams::step. Leave the other drill contested.
        if(Id==4)
        {
            Game.m[10].p={-3.f,Kicks.spot+3.2f};
            for(int J=0;J<Yard::lineupSize();++J)
            {
                if(Yard::defense(J) && J!=10)Game.m[J].p.y=Kicks.spot+14;
                if(Yard::offense(J) && J!=Kicks.kicker && J!=Kicks.holder && J!=Kicks.center)
                    Game.m[J].p.x=J%2?9.f:-9.f;
            }
        }
        const int KickFrames=Id==1?178:150;
        for(int F=0;F<KickFrames;++F)
        {
            if(F==18)Kicks.kick(Game,0,.9f,0);
            if(F>=18)Kicks.step(Game,Dt,Id==4?10:-1,(Kicks.place-Game.m[10].p).unit());
            if(Id>=4 && F==120)
                UE_LOG(LogTemp,Display,TEXT("MotionReview block case=%d result=%d rusher=%d event=%.3f"),Id,int(Kicks.blocked),Kicks.blocker,Kicks.blockAt);
            AnimatePlayers(Dt);LastSide=Game.side;
            Record(Cast,Count);
        }
        Write("Special teams",Names[Id],Count);
        return;
    }
    const int Cast[]={3,1,2,6};
    auto& Runner=Game.m[3];
    auto& S=Personality.now;
    if(ReelFrame==0){
    for(int J=0;J<Yard::lineupSize();++J)
    {
        auto& A=Game.m[J];A.v={};A.down=A.contact=0;A.p={float(J-7)*1.4f,3};
    }
    Runner.p={0,25};LiveRun(3);
    // These takes start in settled possession, outside the catch-to-tuck blend.
    Practice.since=Game.after=.5f;
    S={};
    }
    int Count=1,Frames=156;
    const char* Name=nullptr;
    const char* Group=nullptr;
    bool Dance=Clip>=91 && Clip!=147;
    bool React=Clip>=41 && Clip<91;
    bool Flourish=Clip>=11 && Clip<41;
    const bool Sequence=Clip==147;
    if(Sequence)
    {
        Frames=510; Name="Open field · drive, cut and stop";Group="Running";
    }
    else if(Dance || React)
    {
        RepCall=Dance?Yard::Touchdown:Yard::Tackle;Practice.ended=true;
        Runner.v={};
        if(Dance)
        {
            Runner.p.y=Yard::FieldLength+3;
            S.move=Clip-91;Count=S.count=S.move<5?1:S.move<8?2:4;
            S.scorer=3;S.locked=true;S.start=.26f;S.axis={0,-1};S.anchor=Runner.p;
            for(int N=0;N<Count;++N)
            {
                auto& Part=S.cast[Cast[N]];
                Part.role=Part.order=N;
                if(N && !ReelFrame)Game.m[Cast[N]].p=S.mark(N);
                Part.focus=N?3:Count>1?1:-1;
            }
            Frames=236;Group="Touchdowns";Name=scoreName(S.move);
        }
        else
        {
            auto& Part=S.cast[3];Part.reaction=Clip-41;Part.delay=.17f;Part.duration=2.2f;
            Game.carrier=1;
            Frames=182;Group=Part.reaction<25?"Positive reactions":"Negative reactions";Name=reactionName(Part.reaction);
        }
    }
    else if(Flourish)
    {
        S.runner=3;S.trick=Clip-11;S.runLength=1.45f;
        Group="Flourishes";Name=flourishName(S.trick);
    }
    else
    {
        const char* Labels[]={"Acceleration to full speed","Open field sprint","Swerve and accelerate","Brake and restart","Pursuit without ball","Left cut","Right cut","Back step","Outside spin","Hurdle","Dive and stretch"};
        Group=Clip<5?"Running":"Evasion";Name=Labels[Clip];
        if(Clip<5)Frames=432;
        if(Clip==10)Frames=252;
        if(Clip==4)Game.carrier=1;
    }
    if(RenderReview && ReelFrame>=Frames)
    {
        UE_LOG(LogTemp,Display,TEXT("FilmRender complete frames=%d"),ReelFrame);
        FPlatformMisc::RequestExit(false);
        return;
    }
    for(int F=ReelFrame;F<Frames;++F)
    {
        float T=F*Dt;
        S.age=T;
        if(!Dance && !React)
        {
            const float Pace=Sequence?8.95f*FMath::SmoothStep(.3f,2.34f,T)*(1-FMath::SmoothStep(6.38f,7.94f,T)):
                Clip==2?4.6f+3.45f*FMath::SmoothStep(0.f,5.f,T)-1.2f*FMath::Square(FMath::Cos(T*2.35f)):
                Clip==0?9.4f*(1-FMath::Exp(-1.3f*T)):Clip==3?7.6f*(1-FMath::SmoothStep(2.f,3.15f,T)+FMath::SmoothStep(3.8f,5.1f,T)):
                Clip==1 || Clip==4?8.6f:6.55f;
            const float Turn=Clip==2?.71f*FMath::Sin(T*2.35f):Sequence?-.66f*FMath::SmoothStep(4.1f,4.68f,T):0;
            const Yard::V V={Pace*FMath::Sin(Turn),Pace*FMath::Cos(Turn)};
            if(Flourish)StyleBeat=F>=31?FMath::Max(0.f,S.runLength-(F-31)*Dt):0;
            if((F==42 && Clip>=5 && Clip<=10) || (Sequence && F==240))
            {
                constexpr FDuelMove::EKind Moves[]={FDuelMove::CutLeft,FDuelMove::CutRight,FDuelMove::Retreat,FDuelMove::Spin,FDuelMove::Hurdle,FDuelMove::Dive};
                DuelMoves[0].Begin(Sequence?FDuelMove::CutLeft:Moves[Clip-5],{0,1},V,0,0);
                DuelMoves[0].Stretch=Clip==10;
                DuelMoves[0].SoloRise=Clip==10 && Physical.Socket>=0;
            }
            if(DuelMoves[0].Kind)DuelMoves[0].Advance(Runner,Dt,V.unit());
            else
            {
                const auto Goal=(Clip==10 && F>42)?Yard::V{}:V;
                const auto Diff=Goal-Runner.v;
                Runner.v=F==0?Goal:Runner.v+Diff.unit()*FMath::Min(Diff.length(),13.f*Dt);
                Runner.p=Runner.p+Runner.v*Dt;
            }
            Game.clock+=Dt;
        }
        Game.ball=Game.m[Game.carrier].p;
        AnimatePlayers(Dt);LastSide=Game.side;
        if(RenderReview)
        {
            const auto Aim=FVector(Runner.p.y*100,Runner.p.x*100,102.f)+FVector(24,0,0);
            const auto Eye=Aim+FVector(190,440,86);
            Follow->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
            Follow->GetCameraComponent()->SetFieldOfView(57);
            if(F>=12)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Take-%04d.png"),F),false,false);
            ++ReelFrame;
            return;
        }
        Record(Cast,Count);
    }
    Write(Group,Name,Count);
}
#endif
