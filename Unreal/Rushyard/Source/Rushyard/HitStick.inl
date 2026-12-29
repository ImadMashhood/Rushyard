void AYardHUD::CaptureContact()
{
    if (HaveContactFrame) Swap(ContactOld,ContactNew);
    const auto& PracticeSlots=Yard::Scrimmage::PlayersOnField;
    const int Help=Contest.Style==FDuelContest::Double?Contest.Actors[2]:-1;
    for (int K=0;K<(PassLab?UE_ARRAY_COUNT(PracticeSlots):Help>=0?3:2);++K)
    {
        const int I=PassLab?PracticeSlots[K]:K==2?Help:Physical.Actor[K];
        if(PassLab && !PracticeActive(I))continue;
        auto& Pose=ContactNew.Player[K];
        Pose.Body=Bodies[I]->GetComponentTransform();
        Pose.Helmet=HelmetMark[I]->GetRelativeTransform();
        Pose.Bones=Bodies[I]->BoneSpaceTransforms;
        for (int S=0;S<6;++S) Pose.Labels[S]=Shirt[I][S].Deformed;
    }
    ContactNew.Ball=BallMesh->GetComponentTransform();
    if (!HaveContactFrame) ContactOld=ContactNew;
    HaveContactFrame=true;
}

void AYardHUD::DrawContact(float Fraction)
{
    if (!HaveContactFrame) return;
    const float T=FMath::Clamp(Fraction,0.f,1.f);
    auto Interpolate=[T](const FTransform& A,const FTransform& B) {
        FTransform Value;
        Value.Blend(A,B,T);
        return Value;
    };
    TArray<FVector> Text;
    const auto& PracticeSlots=Yard::Scrimmage::PlayersOnField;
    const int Help=Contest.Style==FDuelContest::Double?Contest.Actors[2]:-1;
    for (int K=0;K<(PassLab?UE_ARRAY_COUNT(PracticeSlots):Help>=0?3:2);++K)
    {
        const int I=PassLab?PracticeSlots[K]:K==2?Help:Physical.Actor[K];
        if(PassLab && !PracticeActive(I))continue;
        auto& A=ContactOld.Player[K];
        auto& B=ContactNew.Player[K];
        auto* Mesh=Bodies[I];
        Mesh->SetWorldTransform(Interpolate(A.Body,B.Body));
        for (int J=0;J<B.Bones.Num();++J)
            Mesh->BoneSpaceTransforms[J]=Interpolate(A.Bones[J],B.Bones[J]);
        HelmetMark[I]->SetRelativeTransform(Interpolate(A.Helmet,B.Helmet));
        for (int S=0;S<6;++S)
        {
            Text.SetNumUninitialized(B.Labels[S].Num());
            if (!Text.Num() || Text.Num()!=A.Labels[S].Num())continue;
            for (int J=0;J<Text.Num();++J)
                Text[J]=FMath::Lerp(A.Labels[S][J],B.Labels[S][J],T);
            Print[I]->UpdateMeshSection(S,Text,{}, {}, {}, {});
        }
        Mesh->RefreshBoneTransforms();
    }
    BallMesh->SetWorldTransform(Interpolate(ContactOld.Ball,ContactNew.Ball));
}
