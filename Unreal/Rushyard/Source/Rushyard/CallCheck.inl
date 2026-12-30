// Exercise the packaged match flow with input events and isolated saves.
#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("CallCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    using Drill=Yard::PassPractice;
    static int Frame=0,Fail=0;
    static float WhistleSpot=0;
    static Yard::V Presnap;
    ++Frame;
    if(FParse::Param(FCommandLine::Get(),TEXT("PocketTape")))
    {
        if(Frame>=112 && Frame<352 && !(Frame%2))
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Pocket-%03d.png"),(Frame-112)/2),false,false);
        if(Frame==355){FPlatformMisc::RequestExit(false);return;}
    }
    auto Expect=[&](bool Ok,const TCHAR* What){
        if(!Ok)++Fail;
        UE_LOG(LogTemp,Display,TEXT("CallCheck %s frame=%d %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Frame,What);
    };
    auto Tap=[&](FKey Key,int At){
        if(Frame==At || Frame==At+1)
            PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                Key,Frame==At?IE_Pressed:IE_Released,Frame==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(!FParse::Param(FCommandLine::Get(),TEXT("PocketTape")) && (Frame==24 || Frame==42 || Frame==106 || Frame==179 || Frame==334 || Frame==373 || Frame==452 || Frame==607 || Frame==710)
        && !FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Call-%d.png"),Frame),true,false);
    if(Frame==9 || Frame==14 || Frame==19 || Frame==23)CallTime=Frame==9?4.5f:Frame==14?8.f:Frame==19?13.f:0.f;
    if((Frame==12 || Frame==17 || Frame==22) && !FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Call-%d.png"),Frame),true,false);
    if(Frame==24)Expect(CallingPlay,TEXT("huddle"));
    Tap(EKeys::E,32);Tap(EKeys::F,36);Tap(EKeys::One,48);
    if(Frame==64)Expect(!CallingPlay && Gathering() && Practice.pattern==Drill::Go && Practice.side<0,TEXT("mirrored downfield break"));
    Tap(EKeys::Two,174);
    if(Frame==180)Expect(!Gathering() && Practice.phase==Drill::Ready && Game.clock==0,TEXT("set and waiting for hut"));
    Tap(EKeys::SpaceBar,185);
    if(Frame==196)Expect(Practice.phase==Drill::Reading && !DuelMoves[0].Kind,TEXT("hut without spin"));
    Tap(EKeys::One,253);
    if(Frame==261)Expect(Practice.phase==Drill::Flight,TEXT("live throw"));
    if(Frame==360)
    {
        Downs={};PlayCorner=true;UserCorner=9;Linebacker=false;
        ResetMatch();PassReset(false);OpenBook();
    }
    Tap(EKeys::Gamepad_RightShoulder,364);Tap(EKeys::Gamepad_FaceButton_Bottom,382);
    Tap(EKeys::SpaceBar,401);
    if(Frame==405)Expect(!Gathering() && DefenseCall==8 && Practice.phase==Drill::Ready,TEXT("called blitz and skipped walkout"));
    Tap(EKeys::Tab,410);
    if(Frame==415)
    {
        Expect(UserCorner!=9,TEXT("switched defender"));
        // At the line, move aggressively toward the neutral zone.
        for(int K=0;K<180;++K)AlignDefender({.2f,-.98f},1.f/60.f);
        Presnap=Game.m[UserCorner].p;
        Expect(Presnap.y>=Game.spot+.4f && Presnap.y<Game.spot+1.8f,TEXT("line of scrimmage guard"));
    }
    if(Frame==435)
    {
        // Set a known cadence after lining up. A defender pressing Enter
        // must not snap the ball, and no input is sent at the real snap.
        CpuCadence=.34f;
        Practice.script=0;RunCall=-1;
    }
    Tap(EKeys::Enter,439);
    if(Frame==445)Expect(Practice.phase==Drill::Ready,TEXT("opponent owns cadence"));
    if(Frame==459)Expect((Presnap-Game.m[UserCorner].p).length()<1 && Practice.phase==Drill::Reading,TEXT("kept defender alignment"));
    if(Frame==470)
    {
        const auto Saved=Game;
        Game.clock=Backfield.autoRelease+.55f;
        int K=7;
        for(int J:{1,2,3})
        {
            auto& D=Game.m[K++];
            const float T=FMath::Clamp((Game.m[J].p-Game.m[0].p).length()/25.f+.21f,.34f,1.15f);
            D.p=Practice.routeFor(J,Game.clock+T);D.v={};D.down=0;
        }
        Expect(ReadPocket()==-1,TEXT("covered QB scrambles at deadline"));
        Game=Saved;
    }
    if(Frame==590){Downs={};PlayCorner=false;ResetMatch();PassReset(false);OpenBook();}
    Tap(EKeys::Q,599);Tap(EKeys::Four,616);Tap(EKeys::SpaceBar,629);Tap(EKeys::Enter,645);
    if(Frame==654)
    {
        Expect(RunCall==3 && Game.carrier==0 && Practice.phase==Drill::Complete,TEXT("QB keeper"));
        Game.m[0].p={Yard::Sideline-.015f,Game.spot+2.f};Game.m[0].v={6.f,1.f};
    }
    if(Frame==662)
    {
        SpotPlay();WhistleSpot=Downs.spot;
        Expect(Practice.ended && RepCall==Yard::Out,TEXT("whistled out"));
    }
    if(Frame==690)
    {
        Expect(Downs.spot==WhistleSpot && Game.m[0].p.x>Yard::Sideline+.2f,TEXT("run through fixed spot"));
        UE_LOG(LogTemp,Display,TEXT("CallCheck sideline x=%.2f width=%.2f"),Game.m[0].p.x,Yard::Sideline);
    }
    Tap(EKeys::SpaceBar,700);
    if(Frame==714)
    {
        Expect(CallingPlay && Downs.down==2,TEXT("next down huddle"));
        Expect(Stats.DrivePlays==1,TEXT("drive recorded once"));
    }
    // All three called exchanges have to reach the back without a second input.
    for(int K=0;K<3;++K)
    {
        const int Start=720+128*K;
        if(Frame==Start && K>0){Downs={};PlayCorner=false;PassReset(false);OpenBook();}
        Tap(EKeys::Q,Start+3);
        Tap(K==0?EKeys::One:K==1?EKeys::Two:EKeys::Three,Start+7);
        Tap(EKeys::SpaceBar,Start+12);
        Tap(EKeys::SpaceBar,Start+20);
        if(Frame==Start+40 && K==2)Expect(Game.carrier==0,TEXT("draw delay"));
        if(Frame==Start+109)Expect(Game.carrier==3 && Backfield.run,TEXT("automatic exchange"));
    }
    if(Frame==1104)
    {
        UE_LOG(LogTemp,Display,TEXT("CallCheck complete failures=%d"),Fail);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
