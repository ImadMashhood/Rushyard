#if !UE_BUILD_SHIPPING
// Force fixture on one locked stance, using the same springs, mounts and bones
// as the field. No procedural animation is authored for the review.
void AYardHUD::EquipmentReview()
{
    const int F=TestFrame-40, I=1;
    auto& S=Equipment.Suit[I];
    const bool Soak=FParse::Param(FCommandLine::Get(),TEXT("SoakCheck"));
    if(!Equipment.Active)
    {
        UE_LOG(LogTemp,Error,TEXT("GearCheck missing articulated mesh"));
        FPlatformMisc::RequestExit(false);return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("GearContact")))
    {
        // Replay an isolated MuJoCo shoulder test through the normal ragdoll
        // blend and equipment mounts. No hand-keyed contact response.
        struct FFrame { FPhysicalPose Body[2]; float Impulse[2][3][3]; };
        static_assert(sizeof(FFrame)==192*sizeof(float));
        static TArray<uint8> Data;
        if(TestFrame==1)
        {
            Physical.Close();
            Physical.ResetOne(3,10);
            Game.phase=Yard::Live;Game.side=0;PassLab=false;
            Choice[0]=0;Choice[1]=1;Downs.home=0;
            Game.m[3].id=3;Game.m[10].id=5;
            KitIDs[3]=KitIDs[10]=-1;
            FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectSavedDir()/TEXT("GearContact.bin")));
        }
        if(!Data.Num() || F>=int(Data.Num()/sizeof(FFrame))){FPlatformMisc::RequestExit(false);return;}
        FFrame Sample;
        FMemory::Memcpy(&Sample,Data.GetData()+FMath::Max(0,F)*sizeof(Sample),sizeof(Sample));
        Physical.Tick=FMath::Max(0,F);
        Physical.Weight=Physical.OtherWeight=1;
        Physical.Shift=Foundry::Center;
        for(int K=0;K<2;++K)Physical.Result.Body[K]=Sample.Body[K];
        AnimatePlayers(1.f/240);
        LastSide=Game.side;
        BallMesh->SetVisibility(false);
        for(int K=0;K<2;++K)
        {
            const int Slot=Physical.Actor[K];
            auto& Actor=Equipment.Suit[Slot];
            Actor.Enabled=true;
            for(int J=0;J<3;++J)
            {
                const auto& V=Sample.Impulse[K][J];
                Actor.Load[J]={V[0],-V[1],V[2]};
            }
        }
        // The clip has native solver impulses, so skip secondary sweeps.
        for(const int Slot:Physical.Actor)
        {
            auto& Actor=Equipment.Suit[Slot];
            for(int J=0;J<3;++J)Actor.Strike(J,Actor.Load[J],FVector::ZeroVector,Equipment.Stress[Actor.Id]);
            Actor.Advance(1.f/240);PoseEquipment(Slot);
        }
        const FVector A=Equipment.Suit[3].Now[FImpactKit::Shell];
        const FVector B=Equipment.Suit[10].Now[FImpactKit::Shell];
        const FVector Aim=FMath::Lerp(A,B,.42)-FVector::UpVector*23.;
        const FVector Camera=Aim+FVector(284,74,94);
        Follow->SetActorLocationAndRotation(Camera,(Aim-Camera).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(42.f);
        if(F>=0)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Contact%03d.png"),F),false,false);
        return;
    }
    if(F<=0)
    {
        Choice[0]=0;Choice[1]=1;Downs.home=0;Game.side=0;
        Game.phase=Yard::Live;Backfield.spread=Backfield.hasBack=true;
        Game.m[I].id=3;Game.m[I].v={};KitIDs[I]=-1;
        AnimatePlayers(1.f/60);
        for(int J=0;J<Yard::lineupSize();++J)Bodies[J]->SetVisibility(J==I,true);
        BallMesh->SetVisibility(false);
        if(F==0)
        {
            S.Enabled=true;S.Valid=true;
            for(int K=0;K<FImpactKit::Points;++K)S.Old[K]=S.Now[K];
        }
    }
    auto Check=[&](bool Valid,const TCHAR* Name)
    {
        UE_LOG(LogTemp,Display,TEXT("GearCheck %s %s frame=%d"),Valid?TEXT("PASS"):TEXT("FAIL"),Name,F);
    };
    if(F>0)
    {
        for(auto& Load:S.Load)Load=FVector::ZeroVector;
        if(F==1)
        {
            auto TrialSuit=S;
            float Wear=0;
            for(int N=0;N<3;++N)
            {
                TrialSuit.Strike(2,FVector(57,0,0),FVector::ZeroVector,Wear);
                TrialSuit.Advance(.5f);
            }
            Check(Wear>0 && !TrialSuit.Loose[0].Free && !TrialSuit.Loose[1].Free && !TrialSuit.Loose[2].Free,
                  TEXT("repeated moderate hits retain all parts"));
        }
        if(F==8)S.Load[0]=(S.Up*.95-S.Forward*.24)*62.;
        if(F==18 || F==42 || F==75 || F==111)S.Load[2]=(-S.Forward*.55+S.Across*.8+S.Up*.24)*110.;
        if(Soak && F>=150 && F<320)
        {
            // Stop the source and fast-forward surface absorption only.
            Equipment.Wounds[S.Id].Next=1;
            for(int K=0;K<5;++K)Equipment.AdvanceDrops(1.f/60,false);
        }
        Equipment.Step(1.f/60);
        Equipment.Draw(ImpactSpray,Stains,Follow->GetActorLocation());
        PoseEquipment(I);
        if(F==11)Check(Equipment.Wounds[S.Id].Remaining<=15 && Equipment.Wounds[S.Id].Remaining>14 && Equipment.Drops.Num()>15,TEXT("heavy blow spray"));
        if(F==136)
        {
            bool Pool=false;
            for(const auto& D:Equipment.Drops)Pool|=D.Type==FImpactKit::Pool;
            Check(Pool,TEXT("blood lands on turf"));
        }
        if(F==11)Check((S.Springs[0].Shift|S.Up)>4 && S.Springs[1].Shift.IsNearlyZero() &&
            S.Springs[2].Shift.IsNearlyZero(),TEXT("isolated shoulder lifts"));
        if(F==41)Check(S.Springs[0].Shift.Size()<.25 && !S.Loose[1].Free,TEXT("strap settles, first hit holds"));
        if(F==43)Check(S.Loose[1].Free && !S.Loose[0].Free,TEXT("guard release"));
        if(F==77)Check(S.Loose[2].Free && !S.Loose[0].Free,TEXT("visor release"));
        if(F==117)Check(S.Loose[0].Free && (S.Result(2).GetLocation()-S.Now[2]).Size()>25,TEXT("shell separates"));
        if(F==320)
        {
            Check(S.Loose[0].Resting && S.Loose[1].Resting && S.Loose[2].Resting,TEXT("all hardware settles"));
            Game.phase=Yard::Huddle;
            AnimatePlayers(1.f/60);
            Check(!S.Loose[0].Free && !S.Loose[1].Free && !S.Loose[2].Free,TEXT("fresh equipment next snap"));
            auto& W=Equipment.Wounds[S.Id];
            const float Left=W.Remaining;
            for(int J=0;J<120;++J)Equipment.AdvanceDrops(1.f/60,false);
            Check(Left>0 && Left==W.Remaining,TEXT("bleeding survives huddle without aging"));
            S.Enabled=S.Valid=S.Seen=true;
            const int Original=S.Id;
            W.Next=0;
            S.Id=(Original+1)%Yard::PoolCount;
            Equipment.Drops.Reset();
            Equipment.AdvanceDrops(1.f/60,true);
            Check(Equipment.Drops.IsEmpty(),TEXT("replacement stays clean"));
            S.Id=Original;
            S.Now[FImpactKit::Shell].Z=175.;
            // Allow time for multiple sparse drops to reach the ground.
            for(int J=0;J<165;++J)
            {
                S.Old[FImpactKit::Hip]=S.Now[FImpactKit::Hip];
                S.Now[FImpactKit::Hip].X+=8;
                S.Now[FImpactKit::Shell].X+=8;
                Equipment.AdvanceDrops(1.f/60,true);
            }
            double First=1.e6,Last=-1.e6;
            for(const auto& D:Equipment.Drops)if(D.Type==FImpactKit::Pool)
            {
                First=FMath::Min(First,D.Point.X);Last=FMath::Max(Last,D.Point.X);
            }
            Check(Last-First>250,TEXT("moving player leaves a world space trail"));
            S.Old[FImpactKit::Hip]=S.Now[FImpactKit::Hip];
            W.Next=0;
            Equipment.AdvanceDrops(1.f/60,true);
            const float Interval=W.Next;
            for(int J=0;J<315;++J)Equipment.AdvanceDrops(1.f/60,true);
            W.Next=0;
            Equipment.AdvanceDrops(1.f/60,true);
            Check(W.Remaining>0 && W.Next>Interval*2,TEXT("drips taper"));
            for(int J=0;J<3400;++J)Equipment.AdvanceDrops(1.f/60,true);
            Check(!W.Remaining && Equipment.Drops.IsEmpty(),TEXT("drips and pools expire"));
            FPlatformMisc::RequestExit(false);
        }
    }
    const double Pull=FMath::SmoothStep(25.,108.,double(F));
    const bool Low=F>=132 && FParse::Param(FCommandLine::Get(),TEXT("HitReview"));
    const FVector Aim=Low?FVector(S.Now[2].X,S.Now[2].Y,Soak?5.:35.):S.Now[2]-FVector::UpVector*17.;
    const FVector Camera=Low?Aim+S.Forward.GetSafeNormal2D()*(Soak?125.:285.)+FVector::UpVector*(Soak?114.:224.):
        Aim+(S.Forward*.96-S.Across*.32)*(231.+126.*Pull)+FVector::UpVector*9.;
    Follow->SetActorLocationAndRotation(Camera,(Aim-Camera).Rotation());
    Follow->GetCameraComponent()->SetFieldOfView(39.f);
    if(F>0 && !FParse::Param(FCommandLine::Get(),TEXT("nullrhi")) &&
       (F==5 || F==11 || F==48 || F==80 || F==119 || F==136 || F==14 || (Soak && (F==162 || F==212 || F==310)) ||
        (F<(Soak?315:150) && FParse::Param(FCommandLine::Get(),TEXT("GearFilm")))))
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Gear%03d.png"),F),false,false);
}
#endif
