// Editor-only capture hook. Included solely in a scratch copy of MotionLab.cpp.
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "UObject/SavePackage.h"

namespace Takes
{
struct FTrack
{
    TArray<FVector> Position, Scale;
    TArray<FQuat> Rotation;
    void Append(const FTransform& T)
    {
        check(!T.ContainsNaN());
        Position.Add(T.GetTranslation());
        Scale.Add(T.GetScale3D());
        FQuat R = T.GetRotation().GetNormalized();
        if (Rotation.Num() && (R | Rotation.Last()) < 0.) R = R * -1.;
        Rotation.Add(R);
    }
};

struct FTake
{
    TMap<int32,TArray<FTrack>> Actors;
    FVector Origin;
    FString Ball;
    void Sample(int Frame, int Lead, UPoseableMeshComponent** Bodies, UProceduralMeshComponent* Football)
    {
        if (Frame==0)
        {
            Origin=Bodies[Lead]->GetComponentLocation();
            Origin.Z=0;
            Ball=TEXT("frame,visible,x_cm,y_cm,z_cm,qx,qy,qz,qw,sx,sy,sz\n");
        }
        for(int I=0; I<14; ++I)
        {
            auto* Body=Bodies[I];
            if(!Body->IsVisible()) continue;
            auto& Keys=Actors.FindOrAdd(I);
            const auto& Transforms=Body->BoneSpaceTransforms;
            Keys.SetNum(Transforms.Num());
            for (int B=0; B<Transforms.Num(); ++B)
            {
                FTransform T=Transforms[B];
                if (B==0)
                {
                    T*=Body->GetComponentTransform();
                    T.AddToTranslation(-Origin);
                }
                Keys[B].Append(T);
            }
        }
        const FVector P=Football->GetComponentLocation()-Origin;
        const FQuat Q=Football->GetComponentQuat();
        const FVector S=Football->GetComponentScale();
        Ball+=FString::Printf(TEXT("%d,%d,%.7f,%.7f,%.7f,%.9f,%.9f,%.9f,%.9f,%.7f,%.7f,%.7f\n"),
            Frame,int(Football->IsVisible()),P.X,P.Y,P.Z,Q.X,Q.Y,Q.Z,Q.W,S.X,S.Y,S.Z);
    }

    void Write(int Drill, int Lead, USkeletalMesh* Mesh)
    {
        const bool Verify=FParse::Param(FCommandLine::Get(),TEXT("VerifyTakes"));
        const FReferenceSkeleton& Ref=Mesh->GetRefSkeleton();
        const FString Prefix=FString::Printf(TEXT("RY_%02d_%s"),Drill+1,*FString(Titles[Drill]).Replace(TEXT(" "),TEXT("_")));
        if(!Verify) FFileHelper::SaveStringToFile(Ball,*(FPaths::ProjectSavedDir()/ (Prefix+TEXT("_Ball.csv"))));
        for(const auto& Entry: Actors)
        {
            const int I=Entry.Key;
            const auto& Keys=Entry.Value;
            check(Keys.Num()==Ref.GetNum() && Keys[0].Position.Num()==FramesPerDrill);
            const FString Name=Prefix+FString::Printf(TEXT("_%s%02d"),I==Lead?TEXT("Lead"):TEXT("Other"),I);
            const FString Path=TEXT("/Game/AnimationLibrary/")+Name;
            UAnimSequence* Sequence=nullptr;
            if(!Verify)
            {
                UPackage* Package=CreatePackage(*Path);
                Sequence=NewObject<UAnimSequence>(Package,FName(*Name),RF_Public|RF_Standalone);
                Sequence->SetSkeleton(Mesh->GetSkeleton());
                Sequence->SetPreviewMesh(Mesh,false);
                auto& Controller=Sequence->GetController();
                Controller.OpenBracket(FText::FromString(Name),false);
                Controller.InitializeModel();
                Controller.SetFrameRate(FFrameRate(60,1),false);
                Controller.SetNumberOfFrames(FFrameNumber(FramesPerDrill-1),false);
                for(int B=0; B<Keys.Num(); ++B)
                {
                    const auto& K=Keys[B];
                    const FName Bone=Ref.GetBoneName(B);
                    if(!Controller.AddBoneCurve(Bone,false) ||
                        !Controller.SetBoneTrackKeys(Bone,K.Position,K.Rotation,K.Scale,false))
                        UE_LOG(LogTemp,Fatal,TEXT("Bone capture failed %s"),*Bone.ToString());
                }
                Controller.NotifyPopulated();
                Controller.CloseBracket(false);
                Sequence->PostEditChange();
                FSavePackageArgs Save;
                Save.TopLevelFlags=RF_Public|RF_Standalone;
                Save.SaveFlags=SAVE_NoError;
                const FString File=FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension());
                if(!UPackage::SavePackage(Package,Sequence,*File,Save)) UE_LOG(LogTemp,Fatal,TEXT("Save failed %s"),*Name);
            }
            else Sequence=LoadObject<UAnimSequence>(nullptr,*(Path+TEXT(".")+Name));
            check(Sequence && Sequence->GetSkeleton()==Mesh->GetSkeleton());
            auto* Model=Sequence->GetDataModel();
            check(Model && Model->GetNumberOfKeys()==FramesPerDrill && Model->GetFrameRate()==FFrameRate(60,1));
            for(int B=0; B<Keys.Num(); ++B)
            {
                TArray<FTransform> Stored;
                Model->GetBoneTrackTransforms(Ref.GetBoneName(B),Stored);
                check(Stored.Num()==FramesPerDrill);
                for(int F=0; F<FramesPerDrill; ++F)
                {
                    const auto& K=Keys[B];
                    if(!Stored[F].Equals(FTransform(K.Rotation[F],K.Position[F],K.Scale[F]),.002))
                        UE_LOG(LogTemp,Fatal,TEXT("Track mismatch %s bone %d frame %d"),*Name,B,F);
                }
            }
            if (Verify)
            {
                FString FileData=TEXT("frame,index,parent,bone,x,y,z,qx,qy,qz,qw,sx,sy,sz,worldX,worldY,worldZ\n");
                for(int F=0; F<FramesPerDrill; ++F)
                {
                    TArray<FTransform> Pose;
                    for(int B=0; B<Keys.Num(); ++B)
                    {
                        const auto& K=Keys[B];
                        const FVector P=K.Position[F], S=K.Scale[F];
                        const FQuat Q=K.Rotation[F];
                        const int Parent=Ref.GetParentIndex(B);
                        FTransform World(Q,P,S);
                        if(Parent>=0) World*=Pose[Parent];
                        Pose.Add(World);
                        const FVector W=World.GetTranslation();
                        FileData+=FString::Printf(TEXT("%d,%d,%d,%s,%.7f,%.7f,%.7f,%.10f,%.10f,%.10f,%.10f,%.8f,%.8f,%.8f,%.6f,%.6f,%.6f\n"),
                            F,B,Parent,*Ref.GetBoneName(B).ToString(),P.X,P.Y,P.Z,Q.X,Q.Y,Q.Z,Q.W,S.X,S.Y,S.Z,W.X,W.Y,W.Z);
                    }
                }
                FFileHelper::SaveStringToFile(FileData,*(FPaths::ProjectSavedDir()/(Name+TEXT(".csv"))));
            }
            UE_LOG(LogTemp,Display,TEXT("AnimLibrary %s %s bones=%d"),Verify?TEXT("verified"):TEXT("saved"),*Name,Keys.Num());
        }
    }
};
}
