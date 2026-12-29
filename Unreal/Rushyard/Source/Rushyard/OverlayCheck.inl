// Development smoke test. Feed normal input edges and capture the resulting
// UI. Use a throwaway -UserDir so the test never changes a player's settings.
#if !UE_BUILD_SHIPPING
if(FParse::Param(FCommandLine::Get(),TEXT("OverlayCheck")) && FParse::Param(FCommandLine::Get(),TEXT("unattended"))
   && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int Frame=0;
    static int Frozen=-1;
    ++Frame;
    auto Tap=[&](FKey Key,int At)
    {
        if(Frame==At || Frame==At+1)
            PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                Key,Frame==At?IE_Pressed:IE_Released,Frame==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    Tap(EKeys::SpaceBar,32);
    Tap(EKeys::Escape,68);
    Tap(EKeys::Down,88);Tap(EKeys::Down,92);Tap(EKeys::Enter,96);
    Tap(EKeys::Left,104);Tap(EKeys::Down,110);Tap(EKeys::Enter,115);
    Tap(EKeys::Escape,129);Tap(EKeys::Down,136);Tap(EKeys::Enter,140);
    Tap(EKeys::Escape,159);Tap(EKeys::Escape,164);
    Tap(EKeys::One,172);
    Tap(EKeys::Gamepad_Special_Right,217);
    Tap(EKeys::Gamepad_DPad_Down,224);Tap(EKeys::Gamepad_FaceButton_Bottom,229);
    Tap(EKeys::Right,234);Tap(EKeys::Down,239);Tap(EKeys::Down,243);Tap(EKeys::Right,247);
    Tap(EKeys::Down,251);Tap(EKeys::Enter,265);
    if(Frame==76)Frozen=DrillTick;
    if(Frame==154)checkf(Frozen==DrillTick && Overlay==EOverlay::Controls,TEXT("Overlay lost pause or control focus"));
    if(Frame==195)checkf(Overlay==EOverlay::Off && DrillTick>Frozen,TEXT("Play did not resume"));
    if(Frame==289)checkf(PlayCorner && Overlay==EOverlay::Off && Choice[0]==2 && Downs.down==1,TEXT("Matchup failed"));
    for(int N:{24,60,83,126,155,190,263,291})
        if(Frame==N)
        {
            UE_LOG(LogTemp,Display,TEXT("OverlayCheck frame=%d page=%d tick=%d row=%d volume=%d strip=%d club=%d defense=%d"),
                Frame,int(Overlay),DrillTick,MenuRow,MenuVolume,int(ShowScore),Choice[0],int(PlayCorner));
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("View-%d.png"),Frame),true,false);
        }
    Tap(EKeys::Escape,295); Tap(EKeys::Up,301);Tap(EKeys::Enter,306);Tap(EKeys::Down,311);Tap(EKeys::Enter,316);
    if(Frame==330){UE_LOG(LogTemp,Error,TEXT("OverlayCheck failed to exit"));FPlatformMisc::RequestExit(false);}
}
#endif
