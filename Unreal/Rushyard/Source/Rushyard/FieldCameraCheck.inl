// Test the same button edges, HUD and camera used by the normal launcher.
// A private user directory keeps the test's saved views isolated.
#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("FieldCameraCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int Frame=0,Failures=0;
    ++Frame;
    const bool Capture=!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    auto Tap=[&](FKey Key,int At)
    {
        if(Frame==At || Frame==At+1)
            PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                Key,Frame==At?IE_Pressed:IE_Released,Frame==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Expect=[&](bool Good,const TCHAR* Label)
    {
        if(!Good)++Failures;
        UE_LOG(LogTemp,Display,TEXT("FieldCameraCheck %s %s frame=%d mode=%d range=%.1f"),Good?TEXT("PASS"):TEXT("FAIL"),Label,Frame,FieldView(),FieldRange);
    };
    auto Take=[&](const FString& Label)
    {
        if(Capture)FScreenshotRequest::RequestScreenshot(Label+TEXT(".png"),true,false);
    };
    if(Frame==9)
    {
        CameraChoice[0]=CameraChoice[1]=FieldViews::Standard;
        Folder=1;CallPage=0;Card=0;Flipped=false;
        ChooseCard();
    }
    Tap(EKeys::Gamepad_FaceButton_Bottom,13);
    for(int I=0;I<FieldViews::Count;++I)
    {
        const int At=27+I*14;
        if(I)Tap(EKeys::Gamepad_DPad_Down,At);
        if(Frame==At+6)
        {
            Expect(Practice.phase==Yard::PassPractice::Ready && FieldView()==I && FieldRange>0,TEXT("pre-snap cycle"));
            const bool Downfield=I==FieldViews::Standard || I==FieldViews::Wide;
            Expect(FMath::Abs(Follow->GetCameraComponent()->FieldOfView-FieldViews::Views[I].Fov-(Downfield?8.f:0.f))<.01f,TEXT("lens"));
            if(Downfield)Expect(FMath::Abs(Follow->GetActorRotation().Pitch)<FieldViews::Views[I].Tilt,TEXT("lower downfield angle"));
            if(I==FieldViews::Broadcast)Expect(ViewToField({1,0}).y>.99f,TEXT("sideline steering"));
            if(I==FieldViews::All22)
            {
                const auto Eye=Follow->GetActorLocation();
                const double TanHalf=FMath::Tan(FMath::DegreesToRadians(double(FieldViews::Views[I].Fov)*.5));
                bool Fits=true;
                for(int J=0;J<Yard::lineupSize();++J)if(PracticeActive(J))
                {
                    const FVector Delta=FVector(Game.m[J].p.y*100,Game.m[J].p.x*100,100)-Eye;
                    const double Edge=(Delta|Follow->GetActorForwardVector())*TanHalf;
                    Fits&=FMath::Abs(Delta|Follow->GetActorRightVector())<Edge && FMath::Abs(Delta|Follow->GetActorUpVector())<Edge*9/16;
                }
                Expect(Fits,TEXT("all players visible"));
            }
            ViewNotice=0;
        }
        if(Frame==At+10)Take(FString::Printf(TEXT("Lens-%d"),I));
    }
    Tap(EKeys::PageDown,114);
    if(Frame==119)Expect(FieldView()==FieldViews::Standard,TEXT("wrap to standard"));
    Tap(EKeys::Gamepad_FaceButton_Bottom,122);
    Tap(EKeys::Gamepad_DPad_Down,139);
    if(Frame==144)Expect(FieldView()==FieldViews::Standard,TEXT("live play preserves lens"));
    if(Frame==162)Take(TEXT("Lens-Pocket"));
    Tap(EKeys::Gamepad_FaceButton_Left,178);
    if(Frame==215)Take(TEXT("Lens-Flight"));
    if(Frame==240)
    {
        PlayCorner=true;UserCorner=9;Linebacker=false;CoverageMode=1;Downs={};
        PassReset(true);CpuCadence=9;
    }
    Tap(EKeys::PageUp,245);
    if(Frame==249)Expect(FieldView()==FieldViews::Classic,TEXT("reverse cycle"));
    Tap(EKeys::Gamepad_DPad_Down,251);
    Tap(EKeys::Gamepad_DPad_Down,255);
    if(Frame==260)
    {
        CameraChoice[0]=CameraChoice[1]=-1;
        LoadPreferences();
        Expect(CameraChoice[0]==FieldViews::Standard && CameraChoice[1]==FieldViews::Wide,TEXT("separate saved cameras"));
        ViewNotice=0;
    }
    if(Frame==274)Take(TEXT("Lens-Defense"));
    if(Frame==277 || Frame==296)
    {
        const bool EdgeRun=Frame==277;
        PlayCorner=false;Downs={};
        CameraChoice[0]=EdgeRun?FieldViews::Broadcast:FieldViews::Wide;
        PassReset(true);Practice.snap(Game);
        Game.m[3].p=EdgeRun?Yard::V{Yard::Sideline-1.6f,Yard::FieldLength-7.f}:Yard::V{0,1.3f};
        Game.m[3].v={};
        LiveRun(3);
    }
    if(Frame==290 || Frame==309)
    {
        const auto& Pos=Game.m[3].p;
        const FVector ToRunner=FVector(Pos.y*100,Pos.x*100,94)-Follow->GetActorLocation();
        Expect(Game.carrier==3 && (ToRunner.GetSafeNormal()|Follow->GetActorForwardVector())>.96,TEXT("runner near center"));
        if(Frame==309)
            Expect(Follow->GetActorLocation().X < -Yard::EndZone*100 && (!GoalFrames[0] || !GoalFrames[0]->IsVisible()),TEXT("clear goalpost"));
        Take(Frame==290?TEXT("Lens-Sideline"):TEXT("Lens-Goal"));
    }
    if(Frame==313){LoadPreferences();PassReset(true);}
    Tap(EKeys::Escape,317);
    Tap(EKeys::Down,321);Tap(EKeys::Down,324);Tap(EKeys::Enter,327);
    if(Frame==342){Expect(Overlay==EOverlay::Settings,TEXT("camera settings menu"));Take(TEXT("Lens-Settings"));}
    if(Frame==349)
    {
        UE_LOG(LogTemp,Display,TEXT("FieldCameraCheck complete failures=%d"),Failures);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
