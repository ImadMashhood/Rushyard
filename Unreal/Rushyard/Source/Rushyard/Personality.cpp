#include "YardMode.h"

bool AYardHUD::CanFlourish(Yard::V Input) const
{
    const int I=Game.carrier;
    if(RepCall || Game.passing || Practice.ended || Backfield.fumbled || Physical.Tick>=0 ||
       Physical.Recovery[I].Active() || DuelMoves[0].Kind || ProtectHeld || Contest.Striking() ||
       (StyleBeat>0 && Personality.now.runner!=I))return false;
    const auto& A=Game.m[I];
    if(A.down>0 || A.contact>0 || A.v.length()<1.9f ||
       (Input.length()>.25f && Yard::Drive::dot(Input.unit(),A.v.unit())<.55f))return false;
    for(int J=0;J<Yard::lineupSize();++J)
    {
        if(!PracticeActive(J) || J==I || Game.m[J].down>0)continue;
        const auto& B=Game.m[J];
        if((B.p-A.p).length()<.96f)return false;
        if(Yard::offense(I)!=Yard::offense(J) && Yard::wrapTime(A,B,Yard::offense(I)?1.f:-1.f)<.24f)return false;
    }
    return true;
}

void AYardHUD::CallFlourish()
{
    if(!CanFlourish({}))return;
    const int I=Game.carrier;
    const auto& A=Game.m[I];
    float Room=Yard::Sideline-FMath::Abs(A.p.x),Near=9;
    int Mate=-1;
    for(int J=0;J<Yard::lineupSize();++J)
    {
        if(!PracticeActive(J) || J==I || Game.m[J].down>0)continue;
        const float Gap=(Game.m[J].p-A.p).length();
        if(Yard::offense(I)!=Yard::offense(J))Room=FMath::Min(Room,Gap);
        else if(Gap<Near){Near=Gap;Mate=J;}
    }
    const float LeanSide=FMath::Abs(Movers[I].Cut)>.21f?Movers[I].Cut:
        (Mate>=0?Game.m[Mate].p.x-A.p.x:A.p.x)*(Yard::offense(I)?1.f:-1.f);
    Personality.chooseRun(I,A.v.length(),Room,Movers[I].Cut,LeanSide<0?-1.f:1.f,Mate);
    StyleBeat=Personality.now.runLength;
}

void AYardHUD::BeginReactions(bool Incomplete)
{
    using Result=Yard::PracticeSeries;
    StyleBeat=0;CutLive=false;
    Personality.reset();
    auto& S=Personality.now;
    const int I=Game.carrier;
    const bool TD=Downs.result==Result::Scored;
    const bool Good=TD?Yard::offense(I):Downs.result==Result::Converted ||
        (Downs.result==Result::NextDown && !Incomplete && Downs.spot>Practice.scrimmage+.01f);
    const bool Stop=RepCall==Yard::Sack || RepCall==Yard::Tackle;
    const bool Big=RepCall==Yard::Sack || Downs.result!=Result::NextDown || MatchClock.tryPlay;
    const int Lead=Incomplete && Game.receiver>=0 && Game.receiver<Yard::lineupSize()?Game.receiver:I;
    TArray<int,TInlineAllocator<8>> Near;
    for(int J=0;J<Yard::lineupSize();++J)
    {
        if(!PracticeActive(J))continue;
        const bool Key=J==Lead || (!J && Practice.releaseGrade>0) || J==Backfield.interceptedBy ||
            (Stop && (Physical.Actor[1]==J || Physical.Helper==J));
        const bool Ally=Yard::offense(J)==Yard::offense(Lead);
        const float Range=(Game.m[J].p-Game.m[Lead].p).length();
        const bool Support=!Key && Range<9 && Ally;
        const int Focus=J!=Lead?Lead:Stop && Physical.Actor[1]!=J?Physical.Actor[1]:J!=0?0:-1;
        Personality.assign(J,Yard::offense(J)==Good,Key,Big,Support,Yard::defense(J),Focus);
        if(TD && J!=I && Ally && Game.m[J].down<=0 && !Physical.Recovery[J].Active() && Range<13.8f)
            Near.Add(J);
    }
    if(!TD || MatchClock.tryPlay)return;
    Near.Sort([&](int A,int B){return (Game.m[A].p-Game.m[I].p).length()<(Game.m[B].p-Game.m[I].p).length();});
    Personality.chooseScore(Near.Num());
    S.scorer=I;
    S.anchor=Game.m[I].p;
    const float Dir=Yard::offense(I)?1.f:-1.f;
    const float Inside=FMath::Clamp(-S.anchor.x/14.f,-1.f,1.f);
    S.axis=Yard::V{Inside,-Dir}.unit();
    S.cast[I].role=0;
    for(int N=1;N<S.count;++N)
    {
        auto& A=S.cast[Near[N-1]];
        A.role=N;A.focus=I;
        A.approach=.08f+Personality.random()*.21f;
    }
}

// Follow the finish until the scorer has braked. No snapping to a mark,
// and no movement requests to an athlete still owned by physical recovery.
void AYardHUD::AdvanceParty(float Dt)
{
    auto& S=Personality.now;
    S.age+=Dt;
    if(S.locked)return;
    S.anchor=Game.m[S.scorer].p;
    const bool Upright=Game.m[S.scorer].down<=0 && !Physical.Recovery[S.scorer].Active() &&
                       Movers[S.scorer].Fall<.04f && Crown[S.scorer].Z>138;
    if(!Upright && S.age>2.27f)
    {
        for(auto& A:S.cast)A.role=-1;
        S.scorer=-1;
        return;
    }
    if(!Upright || S.age<1.48f)return;
    int Joined=0;
    for(int J=0;J<Yard::lineupSize();++J)
    {
        auto& A=S.cast[J];
        if(A.role<1)continue;
        const bool Present=(S.mark(A.role)-Game.m[J].p).length()<1.15f &&
            Game.m[J].down<=0 && !Physical.Recovery[J].Active() && Crown[J].Z>138;
        if(Present)A.order=++Joined;
        else if(S.age>=2.25f)A.role=-1;
    }
    if(Joined==S.count-1 || S.age>=2.25f)
    {
        // Keep the occupied marks, compact only the dance order.
        Personality.settle(Joined);
        UE_LOG(LogTemp,Display,TEXT("Celebration move=%d camera=%d cast=%d joinedAt=%.2f"),S.move,S.shot,S.count,S.start);
    }
}

bool AYardHUD::JoinParty(int I,float Dt)
{
    const auto& S=Personality.now;
    const auto& A=S.cast[I];
    if(A.role<0 || S.age<A.approach || (!A.role && S.age<1.42f))return false;
    auto& M=Game.m[I];
    const float Exit=S.locked?S.age-S.start-S.dance:-1;
    auto Goal=A.role?S.mark(A.role):S.anchor;
    if(Exit>0)
    {
        const float Lane=(A.role%2?1.f:-1.f)*(.36f+.15f*A.role);
        Goal=Goal+Yard::V{Lane,Yard::offense(I)?-1.f:1.f}*(Exit*3.6f);
    }
    const float Speed=Exit>0?3.2f:!A.role?0.f:S.locked?1.9f:7.3f;
    // Steer around other arrivals and already grounded players.
    Yard::V Wish=(Goal-M.p).unit()*FMath::Min(Speed,(Goal-M.p).length()*4.8f);
    if(A.role || Exit>0)
        for(int J=0;J<Yard::lineupSize();++J)if(I!=J && PracticeActive(J))
        {
            const auto Away=M.p-Game.m[J].p;
            const float Gap=Away.length();
            if(Gap<1.08f)Wish=Wish+Away.unit()*((1.08f-Gap)*6.4f);
        }
    const auto Change=Wish-M.v;
    M.v=M.v+Change.unit()*FMath::Min(Dt*20.f,Change.length());
    M.p=M.p+M.v*Dt;
    M.p.x=FMath::Clamp(M.p.x,-Yard::Sideline-1.f,Yard::Sideline+1.f);
    M.p.y=FMath::Clamp(M.p.y,.65f-Yard::EndZone,Yard::FieldLength+Yard::EndZone-.65f);
    return true;
}

// A broadcast cut after the live run-out, then a continuous dolly. All
// camera positions are in centimetres, based on the actual animated helmet.
void AYardHUD::ScoreCamera(FVector& Eye,FVector& Aim,float& Fov,float Dt)
{
    const auto& S=Personality.now;
    if(S.age<.63f || PickShot.active() || BigHit.Active())return;
    const int I=S.scorer;
    const FVector Head=Crown[I];
    if(Head.Z<118 || Physical.Recovery[I].Active() || Game.m[I].down>0)return;
    const double Beat=FMath::SmoothStep(.63,5.65,double(S.age));
    const FVector Axis(S.axis.y,S.axis.x,0);
    const float Side=(Game.m[I].p.x<0?1.f:-1.f)*(Yard::offense(I)?-1.f:1.f);
    FVector SubjectAim=Head-FVector(0,0,54);
    double Radius=368,Height=75,Angle=Side*(24+31*Beat);
    Fov=58;
    switch(S.shot)
    {
    case 0: // ground-level follow, lift as the scorer stops
        Radius=430-117*Beat+35*(S.count-1);Height=44+53*Beat;Angle=Side*(38+24*Beat);break;
    case 1: // tight on the visor and raised ball
        Radius=244-37*Beat;Height=157+17*Beat;Angle=-1*(38+18*Beat);
        SubjectAim.Z+=26;Fov=55;break;
    case 2: // sideline track, leave room for the arriving bench
        Radius=506-94*Beat;Height=149;Angle=Side*(100-33*Beat);Fov=56;break;
    case 3: // reverse from beyond the goal line, crowd behind the partners
        Radius=396+157*Beat;Height=109+154*Beat;Angle=Side*(158-31*Beat);break;
    default: // make room for the entire fan
        Radius=505+42*S.count;Height=222+18*S.count;Angle=Side*(62+41*Beat);Fov=63;break;
    }
    if(S.count>1 && S.shot>=2)
    {
        FVector Sum=Head;int Present=1;
        for(int J=0;J<Yard::lineupSize();++J)if(S.cast[J].role>0 && (Crown[J]-Head).Size2D()<440)
        {Sum+=Crown[J];++Present;}
        SubjectAim+=((Sum/Present)-Head)*FMath::SmoothStep(.8,2.3,double(S.age));
        if(S.shot!=4)Radius+=26*S.count;
    }
    // Anticipate a release, hold both scorer and football in frame for
    // the first bounce and smoothly return to the group. Keep the scorer
    // in charge of camera travel so hard bounces never jerk the viewpoint.
    if(S.locked && S.prop.sampled)
    {
        const double Cue=Yard::Emotion::releaseAt(Yard::Emotion::scoreProp(S.move));
        const double Age=double(S.age-S.start)-Cue*S.dance;
        if(Cue<=1.)
        {
            const double Watch=FMath::SmoothStep(-.45,.12,Age)*(1.-FMath::SmoothStep(1.07,1.8,Age));
            const double BallZ=double(S.prop.height)*100.;
            SubjectAim.Z+=FMath::Clamp(BallZ-SubjectAim.Z,-140.,150.)*Watch*.32;
            Radius+=FMath::Max(0.,390.-Radius)*Watch;
            Fov+=float(Watch*4.);
        }
    }
    auto Take=[&](double Shift,double Lift)
    {
        FVector Pos=SubjectAim+Axis.RotateAngleAxis(Angle+Shift,FVector::UpVector)*Radius;
        Pos.Z=Height+Lift;
        // Keep out of the stands and behind the end line's sign boards.
        Pos.X=FMath::Clamp(Pos.X,-1000.,double(Yard::FieldCm)+1000.);
        Pos.Y=FMath::Clamp(Pos.Y,-100.*(Yard::Sideline+2),100.*(Yard::Sideline+2));
        return Pos;
    };
    auto Blocked=[&](FVector Pos)
    {
        const FVector Focus=Head-FVector(0,0,21);
        if((Pos-Focus).Size2D()<Radius*.72)return true;
        for(int J=0;J<Yard::lineupSize();++J)if(J!=I && PracticeActive(J))
        {
            const auto Skull=Crown[J];
            const auto Ray=FMath::ClosestPointOnSegment(Skull,Focus,Pos);
            const auto Gap=Ray-Skull;
            if((Pos-Skull).Size()<70 || (Gap.Size2D()<43 && Gap.Z<26 && Gap.Z>-159))return true;
        }
        for(double X:{-914.4,10058.4})
        {
            const FVector Stem(X,0,0);
            if(FMath::PointDistToSegment(Stem,FVector(Pos.X,Pos.Y,0),FVector(Focus.X,Focus.Y,0))<39)return true;
            for(double Y:{-282.,282.})
                if(FMath::PointDistToSegment(FVector(X,Y,305),Pos,Focus)<31)return true;
        }
        return false;
    };
    FVector TargetEye=Take(CutAngle,0);
    if(!CutLive || Blocked(TargetEye))
    {
        bool Found=false;
        for(float Dial:{0.f,28.f,-28.f,56.f,-56.f,98.f,-98.f,149.f,-149.f,180.f})
        {
            auto Candidate=Take(Dial,0);
            if(!Blocked(Candidate)){TargetEye=Candidate;CutAngle=Dial;Found=true;break;}
        }
        if(!Found)TargetEye=Take(0,255);
    }
    // Hard cut for a blocked path. Otherwise smooth the moving camera
    // separately from the head aim to filter out footfalls.
    const auto NextEye=FMath::VInterpTo(CutEye,TargetEye,Dt,9.f);
    CutEye=!CutLive || Blocked(NextEye)?TargetEye:NextEye;
    CutAim=CutLive?FMath::VInterpTo(CutAim,SubjectAim,Dt,12.f):SubjectAim;
    CutLive=true;
    Eye=CutEye;Aim=CutAim;
}
