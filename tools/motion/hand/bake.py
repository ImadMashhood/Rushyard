"""Instrument an isolated copy of the game for editor-only key import and validation."""
import shutil,sys
from pathlib import Path
root=Path(__file__).resolve().parents[3]
project=root/'Unreal/Rushyard'
tmp=Path(sys.argv[1]).resolve()
if tmp.is_relative_to(root):raise ValueError("Use a fresh external scratch folder")
tmp.mkdir(exist_ok=False)
for d in ('Source','Config','Content'):
    shutil.copytree(project/d,tmp/d,ignore=shutil.ignore_patterns('Handmade'))
shutil.copy2(project/'Rushyard.uproject',tmp)
base=(root/'tools/motion/library/Takes.inl').read_text()
before=base[:base.index('struct FTake')].replace('namespace Takes','namespace Handmade')
body=base[base.index('            UAnimSequence* Sequence'):base.index('            if (Verify)')].replace('FramesPerDrill','Count')
hook=before+'''
void Import(USkeletalMesh* Mesh)
{
    const bool Verify=FParse::Param(FCommandLine::Get(),TEXT("VerifyTakes"));
    const FReferenceSkeleton& Ref=Mesh->GetRefSkeleton();
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("KeyData");
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files,*(Dir/TEXT("*.bin")),true,false);
    Files.Sort();
    const FString Filter=FCommandLine::Get();
    FString Only;
    FParse::Value(*Filter,TEXT("HandSet="),Only);
    for(const FString& Item:Files)
    {
        const FString Name=FPaths::GetBaseFilename(Item);
        if(!Only.IsEmpty() && !Name.StartsWith(Only))continue;
        const FString Path=TEXT("/Game/AnimationLibrary/Handmade/")+Name;
        TArray<uint8> Blob;
        if(!FFileHelper::LoadFileToArray(Blob,*(Dir/Item))) UE_LOG(LogTemp,Fatal,TEXT("Read %s"),*Name);
        const float* Raw=reinterpret_cast<const float*>(Blob.GetData());
        const int Count=Blob.Num()/(56*7*4);
        check(Ref.GetNum()==56 && Count>1 && Blob.Num()==Count*56*7*4);
        TArray<FTrack> Keys;
        Keys.SetNum(56);
        for(int F=0;F<Count;++F){
            for(int B=0;B<56;++B)
            {
                const float* V=Raw+(F*56+B)*7;
                Keys[B].Append(FTransform(FQuat(V[3],V[4],V[5],V[6]),FVector(V[0],V[1],V[2])));
            }
        }
'''+body+'''
        UE_LOG(LogTemp,Display,TEXT("HandKey %s %s %d"),Verify?TEXT("checked"):TEXT("saved"),*Name,Count);
    }
}
}
'''
p=tmp/'Source/Rushyard/MotionLab.cpp'
s=p.read_text().replace('void AYardHUD::LabTick',hook+'\nvoid AYardHUD::LabTick')
i=s.index('        for (LabDrill=0;')
j=s.index('        LabFrame = -1;',i)
s=s[:i]+'''        LabDrill=0;
        LabPose(0);
        Handmade::Import(CastChecked<USkeletalMesh>(Bodies[1]->GetSkinnedAsset()));
'''+s[j:]
p.write_text(s)
(tmp/'Saved/KeyData').mkdir(parents=True)
