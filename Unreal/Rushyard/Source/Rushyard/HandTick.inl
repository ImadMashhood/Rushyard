#if WITH_EDITOR
    FString ClipID;
    if(FParse::Value(FCommandLine::Get(),TEXT("HandKey="),ClipID))
    {
        auto& Session=HandReview::Hand;
        const auto& Rig=CastChecked<USkeletalMesh>(Bodies[1]->GetSkinnedAsset())->GetRefSkeleton();
        TArray<FString> Playlist;
        ClipID.ParseIntoArray(Playlist,TEXT("+"),true);
        if(Playlist.IsEmpty()){FPlatformMisc::RequestExit(false);return;}
        if(Session.Key.IsEmpty())
        {
            LabDrill=0;
            LabPose(0);
            Session.Load(Playlist[0],Rig);
            LabFrame=0;
        }
        if(Session.Count<=0 || Session.Tracks.Num()>7)
        {
            UE_LOG(LogTemp,Error,TEXT("Invalid performance %s"),*ClipID);
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(Pressed(EKeys::Escape)){FPlatformMisc::RequestExit(false);return;}
        if(Pressed(EKeys::V))LabCamera=(LabCamera+1)%4;
        if(Pressed(EKeys::S))LabRate=(LabRate+1)%3;
        if(Pressed(EKeys::SpaceBar))LabPause=!LabPause;
        int Step=int(Pressed(EKeys::Right))-int(Pressed(EKeys::Left));
        if(Step)LabPause=true;
        if(!LabPause)
        {
            LabDebt+=FMath::Min(Dt,.08f)*60*Rates[LabRate];
            Step=int(LabDebt);
            LabDebt-=Step;
        }
        LabFrame=(LabFrame+Step+Session.Count)%Session.Count;
        if(Session.Record)
        {
            LabFrame=FMath::Max(0,TestFrame-40)-Session.Offset;
            if(LabFrame>=Session.Count)
            {
                const int Next=Session.PlayIndex+1;
                if(!Playlist.IsValidIndex(Next)){FPlatformMisc::RequestExit(false);return;}
                const int Offset=Session.Offset+Session.Count;
                Session=HandReview::FSession();
                Session.PlayIndex=Next;
                Session.Offset=Offset;
                Session.Load(Playlist[Next],Rig);
                if(!Session.Count || Session.Tracks.Num()>7){FPlatformMisc::RequestExit(false);return;}
                LabFrame=0;
            }
        }
        const FVector Origin(2300,0,0);
        FBox Bounds(ForceInit);
        for(int J=0;J<14;++J)Bodies[J]->SetVisibility(false,true);
        for(int A=0;A<Session.Tracks.Num();++A)
        {
            const bool Ally=Session.Key==TEXT("GR14") || (Session.Key.StartsWith(TEXT("EX")) && A==1 && Session.Key!=TEXT("EX17"));
            const int Player=A ? (Ally ? A+1 : A+6) : 1;
            auto* Body=Bodies[Player];
            Body->SetVisibility(true,true);
            Body->SetWorldTransform(FTransform(Origin));
            auto& Locals=Body->BoneSpaceTransforms;
            TArray<FTransform> Pose;
            for(int J=0;J<Locals.Num();++J)
            {
                Locals[J]=Session.Tracks[A][J][LabFrame];
                const int Parent=Rig.GetParentIndex(J);
                Pose.Add(Parent<0 ? Locals[J] : Locals[J]*Pose[Parent]);
            }
            auto Relative=[&](int J){return (RefLocal[J]*ParentBind[J]).Inverse()*Pose[JointIndex[J]];};
            Print[Player]->SetRelativeTransform(Relative(14));
            HelmetMark[Player]->SetRelativeTransform(Relative(1));
            Body->RefreshBoneTransforms();
            Bounds+=Pose[2].GetTranslation();
        }
        BallMesh->SetVisibility(Session.Ball.Num()==Session.Count);
        if(Session.Ball.Num()==Session.Count)BallMesh->SetWorldLocation(Origin+Session.Ball[LabFrame]);
        const FVector Aim=Origin+Bounds.GetCenter()+FVector(0,0,12);
        const float Angle[]={-77.f,48.f,115.f,-155.f};
        const float Radius=FMath::Max(455.,395.+Bounds.GetExtent().Size()*1.75);
        const FVector Eye=Aim+FRotator(0,Angle[LabCamera],0).RotateVector(FVector(Radius,0,90));
        Follow->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(54);
        if(Session.Record && TestFrame++>=40)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Key%04d.png"),LabFrame+Session.Offset),false,false);
        return;
    }
#endif
