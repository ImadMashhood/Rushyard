// Straight, diagonal and long sideline keeper attempts with real protection.
// The first eight downs exercise both directions across all four matchups.
if(FParse::Param(FCommandLine::Get(),TEXT("ContainCheck")))
{
    constexpr int Span=985;
    const int Trial=PassFrame/Span, Tick=PassFrame++%Span;
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("LiveRate")) && !FParse::Param(FCommandLine::Get(),TEXT("StepStudy")))
    {
        // Keep the test controls on the simulation clock across render rates.
        static double NextInput=0.;
        const double Time=FPlatformTime::Seconds();
        if(!Tick)NextInput=Time;
        if(Time<NextInput){--PassFrame;return;}
        NextInput+=1./60.;
    }
#endif
    if(Trial>=8){UE_LOG(LogTemp,Display,TEXT("Contain complete"));FPlatformMisc::RequestExit(false);return;}
    if(!Tick)
    {
        Downs={};Choice[0]=Trial/2;Choice[1]=(Choice[0]+1)%4;
        ResetMatch();PlayCorner=false;CoverageMode=1;TwoDeep=true;Practice.side=Trial%2?-1:1;
        Practice.pattern=Trial<4?P::Go:P::Out;PassReset(true);
        MoveHeld=0;
    }
    if(Tick==12)
    {
        int Active=0,Visible=0,Attack=0,Defense=0;
        for(int J=0;J<Yard::lineupSize();++J)
        {
            if(PracticeActive(J))Active|=1<<J;
            if(Bodies[J]->IsVisible())Visible|=1<<J;
            (Yard::offense(J)?Attack:Defense)|=1<<Game.m[J].id;
        }
        UE_LOG(LogTemp,Display,TEXT("Align trial=%d width=%.3f active=%d visible=%d off=%d def=%d shell=%.2f"),
            Trial,Yard::yards(2*Yard::Sideline),Active,Visible,Attack,Defense,Game.m[Backfield.eight?15:9].p.y-Game.spot);
    }
    if(Tick==18)Practice.snap(Game);
    if(Tick>18 && !Practice.ended)
    {
        const auto& Q=Game.m[0];
        const int Outward=Trial%2?8:2;
        MoveHeld=FMath::Abs(Q.p.x)>=Yard::Sideline-1.4f?1:Outward|int(Trial%4>=2 || Tick>85);
    }
    if(Practice.ended || Tick==Span-1)
    {
        UE_LOG(LogTemp,Display,TEXT("Contain trial=%d tick=%d call=%d result=%d qb=%.1f,%.1f peak=%d"),Trial,Tick,RepCall,
            int(Downs.result),Game.m[0].p.x,Yard::yards(Game.m[0].p.y),Physical.Actor[1]);
        MoveHeld=0;PassFrame=(Trial+1)*Span;
    }
    return;
}
// Play successive downs against the full defense without staging a catch,
// a field position, a whistle or a score. Throw after a short read.
if(FParse::Param(FCommandLine::Get(),TEXT("DriveCheck")))
{
    ++PassFrame;
    if(PassFrame==1){CoverageMode=1;TwoDeep=true;PlayCorner=false;PassReset(false);}
    if(PassFrame>5600 || Downs.result==Yard::PracticeSeries::Scored)
    {
        UE_LOG(LogTemp,Display,TEXT("Drive check ended tick=%d points=%d/%d"),PassFrame,Downs.points[0],Downs.points[1]);
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(Practice.ended)
    {
        MoveHeld=0;
        PassReset(false);
        return;
    }
    if(Practice.phase==P::Ready)Practice.snap(Game);
    const bool CPU=PlayCorner;
    if(Practice.phase==P::Reading && (CPU?Backfield.readyToPass(Game,true):Game.clock>=1.08f))
    {
        Practice.selectTarget(Game,Backfield.readField(Game));
        Practice.fire(Game);
    }
    if(Practice.phase==P::Flight)
    {
        Practice.button(Game,Game.travel<.33f);
    }
    MoveHeld=Practice.phase==P::Complete && UserSlot()==Game.carrier?1:0;
    return;
}
if(FParse::Param(FCommandLine::Get(),TEXT("PocketCheck")))
{
    const int Trial=PassFrame/205, Tick=PassFrame++%205;
    if(Trial>=5){FPlatformMisc::RequestExit(false);return;}
    if(!Tick)
    {
        Downs={};PlayCorner=true;UserCorner=9;CoverageMode=1;TwoDeep=true;
        PassReset(false);Backfield.autoRelease=1.85f+.2f*Trial;
        Practice.snap(Game);
    }
    if(Practice.phase==P::Reading && Backfield.readyToPass(Game,true))
    {
        Practice.selectTarget(Game,Backfield.readField(Game));
        Practice.fire(Game);
        UE_LOG(LogTemp,Display,TEXT("Pocket throw trial=%d decision=%.2f"),Trial,Game.clock);
    }
    Practice.button(Game,Game.travel<Backfield.hold);
    if(Tick==192)UE_LOG(LogTemp,Display,TEXT("Pocket result trial=%d phase=%d release=%.2f"),Trial,int(Practice.phase),Practice.releaseSpeed);
    return;
}
// Fixed spots isolate the handoff between downs from tackle randomness.
// Retain the real player reset, pass miss, post-whistle and camera paths.
const int Rep=PassFrame/132, Frame=PassFrame++%132;
if(Rep>=10){UE_LOG(LogTemp,Display,TEXT("Series complete"));FPlatformMisc::RequestExit(false);return;}
if(!Frame)
{
    if(Rep)PassReset(false);
    UE_LOG(LogTemp,Display,TEXT("Huddle rep=%d offense=%d seat=%d down=%d spot=%.2f target=%.2f qb=%.2f"),
        Rep,Choice[0],int(PlayCorner),Downs.down,Yard::yards(Game.spot),Yard::yards(Game.goal),Game.m[0].p.y);
}
if(Frame==18)Practice.snap(Game);
if(Frame==62)
{
    if(Rep==0 || (Rep>=2 && Rep<=5))
    {
        Practice.incomplete(Game);
    }
    else
    {
        const int J=Rep==8?8:3;
        LiveRun(J,J==8);
        Game.m[J].p.y=Rep==1?32*Yard::YardMetres:Rep==6?95*Yard::YardMetres:Rep==7?Yard::FieldLength+.15f:Game.spot+1;
        RepCall=Rep==7?Yard::Touchdown:Yard::Tackle;
        Practice.ended=true;
    }
}
if(Frame==80 && !Rep)
    UE_LOG(LogTemp,Display,TEXT("Miss runout speed=%.3f pace=%.3f"),Game.m[1].v.length(),Movers[1].Pace);
if(FParse::Param(FCommandLine::Get(),TEXT("LineupShots")) && (Frame==12 || Frame==55 || Frame==82))
    FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Series-%d-%d.png"),Rep,Frame),true,false);
return;
