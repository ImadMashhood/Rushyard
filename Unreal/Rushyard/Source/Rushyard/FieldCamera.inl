// The field camera owns the normal shot. Contact, interception and scoring
// cameras still blend over the result in RepCamera.
void AYardHUD::CycleFieldView(int Side,int Delta)
{
    CameraChoice[Side]=FieldViews::step(CameraChoice[Side],Delta);
    if(Side==int(FieldDefense()))
    {
        FieldRange=0;
        ViewNotice=2.75f;
        // Switching a lens clears a manual tilt without changing possession.
        if(!KickActive && !PickShot.active())
        {
            ViewPitch=29;
            if(!HasPick())ViewYaw=!GameFlow && PlayCorner && FieldView()==FieldViews::Classic?180:0;
        }
    }
    CueField(TEXT("Choose"),.45f);
}

void AYardHUD::FrameField(float Dt,const FVector& Forward,FVector& Focus,float& Range,float& Tilt,float& Fov)
{
    using P=Yard::PassPractice;
    const int Mode=FieldView();
    const auto& Lens=FieldViews::Views[Mode];
    const bool Sideline=Mode==FieldViews::Broadcast;
    const bool Tactical=Mode==FieldViews::All22;
    const bool Overview=Tactical || Sideline;
    const bool Ready=Practice.phase==P::Ready;
    if(!Overview && (Practice.ended || Practice.phase==P::Miss))return;
    const bool Air=Game.passing && Practice.airborne && !Practice.ended;
    const bool Pocket=!PassDuel() && Practice.phase<=P::Flight;
    const bool Cover=!GameFlow && FieldDefense() && (MatchClock.kickRun || !HasPick());
    const bool Close=Mode==FieldViews::Zoom;
    const bool Wide=Mode==FieldViews::Wide;
    const bool Downfield=Mode==FieldViews::Standard || Wide;
    const auto Point=[&](int Slot)
    {
        const auto& P0=Game.m[Slot].p;
        return FVector(100*P0.y,100*P0.x,94);
    };
    const int SubjectSlot=GameFlow?Game.carrier:UserSlot();
    const auto& User=Game.m[SubjectSlot];
    const FVector Person=Point(SubjectSlot);
    const FVector Speed(User.v.y*100,User.v.x*100,0);
    const FVector Ball(Game.ball.y*100,Game.ball.x*100,FMath::Max(0.f,Game.z*100));
    const FVector QB=Point(0), Receiver=Air?Point(Game.receiver):QB;
    const float Flight=Air?FMath::SmoothStep(P::Release,Practice.catchTime,Game.travel):0;
    const float Progress=Pocket?Flight:1;
    const float PitchDegrees=FMath::Clamp(Lens.Tilt+ViewPitch-29+(Overview?0:4*Progress)
        -(Downfield?(Wide?8.f:6.f):0.f),12.f,77.f);
    Tilt=FMath::DegreesToRadians(PitchDegrees);
    Fov=Lens.Fov+(Downfield?8.f:0.f);
    Range=FMath::Lerp(Lens.Pocket,Lens.Carry,Progress);
    if(Tactical)
    {
        FBox Bounds(ForceInit);
        for(int J=0;J<Yard::lineupSize();++J)
            if(PracticeActive(J))Bounds+=Point(J);
        if(Air || Backfield.fumbled)Bounds+=Ball;
        if(Bounds.IsValid)Focus=Bounds.GetCenter();
    }
    else if(Pocket)
    {
        // Put the passer below center. Widen gradually as the routes develop.
        const double Drop=Ready?0.:FMath::Clamp((double(Game.spot)*100-QB.X-315)*.28,0.,195.);
        Focus=QB+FVector(Lens.Lead+Drop+(Downfield?200.:0.),0,0);
        Focus.Y*=.72;
        Range+=(Ready?0.f:FMath::SmoothStep(.08f,1.32f,Game.clock))*(Close?125:285)*(1-Flight);
        if(Air)
        {
            const FVector Lead=FMath::Lerp(Ball,Receiver,.20+.80*Flight);
            Focus=FMath::Lerp(Focus,Lead,double(FMath::SmoothStep(0.f,.53f,Flight)));
        }
        if(Cover && !Sideline)
        {
            // Keep the downfield orientation, even when switching defenders.
            Focus=FMath::Lerp(Focus,Person,Air?.20:.32);
        }
    }
    else
    {
        const FVector Runner=Point(Game.carrier);
        const FVector Lead=Speed.GetClampedToMaxSize(950.)*.26;
        Focus=Person+Lead;
        if(!Sideline)Focus+=Forward*(Downfield?250.:Close?93.:146.);
        if(SubjectSlot!=Game.carrier)
            Focus=FMath::Lerp(Focus,Runner,Cover?.64:.34);
        if(Backfield.fumbled)Focus=FMath::Lerp(Person,Ball,.55);
    }
    const bool TightDefense=Cover && !Overview && !Wide;
    if(TightDefense)
    {
        const FVector Action=Air?FMath::Lerp(Ball,Receiver,.55):Pocket?QB:Point(Game.carrier);
        Focus=Person+(Action-Person).GetClampedToMaxSize(1550.)*(Air?.54:Ready?.52:.46);
        if(Downfield && !Air)Focus+=Forward*100.;
        Range=FMath::Lerp(Close?1450.f:1740.f,Close?955.f:1260.f,Progress);
    }
    if(Sideline && Pocket && !Air)Focus.X-=135;
    // Avoid vertical pumping from the entity skeleton and passes at the apex.
    Focus.Z=94;
    int W=0,H=0;
    PlayerOwner->GetViewportSize(W,H);
    const double Aspect=W>0 && H>0?FMath::Clamp(double(W)/H,1.,3.7):16./9.;
    const double TanHalf=FMath::Tan(FMath::DegreesToRadians(double(Fov)*.5));
    const double Ease=FieldRange<=0?1.:1.-FMath::Exp(-9.*FMath::Clamp(double(Dt),.001,.08));
    const FVector Next=FMath::Lerp(Tracked,Focus,Ease);
    double Minimum=0;
    auto Include=[&](const FVector& At)
    {
        Minimum=FMath::Max(Minimum,FieldViews::fit(At-Next,Forward,Tilt,TanHalf,Aspect));
    };
    auto IncludePlayer=[&](const FVector& At)
    {
        Include(At-FVector(0,0,104));
        Include(At+FVector(0,0,154));
    };
    const bool Formation=Cover && Ready && Wide;
    if(Tactical || Formation || (Wide && Pocket && !Air))
    {
        for(int J=0;J<Yard::lineupSize();++J)
        {
            if(!PracticeActive(J))continue;
            if(Tactical || Formation || (Yard::offense(J) && (Ready || Game.clock<1.15f)))IncludePlayer(Point(J));
        }
    }
    if(!Air || Cover || Tactical)IncludePlayer(Person);
    if(Air || Backfield.fumbled)Include(Ball);
    if(Pocket && !Air)IncludePlayer(QB);
    if(!Pocket && UserSlot()!=Game.carrier && (Cover || Sideline || Wide))IncludePlayer(Point(Game.carrier));
    // Pull back immediately when a required subject reaches a frame edge.
    // Ease back in at the same rate as ordinary tracking.
    if(TightDefense)Minimum=FMath::Min(Minimum,Close?1680.:2050.);
    Range=FMath::Max(Range,float(Minimum));
    if(FieldRange>0 && Minimum>FieldRange)FieldRange=float(Minimum);
}
