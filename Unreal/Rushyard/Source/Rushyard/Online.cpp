#include "YardMode.h"
#include "Camera/CameraActor.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

using Room=FMatchLink;
using Trial=Yard::PassPractice;

int AYardHUD::RoomAttack()const
{
    if(MatchClock.screen==Yard::MatchRules::Conversion)return Squads.team(MatchClock.scoring);
    return Squads.team(Choice[!KickActive && !CallingPlay && HasPick()?1:0]);
}
const Room::Pad& AYardHUD::RoomPad(bool Stop)const
{
    return (RoomAttack()^int(Stop))?MatchNet.Remote.Keys:MatchNet.Local.Keys;
}
bool AYardHUD::Pressed(FKey Key)const{return MatchNet.Active()?RoomPad().Press(Key):PlayerOwner->WasInputKeyJustPressed(Key);}
bool AYardHUD::Holding(FKey Key)const{return MatchNet.Active()?RoomPad().Down(Key):PlayerOwner->IsInputKeyDown(Key);}
float AYardHUD::AxisValue(FKey Key)const{return MatchNet.Active()?RoomPad().Axis(Key):PlayerOwner->GetInputAnalogKeyState(Key);}
Yard::V AYardHUD::RoomStick(bool Stop)const
{
    const auto& K=RoomPad(Stop);
    Yard::V V{float(K.Down(EKeys::D)-K.Down(EKeys::A)),float(K.Down(EKeys::W)-K.Down(EKeys::S))};
    if(!V.length())V={K.X/32767.f,K.Y/32767.f};
    if(V.length()<.19f)return {};
    if(V.length()>1)V=V.unit();
    return ViewToField(V);
}
void AYardHUD::RoomExit()
{
    MatchClock={};Downs={};Training={};CallingPlay=KickActive=false;BreakTime=0;
    Physical.ClearRecoveries();DuelMoves[0]=DuelMoves[1]=CoverMove={};
    PlayCorner=false;ControlSeat=0;
    Squads={};Choice[0]=0;Choice[1]=1;LocalClub=0;
    ResetMatch();PassReset(false);OpenHome();
    CanResume=false;MenuRow=3;
}

bool AYardHUD::RoomTick()
{
    auto& L=MatchNet;
#if !UE_BUILD_SHIPPING
    const bool Audit=FParse::Param(FCommandLine::Get(),TEXT("RoomTest")) &&
        FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir="));
    static bool Started=false,Exported=false;
    static double Begin=FPlatformTime::Seconds();
    if(Audit && !Started)
    {
        Started=true;
        if(FParse::Value(FCommandLine::Get(),TEXT("RoomJoin="),L.Entry))L.Join();
        else L.Listen();
    }
    if(Audit && !Exported && L.Host && L.Entry.Len()==Room::CodeLength)
        Exported=FFileHelper::SaveStringToFile(L.Entry,*(FPaths::ProjectSavedDir()/TEXT("RoomTest.txt")));
    if(Audit && (L.State==Room::Menu || FPlatformTime::Seconds()-Begin>95))
    {
        UE_LOG(LogTemp,Error,TEXT("RoomTest failed %s"),*L.Notice);FPlatformMisc::RequestExit(false);return true;
    }
#endif
    if(L.State==Room::Offline)return false;
    const bool WasPlaying=L.Active();
    if(L.Host)L.Remote.Keys.Edge=0;
    const bool Received=L.Poll();
    if(WasPlaying && !L.Active()){RoomExit();return true;}
    auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    const bool Back=Key(EKeys::Escape)||Key(EKeys::Gamepad_Special_Right)||(!L.Active() && Key(EKeys::Gamepad_FaceButton_Right));
    const bool OK=Key(EKeys::Enter)||Key(EKeys::Gamepad_FaceButton_Bottom)||Key(EKeys::SpaceBar);
    int H=int(Key(EKeys::Right)||Key(EKeys::Gamepad_DPad_Right))-int(Key(EKeys::Left)||Key(EKeys::Gamepad_DPad_Left));
    const int V=int(Key(EKeys::Down)||Key(EKeys::Gamepad_DPad_Down))-int(Key(EKeys::Up)||Key(EKeys::Gamepad_DPad_Up));
    if(Back)
    {
        if(L.Active()){L.Leaving=!L.Leaving;return true;}
        const bool Return=L.State!=Room::Menu;
        L.Close();if(Return)L.State=Room::Menu;
        return true;
    }
    if((L.Leaving || (L.Active() && L.View.PhaseId==Room::Final)) && OK){L.Close();RoomExit();return true;}
    bool Click=Key(EKeys::LeftMouseButton);
    float X=0,Y=0;
    if(!PlayerOwner->GetMousePosition(X,Y) || HudScale<=0)Click=false;
    else {X=(X-LeftEdge)/HudScale;Y=(Y-TopEdge)/HudScale;}
    if(L.State==Room::Menu)
    {
        if(H || V)L.Row=1-L.Row;
        const bool Hit=Click && X>305 && X<1295 && Y>345 && Y<570;
        if(Hit)L.Row=Y>=455;
        if(Hit || OK)
        {
            if(L.Row){L.State=Room::Enter;L.Notice.Reset();}
            else L.Listen();
        }
        return true;
    }
    if(L.State==Room::Waiting)
    {
        if(L.Entry.Len()==Room::CodeLength && (Key(EKeys::C)||OK||Click))
        {
            FPlatformApplicationMisc::ClipboardCopy(*L.Entry);
            L.Notice=TEXT("Copied. Send this code privately to your friend.");
        }
        return true;
    }
    if(L.State==Room::Enter)
    {
        if((Key(EKeys::V) && (PlayerOwner->IsInputKeyDown(EKeys::LeftControl)||PlayerOwner->IsInputKeyDown(EKeys::RightControl))) ||
           Key(EKeys::Gamepad_FaceButton_Top) || (Click && X<800))
        {
            FString Paste;FPlatformApplicationMisc::ClipboardPaste(Paste);L.Entry.Reset();
            for(TCHAR C:Paste.Left(140).ToUpper())if(C && FCString::Strchr(Room::Symbols,C))L.Entry.AppendChar(C);
            if(L.Entry.Len()!=Room::CodeLength){L.Entry.Reset();L.Notice=TEXT("Copy the complete code, then paste again.");}
            else L.Notice.Reset();
        }
        else
        {
            if(Key(EKeys::BackSpace))L.Entry.LeftChopInline(1);
            const FKey Digits[]={EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven};
            for(int I=0;I<32 && L.Entry.Len()<Room::CodeLength;++I)
                if(Key(I<26?FKey(*FString::Chr(Room::Symbols[I])):Digits[I-26]))L.Entry.AppendChar(Room::Symbols[I]);
        }
        if(OK || (Click && X>=800))L.Join();
        return true;
    }
    if(L.State==Room::Connecting)return true;
    auto& S=L.View;
    if(!L.Host && Received && S.PlayingNow)
    {
        if(!L.Active())
        {
            L.State=Room::Playing;FromHome=false;EnterOverlay(EOverlay::Off);
            Squads.reset(S.Club[0],S.Club[1],false);Squads.active=true;Downs.home=Squads.clubs[0];
            MatchClock.start(Squads.clubs[0],Squads.clubs[1]);
            if(FieldGuide)FieldGuide->SetVisibility(false);
        }
        RoomApply();
    }
    if(L.State==Room::Lobby)
    {
        if(Click && Y>260 && Y<650)H=(X<800?X-445:X-1155)<0?-1:1;
        if(H && !L.Local.Ready)L.Local.Club=(L.Local.Club+16+H)%16;
        if(OK || (Click && Y>=650))L.Local.Ready=!L.Local.Ready;
#if !UE_BUILD_SHIPPING
        if(Audit)L.Local.Ready=1;
#endif
        S.Club[L.Seat()]=L.Local.Club;S.Locked[L.Seat()]=L.Local.Ready;
        if(L.Host)
        {
            S.Club[1]=L.Remote.Club;S.Locked[1]=L.Remote.Ready;
            if(S.Locked[0] && S.Locked[1])
            {
                L.State=Room::Playing;StartOnDefense=false;
                PendingSquads.reset(S.Club[0],S.Club[1],false);
                StartSelectedGame();RoomPublish();
                return true;
            }
        }
        L.Send();return true;
    }
    if(L.Host)L.Local.Keys.Edge=0;
    if(!L.Leaving)L.Local.Keys.Read(PlayerOwner);
    else L.Local.Keys={};
    if(S.PhaseId==Room::Book && !L.Leaving)
    {
        const bool D=S.Role!=L.Seat();
        const int Count=Yard::Calls::size(D);
        if(L.Local.Pick<0)
        {
            L.Row=(L.Row+Count+V+8*H)%Count;
            if(OK)L.Local.Pick=L.Row;
        }
        if(Key(EKeys::BackSpace)||Key(EKeys::Gamepad_FaceButton_Right))L.Local.Pick=-1;
    }
#if !UE_BUILD_SHIPPING
    if(Audit)
    {
        static int Previous=-1,Age=0;static bool Snapped=false;
        if(Previous!=S.PhaseId)
        {
            Previous=S.PhaseId;Age=0;
            UE_LOG(LogTemp,Display,TEXT("RoomTest seat=%d phase=%d role=%d slot=%d"),L.Seat(),S.PhaseId,S.Role,S.Slot[L.Seat()]);
            if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Room-%d.png"),Previous),false,false);
        }
        ++Age;
        if(Previous==Room::Book)L.Local.Pick=S.Role==L.Seat()?0:2;
        if(S.Role==L.Seat() && ((Previous==Room::Kick && (Age==24||Age==73||Age==99)) ||
           ((Previous==Room::Ready || Previous==Room::Dead || Previous==Room::Try) && Age==20)))L.Local.Keys.Edge|=1ull<<8;
        if(Previous==Room::Live)
        {
            if(!Snapped)L.Local.Keys.Y=S.Role==L.Seat()?32767:-32767;
            if(Snapped && Age==34 && S.Role==L.Seat())L.Local.Keys.Edge|=1ull<<11;
            if(Snapped && Age==99)
            {
                UE_LOG(LogTemp,Display,TEXT("RoomTest live play passed"));
            }
        }
        if(Previous==Room::Ready)Snapped=true;
        if(Snapped && ((Previous==Room::Dead && Age>(L.Host?18:6)) || (Previous==Room::Live && Age>(L.Host?151:140))))
        {
            UE_LOG(LogTemp,Display,TEXT("RoomTest complete seat=%d"),L.Seat());
            FPlatformMisc::RequestExit(false);
        }
    }
#endif
    if(!L.Host){L.Send();return true;}
    RoomDefense();
    return false;
}

void AYardHUD::RoomDefense()
{
    if(KickActive || Gathering() || Practice.ended || Contest.Racing || MatchClock.screen!=Yard::MatchRules::Field)return;
    const auto& K=RoomPad(true);
    if((K.Press(EKeys::Tab)||K.Press(EKeys::Gamepad_FaceButton_Right)) && !CoverMove.Kind)
    {
        const int Next=NearestSelectable(Game.ball,UserCorner,!HasPick());
        if(Next>=0)UserCorner=Next;
    }
    if(Practice.phase==Trial::Flight && Practice.airborne)
    {
        auto& C=CoverFor(UserCorner);
        if(K.Press(EKeys::G)||K.Press(EKeys::Gamepad_FaceButton_Top)){C.playIntent=1;C.two=true;}
        if(K.Press(EKeys::F)||K.Press(EKeys::Gamepad_FaceButton_Left)){C.playIntent=-1;C.two=false;}
    }
    else if(K.Press(EKeys::LeftMouseButton)||K.Press(EKeys::Gamepad_FaceButton_Left))
        DuelRequests[1]=FDuelMove::HitStick;
}

void AYardHUD::RoomPublish()
{
    if(!MatchNet.Active())return;
    auto& S=MatchNet.View;
    using Rules=Yard::MatchRules;
    const int Phase=MatchClock.screen==Rules::Final?Room::Final:MatchClock.screen==Rules::Interval?Room::Interval:
        MatchClock.screen==Rules::Conversion?Room::Try:KickActive?Room::Kick:CallingPlay?Room::Book:
        Gathering()?Room::Line:Practice.ended?Room::Dead:Practice.phase==Trial::Ready?Room::Ready:Room::Live;
    if(!S.PlayingNow || Phase!=S.PhaseId)
    {
        ++S.Stage;MatchNet.Local.Pick=MatchNet.Remote.Pick=-1;MatchNet.Row=0;
        if(Phase==Room::Book)SetMenu(false);
    }
    S.PhaseId=Phase;S.PlayingNow=1;
    S.Role=RoomAttack();S.Possession=Squads.team(Choice[0]);
    S.Slot[S.Role]=FMath::Clamp(UserSlot(),0,15);
    S.Slot[1-S.Role]=FMath::Clamp(int(KickActive?Kicks.returner:UserCorner),0,15);
    S.Down=Downs.down;S.Need=FMath::Max(1,FMath::CeilToInt(Yard::yards(Downs.target-Downs.spot)-.001f));
    S.Period=MatchClock.period;S.Clock=FMath::CeilToInt(MatchClock.seconds);
    for(int I=0;I<2;++I)
    {
        S.Score[I]=Downs.points[Squads.clubs[I]];
        S.Locked[I]=(I?MatchNet.Remote:MatchNet.Local).Pick>=0;
        S.Contest[I]=Contest.Racing?int(Contest.Progress[I]*100):-1;
    }
    S.KickStep=KickActive && Kicks.stage==Yard::SpecialTeams::Ready?KickPhase:-1;
    S.Power=int(KickPower*100);S.Accuracy=int(KickAccuracy*100);S.Aim=int(KickAim*100);
    S.Passing=Phase==Room::Live && Practice.phase==Trial::Reading && RunCall<0;
    S.Camera.Store(Follow->GetActorTransform());S.Fov=int(Follow->GetCameraComponent()->FieldOfView);
    S.Ball.Store(BallMesh->GetComponentTransform());
    static_assert(JointCount+FImpactKit::Parts==UE_ARRAY_COUNT(S.Players[0].Bones));
    for(int I=0;I<Yard::lineupSize();++I)
    {
        auto& A=S.Players[I];auto* Body=Bodies[I];
        A.Id=FMath::Clamp(int(Game.m[I].id),0,9);A.Visible=Body->IsVisible();
        A.Body.Store(Body->GetComponentTransform());A.Mark.Store(HelmetMark[I]->GetRelativeTransform());
        const auto& Bones=Body->BoneSpaceTransforms;
        for(int J=0;J<JointCount;++J)A.Bones[J].Store(Bones[JointIndex[J]]);
        if(Equipment.Active)for(int J=0;J<FImpactKit::Parts;++J)A.Bones[JointCount+J].Store(Bones[Equipment.Indices[J]]);
    }
    MatchNet.Send();
}

void AYardHUD::RoomApply()
{
    const auto& S=MatchNet.View;
    const float Crowd=MixState.master*MixState.stadium;
    if(CrowdLoop)CrowdLoop->SetVolumeMultiplier(.17f*Crowd);
    if(RoarLoop)RoarLoop->SetVolumeMultiplier((S.PhaseId==Room::Live?.14f:.025f)*Crowd);
    if(MatchNet.LastSignal!=S.Signal && S.SignalId>=0 && S.SignalId<UE_ARRAY_COUNT(Room::Sounds))
    {
        MatchNet.LastSignal=S.Signal;
        CueField(Room::Sounds[S.SignalId],.32f);
    }
    Choice[0]=Squads.clubs[S.Possession];Choice[1]=Squads.clubs[1-S.Possession];
    Game.side=0;
    RefreshStadium();
    for(int I=0;I<Yard::lineupSize();++I)
    {
        auto* Body=Bodies[I];const auto& A=S.Players[I];
        Game.m[I].id=A.Id;UpdateKit(I);
        if(Body->IsVisible()!=bool(A.Visible))Body->SetVisibility(A.Visible!=0,true);
        auto T=A.Body.Load();const double Width=T.GetScale3D().X;
        T.SetScale3D(FVector(Width,Width,1));Body->SetWorldTransform(T);
        auto& Bones=Body->BoneSpaceTransforms;
        for(int J=0;J<JointCount;++J)Bones[JointIndex[J]]=A.Bones[J].Load();
        if(Equipment.Active)for(int J=0;J<FImpactKit::Parts;++J)Bones[Equipment.Indices[J]]=A.Bones[JointCount+J].Load();
        HelmetMark[I]->SetRelativeTransform(A.Mark.Load());Body->RefreshBoneTransforms();
    }
    BallMesh->SetVisibility(true);BallMesh->SetWorldTransform(S.Ball.Load());
    auto Camera=S.Camera.Load();
    Follow->SetActorLocationAndRotation(Camera.GetLocation(),Camera.GetRotation());
    Follow->GetCameraComponent()->SetFieldOfView(FMath::Clamp(S.Fov,30,105));
    ClearSightline();
}
