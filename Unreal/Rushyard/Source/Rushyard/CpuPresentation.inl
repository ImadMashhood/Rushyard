// Only the completed authoritative contact is sampled. Rendered bones are restored
// before the next contact sweep, menu, camera probe or gameplay callback.
void AYardHUD::SaveCpuPose()
{
    if(!Physical.CpuMode || (MatchNet.Active() && !MatchNet.Host) || Physical.Tick<0 ||
       Game.phase!=Yard::Live || Game.passing || Backfield.fumbled ||
       Physical.Securing || HaveContactFrame || Contest.Special() ||
       BigHit.Active() || PickShot.active() || Backfield.highlight>0)
    {
        CpuFrames.Key={}; CpuFrames.Valid=false;
        return;
    }
    const RushCpu::FrameKey Next{Game.serial,Game.carrier,Physical.Actor[0],
        Physical.Actor[1],Physical.Helper,Physical.Tick};
    auto& F=CpuFrames;
    F.Valid=Next.Follows(F.Key);
    F.Key=Next;
    Swap(F.Before,F.After);
    for(int I : {Next.Runner,Next.Stopper,Next.Help})
    {
        if(I<0 || I>=16 || !Bodies[I] || !HelmetMark[I])continue;
        auto& P=F.After.Player[I];
        P.Body=Bodies[I]->GetComponentTransform();
        P.Helmet=HelmetMark[I]->GetRelativeTransform();
        P.Bones=Bodies[I]->BoneSpaceTransforms;
        const auto& Old=F.Before.Player[I];
        if(Old.Bones.Num()!=P.Bones.Num() ||
           FVector::DistSquared(P.Body.GetLocation(),Old.Body.GetLocation())>150.*150.) F.Valid=false;
    }
    F.After.Ball=BallMesh->GetComponentTransform();
    if(FVector::DistSquared(F.Before.Ball.GetLocation(),F.After.Ball.GetLocation())>150.*150.) F.Valid=false;
    F.Start=FPlatformTime::Seconds();
}

void AYardHUD::DrawCpuPose(float T)
{
    auto& F=CpuFrames;
    if(!F.Valid || (T>=1 && !F.Drawn))return;
    auto Blend=[T](const FTransform& A,const FTransform& B) {
        if(T>=1)return B;
        FTransform Result;
        Result.Blend(A,B,T);
        return Result;
    };
    for(int I : {F.Key.Runner,F.Key.Stopper,F.Key.Help})
    {
        if(I<0 || I>=16 || !Bodies[I] || !HelmetMark[I])continue;
        const auto& A=F.Before.Player[I];
        const auto& B=F.After.Player[I];
        auto* Mesh=Bodies[I];
        if(B.Bones.Num()!=Mesh->BoneSpaceTransforms.Num() || !B.Bones.Num())continue;
        Mesh->SetWorldTransform(Blend(A.Body,B.Body));
        for(int J=0; J<B.Bones.Num(); ++J)
            Mesh->BoneSpaceTransforms[J]=Blend(A.Bones[J],B.Bones[J]);
        HelmetMark[I]->SetRelativeTransform(Blend(A.Helmet,B.Helmet));
        Mesh->RefreshBoneTransforms();
        DirtyShirts|=1u<<I;
    }
    BallMesh->SetWorldTransform(Blend(F.Before.Ball,F.After.Ball));
    F.Drawn=T<1;
}
