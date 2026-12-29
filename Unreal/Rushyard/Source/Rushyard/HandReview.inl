// Optional editor game preview. Play all performers on a shared clock and field origin.
#if WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Misc/FileHelper.h"
namespace HandReview
{
struct FSession
{
    TArray<TArray<TArray<FTransform>>> Tracks;
    TArray<FVector> Ball;
    FString Key;
    int32 Count=0, PlayIndex=0, Offset=0;
    bool Record=false;
    void Load(const FString& Code,const FReferenceSkeleton& Ref)
    {
        Key=Code.ToUpper();
        Record=FParse::Param(FCommandLine::Get(),TEXT("HandRecord"));
        const FString Directory=FPaths::ProjectContentDir()/TEXT("AnimationLibrary/Handmade");
        TArray<FString> Files;
        if(Key.Len()!=4 || !FChar::IsAlpha(Key[0]) || !FChar::IsAlpha(Key[1]) ||
           !FChar::IsDigit(Key[2]) || !FChar::IsDigit(Key[3]))return;
        IFileManager::Get().FindFiles(Files,*(Directory/(TEXT("HK_")+Key+TEXT("_*.uasset"))),true,false);
        Files.Sort();
        for(const FString& File:Files)
        {
            const FString AssetName=FPaths::GetBaseFilename(File);
            auto* Anim=LoadObject<UAnimSequence>(nullptr,*(TEXT("/Game/AnimationLibrary/Handmade/")+AssetName+TEXT(".")+AssetName));
            if(!Anim || !Anim->GetDataModel()){Count=0;return;}
            auto* Model=Anim->GetDataModel();
            if(Count && Count!=Model->GetNumberOfKeys()){Count=0;return;}
            Count=Model->GetNumberOfKeys();
            auto& Bones=Tracks.AddDefaulted_GetRef();
            Bones.SetNum(Ref.GetNum());
            for(int J=0;J<Bones.Num();++J)
            {
                Model->GetBoneTrackTransforms(Ref.GetBoneName(J),Bones[J]);
                if(Bones[J].Num()!=Count){Count=0;return;}
            }
        }
        TArray<FString> Lines;
        const FString BallFile=FPaths::ProjectContentDir()/TEXT("Data/HandBall")/(Key+TEXT(".csv"));
        if(FPaths::FileExists(BallFile) && FFileHelper::LoadFileToStringArray(Lines,*BallFile))
            for(const auto& L:Lines)
            {
                TArray<FString> Values;
                if(L.ParseIntoArray(Values,TEXT(","))==3)
                    Ball.Emplace(FCString::Atod(*Values[0]),FCString::Atod(*Values[1]),FCString::Atod(*Values[2]));
            }
        UE_LOG(LogTemp,Display,TEXT("Review %s actors=%d samples=%d"),*Key,Tracks.Num(),Count);
    }
};
static FSession Hand;
}
#endif
