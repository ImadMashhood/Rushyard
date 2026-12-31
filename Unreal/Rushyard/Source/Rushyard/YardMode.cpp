#include "YardMode.h"
#include "SonyPad.h"
#include "Misc/ScopeExit.h"
#include "Components/TextRenderComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Engine/TextureCube.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "ClubCodes.h"
#include "ClubArtwork.h"
#include "PortraitUV.h"
#include "SouthUniforms.h"

#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Rushyard, "Rushyard");

namespace
{
FLinearColor Paint(const char *Hex)
{
    return FLinearColor::FromSRGBColor(FColor::FromHex(UTF8_TO_TCHAR(Hex)));
}
const FName KitSlots[] = {"Jersey", "Gold",  "Band", "Ice",  "Carbon", "Glove",  "Mask", "Lens",
                           "Shell",  "Pants", "Skin", "Boot", "Sole",   "Buckle", "Ink"};
FVector Location(Yard::V V, float Z = 0)
{
    return FVector(V.y * 100, V.x * 100, Z);
}
} // namespace
AYardMode::AYardMode()
{
    HUDClass = AYardHUD::StaticClass();
    DefaultPawnClass = nullptr;
}
#include "ClubNames.inl"

AYardHUD::AYardHUD()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
}
#if PLATFORM_WINDOWS
void StartYardSonyPad();
void StopYardSonyPad();
#endif
void AYardHUD::BeginPlay()
{
    Super::BeginPlay();
#if PLATFORM_WINDOWS
    StartYardSonyPad();
#endif
    Physical.Connect();
#if PLATFORM_WINDOWS
    if(!Physical.CheckWorker())return;
#endif
    SetActorTickEnabled(true);
    for (int T = 0; T < Yard::ClubCount; T++)
    {
        int K = 0;
        for (int Id : Yard::Slots[T])
            Order[T][K++] = Id;
        for (int Id = 0; Id < 10; Id++)
        {
            bool bUsed = false;
            for (int StartingId : Yard::Slots[T])
                if (StartingId == Id)
                    bUsed = true;
            if (!bUsed)
                Order[T][K++] = Id;
        }
    }
    Follow = GetWorld()->SpawnActor<ACameraActor>();
    Follow->GetCameraComponent()->bConstrainAspectRatio = false;
    Follow->GetCameraComponent()->SetFieldOfView(80);
    PlayerOwner->bAutoManageActiveCameraTarget = false;
    PlayerOwner->SetViewTarget(Follow);
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    for (const TCHAR *File :
         {TEXT("stadium.png"), TEXT("home.png"), TEXT("away.png")})
    {
        Art.Add(FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("Data") / File));
    }
    for(const auto* Division:Yard::Divisions)
        Art.Add(FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("League/Marks")/(FString(Division)+TEXT(".png"))));
    Art.Add(FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("League/Helmets.png")));
    ReadRoster();
    StartFieldSound();
    for (auto Face : {TEXT("Anton.ttf"), TEXT("Barlow.ttf")})
    {
        auto *Font = NewObject<UFont>(this);
        Font->FontCacheType = EFontCacheType::Runtime;
        Font->GetMutableInternalCompositeFont() =
            FCompositeFont(FName(TEXT("Regular")), FPaths::ProjectContentDir() / TEXT("Data") / Face,
                           EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        Faces.Add(Font);
    }
    PoseMemory.SetNum(16);
    ExtraCover.SetNum(16);ExtraPose.SetNum(16);
    PassCheck=FParse::Param(FCommandLine::Get(),TEXT("YardThrowsCheck"));
    PassFilm=FParse::Param(FCommandLine::Get(),TEXT("YardThrowsFilm"));
    Linebacker=FParse::Param(FCommandLine::Get(),TEXT("YardLinebacker"));
    PlayCorner=Linebacker || FParse::Param(FCommandLine::Get(),TEXT("YardDefense"));
    if(PlayCorner) UserCorner=Yard::Scrimmage::Help;
    // One game path. The alternate launcher only changes the field and personnel.
    PassLab=true;
#if !UE_BUILD_SHIPPING
    ArenaReel=FParse::Param(FCommandLine::Get(),TEXT("YardArenaFilm"));
    ArenaStudy=ArenaReel || FParse::Param(FCommandLine::Get(),TEXT("YardArena")) ||
               FParse::Param(FCommandLine::Get(),TEXT("FieldReview"));
#endif
    Yard::selectField(FParse::Param(FCommandLine::Get(),TEXT("NarrowEight")));
    Assemble();
#if !UE_BUILD_SHIPPING
    ArenaStudy|=KitCheck;
#endif
    MixPoses=!FParse::Param(FCommandLine::Get(),TEXT("YardRawPoses"));
    OneHit=Balance=FieldControl=true;
    Physical.Learned=true;
    Physical.ActiveLanding=!FParse::Param(FCommandLine::Get(),TEXT("YardPassiveLanding"));
    BeginDuelInput();
    LoadPreferences();
    ResetMatch();
    SetMenu(false);
    PassReset(false);
    GameFlow=!PassCheck && !PassFilm && !FParse::Param(FCommandLine::Get(),TEXT("OverlayCheck")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("YardDefenseCheck"));
    if(ArenaStudy)GameFlow=false;
    if(GameFlow)
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("CallCheck")) || FParse::Param(FCommandLine::Get(),TEXT("BookCheck")) ||
           ((FParse::Param(FCommandLine::Get(),TEXT("SwitchCheck")) || FParse::Param(FCommandLine::Get(),TEXT("FieldCameraCheck"))) &&
            FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))) OpenBook();
        else if(FParse::Param(FCommandLine::Get(),TEXT("FixtureCheck")) ||
                FParse::Param(FCommandLine::Get(),TEXT("EmotionCheck")) ||
                FParse::Param(FCommandLine::Get(),TEXT("MotionReview")))StartFixture();
        else OpenHome();
    }
    UE_LOG(LogTemp, Display, TEXT("Rushyard ready"));
}
void AYardHUD::Assemble()
{
    UWorld *W = GetWorld();
    auto *Sky = W->SpawnActor<ASkyLight>()->GetLightComponent();
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SourceType = SLS_SpecifiedCubemap;
    Sky->SetIntensity(.082f);
    Sky->SetCubemap(LoadObject<UTextureCube>(nullptr, TEXT("/Game/Yard/Pro/T_StadiumLight.T_StadiumLight")));
    auto *Sun = W->SpawnActor<ADirectionalLight>();
    Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    Sun->SetActorRotation(FRotator(-34, 164, 0));
    // Keep both cascades on the play instead of spending texels past the stadium.
    auto* SunLight=CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent());
    SunLight->SetDynamicShadowDistanceMovableLight(5800.f);
    SunLight->SetShadowBias(.14f);
    SunLight->SetShadowSlopeBias(.22f);
    SunLight->ContactShadowLengthInWS=true;
    SunLight->ContactShadowLength=24.f;
    SunLight->ShadowSharpen=.42f;
    Sun->GetLightComponent()->SetIntensity(2.85f);
    Sun->GetLightComponent()->SetLightColor(Paint("ffcb93"));
    auto *Rim = W->SpawnActor<ADirectionalLight>();
    Rim->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    Rim->GetLightComponent()->SetCastShadows(false);
    Rim->SetActorRotation(FRotator(-48, -41, 0));
    Rim->GetLightComponent()->SetIntensity(1.58f);
    Rim->GetLightComponent()->SetLightColor(Paint("bbd9ff"));
    auto *Fog = W->SpawnActor<AExponentialHeightFog>();
    Fog->GetComponent()->SetFogDensity(.024f);
    Fog->GetComponent()->SetStartDistance(2300.f);
    Fog->GetComponent()->SetFogCutoffDistance(42000.f);
    Fog->GetComponent()->SetFogInscatteringColor(Paint("515575"));
    AActor *Rig = W->SpawnActor<AActor>();
    auto *Base = NewObject<USceneComponent>(Rig);
    Rig->SetRootComponent(Base);
    Base->RegisterComponent();
    auto *Material = LoadObject<UMaterial>(nullptr, TEXT("/Game/Yard/M_Kit.M_Kit"));
    if(!FParse::Param(FCommandLine::Get(),TEXT("CleanField")))
        Tracks=TurfWear.Create();
    Stains=Equipment.CreateStains();
    BuildStadium(Rig, Base);
    auto& Post=Follow->GetCameraComponent()->PostProcessSettings;
    Post.bOverride_BloomIntensity=true;
    Post.BloomIntensity=.71f;
    Post.bOverride_VignetteIntensity=true;
    Post.VignetteIntensity=.33f;
    Post.bOverride_ColorContrast=true;
    Post.ColorContrast=FVector4(1.03,1.04,1.035,1.04);
    auto *PlayerMesh = FParse::Param(FCommandLine::Get(),TEXT("ClassicKit")) ? nullptr :
        LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Yard/Pro/Impact/SK_Impact_0_0.SK_Impact_0_0"));
    Equipment.Active=PlayerMesh!=nullptr;
    Equipment.Trace=FParse::Param(FCommandLine::Get(),TEXT("GearTrace"));
    if(!PlayerMesh)PlayerMesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Yard/Pro/SK_AthletePro.SK_AthletePro"));
    auto *Cloth = LoadObject<UMaterialInterface>(nullptr, Tracks ? TEXT("/Game/Yard/Foundry/M_GameKit.M_GameKit") : TEXT("/Game/Yard/Pro/M_Textile.M_Textile"));
    auto *Plastic = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Yard/Pro/M_Armor.M_Armor"));
    auto *Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Yard/Pro/M_Skin.M_Skin"));
    if (!ensure(PlayerMesh && Cloth && Plastic && Skin))
        return;
    const char *Tones[] = {"00543d", "ffa011", "de3721", "f1efe1", "141620", "192128", "262b33", "101c2b",
                           "00543d", "152235", "ffffff", "171c23", "eeeeed", "5c6470", "080b13"};
    const float Finish[] = {.69f, .43f, .55f, .66f, .49f, .53f, .33f, .11f,
                            .22f, .66f, .46f, .37f, .47f, .28f, .62f};
    // Validate the exact hierarchy before sharing bind transforms and caches.
    // A missing variant falls back to the original rig in development builds.
    const auto& OriginalRig=PlayerMesh->GetRefSkeleton();
    for(int T=0;T<4;++T)for(int Shape=0;Shape<4;++Shape)
    {
        const TCHAR* Set=Equipment.Active?TEXT("Impact"):TEXT("South");
        const auto Name=FString::Printf(TEXT("/Game/Yard/Pro/%s/SK_%s_%d_%d.SK_%s_%d_%d"),Set,Set,T,Shape,Set,T,Shape);
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*Name);
        bool Valid=Mesh && Mesh->GetRefSkeleton().GetNum()==OriginalRig.GetNum();
        for(int J=0;Valid && J<OriginalRig.GetNum();++J)
        {
            const auto& NewRig=Mesh->GetRefSkeleton();
            Valid=OriginalRig.GetBoneName(J)==NewRig.GetBoneName(J) &&
                  OriginalRig.GetParentIndex(J)==NewRig.GetParentIndex(J) &&
                  OriginalRig.GetRefBonePose()[J].Equals(NewRig.GetRefBonePose()[J],.001);
        }
        if(!Valid) UE_LOG(LogTemp,Warning,TEXT("Uniform fallback team=%d shape=%d"),T,Shape);
        Wardrobe.Add(Valid?Mesh:PlayerMesh);
    }
    KitCheck=FParse::Param(FCommandLine::Get(),TEXT("YardKitCheck"));
    for (int I = 0; I < Yard::lineupSize(); I++)
    {
        auto *P = NewObject<UPoseableMeshComponent>(Rig);
        Bodies[I] = P;
        P->SetupAttachment(Base);
        P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        P->SetSkinnedAssetAndUpdate(PlayerMesh);
        P->SetBoundsScale(1.65f);
        P->RegisterComponent();
        if (!I)
        {
            auto &Skel = PlayerMesh->GetRefSkeleton();
            if(Equipment.Active)
            {
                const FName Parts[]={"PadA","PadB","Helmet","Faceguard","Visor"};
                for(int K=0;K<FImpactKit::Parts;++K)
                {
                    Equipment.Indices[K]=Skel.FindBoneIndex(Parts[K]);
                    if(!ensure(Equipment.Indices[K]!=INDEX_NONE)) Equipment.Active=false;
                }
                UE_LOG(LogTemp,Display,TEXT("Impact equipment rig active=%d"),Equipment.Active);
            }
            TArray<FName> Joints = {"Head", "Helmet", "BicepA", "BicepB", "ForeA", "ForeB",
                                    "ThighA", "ThighB", "ShinA", "ShinB", "ShoeA", "ShoeB",
                                    "Pelvis", "Lumbar", "Chest", "Neck", "ClavicleA", "ClavicleB",
                                    "RollA", "RollB", "HandA", "HandB", "ToeA", "ToeB"};
            for (TCHAR Side : {TEXT('A'), TEXT('B')})
                for (const TCHAR *Digit : {TEXT("Thumb"),TEXT("Index"),TEXT("Middle"),TEXT("Ring"),TEXT("Pinky")})
                    for (int Link=1; Link<=3; ++Link)
                        Joints.Add(FName(*FString::Printf(TEXT("%s%d%c"),Digit,Link,Side)));
            check(Joints.Num()==JointCount);
            for (int Bone=0; Bone<Skel.GetNum(); ++Bone)
                BoneParents.Add(Skel.GetParentIndex(Bone));
            UE_LOG(LogTemp,Display,TEXT("Rushyard Pro rig: %d articulated joints, %d imported nodes"),
                   Joints.Num(),BoneParents.Num());
            for (int J = 0; J < Joints.Num(); J++)
            {
                int Index = Skel.FindBoneIndex(Joints[J]);
                if (!ensure(Index >= 0))
                    return;
                JointIndex[J] = Index;
                RefLocal[J] = Skel.GetRefBonePose()[Index];
                FTransform T = FTransform::Identity;
                for (int Parent = Skel.GetParentIndex(Index); Parent >= 0;
                     Parent = Skel.GetParentIndex(Parent))
                    T *= Skel.GetRefBonePose()[Parent];
                ParentBind[J] = T;
            }
        }
        for (int J = 0; J < 15; J++)
        {
            auto *Mat = J == 10 ? Skin : (J <= 3 || J == 5 || J == 9) ? Cloth : Plastic;
            int Slot = P->GetMaterialIndex(KitSlots[J]);
            if (!ensure(Slot >= 0))
                return;
            auto *D = P->CreateDynamicMaterialInstance(Slot, Mat);
            Dye[I][J] = D;
            D->SetVectorParameterValue(TEXT("Color"), Paint(Tones[J]));
            D->SetScalarParameterValue(TEXT("Roughness"), Finish[J]);
            D->SetScalarParameterValue(TEXT("Metallic"), J == 7              ? .48f
                                                         : J == 6 || J == 13 ? .42f
                                                         : J == 8            ? .13f
                                                                             : 0.f);
        }
        HelmetMark[I] = NewObject<UProceduralMeshComponent>(Rig);
        HelmetMark[I]->SetupAttachment(P);
        HelmetMark[I]->SetCastShadow(false);
        HelmetMark[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        HelmetMark[I]->RegisterComponent();
        Print[I] = NewObject<UProceduralMeshComponent>(Rig);
        Print[I]->SetupAttachment(P);
        Print[I]->SetCastShadow(false);
        Print[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Print[I]->RegisterComponent();
    }
    if (!FFileHelper::LoadFileToArray(Letters, *(FPaths::ProjectContentDir() / TEXT("Data/Lettering.bin"))))
        return;
    TArray<uint8> Expansion;
    if (!FFileHelper::LoadFileToArray(Expansion, *(FPaths::ProjectContentDir() / TEXT("League/Expansion.bin"))))
    {
        UE_LOG(LogTemp,Error,TEXT("Missing league lettering. Stage Content/League with the build."));
        return;
    }
    Letters.Append(Expansion);
    if (!FFileHelper::LoadFileToArray(Badges, *(FPaths::ProjectContentDir() / TEXT("Data/Badges.bin"))))
        return;
    auto* Badge=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Yard/Pro/M_ClubBadge.M_ClubBadge"));
    if(Badge)for(int D=0;D<UE_ARRAY_COUNT(Yard::Divisions);++D)
    {
        auto* Decal=UMaterialInstanceDynamic::Create(Badge,this);
        Decal->SetTextureParameterValue(TEXT("ClubSheet"),Art[3+D]);
        MarkMaterials.Add(Decal);
    }
    FMemoryReader Atlas(Letters);
    for (auto &Offset : Records)
    {
        int32 Size = 0;
        Atlas << Size;
        Offset = Atlas.Tell();
        if (Atlas.IsError() || Size <= 0 || Offset + Size > Letters.Num())
            return;
        Atlas.Seek(Offset + Size);
    }
    if(PassLab)
    {
        FieldGuide=NewObject<UProceduralMeshComponent>(Rig);
        FieldGuide->SetupAttachment(Base);
        FieldGuide->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FieldGuide->SetCastShadow(false);
        FieldGuide->RegisterComponent();
        for(int J=0;J<3;++J)
            FieldGuide->CreateDynamicMaterialInstance(J,Material)->SetVectorParameterValue(TEXT("Color"),J==2?Paint("ffc034"):J?Paint("c0ff27"):Paint("17bdff"));
    }
    // One depth-tested ground marker. Only its transform changes during a play.
    PlayerRing=NewObject<UProceduralMeshComponent>(Rig);
    PlayerRing->SetupAttachment(Base);
    PlayerRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PlayerRing->SetCastShadow(false);
    PlayerRing->SetVisibility(false);
    PlayerRing->RegisterComponent();
    {
        TArray<FVector> V,N;
        TArray<int32> Tri;
        constexpr int Sides=48;
        for(int I=0;I<=Sides;++I)
        {
            const float A=2.f*PI*I/Sides;
            const FVector D(FMath::Cos(A),FMath::Sin(A),0);
            V.Add(D*55);V.Add(D*61);
            if(I%12)for(int J:{0,1,2,1,3,2,2,1,0,2,3,1})Tri.Add(2*(I-1)+J);
        }
        int First=V.Num();
        V.Add({68,-12,0});V.Add({85,0,0});V.Add({68,12,0});
        for(int J:{0,1,2,2,1,0})Tri.Add(First+J);
        N.Init(FVector::UpVector,V.Num());
        PlayerRing->CreateMeshSection(0,V,Tri,N,{},{},{},false);
        PlayerRing->CreateDynamicMaterialInstance(0,Material)->SetVectorParameterValue(TEXT("Color"),Paint("d5ff52"));
    }
    ImpactSpray=NewObject<UProceduralMeshComponent>(Rig);
    ImpactSpray->SetupAttachment(Base);
    ImpactSpray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ImpactSpray->SetCastShadow(false);
    ImpactSpray->RegisterComponent();
    auto* Mist=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Yard/Foundry/M_Mist.M_Mist"));
    if(ensure(Mist)) ImpactSpray->SetMaterial(0,Mist);
    auto* Shard=ImpactSpray->CreateDynamicMaterialInstance(1,Plastic);
    Shard->SetVectorParameterValue(TEXT("Color"),Paint("97aabe"));
    Shard->SetScalarParameterValue(TEXT("Roughness"),.19f);
    Shard->SetScalarParameterValue(TEXT("Metallic"),.44f);
    BallMesh = NewObject<UProceduralMeshComponent>(Rig);
    BallMesh->SetupAttachment(Base);
    BallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BallMesh->RegisterComponent();
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Data/ball.bin"))))
        return;
    FMemoryReader Reader(Bytes);
    const char *Shades[] = {"008861", "ffd429", "101322", "f8f6ec", "84432a",
                            "192242", "161b32", "833b1f", "da3526"};
    while (!Reader.AtEnd())
    {
        int32 Part, Mat, N, Count;
        Reader << Part << Mat << N << Count;
        if (Reader.IsError() || Part < 0 || Part > 10 || Mat < 0 || Mat > 8 || N < 1 || N > 1000000 ||
            Count < 3 || Count > 3000000)
            return;
        TArray<FVector> V, Normals;
        TArray<int32> Indices;
        for (int J = 0; J < N; J++)
        {
            float X, Y, Z, A, B, C;
            Reader << X << Y << Z << A << B << C;
            V.Add(FVector(X, Y, Z) * 100);
            Normals.Add(FVector(A, B, C));
        }
        Indices.SetNumUninitialized(Count);
        Reader.Serialize(Indices.GetData(), Count * 4);
        for (int J = 0; J + 2 < Count; J += 3)
            Swap(Indices[J], Indices[J + 2]);
        BallMesh->CreateMeshSection(Mat, V, Indices, Normals, {}, {}, {}, false);
        BallMesh->CreateDynamicMaterialInstance(Mat, Material)
            ->SetVectorParameterValue(TEXT("Color"), Paint(Shades[Mat]));
    }
}
void AYardHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (CrowdLoop) CrowdLoop->Stop();
    if (RoarLoop) RoarLoop->Stop();
    if(MenuSong)MenuSong->Stop();
    MusicFile.Reset();
    MatchNet.Close();
#if PLATFORM_WINDOWS
    StopYardSonyPad();
#endif
    EndDuelInput();
    Physical.Close();
    Super::EndPlay(Reason);
}
UTexture2D* AYardHUD::PortraitAtlas(int Id)
{
    if(Id<0 || Id>=Yard::PoolCount)return nullptr;
    const int Club=Id/10;
    if(!Portraits.Num())Portraits.SetNum(Yard::ClubCount);
    if(!Portraits[Club])
        Portraits[Club]=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() /
            FString::Printf(TEXT("League/Caricatures/%s.png"),Yard::ID3[Club]));
    return Portraits[Club].Get();
}

void AYardHUD::ResetMatch()
{
    if(Tracks && !MatchClock.enabled && !(DrivePractice() && Downs.change) && (!OneHit || PassLab || TurfWear.Time<0)) TurfWear.Reset();
    Portrait = Book = false;
    Push = 0;
    Game.init();
    if(Downs.home<0)Stats={};
    Game.arcade=false;
    LastSide = -1;
    MotionSerial = -1;
    Rhythm = 0;
    Pending = 0;
    Halted = false;
    for (int T = 0; T < 2; T++)
    {
        for (int I = 0; I < 10; I++)
        {
            const int PoolID=Squads.player(Choice[T],I);
            const auto& P=Squads.athlete(Choice[T],I);
            Game.pace[T][I]=P.pace;
            Game.force[T][I]=P.power;
            Game.skill[T][I]=Yard::Scouting[PoolID/10][PoolID%10];
            if(I<7)Game.picks[T][I]=Order[Squads.brand(Choice[T])][I];
        }
    }
    Game.set();
}
void AYardHUD::SetMenu(bool Open)
{
    InMenu = Open;
    PlayerOwner->bShowMouseCursor = Open;
    // Keep the hardware pointer hidden after look, click and recapture.
    if (OneHit || Seven || PassLab)
    {
        PlayerOwner->DefaultMouseCursor=Open ? EMouseCursor::Default : EMouseCursor::None;
        PlayerOwner->CurrentMouseCursor=PlayerOwner->DefaultMouseCursor;
    }
    if (Open)
        PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    else
        PlayerOwner->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(!OneHit && !Seven && !PassLab));
}
void AYardHUD::ClearSightline()
{
    if(!Follow)return;
    const auto Eye=Follow->GetActorLocation();
    const auto Dir=Follow->GetActorForwardVector();
    for(int K=0;K<2;++K)
    {
        if(!GoalFrames[K] || !EndStands[K])continue;
        const double Sign=K?1.:-1.;
        const double Plane=(K?Yard::FieldCm:0.)+Sign*Yard::EndZone*100.;
        const double Back=(Eye.X-Plane)*Sign;
        const bool Through=Back>0 && Dir.X*Sign<-.05 && Eye.Z<1850;
        const bool Occluded=Through && FMath::Abs(Eye.Y+(Plane-Eye.X)*Dir.Y/Dir.X)<550+Back*.48;
        GoalFrames[K]->SetVisibility(!Occluded);
        EndStands[K]->SetVisibility(!(Through && Back>620));
    }
}

#include "CpuPresentation.inl"

void AYardHUD::Tick(float DT)
{
    if(CpuFrames.Drawn) DrawCpuPose(1.f);
    Super::Tick(DT);
    ProfileContactFrame();
#if PLATFORM_WINDOWS
    if(!Physical.CheckWorker())return;
#elif PLATFORM_LINUX
    // Explicit CPU trials must not silently benchmark the fallback after a disconnect.
    static const bool RequireCpu=FParse::Param(FCommandLine::Get(),TEXT("CpuFirst")) ||
        FParse::Param(FCommandLine::Get(),TEXT("CpuBaseline"));
    if(RequireCpu && Physical.Socket<0)
    {
        UE_LOG(LogTemp,Error,TEXT("SOMA Linux CPU trial lost its worker"));
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
#endif
    if (!Follow || !PlayerOwner)
        return;
    static const bool FullShirts=FParse::Param(FCommandLine::Get(),TEXT("FullShirts"));
    DeferShirts=!FullShirts;
    ON_SCOPE_EXIT { DeferShirts=false; if(DirtyShirts)FlushShirts(); };
    // Only the authority can own an in-flight simulation step.
    Physical.CpuLocal=Physical.CpuMode && (!MatchNet.Active() || MatchNet.Host) && !Training.active() &&
        !OneFrames && !OneCheck && !PassFilm && !KickActive;
    bool ShowCpuPose=false;
    ON_SCOPE_EXIT
    {
        auto& F=CpuFrames;
        if(!Physical.CpuLocal || !ShowCpuPose || Physical.Socket<0 || Game.serial!=F.Key.Play ||
           Game.phase!=Yard::Live || Game.carrier!=F.Key.Carrier || Game.passing || Backfield.fumbled ||
           F.Key.Runner!=Physical.Actor[0] || F.Key.Stopper!=Physical.Actor[1] ||
           F.Key.Help!=Physical.Helper || Physical.Tick!=F.Key.Step || HaveContactFrame ||
           BigHit.Active() || PickShot.active() || Backfield.highlight>0)
        {
            F.Valid=false;
            F.Key={};
        }
        else if(F.Valid) DrawCpuPose(RushCpu::Fraction(FPlatformTime::Seconds()-F.Start));
    };
    if(Physical.CpuLocal && !Physical.RecoveryReady())
    {
        if(MatchNet.Active() && MatchNet.Host)PendingHostPad.Read(PlayerOwner);
        RecoveryDebt=FMath::Min(2.f/60,RecoveryDebt+DT);
        ShowCpuPose=Physical.Socket>=0;
        return;
    }
    DT+=RecoveryDebt;
    RecoveryDebt=0;
    if(Physical.Contact.Pending)
    {
        // The process runs the full solver while Unreal presents the last
        // completed pose. Only consume a complete pipe message. No spin-wait.
        auto& D=DeferredDuel;
        if(!Physical.ContactReady())
        {
            ShowCpuPose=Physical.Contact.Pending;
            if(Physical.Contact.Pending)
            {
                D.Elapsed+=DT;
                // Preserve short host presses. Remote edges stay queued in
                // the ordered socket until RoomTick consumes the next input.
                if(MatchNet.Active() && MatchNet.Host)PendingHostPad.Read(PlayerOwner);
            }
            else D={};
            return;
        }
        static const bool Timing=FParse::Param(FCommandLine::Get(),TEXT("DrillTiming"));
        if(Timing)UE_LOG(LogTemp,Display,TEXT("PairCommit tick=%d latency=%.3f"),Physical.Tick+1,
            (FPlatformTime::Seconds()-Physical.Contact.Started)*1000.);
        Physical.FinishOne(Game);
        if(Physical.Socket<0){D={};return;}
        if(Physical.Tick>=0)for(int J:Physical.Actor)if(J>=0)Physical.Recovery[J]={};
        FinishPairMotion(D.Playable,D.Contesting,D.WasHit);
        PosePlayers(1.f/60,D.Ready,D.Dead,D.Reset,D.Huddling,D.TrialActive);
        FinishDuel(D.Runner,D.Stopper,D.WasResumed,false);
        if(Physical.CpuLocal)SaveCpuPose();
        // Publish committed bones before another simulation step can start.
        if(MatchNet.Active() && MatchNet.Host)RoomPublish();
        DT+=D.Elapsed;
        D={};
    }
#if !UE_BUILD_SHIPPING
    if(PassCheck && FParse::Param(FCommandLine::Get(),TEXT("FilmCatches")) &&
       FParse::Param(FCommandLine::Get(),TEXT("CatchGrid")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
        MotionReview();
    if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("unattended")) &&
       FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("MotionReview"))){MotionReview();return;}
        if(FParse::Param(FCommandLine::Get(),TEXT("Tape")) && (FParse::Param(FCommandLine::Get(),TEXT("CallCheck")) || FParse::Param(FCommandLine::Get(),TEXT("BookCheck"))))
            MotionReview();
    }
#endif
#include "OverlayCheck.inl"
#include "CallCheck.inl"
#include "BookCheck.inl"
#include "SwitchCheck.inl"
#include "FieldCameraCheck.inl"
#include "FrontCheck.inl"
#include "TrainingCheck.inl"
#include "FixtureCheck.inl"
#include "EmotionCheck.inl"
    ON_SCOPE_EXIT { MenuMusic(); };
    if(RoomTick())return;
    ON_SCOPE_EXIT { if(MatchNet.Active() && MatchNet.Host && !Physical.Contact.Pending)RoomPublish(); };
    if (!MatchNet.Active() && HandlePause(DT)) return;
    ON_SCOPE_EXIT
    {
        ClearSightline();
        if(Tracks) FlushTracks(DT);
        TickFieldSound(DT);
        // The high stadium cameras see below the artificial field-level horizon.
        // Lower the backdrop with the apparent roof line, keeping gameplay steady.
        if(StadiumSky)
        {
            const double Height=Follow->GetActorLocation().Z;
            const double Offset=-18400.*FMath::SmoothStep(1050.,3100.,Height);
            StadiumSky->SetRelativeLocation(FVector(0,0,Offset));
        }
    };
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::F8))
    {
        PlayerOwner->ConsoleCommand(TEXT("stat fps"),true);
        PlayerOwner->ConsoleCommand(TEXT("stat unit"),true);
    }
    RefreshStadium();
    if(ArenaStudy){ArenaCamera();return;}
    if(Training.active()){TrainingTick(DT);return;}
    if(GameFlow && MatchClock.enabled && FixtureTick(DT))return;
    if(GameFlow && CallTick(DT))return;
    if(KickActive || MatchClock.screen!=Yard::MatchRules::Field)return;
    OneTick(DT);
    ShowCpuPose=true;
}

void AYardHUD::UpdateKit(int I)
{
    const int Team=Yard::offense(I) ? Game.side : 1-Game.side;
    int T = Choice[Team];
    int ID = Game.m[I].id;
    KitIDs[I] = ID;
    const int PoolID=Squads.player(T,ID);
    Dress(I,Team,PoolID/10,PoolID%10);
}

void AYardHUD::Dress(int I,int Team,int Origin,int Number)
{
    const int T=Squads.brand(Choice[Team]);
    const bool Road=DrivePractice()?Choice[Team]!=Downs.home:South::Road(Team,Choice[0],false);
    const bool DarkNumber=Road || T==3;
    const int Shape=South::Body[Origin][Number];
    AthleteID[I]=10*Origin+Number+(Choice[Team]==Yard::MirrorClub?Yard::PoolCount:0);
    constexpr float Breadth[]={1.05f,.94f,1.10f,1.16f};
    CapWidth[I]=Breadth[Shape];
    const int Variant=(T%4)*4+Shape;
    const int Identity=1+Number+10*Origin+Yard::PoolCount*(T+Yard::ClubCount*(Team+2*int(Road)));
    if (DressedKey[I]==Identity)return;
    DressedKey[I]=Identity;
    auto* Body=Bodies[I];
    if (Body->GetSkinnedAsset()!=Wardrobe[Variant].Get())
    {
        Body->SetSkinnedAssetAndUpdate(Wardrobe[Variant].Get());
        for(int J=0;J<15;++J)
        {
            const int Slot=Body->GetMaterialIndex(KitSlots[J]);
            if(ensure(Slot>=0)) Body->SetMaterial(Slot,Dye[I][J]);
        }
    }
    if(KitCheck)UE_LOG(LogTemp,Display,TEXT("South uniform club=%d athlete=%d shape=%d road=%d mesh=%s"),T,Number,Shape,int(Road),*Body->GetSkinnedAsset()->GetName());
    const auto& Kit=South::Colors[T];
    const int Detail=(Number+Origin*3)%4;
    const char* Base=Road?Kit.Light:Kit.Jersey;
    const char* Trim=Road?Kit.RoadTrim:Kit.Trim;
    const char* Band=Kit.Yoke;
    const char* Pants=Road?Kit.RoadPants:Kit.Pants;
    const char* Visor[]={"0C1825","201426","101F2D","162529"};
    const char* Swatch[]={Base,Trim,Band,Kit.Light,Kit.Yoke,
        Detail%2?Kit.Light:Kit.Yoke,Kit.Cage,Visor[T%4],
        Kit.Shell,Pants,"FFFFFF",
        Detail==0?Kit.Yoke:Detail==2?Trim:Kit.Light,Detail==1?Kit.Yoke:Kit.Light,"717D88","090D13"};
    for(int J=0;J<15;++J)
        Dye[I][J]->SetVectorParameterValue(TEXT("Color"),Paint(Swatch[J]));
    const FLinearColor Skin[] = {
        {.60f, .46f, .4f}, {2.5f, 2.55f, 2.44f}, {1.2f, .97f, .83f}, {.46f, .34f, .26f}, {1.67f, 1.44f, 1.3f}};
    Dye[I][10]->SetVectorParameterValue(TEXT("Color"), Skin[(Origin + Number) % 5]);
    Dye[I][8]->SetScalarParameterValue(TEXT("Roughness"),T==0?.27f:T==2?.17f:.23f);
    Dye[I][7]->SetScalarParameterValue(TEXT("Metallic"),.56f+.09f*Detail);
    // Glue the sampled decal to the helmet bone, including during late hits.
    constexpr int NGrid = 22, Pitch = NGrid + 1, Points = 2 * Pitch * Pitch;
    if (!MarkMaterials.IsValidIndex(T/4) || !Art[3+T/4])HelmetMark[I]->ClearAllMeshSections();
    else if (Badges.Num() == 4 * Points * 8 * sizeof(float))
    {
        FMemoryReader Decals(Badges);
        // All helmets use the square shell patch. Map it to this club's atlas cell.
        Decals.Seek(2 * Points * 8 * sizeof(float));
        const auto& Region=Yard::ClubRegion[T];

        TArray<FVector> Vertices, Surface;
        TArray<FVector2D> Coords;
        TArray<int32> Indices;
        for (int J = 0; J < Points; J++)
        {
            float X, Y, Z, A, B, C, U, V;
            Decals << X << Y << Z << A << B << C << U << V;
            Vertices.Add(FVector(X, Y, Z) + .19 * FVector(A, B, C));
            Surface.Add(FVector(A, B, C));
            Coords.Add({(Region.X+U*Region.W)/1254.f,(Region.Y+V*Region.H)/1254.f});
            if (J % Pitch < NGrid && (J / Pitch) % Pitch < NGrid)
                Indices.Append({J, J + Pitch, J + 1, J + 1, J + Pitch, J + Pitch + 1});
        }
        HelmetMark[I]->CreateMeshSection(0, Vertices, Indices, Surface, Coords, {}, {}, false);
        HelmetMark[I]->SetMaterial(0, MarkMaterials[T/4]);
    }
    // Numerals, outline and the nameplate hug the curved shoulder pads.
    const int Id=Origin*10+Number;
    FMemoryReader Original(Letters),Edited(BackPrint[Id]);
    Original.Seek(Records[Id]);
    for (int K = 0; K < 6; K++)
    {
        auto& R=(K==5 && BackPrint[Id].Num())?Edited:Original;
        int32 NormalSign = 0, Count = 0, N = 0;
        R << NormalSign << Count << N;
        if (R.IsError() || Count <= 0 || Count > 50000 || N <= 0 || N > 150000)
            return;
        TArray<FVector> V, Normals;
        TArray<FVector2D> UV;
        TArray<int32> Tris;
        for (int L = 0; L < Count; L++)
        {
            float X, Y, Z;
            R << X << Y << Z;
            // Lift the ink a few millimeters above the fitted fabric,
            // including on the curved sides of the shoulder pads.
            V.Add(FVector(X, Y, Z)+FVector(NormalSign,Y*.03,0).GetSafeNormal()*.46);
            Normals.Add(FVector(NormalSign, Y * .03, Z > 146 ? .12f : -.13f).GetSafeNormal());
            UV.Add(FVector2D(.03 * Y, .03 * Z));
        }
        Tris.SetNumUninitialized(N);
        R.Serialize(Tris.GetData(), 4 * N);
        if (R.IsError())
            return;
        Shirt[I][K].Bind=V;
        Shirt[I][K].Deformed=V;
        Print[I]->CreateMeshSection(K, V, Tris, Normals, UV, {}, {}, false);
        int Channel=(K%3==1) ? (T==1 && !Road?4:1) : DarkNumber?4:3;
        Print[I]->SetMaterial(K, Dye[I][Channel]);
    }
}
void AYardHUD::Pose()
{
    if (!BallMesh)
        return;
    float Dt = FMath::Min(GetWorld()->GetDeltaSeconds(), .06f);
    bool Ready = Game.phase == Yard::Huddle, Dead = Game.phase == Yard::Dead;
    if (FullGame) Dt=1.f/30;
    else if (Demo || MotionTest || Fourth || Lab || Bench || BlendTest)
        Dt = 1.f / 60;
    if (!Seven || Ready || Portrait || Game.phase==Yard::Final)
        AnimatePlayers(Game.duel.active() || Game.timing || Game.freeze > 0 || Game.clash.cut>0 ? 0.f : Dt*Game.gameSpeed());
    if (SevenPair && BigHit.Active() && HaveContactFrame && !FullGame)
        DrawContact(FMath::Lerp(1.f,Debt*60.f,1.f-FMath::SmoothStep(1.18f,1.44f,BigHit.Age)));
    FVector Focus = Game.passing ? BallMesh->GetComponentLocation() : Location(Game.ball);
    Focus.Z = 0;
    Focus.Y *= Game.passing ? .61 : .77;
    if (Ready || LastSide != Game.side)
        Tracked = Focus;
    Tracked = FMath::VInterpTo(Tracked, Focus, Dt, Game.passing ? 4.8f : 7.5f);
    float Zoom = Dead && Game.hit >= 7 ? FMath::SmoothStep(0.f, .43f, Game.after) : 0.f;
    FVector Eye = Tracked + FVector(Game.side ? -2170 : -1740, 0, 1340);
    FVector Aim = Tracked + FVector(Game.side ? -290 : 625, 0, 40);
    Push = FMath::FInterpTo(Push, Game.committed && !Game.passing && !Dead && !Ready ? 1.f : 0.f, Dt, 4.f);
    Eye = FMath::Lerp(Eye, Tracked + FVector(Game.side ? -1160 : -760, 0, 540), Push);
    Aim = FMath::Lerp(Aim, Tracked + FVector(Game.side ? -288 : 329, 0, 96), Push);
    auto Center = Game.hit >= 7 ? (Game.m[Game.carrier].p + Game.m[Game.hit].p) * .5f : Game.ball;
    Eye = FMath::Lerp(Eye, Location(Center) + FVector(-356, 287, 213), Zoom);
    Aim = FMath::Lerp(Aim, Location(Center, 83), Zoom);
    auto *Cam = Follow->GetCameraComponent();
    auto &FX = Cam->PostProcessSettings;
    Cam->SetFieldOfView(Portrait ? 40.f : 80.f);
    FX.bOverride_MotionBlurAmount=false;
    RaceZoom=Ready?0:FMath::FInterpTo(RaceZoom,Game.duel.active()?1.f:0.f,Dt,Game.duel.active()?8.f:6.f);
    if (RaceZoom>.001f && !Portrait && !Game.late)
    {
        const FVector Mid=Location(Game.ball,Game.duel.kind==Yard::Drive::HighBall?121:90);
        const float Pan=Game.duel.elapsed*.23f;
        const FVector Direction=FRotator(0,Pan*57.f,0).RotateVector(FVector(-384,Game.ball.x>0?-273:273,181));
        Eye=FMath::Lerp(Eye,Mid+Direction,double(RaceZoom));
        Aim=FMath::Lerp(Aim,Mid-FVector(0,0,35),double(RaceZoom));
        Cam->SetFieldOfView(80-24*RaceZoom);
    }
    if (Dead && Game.late && !Portrait && !Fourth)
    {
        const auto &C=Game.clash;
        const float Pan=FMath::SmoothStep(0.f,.26f,C.age);
        const FVector A=Location(Game.m[Game.attacker].p);
        const FVector B=Location(Game.m[Game.victim].p);
        FVector Axis=(B-A).GetSafeNormal();
        if (Axis.IsNearlyZero()) Axis=FVector::ForwardVector;
        if (Game.side) Axis=FRotator(0,StrikeHeading,0).Vector();
        const FVector Across=FVector::CrossProduct(Axis,FVector::UpVector);
        FVector Middle=(Game.side ? (StrikeOrigin+StrikeTarget)*.5 : (A+B)*.5);
        Middle.Z=88;
        const float Rush=C.kicking ? (1-FMath::SmoothStep(.205f,.29f,Game.swing))*
            (C.scanShown && C.cut<=0 ? FMath::SmoothStep(0.f,.27f,C.reveal) : 1.f) : 0.f;
        Middle=FMath::Lerp(Middle,Crown[Game.victim],Rush);
        Eye=FMath::Lerp(Eye,Middle + Across*(416-305*Rush) - Axis*(202-146*Rush) + FVector(0,0,103-68*Rush),Pan);
        Aim=FMath::Lerp(Aim,Middle,Pan);
        Cam->SetFieldOfView(80-22*Pan-16*Rush);
        FX.bOverride_MotionBlurAmount=true;
        FX.MotionBlurAmount=.20f+.42f*Rush;
    }
    if (Portrait)
    {
        float Azimuth = Orbit + (((Subject < 7) == (Game.side == 0)) ? 0 : PI);
        Aim = Location(Game.m[Subject].p, 133) + FVector(Subject < 7 ? 6 : -6, 0, 0);
        Eye = Aim + FVector(cos(Azimuth) * 384, sin(Azimuth) * 384, 14);
    }
    if (SevenPair && (BigHit.Active() || Contest.Racing))
    {
        const auto A=Landmarks[Physical.Actor[0]][14], B=Landmarks[Physical.Actor[1]][14];
        const double Alpha=Contest.Racing ? .62 : BigHit.Blend();
        const FVector Mid=BigHit.Event==FHitStick::Hyperextension ?
            Landmarks[BigHit.JointActor][BigHit.JointIndex] : (A+B)*.5+FVector(0,0,20);
        const FVector Forward=FVector::ForwardVector.RotateAngleAxis(BigHit.Pan*(54+38*FMath::SmoothStep(0.f,1.26f,BigHit.Age)),FVector::UpVector);
        Eye=FMath::Lerp(Eye,Mid-Forward*(428+.52*FVector::Dist2D(A,B))+FVector(0,0,142),Alpha);
        Aim=FMath::Lerp(Aim,Mid,Alpha);
        Cam->SetFieldOfView(80-19*Alpha);
    }
    if(SevenPair) SignatureCamera(Eye,Aim);
    FX.bOverride_DepthOfFieldFstop = true;
    FX.DepthOfFieldFstop = Portrait ? 1.45f : 2.6f;
    FX.bOverride_DepthOfFieldFocalDistance = true;
    FX.DepthOfFieldFocalDistance = Portrait || Zoom > .75f ? (Aim - Eye).Size() : 0;
    FX.bOverride_DepthOfFieldSensorWidth = true;
    FX.DepthOfFieldSensorWidth = Portrait ? 64.f : 36.f;
    Eye.Z += Shake * (Game.clash.kicking ? 18 : 60) * FMath::Sin(Shake * 115);
    Follow->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
    LastSide = Game.side;
}

// A reproducible open-field matchup. All actions after setup go through PlayerInput.
