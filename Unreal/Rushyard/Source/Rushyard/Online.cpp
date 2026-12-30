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
        else L.Listen(FParse::Param(FCommandLine::Get(),TEXT("RoomDraftTest")));
    }
    if(Audit && !Exported && L.Host && L.Entry.Len()==Room::CodeLength)
        Exported=FFileHelper::SaveStringToFile(L.Entry,*(FPaths::ProjectSavedDir()/TEXT("RoomTest.txt")));
    if(Audit && FParse::Param(FCommandLine::Get(),TEXT("RoomTestBarrier")) &&
       FPaths::FileExists(FPaths::ProjectSavedDir()/TEXT("RoomStop.txt")))
    {
        FPlatformMisc::RequestExit(false);return true;
    }
    if(Audit && (L.State==Room::Menu || FPlatformTime::Seconds()-Begin>125))
    {
        UE_LOG(LogTemp,Error,TEXT("RoomTest failed %s"),*L.Notice);FPlatformMisc::RequestExit(false);return true;
    }
#endif
    if(L.State==Room::Offline)return false;
    const bool WasPlaying=L.Active();
    const int PreviousDraftPhase=L.View.Draft.Phase;
    if(L.Host)L.Remote.Keys.Edge=0;
    const bool Received=L.Poll();
    if(WasPlaying && !L.Active()){RoomExit();return true;}
    auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    const bool Back=Key(EKeys::Escape)||Key(EKeys::Gamepad_Special_Right)||(!L.Active() && Key(EKeys::Gamepad_FaceButton_Right));
    const bool OK=Key(EKeys::Enter)||Key(EKeys::Gamepad_FaceButton_Bottom)||Key(EKeys::SpaceBar);
    int H=int(Key(EKeys::Right)||Key(EKeys::Gamepad_DPad_Right)||Key(EKeys::Gamepad_LeftStick_Right)||Key(EKeys::Gamepad_RightStick_Right))-int(Key(EKeys::Left)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_LeftStick_Left)||Key(EKeys::Gamepad_RightStick_Left));
    const int V=int(Key(EKeys::Down)||Key(EKeys::Gamepad_DPad_Down)||Key(EKeys::Gamepad_LeftStick_Down)||Key(EKeys::Gamepad_RightStick_Down))-int(Key(EKeys::Up)||Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_LeftStick_Up)||Key(EKeys::Gamepad_RightStick_Up));
    if(Back)
    {
        if(L.Active()){L.Leaving=!L.Leaving;return true;}
        if(L.State==Room::Lobby && OnlineLineupUnit>=0)
        {
            if(EditingRole>=0){LineupInput(OnlineLineupUnit);return true;}
            
            OnlineLineupUnit=-1;
            return true;
        }
        const bool Return=L.State!=Room::Menu;
        OnlineLineupUnit=-1;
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
        OnlineLineupUnit=-1;EditingRole=-1;DraftCue=-1;PoolPage=0;MenuRow=0;
        if(H || V)L.Row=(L.Row+3+(V?V:H))%3;
        const bool Hit=Click && X>305 && X<1295 && Y>=315 && Y<635;
        if(Hit)L.Row=int((Y-315)/110);
        if(Hit || OK)
        {
            if(L.Row==2){L.State=Room::Enter;L.Notice.Reset();}
            else L.Listen(L.Row==1);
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
            FString Paste;FPlatformApplicationMisc::ClipboardPaste(Paste);
            L.Entry=Room::ParseCode(Paste);
            L.Notice=L.Entry.IsEmpty()?TEXT("Use the 10-character code from your host."):TEXT("");
        }
        else
        {
            const int Before=L.Entry.Len();
            if(Key(EKeys::BackSpace))L.Entry.LeftChopInline(1);
            const FKey Digits[]={EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
            const FKey PadDigits[]={EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,
                                    EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
            for(TCHAR Symbol:Room::Symbols)
            {
                if(!Symbol || L.Entry.Len()>=Room::CodeLength)break;
                if(FChar::IsDigit(Symbol)?(Key(Digits[Symbol-'2'])||Key(PadDigits[Symbol-'2'])):Key(FKey(*FString::Chr(Symbol))))
                    L.Entry.AppendChar(Symbol);
            }
            if(Before!=L.Entry.Len())L.Notice.Reset();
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
            if(S.DraftMode)Squads.loadDraft(S.Club[0],S.Club[1],S.Draft.First,S.Draft.Count,S.DraftPool,S.Draft.Seed);
            else Squads.reset(S.Club[0],S.Club[1],false);
            Squads.active=true;Downs.home=Squads.clubs[0];
            for(int I=0;I<2;++I)Squads.applyLineup(I,S.Lineup[I]);
            const int Receiver=FMath::Max(0,S.TossReceiver);
            MatchClock.start(Squads.clubs[Receiver],Squads.clubs[1-Receiver]);
            if(FieldGuide)FieldGuide->SetVisibility(false);
        }
        RoomApply();
    }
    if(L.State==Room::Lobby)
    {
        using D=Yard::DraftFlow;
        const int Me=L.Seat();
        auto& Draft=S.Draft;
        if(!L.Host && Received && PreviousDraftPhase!=Draft.Phase)
        {
            if(Draft.Phase==D::Coin){PoolPage=0;MenuRow=0;}
            if(Draft.Phase==D::Lineups){L.Local.Ready=0;S.Locked[Me]=0;}
        }
        if(S.DraftMode && Draft.Phase!=D::Off && Draft.Phase!=D::Lineups)
        {
            if(Draft.turn()==Me && Draft.Phase==D::Picking)
            {
                if(!L.Host)OnlineDraftSquads.deal(Draft.Seed);
                const int Id=DraftInput(OnlineDraftSquads);
                if(Id>=0)L.Local.DraftPick=Id;
#if !UE_BUILD_SHIPPING
                if(Audit && L.Local.DraftPick<0)
                {
                    Yard::MatchSquads Pool;
                    Pool.loadDraft(S.Club[0],S.Club[1],Draft.First,Draft.Count,S.DraftPool,S.Draft.Seed);
                    L.Local.DraftPick=Pool.draftCpu(Me);
                }
#endif
            }
            if(L.Host)
            {
                const int Prev=Draft.Phase;
                Draft.advance(GetWorld()->GetDeltaSeconds());
                if(Prev==D::Picking)
                {
                    const int Seat=Draft.turn();
                    const int Id=Seat==0?L.Local.DraftPick:L.Remote.Stage==S.Stage?L.Remote.DraftPick:-1;
                    if(OnlineDraftSquads.draftPlayer(Seat,Id))
                    {
                        Draft.picked(Id);
                        FMemory::Memcpy(S.DraftPool,OnlineDraftSquads.pool,sizeof(S.DraftPool));
                    }
                    L.Local.DraftPick=-1;
                }
                if(Prev!=Draft.Phase)++S.Stage;
                if(Draft.Phase==D::Lineups)
                {
                    L.Local.Ready=0;S.Locked[0]=S.Locked[1]=0;
                }
            }
            DraftAudio(Draft);
            L.Send();
            return true;
        }
        if(S.TossReceiver<0)
        {
            if(OnlineLineupUnit>=0)
            {
                if(LineupInput(OnlineLineupUnit))
                {
                    FMemory::Memcpy(L.Local.Lineup,PendingSquads.starter[0],sizeof(L.Local.Lineup));
                    OnlineLineupUnit=-1;
                    L.Local.Ready=1;
                }
            }
            else
            {
                const bool OwnCard=Me?X>=830 && X<=1480:X>=120 && X<=770;
                if(Click && OwnCard && Y>=263 && Y<637)H=(X<(Me?1155:445))?-1:1;
                if(H && !L.Local.Ready && Draft.Phase==D::Off)
                {
                    L.Local.Club=(L.Local.Club+Yard::ClubCount+H)%Yard::ClubCount;
                    FMemory::Memzero(L.Local.Lineup);
                }
                const bool Edit=Key(EKeys::X)||Key(EKeys::Gamepad_FaceButton_Left)||
                    (Click && OwnCard && Y>=650 && Y<742 && X<(Me?1155:445));
                const bool ClubLock=S.DraftMode && Draft.Phase==D::Off;
                const bool Ready=OK || (Click && OwnCard && Y>=650 && Y<742 &&
                    (ClubLock || L.Local.Ready || X>=(Me?1155:445)));
                if(Edit && !L.Local.Ready && (!S.DraftMode || Draft.Phase==D::Lineups))
                {
                    if(S.DraftMode)
                    {
                        PendingSquads.loadDraft(S.Club[0],S.Club[1],Draft.First,Draft.Count,S.DraftPool,S.Draft.Seed);
                        if(Me)
                        {
                            for(int I=0;I<10;++I)Swap(PendingSquads.pool[0][I],PendingSquads.pool[1][I]);
                            for(int U=0;U<2;++U)for(int I=0;I<8;++I)
                                Swap(PendingSquads.starter[0][U][I],PendingSquads.starter[1][U][I]);
                            PendingSquads.clubs[0]=S.Club[1];
                            PendingSquads.clubs[1]=S.Club[0];
                        }
                    }
                    else PendingSquads.reset(L.Local.Club,S.Club[1-Me],false);
                    PendingSquads.applyLineup(0,L.Local.Lineup);
                    OnlineLineupUnit=0;EditingRole=-1;MenuRow=0;
                }
                else if(Ready)L.Local.Ready=!L.Local.Ready;
            }
#if !UE_BUILD_SHIPPING
            if(Audit)L.Local.Ready=1;
#endif
            S.Club[Me]=L.Local.Club;S.Locked[Me]=L.Local.Ready;
            if(L.Host)
            {
                if(Draft.Phase==D::Off)S.Club[1]=L.Remote.Club;
                S.Locked[1]=L.Remote.Stage==S.Stage?L.Remote.Ready:0;
                if(S.Locked[0] && S.Locked[1])
                {
                    if(S.DraftMode && Draft.Phase==D::Off)
                    {
                        Draft.begin(int(FMath::RandBool()),FGuid::NewGuid().A);
                        OnlineDraftSquads.reset(S.Club[0],S.Club[1],true,Draft.Seed);++S.Stage;
                        PoolPage=0;MenuRow=0;DraftAudio(Draft);
                        L.Send();return true;
                    }
                    S.TossReceiver=int(FMath::RandBool()); S.TossAge=0;
                    if(S.DraftMode)PendingSquads=OnlineDraftSquads;
                    else PendingSquads.reset(S.Club[0],S.Club[1],false);
                    PendingSquads.applyLineup(0,L.Local.Lineup);
                    PendingSquads.applyLineup(1,L.Remote.Lineup);
                    FMemory::Memcpy(S.Lineup,PendingSquads.starter,sizeof(S.Lineup));
                }
            }
        }
        else if(L.Host && (S.TossAge+=GetWorld()->GetDeltaSeconds())>=1.85f)
        {
            L.State=Room::Playing;StartOnDefense=S.TossReceiver==1;
            StartSelectedGame();RoomPublish();
            return true;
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
        static int Previous=-1,Age=0,LastMeter=-1;
        static bool Snapped=false;
        // A PAT and the ensuing kickoff share Room::Kick. The ready meter
        // reappears after the ball was in flight, even without a phase change.
        const bool NextKickMeter=S.PhaseId==Room::Kick && S.KickStep>=0 && LastMeter<0;
        LastMeter=S.PhaseId==Room::Kick?S.KickStep:-1;
        if(Previous!=S.PhaseId || NextKickMeter)
        {
            Previous=S.PhaseId;Age=0;
            UE_LOG(LogTemp,Display,TEXT("RoomTest seat=%d phase=%d role=%d slot=%d"),L.Seat(),S.PhaseId,S.Role,S.Slot[L.Seat()]);
            if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Room-%d.png"),Previous),false,false);
        }
        ++Age;
        if(Previous==Room::Book)L.Local.Pick=S.Role==L.Seat()?0:2;
        // Only press when the corresponding meter is ready. If a packet
        // arrives late, retry the pending step instead of waiting forever.
        const bool KickTap=Previous==Room::Kick && LastMeter>=0 &&
            ((LastMeter==0 && Age==24) || (LastMeter==1 && Age==73) ||
             (LastMeter==2 && Age==99) || (Age>120 && Age%45==0));
        if(S.Role==L.Seat() && (KickTap ||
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
        // Both seats must observe a play after the snap. The game host can
        // run at a lower frame rate while it solves contacts. Don't disconnect
        // it just because the observer's render counter reached 140 first.
        static bool Finished=false;
        if(!Finished && Snapped && ((Previous==Room::Dead && Age>6) || (Previous==Room::Live && Age>140)))
        {
            Finished=true;
            UE_LOG(LogTemp,Display,TEXT("RoomTest complete seat=%d"),L.Seat());
            if(!FParse::Param(FCommandLine::Get(),TEXT("RoomTestBarrier")))FPlatformMisc::RequestExit(false);
            else if(!FFileHelper::SaveStringToFile(TEXT("done"),*(FPaths::ProjectSavedDir()/TEXT("PlayComplete.txt"))))
            {
                UE_LOG(LogTemp,Error,TEXT("RoomTest failed to write completion marker"));
                FPlatformMisc::RequestExit(false);
            }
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
    // The kick meter is unused on dead balls. Reuse its three integers
    // for the recap so both ends keep the same frame size and layout.
    if(Phase==Room::Dead)
    {
        S.Power=Recap.Player;S.Aim=Recap.Yards;S.Accuracy=int(Recap.Kind);
    }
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
