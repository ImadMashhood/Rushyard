#include "YardMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

namespace
{
using P=Yard::PassPractice;
namespace Sheet=Yard::Calls;
constexpr float BreakDuration=1.86f;


}

void AYardHUD::OpenBook()
{
    if(Practice.ended)
    {
        SpotPlay();
        if(MatchClock.enabled && NextSnap())return;
        PassReset(false);
    }
    CallingPlay=true;
    BreakTime=CallTime=WhistleTime=BalanceDebt=0;
    LastFolder=Folder=CallPage=Card=0;
    Flipped=false;
    ClearMenuInput();
    SetMenu(true);
    HuddleCenter[0]={0,Game.spot-5.f};
    HuddleCenter[1]={0,Game.spot+5.f};
    // Preserve the lateral order out of both circles. Outer receivers
    // have a clear lane and the QB breaks away from the line.
    const int Around[2][8]={{0,3,2,4,14,5,1,6},{9,7,11,10,12,13,8,15}};
    for(int T=0;T<2;++T)
    {
        int N=0;
        for(int I:Around[T])
        {
            if(!PracticeActive(I))continue;
            const float Angle=N++*2.f*PI/(Backfield.eight?8.f:7.f);
            Circle[I]=HuddleCenter[T]+Yard::V{-1.42f*FMath::Sin(Angle),(T?1.32f:-1.32f)*FMath::Cos(Angle)};
            Game.m[I].p=Circle[I];Game.m[I].v={};
        }
    }
    if(FieldGuide)FieldGuide->SetVisibility(false);
    MotionSerial=-1;
    UE_LOG(LogTemp,Display,TEXT("Playbook open down=%d side=%d"),Downs.down,int(PlayCorner));
}

void AYardHUD::ChooseCard()
{
    const int Pick=Folder*8+CallPage*4+Card;
    int Attack=Pick;
    if(PlayCorner)
    {
        const float Need=Yard::yards(Downs.target-Downs.spot);
        const float RunOdds=Need<=3?.60f:Downs.down>=3?.22f:.41f;
        const bool Ground=FMath::FRand()<RunOdds;
        const int First=Ground?48:0,Last=Ground?int(UE_ARRAY_COUNT(Sheet::Off))-1:47;
        Attack=FMath::RandRange(First,Last);
        // Adapt only to completed snaps. Screens and quick routes punish
        // repeated pressure without reading this snap's defensive card.
        if(!Ground && BlitzTrend>=2 && FMath::FRand()<(BlitzTrend>=3?.72f:.50f))
        {
            constexpr int Quick[]={0,2,4,5,6,7,16,24,25,26};
            int Index=FMath::RandRange(0,int(UE_ARRAY_COUNT(Quick))-1);
            if(Quick[Index]==LastCpuPlay)Index=(Index+1)%int(UE_ARRAY_COUNT(Quick));
            Attack=Quick[Index];
        }
        else if(Attack==LastCpuPlay)Attack=Attack==Last?First:Attack+1;
        LastCpuPlay=Attack;
    }
    // PassReset clears the prior scheme. Preserve this snap's committed call.
    const int SelectedDefense=MatchNet.Active()?DefenseCall:PlayCorner?Pick:
        Yard::Scrimmage::defenseFor(Downs.down,Yard::yards(Downs.target-Downs.spot),FMath::RandRange(0,99));
    if(!MatchNet.Active() && !PlayCorner)RoomFlipDefense=FMath::RandBool();
    CoverageMode=Sheet::Def[SelectedDefense].shade;
    Practice.pattern=Sheet::token(Attack,1);
    Practice.side=PlayCorner?(FMath::RandBool()?1.f:-1.f):(Flipped?-1.f:1.f);
    PassReset(true);
    Practice.script=Attack;
    Practice.splitBack=Sheet::canFlex(Attack) && (PlayCorner?FMath::FRand()<.31f:bool(PackageIndex&1));
    for(int J:{1,2,3})Game.m[J].p=Practice.routeFor(J,0);
    if(Sheet::ground(Attack))RunCall=Attack>=48?Attack-48:8;
    SetScheme(SelectedDefense);
    RoutePaint();
    for(int I=0;I<Yard::lineupSize();++I)
    {
        auto& A=Game.m[I];
        Lineup[I]=A.p;

        A.p=Circle[I];
        A.v={};
    }
    CallingPlay=false;BreakTime=BreakDuration;
    ClearMenuInput();SetMenu(false);
    CueField(TEXT("Lock"),.52f);
    UE_LOG(LogTemp,Display,TEXT("Play selected card=%d route=%d run=%d defense=%d attack=%d cadence=%.3f split=%d"),Pick,Practice.pattern,RunCall,DefenseCall,Attack,CpuCadence,int(Practice.splitBack));
}

void AYardHUD::StageTeam(float Dt)
{
    const int Team=PlayCorner?1:0;
    const float Sign=Team && FieldView()==FieldViews::Classic?-1.f:1.f;
    const auto Middle=HuddleCenter[Team];
    const FVector Focus(Middle.y*100,Middle.x*100,102);
    FVector Eye,Look;
    if(CallingPlay)
    {
        const float T=FMath::Fmod(CallTime,17.f);
        const float Arc=Sign*(.32f+.092f*T);
        Eye=Focus+FVector(-Sign*585*FMath::Cos(Arc),585*FMath::Sin(Arc),163+8*FMath::Sin(T));
        Look=Focus-FVector(0,0,18);
        if(T>4 && T<7)
        {
            const auto Other=HuddleCenter[1-Team];
            const FVector Opposite(Other.y*100,Other.x*100,98);
            Eye=Opposite+FVector(-Sign*639,-295+100*(T-4),126);
            Look=Opposite;
        }
        else if(T>=7 && T<12)
        {
            // Sideline crowd and bowl behind the teams.
            const float Edge=100*Yard::Sideline;
            Eye=Focus+FVector(-Sign*610,Edge-808+50*(T-7),88);
            Look=Focus+FVector(0,Edge+370,14);
        }
        else if(T>=12)
        {
            Eye=Focus+FVector(-Sign*1240,-1380+98*(T-12),1080);
            Look=Focus+FVector(Sign*200,90,-330);
        }
    }
    else
    {
        const float Progress=1-BreakTime/BreakDuration;
        const float Cut=FMath::SmoothStep(0.f,1.f,Progress);
        Yard::V Was[16]{};
        for(int I=0;I<Yard::lineupSize();++I)
        {
            auto& A=Game.m[I];
            const auto Path=Lineup[I]-Circle[I];
            const float Span=FMath::Max(.56f,FMath::Min(BreakDuration,.52f+.142f*Path.length()));
            const float Delay=(BreakDuration-Span)*.45f;
            const float U=FMath::Clamp((BreakDuration-BreakTime-Delay)/Span,0.f,1.f);
            const float Blend=U<.2f?3.125f*U*U:U>.8f?1-3.125f*(1-U)*(1-U):1.25f*U-.125f;
            const auto Next=Circle[I]+Path*Blend;
            Was[I]=A.p;
            A.p=Next;
        }
        // Separate crossing paths during the break, including mirrored calls.
        for(int Pass=0;Pass<3;++Pass)
            for(int I=0;I<Yard::lineupSize();++I)
                for(int J=0;J<I;++J)
                {
                    auto& A=Game.m[I].p;
                    auto& B=Game.m[J].p;
                    const auto D=A-B;
                    const float Gap=D.length();
                    if(Gap>=.85f)continue;
                    const auto GapShift=(Gap>.01f?D.unit():Yard::V{1,0})*((.85f-Gap)*.5f);
                    A=A+GapShift; B=B-GapShift;
                }
        for(int I=0;I<Yard::lineupSize();++I)
        {
            auto& A=Game.m[I];
            const auto Delta=A.p-Was[I];
            A.v=Delta.unit()*FMath::Min(10.f,Delta.length()/FMath::Max(.001f,Dt));
        }
        Eye=Focus+FVector(-Sign*(712+670*Cut),Sign*596*(1-Cut),440+426*Cut);
        Look=Focus+FVector(Sign*540*Cut,0,0);
        if(PlayCorner && FieldView()!=FieldViews::Classic)
        {
            // Blend into the selected defensive lens as the huddle breaks.
            const auto Direction=ViewToField({0,1});
            const FVector Forward(Direction.y,Direction.x,0);
            float Range=0,Tilt=0,Fov=0;
            FVector Aim=Focus;
            FrameField(Dt,Forward,Aim,Range,Tilt,Fov);
            const auto SetEye=Aim-Forward*(Range*FMath::Cos(Tilt))+FVector(0,0,Range*FMath::Sin(Tilt));
            Eye=FMath::Lerp(Eye,SetEye,double(Cut));
            Look=FMath::Lerp(Look,Aim,double(Cut));
        }
    }
    AnimatePlayers(Dt);
    LastSide=Game.side;
    Follow->GetCameraComponent()->SetFieldOfView(CallingPlay?53:PlayCorner?FieldViews::Views[FieldView()].Fov:70);
    Follow->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
}

bool AYardHUD::CallTick(float Dt)
{
    Dt=FMath::Min(Dt,.067f);
    auto Key=[this](FKey K){return Pressed(K);};
    const bool Accept=Key(EKeys::Enter)||Key(EKeys::SpaceBar)||Key(EKeys::Gamepad_FaceButton_Bottom);
    const bool ChangeSide=!MatchNet.Active() && !Training.active() && (Key(EKeys::V)||Key(EKeys::Gamepad_Special_Left));
    if(!Gathering())
    {
        if(!Practice.ended && Practice.phase==P::Ready)
        {
            const bool PadUp=Key(EKeys::Gamepad_DPad_Up), PadDown=Key(EKeys::Gamepad_DPad_Down);
            const int Step=int(Key(EKeys::PageDown)||PadDown)-int(Key(EKeys::PageUp)||PadUp);
            if(Step)
            {
                UsingPad=PadUp || PadDown;
                CycleFieldView(PlayCorner?1:0,Step);
                SavePreferences();
            }
        }
        if(Practice.ended)
        {
            SpotPlay();
            WhistleTime+=Dt;
            bool GettingUp=false;
            if(WhistleTime>=4.6f)
                for(int J=0;J<Yard::lineupSize();++J)
                    GettingUp|=Physical.Recovery[J].Active() || Game.m[J].down>0;
            if(WhistleTime>=6.5f || (WhistleTime>=(Personality.now.team()?6.15f:4.6f) && !GettingUp) ||
               (WhistleTime>.28f && (Accept||Key(EKeys::N)||Key(EKeys::T))))
                OpenBook();
        }
        else if(Practice.phase==P::Ready && (Key(EKeys::N)||Key(FootballPad()?EKeys::Gamepad_FaceButton_Left:EKeys::Gamepad_FaceButton_Right)||ChangeSide))
        {
            if(ChangeSide){PlayCorner=!PlayCorner;UserCorner=9;Linebacker=false;}
            PassReset(!ChangeSide);
            OpenBook();
        }
        if(!Gathering())return false;
        StageTeam(Dt);
        return true;
    }
    ClearMenuInput();
    if(!CallingPlay)
    {
        BreakTime=FMath::Max(0.f,BreakTime-Dt);
        if(Accept)BreakTime=0;
        if(BreakTime<=0)
        {
            for(int I=0;I<Yard::lineupSize();++I){Game.m[I].p=Lineup[I];Game.m[I].v={};}
            if(FieldGuide)FieldGuide->SetVisibility(true);
            AnimatePlayers(Dt);
            RepCamera(Dt);
            BalanceDebt=0;
            UE_LOG(LogTemp,Display,TEXT("Line set phase=%d playclock=%.2f"),int(Practice.phase),Game.clock);
        }
        else StageTeam(Dt);
        return true;
    }
    CallTime+=Dt;
    if(MatchNet.Active())
    {
        const int Attack=RoomAttack()?MatchNet.Remote.Pick:MatchNet.Local.Pick;
        const int Stop=RoomAttack()?MatchNet.Local.Pick:MatchNet.Remote.Pick;
        if(Attack>=0 && Attack<Sheet::size(false) && Stop>=0 && Stop<Sheet::size(true))
        {
            Folder=Attack/8;CallPage=Attack/4%2;Card=Attack%4;DefenseCall=Stop;
            const auto& Off=RoomAttack()?MatchNet.Remote:MatchNet.Local;
            const auto& Def=RoomAttack()?MatchNet.Local:MatchNet.Remote;
            Flipped=Off.Flip!=0;PackageIndex=Off.Package;RoomFlipDefense=Def.Flip!=0;
            UserCorner=10;
            ChooseCard();
        }
        else StageTeam(Dt);
        return true;
    }
    if(ChangeSide)
    {
        PlayCorner=!PlayCorner;UserCorner=9;Linebacker=false;
        PassReset(false);OpenBook();StageTeam(Dt);return true;
    }
    BrowseCalls(PlayCorner);
    if(!KickActive)StageTeam(Dt);
    return true;
}

// Each machine navigates the standard book locally. Only committed calls
// and personnel choices reach the simulation, never an opponent's cursor.
void AYardHUD::BrowseCalls(bool Defense)
{
    const bool Online=MatchNet.Active();
    auto Key=[this](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    auto& Local=MatchNet.Local;
    if(Online && Local.Pick>=0)
    {
        if(Key(EKeys::BackSpace)||Key(EKeys::Gamepad_FaceButton_Right))Local.Pick=-1;
        return;
    }
    const bool Accept=Key(EKeys::Enter)||Key(EKeys::SpaceBar)||Key(EKeys::Gamepad_FaceButton_Bottom);
    auto RotatePersonnel=[&](){PackageIndex=(PackageIndex+1)%(Squads.active?2:4);CueField(TEXT("Tick"),.4f);};
    if(!Defense && (Key(EKeys::H)||Key(EKeys::Gamepad_RightStick_Up)))
    {
        UsingPad=Key(EKeys::Gamepad_RightStick_Up);
        RotatePersonnel();
    }
    if(Key(EKeys::Gamepad_LeftShoulder) || Key(EKeys::Gamepad_RightShoulder) ||
       Key(EKeys::Gamepad_DPad_Left) || Key(EKeys::Gamepad_DPad_Right) ||
       Key(EKeys::Gamepad_FaceButton_Top) || Key(EKeys::Gamepad_Special_Left))UsingPad=true;
    else if(Key(EKeys::Q)||Key(EKeys::E)||Key(EKeys::Left)||Key(EKeys::Right)||
            Key(EKeys::A)||Key(EKeys::D)||Key(EKeys::F))UsingPad=false;
    const int Groups=Training.active()?4:Sheet::size(Defense)/8;
    auto OpenFolder=[&](int Next)
    {
        Next=(Next+Groups)%Groups;
        if(Next==Folder)return;
        LastFolder=Folder; Folder=Next; CallPage=Card=0;
        CueField(TEXT("Tick"),.4f);
    };
    if(Key(EKeys::E)||Key(EKeys::Gamepad_RightShoulder))OpenFolder(Folder+1);
    if(Key(EKeys::Q)||Key(EKeys::Gamepad_LeftShoulder))OpenFolder(Folder-1);
    if(Key(EKeys::BackSpace)||Key(EKeys::Gamepad_FaceButton_Right))OpenFolder(LastFolder);
    if(Key(EKeys::Up)||Key(EKeys::Down)||Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_DPad_Down)||Key(EKeys::Gamepad_LeftStick_Up)||Key(EKeys::Gamepad_LeftStick_Down))
    {
        CallPage^=1;
        UsingPad=Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_DPad_Down);
    }
    const int Dir=int(Key(EKeys::Right)||Key(EKeys::D)||Key(EKeys::Gamepad_DPad_Right)||Key(EKeys::Gamepad_LeftStick_Right))-
                  int(Key(EKeys::Left)||Key(EKeys::A)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_LeftStick_Left));
    Card=(Card+Dir+4)%4;
    if(Key(EKeys::F)||Key(EKeys::Gamepad_FaceButton_Top))Flipped=!Flipped;
    const int Team=int(Defense);
    if(Key(EKeys::G)||Key(EKeys::Gamepad_FaceButton_Left))
    {
        Favorite[Team]=Folder*8+CallPage*4+Card;
        SavedMirror[Team]=Flipped;
        SavePreferences();CueField(TEXT("Choose"),.5f);
    }
    const bool Quick=Favorite[Team]>=0 && Favorite[Team]<Groups*8 &&
        (Key(EKeys::R)||Key(EKeys::Gamepad_RightTrigger));
    if(Quick)
    {
        OpenFolder(Favorite[Team]/8);CallPage=Favorite[Team]/4%2;
        Card=Favorite[Team]%4;Flipped=SavedMirror[Team];
    }
    const FKey Digits[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
    bool Confirm=Accept || Quick;
    for(int K=0;K<4;++K)if(Key(Digits[K])){Card=K;Confirm=true;}
    float MX=0,MY=0;
    if(PlayerOwner->GetMousePosition(MX,MY) && HudScale>0)
    {
        MX=(MX-LeftEdge)/HudScale;MY=(MY-TopEdge)/HudScale;
        const bool Click=Key(EKeys::LeftMouseButton);
        if(Click && !Defense && MY>=318 && MY<368 && MX>=958 && MX<1526)RotatePersonnel();
        if(Click && MatchClock.enabled && !MatchClock.tryPlay && !Defense &&
            MX>=878 && MX<1526 && MY>=375 && MY<425)
        {
            if(Online)MatchNet.Local.Special=MX>=1068?1:2;
            else StartKick(MX>=1068?Yard::SpecialTeams::FieldGoal:Yard::SpecialTeams::Punt);
            return;
        }
        if(!Confirm && MY>=528 && MY<785 && MX>=67 && MX<1535)
        {
            if(Click || (PointerX>=0 && (PointerX!=MX || PointerY!=MY)))Card=int(MX-67)/367;
            Confirm|=Click;
        }
        if(Click && MY>464 && MY<524 && MX>=67 && MX<67+Groups*175)OpenFolder(int(MX-67)/175);
        if(Click && MY>464 && MY<524 && MX>=1350 && MX<1530)CallPage^=1;
        PointerX=MX;PointerY=MY;
    }
    if(!Confirm)return;
    if(!Online){ChooseCard();return;}
    Local.Pick=Folder*8+CallPage*4+Card;
    Local.Flip=int(Flipped);
    if(!Defense)Local.Package=PackageIndex&1;
    CueField(TEXT("Lock"),.4f);
}

void AYardHUD::AlignDefender(Yard::V Stick,float Dt)
{
    for(int J:Yard::Scrimmage::Defense)if(J!=UserCorner)Game.m[J].v={};
    auto& M=Game.m[UserCorner];
    const auto Prev=M.p;
    const auto Change=Stick*5.8f-M.v;
    M.v=M.v+Change.unit()*FMath::Min(29*Dt,Change.length());
    M.p=M.p+M.v*Dt;
    for(int J:Yard::Scrimmage::Defense)
    {
        if(J==UserCorner || !PracticeActive(J))continue;
        const auto D=M.p-Game.m[J].p;
        if(D.length()<.95f)M.p=Game.m[J].p+(D.length()>.001f?D.unit():Yard::V{1,0})*.95f;
    }
    M.p.x=FMath::Clamp(M.p.x,-Yard::Sideline+.35f,Yard::Sideline-.35f);
    M.p.y=FMath::Clamp(M.p.y,Game.spot+.42f,Yard::FieldLength+Yard::EndZone-.45f);
    M.v=(M.p-Prev)*(1.f/Dt);
    CoverFor(UserCorner).face=(Game.m[0].p-M.p).unit();
}

// Return -2 while reading coverage and -1 when the QB commits to a run.
int AYardHUD::ReadPocket(bool Hot) const
{
    int Open=-1;float Best=-100;
    const auto& QB=Game.m[0];
    for(int J:{1,2,3})
    {
        const auto& A=Game.m[J];
        if(!PracticeActive(J) || A.down>0 || Physical.Recovery[J].Active())continue;
        const float Flight=FMath::Clamp((A.p-QB.p).length()/25.f+.21f,.34f,1.15f);
        const auto Goal=Practice.routeFor(J,Game.clock+Flight);
        float Space=8;
        for(int K:Yard::Scrimmage::Defense)if(PracticeActive(K) && Game.m[K].down<=0)
        {
            const auto& D=Game.m[K];
            Space=FMath::Min(Space,(Goal-D.p-D.v*Flight).length());
        }
        if(Hot && (Space<2.65f || Flight>1.04f || Goal.y<Game.spot-3.5f))continue;
        if(Space<(J==3?2.3f:1.72f) || (Goal-A.p).length()>Flight*9+.5f)continue;
        const float Value=Hot?Space-Flight*4.f:Space+(Practice.script>=0 && Sheet::Off[Practice.script].first==J?1.5f:0.f)+.15f*(Goal.y-Game.spot)+(J==3?-3.f:0.f);
        if(Value>Best){Best=Value;Open=J;}
    }
    if(Open>=0)return Open;
    if(Hot)return -2;
    const bool Pressure=Game.clock<Backfield.autoRelease;
    return Pressure || Game.clock>=Backfield.autoRelease+.5f?-1:-2;
}

void AYardHUD::DrawCalls()
{
    if(!CallingPlay)return;
    auto Color=[](const TCHAR* Code){return FLinearColor::FromSRGBColor(FColor::FromHex(Code));};
    const auto Ink=Color(TEXT("090F19")),Volt=Color(TEXT("D5FF43")),Sky=Color(TEXT("77E6FF")),
               Amber=Color(TEXT("FFCA55")),White=FLinearColor::White,Muted=Color(TEXT("B1BFCD"));
    const auto PanelInk=Color(TEXT("131E2B"));
    static const TCHAR* Pages[]={TEXT("QUICK"),TEXT("DEEP"),TEXT("INTERMEDIATE"),TEXT("SCREEN / PA"),TEXT("TRICKS"),TEXT("SITUATIONAL"),TEXT("RUN"),TEXT("COVERAGE"),TEXT("PRESSURE")};
    static const TCHAR* Sets[]={TEXT("SPREAD"),TEXT("TIGHT"),TEXT("BUNCH"),TEXT("TRIPS"),TEXT("WIDE"),TEXT("STACK"),TEXT("SPLIT")};
    const int Club=Choice[PlayCorner?1:0];
    DrawStrip();
    Panel(-2200,455,6000,900,Ink);
    for(int J=0;J<(Training.active()?4:Sheet::size(PlayCorner)/8);++J)
    {
        const float X=67+J*175;
        if(J==Folder)Slab(X,471,161,44,9,Volt);
        Caption(Pages[J+(PlayCorner?7:0)],X+85,493,19,J==Folder?Ink:Muted,true);
    }
    Panel(1350,471,176,44,PanelInk);
    Caption(CallPage?TEXT("<   PAGE 2 / 2   >"):TEXT("<   PAGE 1 / 2   >"),1438,493,18,White,true);
    Panel(67,375,PlayCorner?305:299,54,Ink);
    Slab(67,375,10,54,9,Volt);
    Caption(PlayCorner?TEXT("CALL DEFENSE"):TEXT("CALL OFFENSE"),103,402,35,White,true,false);
    Panel(67,427,1460,29,Ink);
    Caption(UsingPad?TEXT("LB / RB   FOLDER       D-PAD UP / DOWN   PAGE       A   CALL       Y   FLIP       X   SAVE       RT   FAVORITE       B   BACK"):
        TEXT("Q / E   FOLDER      UP / DOWN   PAGE      1 - 4   CALL      F   FLIP      G   SAVE      R   FAVORITE      BACKSPACE   BACK"),87,441,16,Muted,true,false);
    if(Flipped)Caption(TEXT("MIRRORED"),1430,441,16,Volt,true);
    if(MatchClock.enabled)DrawCallExtras();
    if(!PlayCorner)
    {
        Panel(958,318,568,50,Ink);
        Caption(UsingPad?TEXT("RS UP   PERSONNEL"):TEXT("H   PERSONNEL"),979,343,18,Muted,true,false);
        Caption(FString::Printf(TEXT("%s    /    %s"),Squads.active?TEXT("MY LINEUP"):PackageIndex&2?TEXT("TWO-WAY"):TEXT("SPECIALISTS"),
            PackageIndex&1?TEXT("FLEX RB"):TEXT("BACKFIELD")),1339,343,20,Volt,true);
    }
    for(int I=0;I<4;++I)
    {
        const int Pick=Folder*8+CallPage*4+I;
        const bool Hot=I==Card;
        const float X=67+I*367,Y=532;
        const auto Tone=Hot?Volt:Muted;
        Panel(X,Y,353,250,Hot?Volt:PanelInk);
        Panel(X+3,Y+3,347,192,PanelInk);
        for(int L=0;L<5;++L)Panel(X+19,Y+25+L*35,315,1,Color(TEXT("263344")));
        const float CX=X+178,BY=Y+149;
        auto Path=[&](FVector2D A,FVector2D B,FLinearColor C,bool End)
        {
            Stroke(A.X,A.Y,B.X,B.Y,C,3);
            if(End)
            {
                const auto D=(B-A).GetSafeNormal();
                const FVector2D N(-D.Y,D.X);
                for(int Side:{-1,1})
                {
                    const auto Wing=B-D*9.+N*(5.*Side);
                    Stroke(B.X,B.Y,Wing.X,Wing.Y,C,3);
                }
            }
        };
        if(!PlayCorner)
        {
            const auto& Call=Sheet::Off[Pick];
            const int Side=Flipped?-1:1;
            const bool Ground=Sheet::ground(Pick);
            auto Point=[&](Yard::V V){return FVector2D(CX+V.x*6.35f,BY-V.y*4.8f);};
            for(int J:{1,2,3})
            {
                auto Prev=Point(Sheet::route(Pick,J,0,Side,0,PackageIndex&1));
                const auto C=J==Call.first?Volt:J==3?Amber:Sky;
                Disc(Prev.X,Prev.Y,5.3f,C);
                if(Ground && J!=Call.first)
                {
                    if(J!=3)Path(Prev,Prev+FVector2D(Side*Sheet::lane(Pick)*2,-26),Muted,true);
                    continue;
                }
                if(Ground)continue;
                for(int K=1;K<=27;++K)
                {
                    const auto Next=Point(Sheet::route(Pick,J,K*.125f,Side,0,PackageIndex&1));
                    if((Next-Prev).Size()<.1f)continue;
                    const bool End=K==27 || (Point(Sheet::route(Pick,J,(K+1)*.125f,Side,0,PackageIndex&1))-Next).Size()<.1f;
                    Path(Prev,Next,C,End);Prev=Next;
                    if(End)break;
                }
            }
            if(Backfield.eight)Disc(CX+16,BY+12,4,Muted);
            for(int J:{-1,0,1})
            {
                Panel(CX+J*10-3,BY-1,6,6,Muted);
                Path({CX+J*10,BY},{CX+J*10+(Ground?Side*Sheet::lane(Pick):J*6.f),BY-16},Muted,true);
            }
            Disc(CX,BY+16,5,White);
            if(Ground)
            {
                auto A=Sheet::start(Pick,Call.first);A.x*=Side;
                const float Lane=Side*Sheet::lane(Pick);
                const FVector2D B(CX+Lane*4,BY-3);
                if(Call.action==Sheet::Counter)
                {
                    Path(Point(A),{CX+Side*20,BY+12},Volt,false);
                    Path({CX+Side*20,BY+12},B,Volt,false);
                }
                else Path(Point(A),B,Volt,false);
                Path(B,{CX+Lane*9,BY-89},Volt,true);
            }
            Caption(Sets[Call.set],X+15,Y+17,14,Muted,true,false);
            const int Target=Call.first;
            const FString Read=Ground?(Target==0?TEXT("QB"):Target==4?TEXT("RB"):TEXT("WR")):
                FString::Printf(TEXT("READ %d"),Target);
            Caption(Read,X+305,Y+17,14,Volt,true);
        }
        else
        {
            for(int J:Yard::Scrimmage::Defense)if(MatchNet.Active()?(J!=15 || Backfield.eight):PracticeActive(J))
            {
                const bool Rush=Sheet::Def[Pick].rush==J || (Pick==15 && J==10) || J==11 || J==12;
                const bool Zone=J==9 || J==13 || J==10 || J==15 || (Pick>=3 && Pick<=5) || Pick==11;
                const float Lane=J==7?-97:J==8?99:J==13?53:J==11?-14:J==12?14:J==10?-36:J==15?-26:0;
                const float Depth=J==15?121:J==9?96:J==10?53:J==11?12:J==12?12:Pick==5?70:Pick==2?52:30;
                const auto C=Rush?Amber:Zone?Sky:Volt;
                FVector2D A(CX+(Flipped?-Lane:Lane),BY-Depth);
                Disc(A.X,A.Y,5.8f,C);
                if(Rush)Path(A,{CX+(Flipped?-1:1)*Lane*.12f,BY+26},C,true);
                else
                {
                    const float Bias=Zone?Lane*.26f:(Pick==1?1.f:-1.f)*FMath::Sign(Lane)*17;
                    Path(A,{A.X+(Flipped?-Bias:Bias),A.Y-(J==15?17:31)},C,true);
                }
            }
        }
        Caption(FString::FromInt(I+1),X+28,Y+222,21,Hot?Ink:Tone,true);
        const FString Label=UTF8_TO_TCHAR(PlayCorner?Sheet::Def[Pick].name:Sheet::Off[Pick].name);
        Caption(Label.ToUpper(),X+58,Y+222,23,Hot?Ink:White,true,false);
        if(Favorite[PlayCorner?1:0]==Pick)Caption(TEXT("FAV"),X+320,Y+222,15,Hot?Ink:Amber,true);
    }
    Panel(68,807,1454,1,PanelInk);
    Crest(Club,103,846,56);
    Caption(PlayCorner?TEXT("DEFENSE"):TEXT("OFFENSE"),151,846,19,White,true,false);
    const int Slot=PlayCorner?UserCorner:0;
    const int PlayerId=Squads.player(Club,Game.m[Slot].id);
    const auto& Skill=MatchNet.Active()?Yard::Scouting[PlayerId/10][PlayerId%10]:Game.ability(Slot);
    const auto& Line=Stats.Player[Club][Game.m[Slot].id];
    FString Athlete=RosterName(Squads.player(Club,Game.m[Slot].id));
    if(Training.active())
    {
        Caption(TEXT("PICK A PASS PLAY"),284,846,19,Muted,true,false);
        Caption(Athlete.ToUpper(),940,846,FMath::Clamp(360.f/Athlete.Len(),13.f,21.f),White,true);
        Caption(FString::Printf(TEXT("PASS %d     /     %d COMPLETIONS"),Skill.pass,Training.successes),1304,846,19,Volt,true);
        return;
    }
    Caption(FString::Printf(TEXT("DRIVE    PLAYS %d     YDS %.0f     FIRST DOWNS %d"),
        Stats.DrivePlays,Stats.DriveYards,Stats.Firsts),284,846,18,Muted,true,false);
    Panel(771,831,2,30,PanelInk);
    Caption(Athlete.ToUpper(),940,846,FMath::Clamp(360.f/Athlete.Len(),13.f,21.f),White,true);
    Caption(PlayCorner?FString::Printf(TEXT("COV %d   TKL %d    STOPS %d   SK %d   INT %d"),Skill.cover,Skill.tackle,Line.Stops,Line.Sacks,Line.Picks):
        FString::Printf(TEXT("PASS %d    ON MOVE %d       %d / %d CMP"),Skill.pass,Skill.moving,Line.Completions,Line.Attempts),1304,846,19,Volt,true);
}
