#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Drive.h"
#include "PoseContinuity.h"
#include "PadSweep.h"
#include "Training.h"
#include "Rosters.h"
#include "FourthPace.h"
#include "PhysicalPair.h"
#include "ImpactKit.h"
#include "DuelMove.h"
#include "CornerMotion.h"
#include "DuelContest.h"
#include "FlightGloves.h"
#include "Scrimmage.h"
#include "PracticeSeries.h"
#include "RunnerRead.h"
#include "HitStick.h"
#include "InterceptionShot.h"
#include "FieldMix.h"
#include "FieldPad.h"
#include "MatchLink.h"
#include "FieldViews.h"
#include "MatchSquads.h"
#include "TurfWear.h"
#include "SpecialTeams.h"
#include "MatchRules.h"
#include "ExpressionPlan.h"
#include "CpuTackle.h"
#include "YardMode.generated.h"

class UProceduralMeshComponent;
class UPoseableMeshComponent;
class ACameraActor;
class UMaterialInstanceDynamic;
class UTexture2D;
class USoundWave;
class UAudioComponent;
class USoundAttenuation;
class USceneComponent;
class UStaticMesh;
class USkeletalMesh;
class UTextRenderComponent;
class UMaterialInterface;

UCLASS()
class AYardMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    AYardMode();
};

UCLASS()
class AYardHUD : public AHUD
{
    GENERATED_BODY()
  public:
    AYardHUD();
    void BeginPlay() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Tick(float DeltaSeconds) override;
    void DrawHUD() override;

  private:
    // Keep reflected fields ahead of the per-player buffers. Unreal stores
    // their offsets in 16 bits, including in the larger editor build.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTexture2D>> Art;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTexture2D>> Portraits;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFont>> Faces;
    UPROPERTY(Transient)
    TMap<FName,TObjectPtr<USoundWave>> FieldBank;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> CrowdLoop;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> MenuSong;
    UPROPERTY(Transient)
    TObjectPtr<class USoundWaveProcedural> MusicStream;
    TUniquePtr<FArchive> MusicFile;
    int TrackIndex=0;
    FString NowPlaying;
    double MenuSongStartedAt=0;
    void MenuMusic();
    void DrawNowPlaying();
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> RoarLoop;
    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> FieldPan;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> MarkMaterials;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USkeletalMesh>> Wardrobe;
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> PlayerRing;
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> StadiumSigns;
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> GoalFrames[2];
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> EndStands[2];
    void ClearSightline();
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> StadiumSky;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> Tracks;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> Stains;

    FMatchLink MatchNet;
    bool RoomTick();
    void RoomPublish();
    int OnlineLineupUnit=-1;
 Yard::DraftFlow LocalDraft{};
 Yard::MatchSquads OnlineDraftSquads{};
 int DraftCue=-1;
 int DraftInput(const Yard::MatchSquads& Pool);
 void DraftAudio(const Yard::DraftFlow& Flow);
 void DrawDraft(const Yard::DraftFlow& Flow,const Yard::MatchSquads& Teams,int Seat);
 void DrawDraftCoin(int Winner,bool Tails,float Age,bool Draft);
    void RoomApply();
    void RoomDraw();
    void DrawMatch();
    void DrawClubCards(const int* Clubs,bool Online);
    void BrowseCalls(bool Defense);
    bool RoomFlipDefense=false,RoomUsingPad=false;
    FieldPad::Stick DefenseStick{};
    void RoomExit();
    void RoomRematch();
    void RoomDefense();
    int RoomAttack() const;
    int CoverSlot() const {return MatchNet.Active()?UserCorner:UserSlot();}
    const FMatchLink::Pad& RoomPad(bool Stop=false)const;
    bool Pressed(FKey Key)const;
    bool Holding(FKey Key)const;
    float AxisValue(FKey Key)const;
    Yard::V RoomStick(bool Stop)const;
    Yard::Drive Game{};
    FPhysicalPair Physical;
    ACameraActor *Follow = nullptr;
    UPoseableMeshComponent *Bodies[16]{};
    UProceduralMeshComponent *BallMesh = nullptr;
    // Slots 0..11 preserve the existing solver API. The root is the mesh transform.
    static constexpr int JointCount = 54;
    int JointIndex[JointCount]{};
    FTransform RefLocal[JointCount];
    FTransform ParentBind[JointCount];
    TArray<int32> BoneParents;
    UMaterialInstanceDynamic *Dye[16][15]{};
    int Choice[2] = {0, 1}, Cursor = 0, Hand = -1, LastSide = -1, Pending = 0;
    int Order[Yard::ClubCount][10]{};
    FVector Crown[16]{}, StrikeOrigin{}, StrikeTarget{};
    float StrikeHeading=0;
    bool InMenu = true, Editing = false, Halted = false;
    FFieldMix MixState;
    void StartFieldSound();
    void TickFieldSound(float Dt);
    void CueField(FName Id,float Gain,float Pitch=1.f,int Actor=-1);
    void VaryField(const TCHAR* Group,int Count,float Gain,int Actor=-1,float Pitch=1.f);
    float Debt = 0;
    bool Book = false;
    int PagePlay = 0;
    bool Portrait = false;
    int Subject = 0;
    float Orbit = -.44f, Push = 0;
    struct PlayerMotion
    {
        float Step = 0, Pace = 0, Yaw = 0, Cut = 0, Fall = 0, Block = 0, Reach = 0;
        bool DiveLanding=false;
        float CatchTwist=0, ReachDistance=0;
        float Set = 0, CatchYaw = 0, Launch = 0, Strike = 0, Drive = 0, Dive = 0;
        bool Valid = false;
        Yard::V Last{};
        FVector AirCatch = FVector::ZeroVector;
        FVector Separation = FVector::ZeroVector;
        FVector Anchor[2]{};
        FVector SupportPoint[2]{};
        bool Supporting[2]{};
        bool Planted[2]{};
        double Clearance[2]{};
        uint32 StrideIndex=0;
        int Sequence=-1, SequenceCycle=0, PriorSequence=-1, PriorCycle=0;
        int SourceFrame=-1, SourceTake=-1;
        float SourceWeight=0;
        int Traction[2]{};
        FVector CleatPlant[2]{};
        float DriveMetres=0;
        float ReactAge=0, RiseDepth=0, ReleaseEase=0, SprintLoad=0, Protect=0; bool RiseProne=false;
        float PlantTime = 0, PlantSide = 0, SpinSide = 1, Load = 0, Stop = 0, SideStep = 0, BackStep = 0, LastVault = 0, Landing = 0, Rise = 0;
    };
    PlayerMotion Movers[16]{};
    FImpactKit Equipment;
    UProceduralMeshComponent* ImpactSpray=nullptr;
    int AthleteID[16]{};
    float CapWidth[16]{};
    void PoseEquipment(int I);
    void EquipmentReview();
    TArray<RushPose::History<JointCount>> PoseMemory;
    bool MixPoses=true, BlendTest=false;
    int ReviewLens=0;
    FVector ReleasePoint = FVector::ZeroVector;
    float Rhythm = 0;
    int MotionSerial = -1;
    void AnimatePlayers(float Dt,bool Defer=false);
    void FinishPairMotion(bool Playable,bool Contesting,bool WasHit);
    void PosePlayers(float Dt,bool Ready,bool Dead,bool Reset,bool Huddling,bool TrialActive);
    void FinishDuel(int RunnerSlot,int StopperSlot,bool WasResumed,bool Settled);
    // One incomplete 60 Hz step, owned by the game thread. No future input,
    // resets or gameplay callbacks run between submission and commit.
    struct FDeferredDuel
    {
        int Runner=0,Stopper=0;
        bool WasResumed=false,Playable=false,Contesting=false,WasHit=false;
        bool Ready=false,Dead=false,Reset=false,Huddling=false,TrialActive=false;
        float Elapsed=0;
    } DeferredDuel;
    FMatchLink::Pad PendingHostPad{};
    float RecoveryDebt=0;
    struct FCpuFrames
    {
        FContactPicture Before,After;
        RushCpu::FrameKey Key;
        double Start=0;
        bool Valid=false,Drawn=false;
    } CpuFrames;
    void SaveCpuPose();
    void DrawCpuPose(float T);
    void ProfileContactFrame();
    float Shake = 0;
    int FocusTeam = 0;
    FVector Tracked = FVector::ZeroVector;
    UProceduralMeshComponent *Print[16]{};
    struct FShirtPatch
    {
        TArray<FVector> Bind, Deformed;
    };
    FShirtPatch Shirt[16][6];
    // Presentation only. Never replicate camera-dependent visibility.
    uint32 DirtyShirts=0;
    bool DeferShirts=false;
    void FlushShirts();
    void SkinShirt(int I,TConstArrayView<FTransform> PoseBones);
    TArray<uint8> Letters, Badges;
    UProceduralMeshComponent *HelmetMark[16]{};
    int64 Records[Yard::PoolCount]{};
    int KitIDs[16]{};
    int DressedKey[16]{};
    FString EditedNames[Yard::PoolCount];
    TArray<uint8> BackPrint[Yard::PoolCount];
    FString RosterName(int Id) const;
    void ReadRoster();
    bool KitCheck=false;
    int KitFrame=0;
    void Dress(int I,int Team,int Origin,int Number);
    bool TackleReview=false, TackleFilm=false, TookHit=false, BrokeFree=false, Missed=false;
    int ReviewPlay=0;
    float DrillClosing=0, NearestGap=99, ReviewTime=0;
    bool OneHit=false, OneCheck=false, OneFrames=false;
    float OneOffset=0, OneSpeed=5.4f;
    bool FieldControl=false, RepStarted=false;
    int ControlSeat=0, RepCall=0, InputCase=0, DefenderReady=0;
    float FieldRange=0, RepTime=0;
    int CameraChoice[2]={FieldViews::Standard,FieldViews::Standard};
    // Kickoff teams keep their original roster slots when possession flips.
    bool FieldDefense() const {return MatchClock.kickRun && !KickActive ? ControlSeat==1 : PlayCorner;}
    int FieldView() const {return GameFlow && !KickActive ? CameraChoice[FieldDefense()?1:0] : FieldViews::Classic;}
    float FieldHeading() const {return FieldView()==FieldViews::Broadcast ? -90.f:ViewYaw;}
    float ViewNotice=0;
    void CycleFieldView(int Side,int Delta);
    void FrameField(float Dt,const FVector& Forward,FVector& Focus,float& Range,float& Tilt,float& Fov);
    float ViewYaw=0, ViewPitch=33, SpinBuffer=0, SpinDirection=0;
    bool Aiming=false, JumpLayout=false;
    float LastBallEdge=0;
    Yard::V SpinStick{}, DiveAim{};
    void UpdateDuelView(float Dt);
    Yard::V ViewToField(Yard::V Stick) const;
    uint8 MoveHeld=0, MovePending=0;
    FDuelMove DuelMoves[2];
    // The selected defender can move independently of the active tackle pair.
    FDuelMove CoverMove{};
    bool ChaseView=false;
    float ChaseYaw=180;
    float ChaseTurn=0, ReturnYaw=0;
    Yard::InterceptionShot PickShot;
    bool PassLab=false, PassCheck=false, PassFilm=false;
    Yard::PassPractice Practice{};
    Yard::Cornerback Coverage{};
    Yard::CornerMotion CornerPose{};
    Yard::Scrimmage Backfield{};
    Yard::Cornerback DeepCorner{};
    Yard::CornerMotion ZonePose{};
    bool TwoDeep=true, PlayCorner=false, Linebacker=false;
    TArray<Yard::Cornerback> ExtraCover;
    TArray<Yard::CornerMotion> ExtraPose;
    Yard::Cornerback& CoverFor(int I) {return I==8?Coverage:I==9?DeepCorner:ExtraCover[I];}
    const Yard::Cornerback& CoverFor(int I) const {return I==8?Coverage:I==9?DeepCorner:ExtraCover[I];}
    bool PracticeActive(int I) const
    {
        return Yard::offense(I) ? Backfield.enabled(I) : CoverFor(I).active;
    }
    int UserCorner=8;
    int CoverageMode=1;
    void LiveRun(int Carrier,bool Picked=false,int Rusher=-1);
    UProceduralMeshComponent* FieldGuide=nullptr;
    void RoutePaint();
    void Pursuit(float Dt);
    Yard::Pads::Body PadShapes[16]{},EarlierPads[16]{};
    void Traffic(float Dt);
    void RunOut(float Dt);
    Yard::Emotion::Director Personality{};
    void BeginReactions(bool Incomplete);
    void CallFlourish();
    bool CanFlourish(Yard::V Input) const;
    void AdvanceParty(float Dt);
    bool JoinParty(int I,float Dt);
    void ScoreCamera(FVector& Eye,FVector& Aim,float& Fov,float Dt);
    FVector CutEye{},CutAim{};
    float CutAngle=0; bool CutLive=false;
    void ChaseSpill(float Dt);
    void SpillCheck(float Dt);
    int UserSlot() const;
    bool HasPick() const {for(int J:Yard::Scrimmage::Defense)if(CoverFor(J).stolen())return true;return false;}
    // A live reception changes the physical pair from QB/WR to WR/CB.
    Yard::FlightGloves Gloves{};
    bool PassImpact() const { return PassLab && Physical.Actor[0]==Game.receiver && Physical.Tick>=0; }
    bool PassDuel() const
    {
        return PassLab && (Backfield.run || ((Coverage.active || Practice.intent==Yard::PassPractice::LayoutCatch) && Practice.phase==Yard::PassPractice::Complete &&
            (!Practice.downOnCatch() || Practice.intent==Yard::PassPractice::LayoutCatch || PassImpact())));
    }
    int NearestSelectable(Yard::V Target,int Current,bool Defensive,bool PadSwitch=false,
        Yard::V Aim={}) const;
    // Remember the original defender if the stick crosses the flick
    // threshold just after B. A plain button press stays immediate.
    struct FSwitchGesture
    {
        Yard::V Last{},Aim{};
        double Until=0,FollowUntil=0;
        int From=-1,Seat=-1;
        bool Ready=false;
    } SwitchGesture;
    int AimSwitch(int Current,bool Button);
    void SelectNearest(bool PadSwitch=false);
    bool RingRequested=false;
    void DrawSelection();
    void DrawPlayerNames();
    UTexture2D* PortraitAtlas(int Id);
    bool DrawPortrait(int Id,float CenterX,float Bottom,float Size);
    void DrawRecap();
    struct FPlayRecap
    {
        enum EKind { Run, Catch, Sack, Return, Recovery, Interception, Takeaway } Kind=Run;
        int Player=-1,Club=-1,Yards=0;
        float ReturnStart=0;
    } Recap;
    void DrawLandingRing(Yard::V Spot);
    int LooseSelection=-1,AirSelection=-1,LastSelection=-1;
    double SelectionTime=0;
    // Only game actions are remapped. Modal inputs and the playbook stay fixed.
    int ContextKeys[3]={0,1,2};
    // 0 football, 1 original, 2 original with LB and B swapped.
    int PadLayout=0;
    bool FootballPad() const {return PassLab && (MatchNet.Active() || PadLayout==0);}
    bool SwapPad() const {return PadLayout==2;}
    FieldPad::Stick SkillStick{};
    bool ProtectHeld=false;
    float StripUntil=-1,ArmReady=-1;
    int StripSlot=-1;
    float BallCover=0.f, StyleBeat=0.f, NextShed=0.f;
    float SlotMotion=0.f;
    int ExtraBlitz=-1;
    void ReadContextControls(bool Second=false);
    void AdjustControl(int Delta);

    Yard::PracticeSeries Downs;
    Yard::MatchRules MatchClock;
    Yard::SpecialTeams Kicks;
    bool KickActive=false,OpeningDefense=false,NextKick=false;
    int KickUser=0,KickOther=9,KickPhase=0,LocalClub=0,NextOffense=0;
    float KickAim=0,KickPower=0,KickAccuracy=0,KickTime=0,KickWait=0,KickDebt=0;
    float BreakNotice=0;
    FVector KickEye{},KickLook{};
    void StartFixture();
    void PutUnit(int Club,float Location,bool ResetSeries);
    void StartKick(Yard::SpecialTeams::Kind Type);
    bool FixtureTick(float Dt);
    bool NextSnap();
    void AfterSeries(bool EndDrive,bool ScheduleKick,int Club);
    void FinishKick();
    int FakeChoice=0, PackageIndex=0;
    void HolderPlay(bool Keep);
    void MotionReview();
    void TickKick(float Dt);
    void DrawFixture();
    void DrawCallExtras();
    float StrikeAge() const;
    void DrawPeriod();
    bool DrivePractice() const {return PassLab && ((!PassCheck && !PassFilm) || SeriesCheck);}
    bool SeriesCheck=false;
    void SpotPlay();
    int PassFrame=0;
    void PassInput(bool Snap);
    void PassHUD();
    void StepAirDives(float Dt);
    bool AirDivePressed=false;
    FDuelMove AirMoves[16]{};

    // Call -> break huddle -> set -> live -> whistle. The pass simulation
    // owns only set/live/whistle and stays stopped while choosing a call.
    bool GameFlow=false,CallingPlay=false,Flipped=false;
    int Folder=0,LastFolder=0,Favorite[2]={-1,-1},RelayStep=0;
    bool SavedMirror[2]{};
    float ExchangeTime=0;
    void SetScheme(int Index);
    bool SchemeStep(int Slot,float Dt);
    bool MeshPlay(float Dt);
    void SupportPlay(float Dt);
    int CallPage=0,Card=0,RunCall=-1,DefenseCall=0;
    int LastCpuPlay=-1;
    int BlitzTrend=0;
    bool SawRush=false;
    float CpuCadence=0;
    float CallTime=0,BreakTime=0,WhistleTime=0;
    Yard::V HuddleCenter[2]{},Circle[16]{},Lineup[16]{};
    struct FMatchStats
    {
        int DrivePlays=0,Firsts=0;
        float DriveYards=0;
        struct FLine {int Attempts=0,Completions=0,Stops=0,Picks=0,Sacks=0,TD=0,FG=0,XP=0,Runs=0;float Yards=0;} Player[Yard::MatchSlots][10]{};
    } Stats;
    Yard::V EscapeLane{};
    bool Gathering() const {return CallingPlay || BreakTime>0;}
    void OpenBook();
    void ChooseCard();
    void DrawCalls();
    bool CallTick(float Dt);
    void StageTeam(float Dt);
    void AlignDefender(Yard::V Stick,float Dt);
    int ReadPocket(bool Hot=false) const;
    enum class EOverlay : uint8 { Off, Pause, Settings, Controls, Quit, Home, Teams, Draft, AttackUnit, StopUnit, Drills, CoinToss };
    Yard::TrainingSet Training{};
    bool DrillDefense=false;
    void StartTraining(Yard::TrainingSet::Kind Kind);
    void NextAttempt();
    void TrainingTick(float Dt);
    void DrawTraining();
    void WatchEscape(float Dt);
    Yard::MatchSquads Squads{},PendingSquads{};
    bool FromHome=false, CanResume=false, DraftMode=false;
    int LocalSide=0;
    int PoolPage=0, EditingRole=-1;
    void OpenHome();
    void DrawFront();
    void DrawLineup(int Unit,bool Online);
    bool LineupInput(int Unit);
    void DrawCoinToss(int Receiving,int Kicking,bool Tails,float Age);
    void BeginCoinToss();
    bool FrontInput();
    void StartSelectedGame();
    EOverlay Overlay=EOverlay::Off;
    int MenuRow=0, PendingTeams[2]{}, MenuVolume=10;
    bool StartOnDefense=false, ShowScore=true, ShowRoutes=true, ShowNames=true, ShowBack=false, UsingPad=false;
    float MenuAge=0, PointerX=-1, PointerY=-1;
    void LoadPreferences();
    void SavePreferences();
    bool HandlePause(float Dt);
    void EnterOverlay(EOverlay Page,int Row=0);
    void ClearMenuInput();
    void DrawOverlay();
    void DrawStrip();
    void Slab(float X,float Y,float W,float H,float Slant,FLinearColor Color);
    void Disc(float X,float Y,float Radius,FLinearColor Color);

    void PassReset(bool Repeat);
    bool Seven=false, SevenPair=false;
    int SevenCheck=0;
    void ContactEvents(bool Settled);
    bool StrikeStep();
    bool OfferRun(int Runner,int Defender,bool Dive);
    bool OfferMoss(int Runner,int Defender);
    void BeginSpecial(FDuelContest::EStyle Style,int Runner,int Defender,int Helper=-1);
    bool SpecialStep(float H);
    bool SignatureReview();
    void SignatureCamera(FVector& Eye,FVector& Aim) const;
    int SignatureTake=-1;
    float BallEdge(int Direction) const;
    Yard::RunnerRead RunnerAI{};
    FHitStick BigHit{};
    FDuelContest Contest{};
    FContactPicture ContactOld, ContactNew;
    bool HaveContactFrame=false;
    int FilmIndex=0;
    void CaptureContact();
    void DrawContact(float Fraction);
    int DefenseReps=0;
    FDuelMove::EKind DuelRequests[2]{};
    TSharedPtr<class FDuelKeyboard> DuelKeyboard;
    void BeginDuelInput();
    void EndDuelInput();
    void ReadMovement();
    void DriveRep(float H);
    void RepCamera(float Dt);
    void OneTick(float Dt);
    bool Balance=false, BalanceFilm=false, Bench=false, SlowLab=false, ControlCase=false;
    int ContactLane=0, DrillTick=0, WrapCount=0, Decisions=0;
    float BalanceDebt=0;
    double BenchStart=0;
    TArray<float> Timings;
    int TestFrame = 0;
    bool MotionTest = false;
    bool LabAll = false, LabAudit = false, Lab = false, LabFilm = false, LabBones = true, LabPause = false;
    int LabFrame = -1, LabDrill = 0, LabCamera = 0, LabPlayer = 1, LabRate = 0;
    float LabDebt = 0;
    FVector Landmarks[16][20]{};
    FVector LabJoints[JointCount]{};
    bool Fourth = false, RecordFourth = false, ProofFourth = false;
    int Reel = -1, SimClock = -1, Presses = 0, LastPress = -100;
    static constexpr int ScanStart = 246, ScanFrames = 38, ScanEnd = ScanStart + ScanFrames;
    static constexpr int LastFrame = 354 + ScanFrames + FourthPace::Shift;
    int ActionFrame() const
    {
        const int F = FourthPace::Cue(Reel);
        return F < ScanStart ? F : FMath::Max(ScanStart - 1, F - ScanFrames);
    }
    bool Demo = false, InputCheck = false;
    bool FullGame=false, HighlightFilm=false;
    int MatchFrame=0, MatchEnd=0, MatchSaved=0, MatchSeen=0, MatchTail=0, MatchHuddle=0;
    float MatchDebt=0, RaceZoom=0;
    float HudScale = 1, LeftEdge = 0, TopEdge = 0;
    void Panel(float X, float Y, float W, float H, FLinearColor Color);
    void Stroke(float X, float Y, float A, float B, FLinearColor Color, float W);
    void BuildStadium(AActor *Rig, USceneComponent *Base);
    FTurfWear TurfWear;
    void BindTracks(UProceduralMeshComponent* Surface);
    int WearPlayer(int Slot) const;
    void SampleWear(int Slot,TConstArrayView<FTransform> PoseBones,const FTransform& World,
                    float Speed,int Serial,float Dt,bool Pivot,bool Diving,bool Hurdling);
    void FlushTracks(float Dt);
    int StadiumKey=-1;
    void RefreshStadium();
    bool ArenaStudy=false, ArenaReel=false;
    void ArenaCamera();
    void UpdateKit(int Index);
    void SetMenu(bool Open);
    void Caption(const FString &Message, float X, float Y, float Size, FLinearColor Color,
                 bool Display = false, bool Centered = true);
    void VegasName(float X,float Y,float Size);
    void Crest(int Club, float X, float Y, float Size);
    void Assemble();
    void Pose();
    void ResetMatch();
};
