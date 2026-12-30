// Live field and pause interface share the same 1600 x 900 safe frame.
#include "Misc/ConfigCacheIni.h"
#include "Components/AudioComponent.h"
namespace
{
const FLinearColor ClubInk[]={Ink(TEXT("9D1839")),Ink(TEXT("224AB1")),Ink(TEXT("007574")),Ink(TEXT("295570")),
    Ink(TEXT("1742B7")),Ink(TEXT("008088")),Ink(TEXT("122453")),Ink(TEXT("006449")),Ink(TEXT("522090")),Ink(TEXT("CE430D")),Ink(TEXT("522B20")),Ink(TEXT("1A202B")),Ink(TEXT("D4471A")),Ink(TEXT("C51633")),Ink(TEXT("171A21")),Ink(TEXT("0066B7"))};
const FLinearColor Volt=Ink(TEXT("D5FF43")), Coal=Ink(TEXT("0A101A")), Paper=Ink(TEXT("F5F6EE"));
constexpr const TCHAR* OptionsSection=TEXT("Rushyard.Game");
constexpr float RowLeft=85,RowTop=293,RowWidth=560,RowHeight=65;
const TCHAR* Routes[]={TEXT("GO"),TEXT("SLANT"),TEXT("OUT"),TEXT("DIG"),TEXT("POST"),TEXT("CORNER"),TEXT("CURL"),TEXT("DRAG")};
}

void AYardHUD::Slab(float X,float Y,float W,float H,float Slant,FLinearColor Color)
{
    auto P=[&](float A,float B){return FVector2D(LeftEdge+A*HudScale,TopEdge+B*HudScale);};
    TArray<FCanvasUVTri> Tris;
    Tris.SetNum(2);
    Tris[0].V0_Pos=Tris[1].V0_Pos=P(X+Slant,Y);
    Tris[0].V1_Pos=P(X+W+Slant,Y);
    Tris[0].V2_Pos=Tris[1].V1_Pos=P(X+W,Y+H);
    Tris[1].V2_Pos=P(X,Y+H);
    for(auto& T:Tris)T.V0_Color=T.V1_Color=T.V2_Color=Color;
    Canvas->K2_DrawTriangle(nullptr,MoveTemp(Tris));
}

void AYardHUD::Disc(float X,float Y,float Radius,FLinearColor Color)
{
    Canvas->K2_DrawPolygon(nullptr,{LeftEdge+X*HudScale,TopEdge+Y*HudScale},
                           FVector2D(Radius,Radius)*HudScale,32,Color);
}

void AYardHUD::DrawStrip()
{
    using S=Yard::PracticeSeries;
    if(Training.active() || !ShowScore || !DrivePractice() || Downs.home<0)return;
    const int Left=Downs.home,Right=Choice[0]==Left?Choice[1]:Choice[0];
    const bool Picked=MatchNet.Active()?(MatchNet.View.Flags&FMatchLink::Picked)!=0:HasPick();
    const int Possession=Choice[Downs.change || (!Practice.ended && Picked) ? 1 : 0];
    const int Need=FMath::Max(1,FMath::CeilToInt(Yard::yards(Downs.target-Downs.spot)-.0001f));
    static const TCHAR* Ord[]={TEXT(""),TEXT("1ST"),TEXT("2ND"),TEXT("3RD"),TEXT("4TH")};
    const FString Distance=Downs.target>=Yard::FieldLength?TEXT("GOAL"):FString::FromInt(Need);
    FString State=FString::Printf(TEXT("%s & %s"),Ord[Downs.down],*Distance);
    FString Detail;
    const float Yards=Yard::yards(Downs.spot);
    Detail=FString::Printf(TEXT("%s  %d"),Yards>50?TEXT("OPP"):TEXT("OWN"),FMath::RoundToInt(Yards>50?100-Yards:Yards));
    if(Yards<.5f || Yards>99.5f)Detail=Yards>50?TEXT("OPP  <1"):TEXT("OWN  <1");
    if(Downs.result==S::Scored){State=TEXT("TOUCHDOWN");Detail=TEXT("+6");}
    else if(Downs.result==S::OnDowns){State=TEXT("TURNOVER");Detail=RepCall==Yard::Sack?TEXT("SACK"):TEXT("DOWNS");}
    else if(Downs.result==S::Returned)State=TEXT("RETURN");
    else if(Downs.result==S::Touchback)State=TEXT("TOUCHBACK");
    else if(Downs.result==S::Safety){State=TEXT("SAFETY");Detail=TEXT("+2");}
    else if(Downs.result==S::Takeaway){State=TEXT("TAKEAWAY");}
    else if(Downs.result==S::Converted)State=TEXT("FIRST DOWN");
    else if(Practice.ended && Practice.phase==Yard::PassPractice::Miss)Detail=TEXT("INCOMPLETE");
    else if(Practice.ended && RepCall==Yard::Sack)Detail=TEXT("SACK");
    else if(Backfield.fumbled)State=TEXT("FUMBLE");
    else if(Picked && !Practice.ended)State=(MatchNet.Active()?MatchClock.kickRun:Backfield.recovered>=0)?TEXT("RETURN"):TEXT("PICK");
    if(MatchClock.enabled)
    {
        if(KickActive)
        {
            using ST=Yard::SpecialTeams;
            State=Kicks.kind==ST::Kickoff?TEXT("KICKOFF"):Kicks.kind==ST::Punt?TEXT("PUNT"):Kicks.kind==ST::ExtraPoint?TEXT("PAT"):TEXT("FIELD GOAL");
            if(Kicks.kind==ST::FieldGoal || Kicks.kind==ST::ExtraPoint)
                Detail=FString::Printf(TEXT("%d YDS"),FMath::RoundToInt(Kicks.distanceYards()));
        }
        else if(MatchClock.tryPlay){ State=TEXT("TRY");Detail=TEXT("2 POINTS"); }
        else if(MatchClock.kickRun && !Practice.ended){State=TEXT("RETURN");Detail=TEXT("");}
        DrawPeriod();
    }
    const float Y=24-7*(1-FMath::SmoothStep(0.f,.17f,MenuAge));
    Slab(535,Y+3,518,58,12,Coal);
    Slab(535,Y,518,57,12,Coal);
    for(int J=0;J<2;++J)
    {
        const int Club=J?Right:Left;
        const float X=J?886:535;
        Slab(X,Y,167,57,12,ClubInk[Squads.brand(Club)]);
        Crest(Club,X+(J?141:33),Y+28,45);
        Caption(Right==Yard::MirrorClub?(J?TEXT("AWAY"):TEXT("HOME")):ID3[Squads.brand(Club)],X+(J?90:84),Y+29,23,Paper,true);
        Caption(FString::FromInt(Downs.points[Club]),X+(J?36:141),Y+28,32,White,true);
        if(Possession==Club)Slab(X,Y+57,167,4,1,Volt);
    }
    Caption(State,800,Y+19,State.Len()>8?20:22,White,true);
    Caption(Detail,800,Y+43,14,Volt,true);
    if(Backfield.flag)
    {
        Slab(702,Y+62,188,27,7,Gold);
        Caption(TEXT("PASS INTERFERENCE"),800,Y+75,15,Coal,true);
    }
}

void AYardHUD::PassHUD()
{
    using P=Yard::PassPractice;
    const auto& D=Practice;
    if(SeriesCheck && PassFrame<=420 && FParse::Param(FCommandLine::Get(),TEXT("GaitReel")))
    {
        if(FieldGuide)FieldGuide->SetMeshSectionVisible(1,false);
        return;
    }
    if(PassFilm || (PassCheck && FParse::Param(FCommandLine::Get(),TEXT("AllGrabs"))))return;
    const bool Online=MatchNet.Active();
    const bool Picked=Online?(MatchNet.View.Flags&FMatchLink::Picked)!=0:HasPick();
    const bool Open=Online?(MatchNet.View.Flags&FMatchLink::Open)!=0:D.phase<=P::Reading && !Game.committed && !D.ended && !Backfield.exchange;
    if(FieldGuide)
    {
        FieldGuide->SetMeshSectionVisible(1,ShowRoutes && !PlayCorner && D.phase==P::Ready);
        FieldGuide->SetMeshSectionVisible(0,Open);
        FieldGuide->SetMeshSectionVisible(2,!Training.active() && DrivePractice() && !D.ended && !Picked && Game.goal<Yard::FieldLength);
    }
    auto Screen=[&](int J,float Z){
        const auto P=Game.m[J].p;
        const FVector XY=Project(FVector(P.y*100,P.x*100,Z));
        return FVector2D((XY.X-LeftEdge)/HudScale,(XY.Y-TopEdge)/HudScale);
    };
    DrawStrip();
    if(Contest.Racing && GameFlow)
    {
#include "TapRing.inl"
        return;
    }
    if(Practice.ended || (Online?(MatchNet.View.Flags&FMatchLink::HideRing)!=0:Contest.Special() || BigHit.Active()))return;
    if(Online)
    {
        if(MatchNet.View.Flags&FMatchLink::Landing)DrawLandingRing({MatchNet.View.LandX,MatchNet.View.LandY});
    }
    else if(Game.passing && Practice.airborne && !Practice.ended && !Practice.hops && !Practice.loose && !Practice.tipped && !Backfield.fumbled)
        DrawLandingRing(Practice.landingPoint(Game));
    DrawSelection();
    if(D.phase==P::Ready && ViewNotice>0)
    {
        Slab(60,808,398,43,10,Coal);
        Caption(FString::Printf(TEXT("%s    /    %s"),UsingPad?TEXT("D-PAD UP / DOWN"):TEXT("PGUP / PGDN"),
            FieldViews::Views[FieldView()].Name),260,830,19,Volt,true);
    }
    if(MatchClock.kickRun && Kicks.insideGoal && (Online?!PlayCorner:PlayCorner) && Picked && !Backfield.fumbled)
    {
        Slab(657,120,286,34,7,Coal);
        Caption(UsingPad?TEXT("Y   TAKE TOUCHBACK"):TEXT("F   TAKE TOUCHBACK"),800,137,18,Paper,true);
    }
    if(PlayCorner || (Online?!MatchNet.View.Passing:!Open || DuelMoves[0].Kind || RunCall>=0 || (Yard::Calls::relay(D.script) && RelayStep>=0)))return;

    static const TCHAR* Pad[]={TEXT("X"),TEXT("LT X"),TEXT("LT Y"),TEXT("LT B")};
    const FLinearColor Tint[]={Volt,Ink(TEXT("77E6FF")),Ink(TEXT("FFCA55")),Paper};
    FVector2D Placed[4];
    int Count=0;
    for(int I=0;I<(Backfield.spread?((ShowBack || D.script>=0)?3:2):1);++I)
    {
        const int J=FieldPad::Slot[I];
        const auto M=Screen(J,251);
        if(M.X<1 || M.X>1599 || M.Y<1 || M.Y>899)continue;
        float X=FMath::Clamp(float(M.X),26.f,1574.f);
        float Y=FMath::Clamp(float(M.Y),X>470 && X<1130?118.f:28.f,869.f);
        const float Offset=Y<277?51.f:-51.f;
        for(int K=0;K<Count;++K)
            if(FMath::Abs(X-Placed[K].X)<49 && FMath::Abs(Y-Placed[K].Y)<48)
            {Y+=Offset; K=-1;}
        Placed[Count++]={X,Y};
        Disc(X,Y+1,23,Coal);
        Disc(X,Y,19,Tint[I]);
        static const TCHAR* Symbols[]={TEXT("SQ"),TEXT("O"),TEXT("TRI"),TEXT("R1")};
        const FString Label=FootballPad() && YardSony::Active()?FString(Symbols[FieldPad::Target[I]]):FootballPad()?FString(UTF8_TO_TCHAR(FieldPad::Glyph[FieldPad::Target[I]])):FString(Pad[I]);
        Caption(UsingPad?Label:FString::FromInt(I+1),X,Y,UsingPad && Label.Len()>1?14:23,Coal,true);
    }
}

void AYardHUD::LoadPreferences()
{
    GConfig->GetInt(OptionsSection,TEXT("Favorite0"),Favorite[0],GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection,TEXT("SavedMirror0"),SavedMirror[0],GGameUserSettingsIni);
    GConfig->GetInt(OptionsSection,TEXT("Favorite1"),Favorite[1],GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection,TEXT("SavedMirror1"),SavedMirror[1],GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection,TEXT("Score"),ShowScore,GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection,TEXT("Routes"),ShowRoutes,GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection,TEXT("Names"),ShowNames,GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection,TEXT("Back"),ShowBack,GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection,TEXT("Swap"),JumpLayout,GGameUserSettingsIni);
    for(int I=0;I<2;++I)
    {
        GConfig->GetInt(OptionsSection,I?TEXT("DefenseCamera"):TEXT("OffenseCamera"),CameraChoice[I],GGameUserSettingsIni);
        if(CameraChoice[I]<0 || CameraChoice[I]>=FieldViews::Count)CameraChoice[I]=FieldViews::Standard;
    }
    bool OldSwap=false;
    GConfig->GetBool(OptionsSection,TEXT("AltActionPad"),OldSwap,GGameUserSettingsIni);
    PadLayout=OldSwap?2:0;
    GConfig->GetInt(OptionsSection,TEXT("PadLayout"),PadLayout,GGameUserSettingsIni);
    PadLayout=FMath::Clamp(PadLayout,0,2);
    bool Valid=true;
    for(int I=0;I<3;++I)
    {
        GConfig->GetInt(OptionsSection,*FString::Printf(TEXT("ContextKey%d"),I),ContextKeys[I],GGameUserSettingsIni);
        Valid&=ContextKeys[I]>=0 && ContextKeys[I]<6;
        for(int J=0;J<I;++J)Valid&=ContextKeys[I]!=ContextKeys[J];
    }
    if(!Valid)for(int I=0;I<3;++I)ContextKeys[I]=I;
    MenuVolume=FMath::RoundToInt(MixState.master*10);
    if(!FParse::Param(FCommandLine::Get(),TEXT("SoundAudit")) &&
        !FCString::Strifind(FCommandLine::Get(),TEXT("MixMaster=")))
        GConfig->GetInt(OptionsSection,TEXT("Volume"),MenuVolume,GGameUserSettingsIni);
    MenuVolume=FMath::Clamp(MenuVolume,0,10);
    MixState.master=MenuVolume*.1f;
}

void AYardHUD::SavePreferences()
{
    GConfig->SetInt(OptionsSection,TEXT("Favorite0"),Favorite[0],GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection,TEXT("SavedMirror0"),SavedMirror[0],GGameUserSettingsIni);
    GConfig->SetInt(OptionsSection,TEXT("Favorite1"),Favorite[1],GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection,TEXT("SavedMirror1"),SavedMirror[1],GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection,TEXT("Score"),ShowScore,GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection,TEXT("Routes"),ShowRoutes,GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection,TEXT("Names"),ShowNames,GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection,TEXT("Back"),ShowBack,GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection,TEXT("Swap"),JumpLayout,GGameUserSettingsIni);
    for(int I=0;I<2;++I)
        GConfig->SetInt(OptionsSection,I?TEXT("DefenseCamera"):TEXT("OffenseCamera"),CameraChoice[I],GGameUserSettingsIni);
    GConfig->SetInt(OptionsSection,TEXT("PadLayout"),PadLayout,GGameUserSettingsIni);
    for(int I=0;I<3;++I)
        GConfig->SetInt(OptionsSection,*FString::Printf(TEXT("ContextKey%d"),I),ContextKeys[I],GGameUserSettingsIni);
    GConfig->SetInt(OptionsSection,TEXT("Volume"),MenuVolume,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

#include "FrontMenu.inl"

void AYardHUD::EnterOverlay(EOverlay Page,int Row)
{
    if(Page==EOverlay::Pause && FromHome)Page=EOverlay::Home;
    const bool Open=Page!=EOverlay::Off;
    if(Overlay==EOverlay::Settings || Overlay==EOverlay::Controls)SavePreferences();
    if(Page==EOverlay::Matchup)
    {
        PendingTeams[0]=Squads.brand(Choice[int(PlayCorner)]);PendingTeams[1]=Squads.brand(Choice[int(!PlayCorner)]);
        StartOnDefense=PlayCorner;
    }
    if(Open!=(Overlay!=EOverlay::Off))
    {
        SetMenu(Open || CallingPlay);
        if(CrowdLoop)CrowdLoop->SetPaused(Open);
        if(RoarLoop)RoarLoop->SetPaused(Open);
    }
    Overlay=Page;MenuRow=Row;MenuAge=0;
    ClearMenuInput();
    CueField(Open?TEXT("Page"):TEXT("Back"),.48f);
}

bool AYardHUD::HandlePause(float Dt)
{
    using Page=EOverlay;
    MenuAge+=Dt;
    auto Key=[this](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    const bool MenuKey=Key(EKeys::Escape) || Key(EKeys::Gamepad_Special_Right);
    if(Key(EKeys::Gamepad_FaceButton_Bottom) || Key(EKeys::Gamepad_Special_Right) ||
       Key(EKeys::Gamepad_FaceButton_Left) || Key(EKeys::Gamepad_FaceButton_Right) || Key(EKeys::Gamepad_FaceButton_Top) ||
       Key(EKeys::Gamepad_RightThumbstick) || Key(EKeys::Gamepad_RightShoulder) || Key(EKeys::Gamepad_LeftShoulder) ||
       Key(EKeys::Gamepad_RightTrigger) || PlayerOwner->IsInputKeyDown(EKeys::Gamepad_LeftTrigger) ||
       FMath::Abs(PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftX))>.2f ||
       FMath::Abs(PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY))>.2f)UsingPad=true;
    else if(Key(EKeys::SpaceBar) || Key(EKeys::One) || Key(EKeys::W) || Key(EKeys::Escape) ||
            Key(EKeys::Enter) || Key(EKeys::LeftMouseButton))UsingPad=false;
    if(Overlay==Page::Off)
    {
        if(!MenuKey)return false;
        EnterOverlay(Page::Pause);
        return true;
    }
    ClearMenuInput();
    if(Overlay>=Page::Home)return FrontInput();
    if(MenuKey || Key(EKeys::Gamepad_FaceButton_Right) || Key(EKeys::RightMouseButton))
    {
        if(Overlay==Page::Pause)EnterOverlay(Page::Off);
        else EnterOverlay(Page::Pause,Overlay==Page::Matchup?1:Overlay==Page::Settings?2:Overlay==Page::Controls?3:4);
        return true;
    }
    const int Rows=Overlay==Page::Pause?5:Overlay==Page::Settings?8:Overlay==Page::Controls?7:Overlay==Page::Matchup?5:Overlay==Page::Quit?2:1;
    bool Click=false;
    float MX=0,MY=0;
    if(PlayerOwner->GetMousePosition(MX,MY) && HudScale>0)
    {
        MX=(MX-LeftEdge)/HudScale; MY=(MY-TopEdge)/HudScale;
        const int Hover=FMath::FloorToInt((MY-RowTop)/RowHeight);
        if(MX>=RowLeft && MX<=RowLeft+RowWidth && Hover>=0 && Hover<Rows)
        {
            Click=Key(EKeys::LeftMouseButton);
            if(Click || (PointerX>=0 && (MX!=PointerX || MY!=PointerY)))MenuRow=Hover;
        }
        PointerX=MX;PointerY=MY;
    }
    const int Move=int(Key(EKeys::Down)||Key(EKeys::S)||Key(EKeys::Gamepad_DPad_Down))-
                   int(Key(EKeys::Up)||Key(EKeys::W)||Key(EKeys::Gamepad_DPad_Up));
    if(Move){MenuRow=(MenuRow+Rows+Move)%Rows;CueField(TEXT("Tick"),.4f);}
    int Change=int(Key(EKeys::Right)||Key(EKeys::D)||Key(EKeys::Gamepad_DPad_Right))-
               int(Key(EKeys::Left)||Key(EKeys::A)||Key(EKeys::Gamepad_DPad_Left));
    const bool Select=Click || Key(EKeys::Enter) || Key(EKeys::SpaceBar) || Key(EKeys::Gamepad_FaceButton_Bottom);
    if(!Change && !Select)return true;
    if(!Change)Change=Click && MX>RowLeft+270 && MX<RowLeft+400?-1:1;
    if(Overlay==Page::Pause && Select)
    {
        static const Page Pages[]={Page::Off,Page::Matchup,Page::Settings,Page::Controls,Page::Quit};
        if(MenuRow==1 && GameFlow)OpenHome();else EnterOverlay(Pages[MenuRow]);
    }
    else if(Overlay==Page::Settings)
    {
        if(MenuRow==7){if(Select)EnterOverlay(Page::Pause,2);return true;}
        if(MenuRow==5 || MenuRow==6){CycleFieldView(MenuRow-5,Change);return true;}
        if(MenuRow==0)
        {
            if(Click && MX>RowLeft+288)
                MenuVolume=FMath::Clamp(FMath::RoundToInt((MX-RowLeft-312)/17),0,10);
            else MenuVolume=FMath::Clamp(MenuVolume+Change,0,10);
            MixState.master=MenuVolume*.1f;
        }
        else
        {
            bool* Toggles[]={&ShowScore,&ShowRoutes,&ShowNames,&ShowBack};
            bool& Value=*Toggles[MenuRow-1]; Value=!Value;
        }
        CueField(TEXT("Choose"),.45f);
    }
    else if(Overlay==Page::Matchup)
    {
        if(MenuRow<2)
        {
            int& Club=PendingTeams[MenuRow];
            Club=(Club+Change+Yard::ClubCount)%Yard::ClubCount;
        }
        else if(MenuRow==2)return true;
        else if(Select && MenuRow==3)
        {
            Downs={};
            StartOnDefense=FMath::RandBool();
            PendingSquads.reset(PendingTeams[0],PendingTeams[1],false);
            Squads=PendingSquads;Squads.active=true;
            Choice[0]=Squads.clubs[int(StartOnDefense)];Choice[1]=Squads.clubs[int(!StartOnDefense)];
            PlayCorner=StartOnDefense;CoverageMode=1;TwoDeep=true;Linebacker=false;UserCorner=9;
            ResetMatch(); PassReset(false); EnterOverlay(Page::Off);
            if(GameFlow)StartFixture();
        }
        else if(Select)EnterOverlay(Page::Pause,1);
    }
    else if(Overlay==Page::Quit && Select)
    {
        if(MenuRow==0)EnterOverlay(Page::Pause,4);
        else FPlatformMisc::RequestExit(false);
    }
    else if(Overlay==Page::Controls && (MenuRow<5 || Select))AdjustControl(Change);
    return true;
}

void AYardHUD::DrawOverlay()
{
    using Page=EOverlay;
    if(Overlay>=Page::Home){DrawFront();return;}
    const bool Settings=Overlay==Page::Settings, Match=Overlay==Page::Matchup;
    const bool Guide=Overlay==Page::Controls, Quit=Overlay==Page::Quit;
    const float Reveal=FMath::SmoothStep(0.f,.13f,MenuAge);
    Panel(-2400,-1600,6400,4100,FLinearColor(.001f,.003f,.008f,.64f));
    Slab(-2230,-180,2880,1260,155,Coal);
    Slab(670,-180,5,1260,155,Volt);
    for(int K=0;K<3;++K)Slab(82+K*17,63,11,30,12,Volt);
    Caption(TEXT("RUSHYARD"),152,78,26,Paper,true,false);
    Caption(Backfield.eight?TEXT("8 V 8     /     NARROW"):TEXT("7 V 7     /     STANDARD"),395,79,16,Dim,true,false);
    const TCHAR* Heading=Match?TEXT("NEW GAME"):Settings?TEXT("SETTINGS"):Guide?TEXT("CONTROLS"):Quit?TEXT("QUIT GAME?"):TEXT("PAUSED");
    Caption(Heading,80,193,87,Paper,true,false);
    auto Row=[&](int N,const FString& Label,const FString& Value=FString(),bool Volume=false)
    {
        const bool Hot=MenuRow==N;
        const auto Tone=Hot?Coal:Paper;
        const float Y=RowTop+N*RowHeight;
        const float X=RowLeft+(Hot?7:0)-10*(1-Reveal);
        if(Hot)Slab(X-9,Y+2,RowWidth-10,57,10,Volt);
        else Panel(X,Y+62,RowWidth,1,Ink(TEXT("253140")));
        Caption(Label,X+15,Y+30,Settings?22:25,Tone,true,false);
        if(Volume)
        {
            for(int I=0;I<10;++I)Slab(X+307+17*I,Y+22,13,19,4,I<MenuVolume?Tone:FLinearColor(.15,.19,.19,.5));
            Caption(FString::FromInt(MenuVolume*10),X+512,Y+31,20,Tone,true);
        }
        else if(!Value.IsEmpty())
        {
            Caption(TEXT("<"),X+311,Y+30,22,Tone,true);
            Caption(Value,X+414,Y+31,20,Tone,true);
            Caption(TEXT(">"),X+517,Y+30,22,Tone,true);
        }
        else if(Hot)
        {
            Stroke(X+510,Y+23,X+518,Y+31,Coal,3);
            Stroke(X+518,Y+31,X+510,Y+39,Coal,3);
        }
    };
    if(Settings)
    {
        auto State=[](bool Value){return Value?TEXT("ON"):TEXT("OFF");};
        Row(0,TEXT("MASTER VOLUME"),TEXT(""),true);
        Row(1,TEXT("SCORE STRIP"),State(ShowScore));
        Row(2,TEXT("ROUTE LINES"),State(ShowRoutes));
        Row(3,TEXT("PLAYER NAMES"),State(ShowNames));
        Row(4,TEXT("BACK MARKER IN PRACTICE"),State(ShowBack));
        Row(5,TEXT("OFFENSE CAMERA"),FieldViews::Views[CameraChoice[0]].Name);
        Row(6,TEXT("DEFENSE CAMERA"),FieldViews::Views[CameraChoice[1]].Name);
        Row(7,TEXT("BACK"));
    }
    else if(Match)
    {
        Row(0,TEXT("YOUR TEAM"),City[PendingTeams[0]]);
        Row(1,TEXT("OPPONENT"),City[PendingTeams[1]]);
        Row(2,TEXT("OPENING KICKOFF"),TEXT("COIN TOSS"));
        Row(3,TEXT("START NEW GAME"));
        Row(4,TEXT("CANCEL"));
        Caption(TEXT("Starting a new game resets the score."),87,667,22,Dim,false,false);
    }
    else if(Quit)
    {
        Row(0,TEXT("CANCEL"));Row(1,TEXT("QUIT TO DESKTOP"));
        Caption(TEXT("Exit Rushyard?"),87,468,22,Dim,false,false);
    }
    else if(Guide)
    {
        static const TCHAR* BindLabels[]={TEXT("F"),TEXT("G"),TEXT("LEFT CTRL"),TEXT("Z"),TEXT("U"),TEXT("MIDDLE CLICK")};
        Row(0,TEXT("THROW AWAY / SWAT"),BindLabels[ContextKeys[0]]);
        Row(1,TEXT("ATTEMPT PICK"),BindLabels[ContextKeys[1]]);
        Row(2,TEXT("PROTECT BALL"),BindLabels[ContextKeys[2]]);
        Row(3,TEXT("PAD LAYOUT"),PadLayout==0?TEXT("FOOTBALL"):SwapPad()?TEXT("CLASSIC B"):TEXT("CLASSIC"));
        Row(4,TEXT("SPACE BAR"),JumpLayout?TEXT("HURDLE"):TEXT("SPIN"));
        Row(5,TEXT("RESTORE DEFAULTS"));
        Row(6,TEXT("BACK"));
        Caption(FootballPad()?TEXT("Left / right to change. LB + receiver throws high."):TEXT("Left / right to remap. Swat also breaks a block."),88,776,19,Volt,false,false);
    }
    else
    {
        Row(0,TEXT("RESUME")); Row(1,TEXT("NEW GAME")); Row(2,TEXT("SETTINGS"));
        Row(3,TEXT("CONTROLS")); Row(4,TEXT("QUIT GAME"));
    }
    Caption(UsingPad?TEXT("D-PAD    Navigate       A    Select       B    Back"):TEXT("ARROWS    Navigate       ENTER    Select       ESC    Back"),88,837,18,Dim,false,false);
    if(Guide)
    {
        Slab(784,85,726,731,45,Coal);
        Caption(TEXT("ON THE FIELD"),879,152,34,Volt,true,false);
        Caption(TEXT("KEYS"),1164,156,16,Dim,true,false);
        Caption(TEXT("GAMEPAD"),1351,156,16,Dim,true,false);
        auto Binding=[&](int I,const TCHAR* Action,const TCHAR* Keys,const TCHAR* Pad)
        {
            const float Y=209+I*34;
            Panel(867,Y-17,593,1,Ink(TEXT("2A3645")));
            Caption(Action,877,Y,18,Paper,true,false);
            Caption(Keys,1164,Y,18,White,false,false);
            Caption(Pad,1351,Y,18,White,false,false);
        };
        if(FootballPad())
        {
            Binding(0,TEXT("MOVE / SPRINT"),TEXT("WASD"),TEXT("LS / RT"));
            Binding(1,TEXT("SNAP / AUDIBLE"),TEXT("Space / N"),TEXT("A / X"));
            Binding(2,TEXT("PASS   WR1 / WR2 / BACK"),TEXT("1 / 2 / 3"),TEXT("X / B / Y"));
            Binding(3,TEXT("HANDOFF / THROW AWAY"),TEXT("H / Action"),TEXT("A / RS click"));
            Binding(4,TEXT("STRIDE / GATHER / JUMP"),TEXT("Automatic"),TEXT("X / A / Y"));
            Binding(5,TEXT("DIVE FOR PASS / SWITCH"),TEXT("Click / Tab"),TEXT("RB / B"));
            Binding(6,TEXT("DIVE / SPIN / HURDLE"),JumpLayout?TEXT("LMB / RMB / Space"):TEXT("LMB / Space / RMB"),TEXT("X / B / Y"));
            Binding(7,TEXT("JUKE / STEP BACK"),TEXT("Q / E / X"),TEXT("RS sides / down"));
            Binding(8,TEXT("TRUCK / STIFF ARM"),TEXT("-"),TEXT("RS up / A"));
            Binding(9,TEXT("PROTECT / FLOURISH"),TEXT("Guard / L"),TEXT("RB / LB"));
            Binding(10,TEXT("SWAT / INTERCEPT"),TEXT("Action / Pick"),TEXT("X / Y"));
            Binding(11,TEXT("WRAP / HIT STICK"),TEXT("Contact / Click"),TEXT("Hold A / X"));
            Binding(12,TEXT("HIT / LOW DIVE"),TEXT("-"),TEXT("RS up / down"));
            Binding(13,TEXT("SHED BLOCK / STRIP"),TEXT("Action / -"),TEXT("LB / RB"));
            Binding(14,TEXT("LOOK DURING RUN"),TEXT("Mouse"),TEXT("LT + RS"));
            Binding(15,TEXT("PUNT / FIELD GOAL"),TEXT("P / K"),TEXT("LT / RS click"));
            Binding(16,TEXT("KICK / FAIR CATCH"),TEXT("Space / F"),TEXT("A / Y"));
            return;
        }
        Binding(0,TEXT("MOVE"),TEXT("WASD"),TEXT("Left stick"));
        Binding(1,TEXT("SNAP / NEXT PLAY"),TEXT("Space"),TEXT("A"));
        Binding(2,TEXT("PASS TO RECEIVERS"),TEXT("1 / 2 / 3"),TEXT("X / LT+X / LT+Y"));
        Binding(3,TEXT("PASS TO BACK"),TEXT("4"),TEXT("LT+B"));
        Binding(4,TEXT("HANDOFF"),TEXT("H"),TEXT("RT"));
        Binding(5,TEXT("CATCH"),TEXT("Automatic"),TEXT("Automatic"));
        Binding(6,TEXT("DIVE"),TEXT("Left click"),TEXT("RB"));
        Binding(7,TEXT("SPIN"),JumpLayout?TEXT("Right click"):TEXT("Space"),TEXT("Y"));
        Binding(8,TEXT("HURDLE"),JumpLayout?TEXT("Space"):TEXT("Right click"),TEXT("D-pad up"));
        Binding(9,TEXT("JUKE"),TEXT("Shift + A / S / D"),TEXT("D-pad"));
        Binding(10,TEXT("SWITCH TO NEAREST"),TEXT("Tab"),TEXT("Right stick"));
        Binding(11,TEXT("MOTION / SHADE"),TEXT("M"),TEXT("D-pad left"));
        Binding(12,TEXT("ADD BLITZ"),TEXT("B"),TEXT("D-pad right"));
        Binding(13,TEXT("ACTION / PICK / GUARD"),TEXT("See left"),SwapPad()?TEXT("B / RT / LT"):TEXT("LB / RT / LT"));
        Binding(14,TEXT("FLOURISH"),TEXT("L"),SwapPad()?TEXT("LB"):TEXT("B"));
        Binding(15,TEXT("PUNT / FIELD GOAL"),TEXT("P / K"),TEXT("LT / RS"));
        Binding(16,TEXT("KICK / FAIR CATCH"),TEXT("Space / F"),TEXT("A / Y"));
        return;
    }
    if(FromHome)
    {
        Caption(TEXT("RUSHYARD"),1100,401,132,Paper,true);
        Caption(Backfield.eight?TEXT("8 V 8     /     NARROW FIELD"):TEXT("7 V 7     /     STANDARD FIELD"),1100,522,28,Volt,true);
        return;
    }
    const int First=Match?PendingTeams[0]:Choice[0],Second=Match?PendingTeams[1]:Choice[1];
    Caption(Match?TEXT("MATCHUP"):TEXT("GAME STATUS"),872,220,20,Volt,true,false);
    Caption(TEXT("AFD   /   16 CLUBS"),1398,220,18,Paper,true);
    Panel(871,248,599,2,Paper);
    for(int K=0;K<2;++K)
    {
        const int Club=K?Second:First;
        const float X=851-18*K+20*(1-Reveal), Y=269+K*150;
        Slab(X,Y,603,139,18,ClubInk[Squads.brand(Club)]);
        for(int I=0;I<3;++I)Slab(X+19+29*I,Y,14,139,18,ClubInk[Squads.brand(Club)]*.60f);
        Crest(Club,X+98,Y+70,130);
        Caption(City[Squads.brand(Club)],X+198,Y+39,20,Paper,true,false);
        const TCHAR* Short=FCString::Strlen(Nick[Squads.brand(Club)])>20?ID3[Squads.brand(Club)]:Nick[Squads.brand(Club)];
        if(Squads.brand(Club)==14)VegasName(X+196,Y+91,46);
        else Caption(Short,X+196,Y+91,FMath::Min(46.f,564.f/FCString::Strlen(Short)),White,true,false);
        if(Match) Caption((StartOnDefense==bool(K))?TEXT("YOU"):TEXT("CPU"),X+542,Y+71,25,Paper,true);
        else Caption(FString::FromInt(Downs.points[Club]),X+542,Y+70,61,Paper,true);
    }
    Slab(815,569,603,76,10,Coal);
    const bool Defense=Match?StartOnDefense:PlayCorner;
    Caption(Defense?TEXT("DEFENSE"):TEXT("OFFENSE"),854,606,23,Volt,true,false);
    Caption(Match ? TEXT("1ST & 10    /    OWN 20") :
        Defense?FString(TEXT("COVERAGE")) :
        FString::Printf(TEXT("%s     /     %s"),Routes[Practice.pattern],Practice.side>0?TEXT("RIGHT"):TEXT("LEFT")),
        1242,606,21,Paper,true);
}
