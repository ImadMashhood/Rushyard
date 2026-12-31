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
    const bool Analog=!V.length();
    if(Analog)V={K.X/32767.f,K.Y/32767.f};
    if(V.length()<.19f)return {};
    if(V.length()>1)V=V.unit();
    if(Stop && Analog && !KickActive)V=V*FieldPad::pace(K.Down(EKeys::Gamepad_RightTrigger),K.Down(EKeys::Gamepad_LeftTrigger),false);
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

void AYardHUD::RoomRematch()
{
    auto& L=MatchNet;
    auto& S=L.View;
    if(L.Host)
    {
        const int Home=S.Club[0],Away=S.Club[1],WasDraft=S.DraftMode;
        const uint32 NewStage=S.Stage+1;
        S=Room::Frame{};
        S.Stage=NewStage;S.Club[0]=Home;S.Club[1]=Away;S.DraftMode=WasDraft;
        L.Remote.Ready=L.Remote.ReturnLobby=0;
        L.Remote.Keys={};
    }
    // Preserve the socket, invite, compression baseline and ack sequence.
    // Both players must explicitly ready up again, even after a draft.
    L.State=Room::Lobby;L.Leaving=false;L.Row=0;
    const uint32 Ack=L.Local.Ack;
    L.Local=Room::Command{};
    L.Local.Ack=Ack;L.Local.Stage=S.Stage;L.Local.Club=S.Club[L.Seat()];
    MatchClock={};Downs={};Training={};Contest={};SwitchGesture={};
    PlayCorner=CallingPlay=KickActive=false;ControlSeat=0;BreakTime=0;
    Physical.ClearRecoveries();DuelMoves[0]=DuelMoves[1]=CoverMove={};
    Squads={};PendingSquads={};OnlineDraftSquads={};
    Choice[0]=0;Choice[1]=1;LocalClub=0;
    ResetMatch();PassReset(false);
    CanResume=false;FromHome=true;OnlineLineupUnit=EditingRole=DraftCue=-1;
    PoolPage=MenuRow=PackageIndex=0;ClearMenuInput();SetMenu(true);
}

bool AYardHUD::RoomTick()
{
    auto& L=MatchNet;
#if !UE_BUILD_SHIPPING
    const bool Audit=FParse::Param(FCommandLine::Get(),TEXT("RoomTest")) &&
        FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir="));
    static bool Started=false,Exported=false,Returning=false;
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
    if(L.Host)L.Remote.Keys.ClearEdges();
    const uint32 DisplayedFrame=L.Local.Ack;
    const bool Received=L.Poll();
    if(WasPlaying && !L.Active()){RoomExit();return true;}
    if(WasPlaying && !L.Host && Received && !L.View.PlayingNow)
    {
        RoomRematch();L.Send();return true;
    }
    if(L.State==Room::Menu)OnlineLineupUnit=-1;
    auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    if(Key(EKeys::Gamepad_FaceButton_Bottom)||Key(EKeys::Gamepad_FaceButton_Left)||Key(EKeys::Gamepad_DPad_Right)||
       Key(EKeys::Gamepad_LeftStick_Up)||Key(EKeys::Gamepad_LeftStick_Left)||Key(EKeys::Gamepad_LeftStick_Right)||
       Key(EKeys::Gamepad_RightShoulder)||Key(EKeys::Gamepad_LeftShoulder))RoomUsingPad=true;
    if(Key(EKeys::Enter)||Key(EKeys::LeftMouseButton)||Key(EKeys::SpaceBar)||Key(EKeys::Right))RoomUsingPad=false;
    UsingPad=RoomUsingPad;
    const bool Back=Key(EKeys::Escape)||Key(EKeys::Gamepad_Special_Right)||(!L.Active() && Key(EKeys::Gamepad_FaceButton_Right));
    const bool OK=Key(EKeys::Enter)||Key(EKeys::Gamepad_FaceButton_Bottom)||Key(EKeys::SpaceBar);
    int H=int(Key(EKeys::Right)||Key(EKeys::Gamepad_DPad_Right)||Key(EKeys::Gamepad_LeftStick_Right)||Key(EKeys::Gamepad_RightStick_Right))-int(Key(EKeys::Left)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_LeftStick_Left)||Key(EKeys::Gamepad_RightStick_Left));
    const int V=int(Key(EKeys::Down)||Key(EKeys::Gamepad_DPad_Down)||Key(EKeys::Gamepad_LeftStick_Down)||Key(EKeys::Gamepad_RightStick_Down))-int(Key(EKeys::Up)||Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_LeftStick_Up)||Key(EKeys::Gamepad_RightStick_Up));
    if(Back)
    {
        if(L.Active()){L.Leaving=!L.Leaving;return true;}
        if((L.State==Room::Lobby || L.State==Room::Waiting) && OnlineLineupUnit>=0)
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
    if(L.Leaving && OK){L.Close();RoomExit();return true;}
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
    if(L.State==Room::Waiting && L.Entry.Len()==Room::CodeLength &&
       (Key(EKeys::C)||Key(EKeys::Gamepad_RightShoulder)||(Click && Y>=100 && Y<172 && X>=930 && X<=1220)))
    {
        FPlatformApplicationMisc::ClipboardCopy(*L.Entry);
        L.Notice=TEXT("Copied. Send this code privately to your friend.");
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
            Training={};Contest={};Backfield.fumbled=false;CallingPlay=false;KickActive=false;
            L.State=Room::Playing;FromHome=false;EnterOverlay(EOverlay::Off);
            // Guests never call StartFixture. Reset once per match, not per
            // play. A rematch can enter with the overlay already closed.
            if(InMenu)SetMenu(false);
            L.LastWearTime=0;
            if(Tracks)TurfWear.Reset();
            if(S.DraftMode)Squads.loadDraft(S.Club[0],S.Club[1],S.Draft.First,S.Draft.Count,S.DraftPool,S.Draft.Seed);
            else Squads.reset(S.Club[0],S.Club[1],false);
            Squads.active=true;Downs.home=Squads.clubs[0];
            for(int I=0;I<2;++I)Squads.applyLineup(I,S.Lineup[I]);
            const int Receiver=FMath::Max(0,S.TossReceiver);
            MatchClock.start(Squads.clubs[Receiver],Squads.clubs[1-Receiver]);
            if(FieldGuide)FieldGuide->SetVisibility(false);
        }
        if(CallingPlay!=(S.PhaseId==Room::Book))
        {
            ClearMenuInput();SetMenu(S.PhaseId==Room::Book);
            LastFolder=Folder=CallPage=Card=0;Flipped=false;
            PackageIndex=L.Local.Package;
        }
        RoomApply();
    }
    if(L.Active() && S.PhaseId==Room::Final)
    {
        if(OK && !L.Leaving)L.Local.ReturnLobby=1;
#if !UE_BUILD_SHIPPING
        if(Audit)
        {
            Returning=true;
            if(!L.Host)L.Local.ReturnLobby=1;
        }
#endif
        if(L.Host && (L.Local.ReturnLobby || (L.Remote.Stage==S.Stage && L.Remote.ReturnLobby==1)))
            RoomRematch();
        L.Send();return true;
    }
    if(L.State==Room::Lobby || L.State==Room::Waiting)
    {
#if !UE_BUILD_SHIPPING
        if(Audit && Returning)
        {
            static bool Marked=false;
            if(!Marked && L.Authenticated && L.State==Room::Lobby && !S.PlayingNow &&
               !L.Local.Ready && S.TossReceiver<0 && !S.Locked[0] && !S.Locked[1])
            {
                Marked=true;
                UE_LOG(LogTemp,Display,TEXT("RoomTest complete seat=%d returned to lobby"),L.Seat());
                if(!FParse::Param(FCommandLine::Get(),TEXT("RoomTestBarrier")))FPlatformMisc::RequestExit(false);
                else if(!FFileHelper::SaveStringToFile(TEXT("done"),*(FPaths::ProjectSavedDir()/TEXT("PlayComplete.txt"))))
                {
                    UE_LOG(LogTemp,Error,TEXT("RoomTest failed to write completion marker"));
                    FPlatformMisc::RequestExit(false);
                }
            }
            L.Send();return true;
        }
#endif
        using D=Yard::DraftFlow;
        const int Me=L.Seat();
        auto& Draft=S.Draft;
        if(S.DraftMode)L.Local.Club=S.Club[Me];
        if(!L.Host && Received && PreviousDraftPhase!=Draft.Phase)
        {
            if(Draft.Phase==D::Coin){PoolPage=0;MenuRow=0;}
            if(Draft.Phase==D::Lineups){L.Local.Ready=0;S.Locked[Me]=0;}
        }
        if(S.DraftMode && Draft.Phase!=D::Off && Draft.Phase!=D::Lineups)
        {
            if(Draft.turn()==Me && Draft.Phase==D::Picking)
            {
                if(!L.Host)OnlineDraftSquads.loadDraft(S.Club[0],S.Club[1],Draft.First,Draft.Count,S.DraftPool,Draft.Seed);
                const int Id=DraftInput(OnlineDraftSquads);
                L.Local.Highlight=OnlineDraftSquads.board[Yard::MatchSquads::Offset[PoolPage]+MenuRow];
                S.Highlight=L.Local.Highlight;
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
                    const int Focus=Seat==0?L.Local.Highlight:L.Remote.Stage==S.Stage?L.Remote.Highlight:-1;
                    S.Highlight=OnlineDraftSquads.offered(Focus)?Focus:-1;
                    const int Id=Seat==0?L.Local.DraftPick:L.Remote.Stage==S.Stage?L.Remote.DraftPick:-1;
                    if(OnlineDraftSquads.draftPlayer(Seat,Id))
                    {
                        Draft.picked(Id);
                        FMemory::Memcpy(S.DraftPool,OnlineDraftSquads.pool,sizeof(S.DraftPool));
                    }
                    L.Local.DraftPick=-1;
                }
                if(Prev!=Draft.Phase){++S.Stage;S.Highlight=-1;}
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
                const float Center=Me?432.f:1168.f;
                const bool OwnCard=FMath::Abs(X-Center)<=343;
                const bool ClubLock=S.DraftMode && Draft.Phase==D::Off;
                const bool Random=Key(EKeys::R)||Key(EKeys::Gamepad_FaceButton_Top)||
                    (Click && OwnCard && Y>=765 && Y<813);
                if(Click && OwnCard && Y>=180 && Y<650)H=X<Center?-1:1;
                if((Random || H) && !L.Local.Ready && !S.DraftMode)
                {
                    L.Local.Club=(L.Local.Club+Yard::ClubCount+(Random?FMath::RandRange(1,Yard::ClubCount-1):H))%Yard::ClubCount;
                    FMemory::Memzero(L.Local.Lineup);
                    CueField(TEXT("Tick"),.45f);
                }
                const bool Button=Click && OwnCard && Y>=656 && Y<749;
                const bool Edit=Key(EKeys::X)||Key(EKeys::Gamepad_FaceButton_Left)||(Button && X<Center);
                const bool Ready=OK || (Button && (ClubLock || L.Local.Ready || X>=Center));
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
                if(!S.DraftMode && L.Authenticated)S.Club[1]=L.Remote.Club;
                S.Locked[1]=L.Remote.Stage==S.Stage?L.Remote.Ready:0;
                if(L.Authenticated && S.Locked[0] && S.Locked[1])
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
    if(L.Host)
    {
        L.Local.Keys.ClearEdges();
        L.Local.Keys.Edge=PendingHostPad.Edge;
        L.Local.Keys.KeepFlick(PendingHostPad.FlickX,PendingHostPad.FlickY);
        PendingHostPad={};
    }
    if(!L.Leaving)
    {
        const bool PendingCatch=L.Local.Keys.CatchPressed();
        L.Local.Keys.Read(PlayerOwner);
        if(!L.Host && !PendingCatch && L.Local.Keys.CatchPressed())L.Local.CatchFrame=DisplayedFrame;
    }
    else L.Local.Keys={};
    if(S.PhaseId==Room::Book && !L.Leaving)BrowseCalls(S.Role!=L.Seat());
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
        }
        // Both seats have played. Force a final and require the guest to
        // request a rematch over the same connection before either passes.
        if(Finished && !L.Host)L.Local.ReturnLobby=2;
        if(Finished && L.Host && L.Remote.ReturnLobby==2)
        {
            MatchClock.screen=Yard::MatchRules::Final;
            RoomPublish();return true;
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
    const bool Switch=K.Press(EKeys::Gamepad_FaceButton_Right);
    const int Aimed=!HasPick() && !CoverMove.Kind?AimSwitch(UserCorner,Switch):-1;
    if((Aimed>=0 || K.Press(EKeys::Tab) || Switch) && !CoverMove.Kind)
    {
        const int Next=Aimed>=0?Aimed:NearestSelectable(Game.ball,UserCorner,!HasPick(),Switch);
        if(Next>=0)UserCorner=Next;
    }
    ReadContextControls(true);
    const bool Live=PassDuel() && !Backfield.fumbled;
    const auto Flick=DefenseStick.sample(K.Axis(EKeys::Gamepad_RightX),K.Axis(EKeys::Gamepad_RightY),
        Live && !K.Down(EKeys::Gamepad_LeftTrigger) && !RepCall);
    if(Practice.phase==Trial::Ready || (Practice.phase==Trial::Flight && Practice.airborne))return;
    if(Live && Flick==FieldPad::Flick::Up && Game.clock>Game.powerUntil+.42f)
    {
        Game.powerSlot=UserCorner;Game.powerUntil=Game.clock+.32f;
    }
    if(K.Press(EKeys::LeftMouseButton)||K.Press(EKeys::Gamepad_FaceButton_Left))
        DuelRequests[1]=FDuelMove::HitStick;
    else if(Flick==FieldPad::Flick::Down)DuelRequests[1]=FDuelMove::Dive;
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
        MatchNet.Local.Special=MatchNet.Remote.Special=0;
        if(Phase==Room::Book){SetMenu(true);PackageIndex=MatchNet.Local.Package;}
    }
    S.PhaseId=Phase;S.PlayingNow=1;
    S.Role=RoomAttack();S.Possession=Squads.team(Choice[0]);
    S.Slot[S.Role]=FMath::Clamp(UserSlot(),0,15);
    S.Slot[1-S.Role]=FMath::Clamp(int(KickActive?KickOther:UserCorner),0,15);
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
    const bool Open=Practice.phase<=Trial::Reading && !Game.committed && !Practice.ended && !Backfield.exchange;
    S.Passing=Open && !DuelMoves[0].Kind && RunCall<0 && !(Yard::Calls::relay(Practice.script) && RelayStep>=0);
    S.Flags=0;
    auto Flag=[&](bool Condition,Room::Display Bit){if(Condition)S.Flags|=int(Bit);};
    Flag(MatchClock.tryPlay,Room::TryPlay);Flag(MatchClock.kickRun,Room::Return);
    Flag(Backfield.flag,Room::Flag);Flag(Backfield.fumbled,Room::Loose);Flag(HasPick(),Room::Picked);
    Flag(Practice.phase==Trial::Miss,Room::Incomplete);Flag(Kicks.fair,Room::Fair);Flag(Kicks.blocked,Room::Blocked);
    Flag(Kicks.muffed,Room::Muff);Flag(Kicks.insideGoal,Room::InGoal);Flag(Practice.splitBack,Room::Split);
    Flag(Open,Room::Open);Flag(Contest.DefenderWins,Room::DefenderWon);Flag(Backfield.spread,Room::Wide);
    Flag(Contest.Special() || BigHit.Active(),Room::HideRing);
    const bool Landing=KickActive?Kicks.stage==Yard::SpecialTeams::Flight && Kicks.fieldable() && !Kicks.blocked && !Kicks.hops:
        Game.passing && Practice.airborne && !Practice.ended && !Practice.hops && !Practice.loose && !Practice.tipped && !Backfield.fumbled;
    Flag(Landing,Room::Landing);
    const auto Land=KickActive?Kicks.landing:Landing?Practice.landingPoint(Game):Yard::V{};
    S.LandX=Land.x;S.LandY=Land.y;S.Line=Game.spot;S.Goal=Game.goal;
    S.Spot=Downs.spot;S.Target=Downs.target;S.Result=int(Downs.result);S.Changed=int(Downs.change);
    S.OvertimeLeg=MatchClock.otLeg;S.OTFirst=Squads.team(MatchClock.otFirst);S.Runoff=MatchClock.runoff;
    S.BreakFlash=BreakNotice;S.Whistle=WhistleTime;S.Rep=RepCall;S.RecapSeat=Squads.team(Recap.Club);
    S.KickType=int(Kicks.kind);S.KickStage=int(Kicks.stage);S.KickResult=int(Kicks.outcome);
    S.PlaceX=Kicks.place.x;S.PlaceY=Kicks.place.y;S.KickSpot=Kicks.spot;
    S.Script=Practice.script;S.Side=Practice.side;S.Motion=Practice.motionOffset;
    S.Run=RunCall;S.Defender=UserCorner;S.Style=int(Contest.Style);S.TapTime=Contest.Time;S.TapResult=Contest.HoldResult;
    S.DrivePlays=Stats.DrivePlays;S.DriveYards=Stats.DriveYards;S.Firsts=Stats.Firsts;
    for(int T=0;T<2;++T)
    {
        const int Club=Squads.clubs[T];
        S.Timeouts[T]=MatchClock.breaks[Club];S.Pulse[T]=Contest.Pulse[T];
        if(Phase!=Room::Final && Phase!=Room::Book)continue;
        for(int J=0;J<10;++J)
        {
            const auto& P=Stats.Player[Club][J];
            auto& Line=S.Stats[T][J];
            Line[0]=P.Attempts;Line[1]=P.Completions;Line[2]=P.Stops;Line[3]=P.Picks;
            Line[4]=P.Sacks;Line[5]=P.TD;Line[6]=P.FG;Line[7]=FMath::RoundToInt(P.Yards);
        }
    }
    S.Camera.Store(Follow->GetActorTransform());S.Fov=int(Follow->GetCameraComponent()->FieldOfView);
    S.Ball.Store(BallMesh->GetComponentTransform());
    static_assert(JointCount+FImpactKit::Parts==UE_ARRAY_COUNT(S.Players[0].Bones));
    for(int I=0;I<Yard::lineupSize();++I)
    {
        auto& A=S.Players[I];auto* Body=Bodies[I];
        A.Id=FMath::Clamp(int(Game.m[I].id),0,9);A.Visible=Body->IsVisible();
        const auto& Contact=TurfWear.State[I];
        S.Wear[I]=Tracks && A.Visible && !InMenu && !Portrait &&
            Contact.Serial==Game.serial && Contact.Player==WearPlayer(I)?Contact.SampleFlags:0;
        A.Body.Store(Body->GetComponentTransform());A.Mark.Store(HelmetMark[I]->GetRelativeTransform());
        const auto& Bones=Body->BoneSpaceTransforms;
        for(int J=0;J<JointCount;++J)A.Bones[J].Store(Bones[JointIndex[J]]);
        if(Equipment.Active)for(int J=0;J<FImpactKit::Parts;++J)A.Bones[JointCount+J].Store(Bones[Equipment.Indices[J]]);
    }
    const uint32 PreviousFrame=MatchNet.Published;
    MatchNet.Send();
    if(MatchNet.Published!=PreviousFrame)
        MatchNet.RecordFlight(Phase==Room::Live && !KickActive && Landing?Practice.left(Game):0.f);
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
    const bool Repaint=S.PhaseId==Room::Ready && (Practice.phase!=Trial::Ready || CallingPlay || KickActive ||
        Practice.script!=S.Script || Practice.motionOffset!=S.Motion || Game.spot!=S.Line || BreakTime>0);
    using Rules=Yard::MatchRules;
    using ST=Yard::SpecialTeams;
    auto Has=[&](Room::Display Bit){return (S.Flags&int(Bit))!=0;};
    MatchClock.screen=S.PhaseId==Room::Try?Rules::Conversion:S.PhaseId==Room::Final?Rules::Final:
        S.PhaseId==Room::Interval?Rules::Interval:Rules::Field;
    MatchClock.period=S.Period;MatchClock.seconds=float(S.Clock);MatchClock.otLeg=S.OvertimeLeg;
    MatchClock.otFirst=Squads.clubs[S.OTFirst];MatchClock.scoring=Squads.clubs[S.Role];
    MatchClock.tryPlay=Has(Room::TryPlay);MatchClock.kickRun=Has(Room::Return);MatchClock.runoff=S.Runoff;
    BreakNotice=S.BreakFlash;WhistleTime=S.Whistle;RepCall=S.Rep;
    Downs.down=S.Down;Downs.spot=S.Spot;Downs.target=S.Target;
    Downs.result=Yard::PracticeSeries::Outcome(S.Result);Downs.change=S.Changed!=0;
    Stats.DrivePlays=S.DrivePlays;Stats.DriveYards=S.DriveYards;Stats.Firsts=S.Firsts;
    for(int T=0;T<2;++T)
    {
        const int Club=Squads.clubs[T];
        Downs.points[Club]=S.Score[T];MatchClock.breaks[Club]=S.Timeouts[T];
        Contest.Shown[T]=Contest.Progress[T]=FMath::Max(0,S.Contest[T])*.01f;Contest.Pulse[T]=S.Pulse[T];
        if(S.PhaseId!=Room::Book && S.PhaseId!=Room::Final)continue;
        for(int J=0;J<10;++J)
        {
            auto& P=Stats.Player[Club][J];
            const auto& Line=S.Stats[T][J];
            P.Attempts=Line[0];P.Completions=Line[1];P.Stops=Line[2];P.Picks=Line[3];
            P.Sacks=Line[4];P.TD=Line[5];P.FG=Line[6];P.Yards=float(Line[7]);
        }
    }
    Contest.Racing=S.Contest[0]>=0;Contest.DefenderWins=Has(Room::DefenderWon);
    Contest.Style=FDuelContest::EStyle(S.Style);Contest.Time=S.TapTime;Contest.HoldResult=S.TapResult;
    CallingPlay=S.PhaseId==Room::Book;KickActive=S.PhaseId==Room::Kick;BreakTime=S.PhaseId==Room::Line?1.f:0.f;
    UserCorner=S.Defender;RunCall=S.Run;Game.spot=Practice.scrimmage=S.Line;Game.goal=S.Goal;
    Practice.phase=S.PhaseId==Room::Ready?Trial::Ready:Has(Room::Incomplete)?Trial::Miss:Has(Room::Open)?Trial::Reading:Trial::Complete;
    Practice.ended=S.PhaseId==Room::Dead;Practice.side=S.Side;Practice.script=S.Script;
    Practice.motionOffset=S.Motion;Practice.splitBack=Has(Room::Split);Practice.holderPass=false;
    Backfield.spread=Has(Room::Wide);Backfield.fumbled=Has(Room::Loose);Backfield.flag=Has(Room::Flag);
    Kicks.kind=ST::Kind(S.KickType);Kicks.stage=ST::Stage(S.KickStage);Kicks.outcome=ST::Outcome(S.KickResult);
    Kicks.place={S.PlaceX,S.PlaceY};Kicks.spot=S.KickSpot;Kicks.landing={S.LandX,S.LandY};
    Kicks.fair=Has(Room::Fair);Kicks.blocked=Has(Room::Blocked);Kicks.muffed=Has(Room::Muff);Kicks.insideGoal=Has(Room::InGoal);
    KickPhase=S.KickStep;KickAim=S.Aim*.01f;KickPower=S.Power*.01f;KickAccuracy=S.Accuracy*.01f;
    Recap={};
    if(Practice.ended && S.Power>=0 && S.Power<Yard::PoolCount && S.Accuracy>=0 && S.Accuracy<=FPlayRecap::Takeaway)
    {
        Recap.Kind=FPlayRecap::EKind(S.Accuracy);Recap.Player=S.Power;Recap.Club=Squads.clubs[S.RecapSeat];Recap.Yards=S.Aim;
    }
    if(FieldGuide)FieldGuide->SetVisibility(S.PhaseId==Room::Ready || S.PhaseId==Room::Live);
    RefreshStadium();
    // RoomApply runs once for the newest received pose. Measure the interval
    // between snapshots, not the client's render delta or the host tick rate.
    const double WearNow=FPlatformTime::Seconds();
    const float WearDt=MatchNet.LastWearTime>0?
        FMath::Clamp(float(WearNow-MatchNet.LastWearTime),1.f/120.f,.25f):1.f/32.f;
    MatchNet.LastWearTime=WearNow;
    for(int I=0;I<Yard::lineupSize();++I)
    {
        auto* Body=Bodies[I];const auto& A=S.Players[I];
        Game.m[I].id=A.Id;UpdateKit(I);
        if(Body->IsVisible()!=bool(A.Visible))Body->SetVisibility(A.Visible!=0,true);
        auto T=A.Body.Load();const double Width=T.GetScale3D().X;
        T.SetScale3D(FVector(Width,Width,1));Body->SetWorldTransform(T);
        const FVector At=T.GetLocation();
        Game.m[I].p={float(At.Y*.01),float(At.X*.01)};
        auto& Bones=Body->BoneSpaceTransforms;
        for(int J=0;J<JointCount;++J)Bones[JointIndex[J]]=A.Bones[J].Load();
        if(Equipment.Active)for(int J=0;J<FImpactKit::Parts;++J)Bones[Equipment.Indices[J]]=A.Bones[JointCount+J].Load();
        HelmetMark[I]->SetRelativeTransform(A.Mark.Load());
        Body->RefreshBoneTransforms();
        // The guest bypasses AnimatePlayers. Update the six jersey sections
        // only after the received local transforms have been composed.
        if(Print[I]->IsVisible()!=bool(A.Visible))Print[I]->SetVisibility(A.Visible!=0);
        const auto& PoseBones=Body->GetComponentSpaceTransforms();
        if(A.Visible)SkinShirt(I,PoseBones);
        const uint8 WearFlags=S.Wear[I];
        if(Tracks && A.Visible && !InMenu && !Portrait && (WearFlags&FTurfWear::Sampled))
        {
            TGuardValue<float> SurfaceWetness(TurfWear.Wetness,(WearFlags&FTurfWear::WetField)?1.f:.40f);
            SampleWear(I,PoseBones,T,(WearFlags&FTurfWear::Moving)?1.f:0.f,int(S.Stage),WearDt,
                (WearFlags&FTurfWear::Pivoting)!=0,(WearFlags&FTurfWear::DivingPose)!=0,
                (WearFlags&FTurfWear::HurdlingPose)!=0);
        }
        else TurfWear.State[I]={}; // Never connect a slide through a hidden or replaced player.
    }
    // Guest ticks return before the normal field upload in YardMode.cpp.
    if(Tracks)FlushTracks(WearDt);
    if(Repaint)RoutePaint();
    BallMesh->SetVisibility(true);BallMesh->SetWorldTransform(S.Ball.Load());
    auto Camera=S.Camera.Load();
    Follow->SetActorLocationAndRotation(Camera.GetLocation(),Camera.GetRotation());
    Follow->GetCameraComponent()->SetFieldOfView(FMath::Clamp(S.Fov,30,105));
    ClearSightline();
}
