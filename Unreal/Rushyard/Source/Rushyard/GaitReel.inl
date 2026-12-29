// Three continuous game-speed shots. Follow a route, a handoff, then
// use the standard defensive view with the normal throw delay.
const int Take=PassFrame/210, Frame=PassFrame%210;
if(Take>=3){FPlatformMisc::RequestExit(false);return;}
if(!PassFrame)
{
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("RunReview");
    IFileManager::Get().MakeDirectory(*Dir,true);
    UGameViewportClient::OnScreenshotCaptured().AddWeakLambda(this,
        [this,Dir](int32 W,int32 H,const TArray<FColor>& Pixels)
        {
            const FString Out=Dir/FString::Printf(TEXT("%04d.bgra"),PassFrame-1);
            TArrayView64<const uint8> Raw(reinterpret_cast<const uint8*>(Pixels.GetData()),int64(W)*H*4);
            FFileHelper::SaveArrayToFile(Raw,*Out);
        });
}
if(!Frame)
{
    Downs={};PlayCorner=Take==2;UserCorner=9;CoverageMode=Take?1:0;TwoDeep=true;
    Practice.pattern=Take?P::Go:P::Dig;Practice.side=1;
    PassReset(true);
    Backfield.autoRelease=2.10f;
}
if(Frame==18){Practice.snap(Game);Backfield.exchange=Take==1;}
MoveHeld=Take==1 && Frame>34?(Frame<81?9:Frame<140?1:3):Take==2 && Frame>28 && Frame<89?6:0;
if(Take==2 && Practice.phase==P::Reading && Backfield.readyToPass(Game,DrivePractice()))
{
    Practice.selectTarget(Game,Backfield.readField(Game));
    Practice.fire(Game);
}
if(Take==2) Practice.button(Game,Game.travel<Backfield.hold);
++PassFrame;
FScreenshotRequest::RequestScreenshot(false);
return;
