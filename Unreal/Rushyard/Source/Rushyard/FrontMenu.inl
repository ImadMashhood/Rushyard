// Keep the entire new match provisional until both units are confirmed.
void AYardHUD::OpenHome()
{
    ReadRoster();
    FromHome=true;EditingRole=-1;LocalDraft={};DraftCue=-1;
    CanResume=Training.active() || (MatchClock.enabled && MatchClock.screen!=Yard::MatchRules::Final);
    StartOnDefense=MatchClock.enabled?OpeningDefense:PlayCorner;
    const int HomeClub=MatchClock.enabled?LocalClub:Choice[int(PlayCorner)];
    LocalSide=0;
    PendingTeams[0]=Squads.brand(HomeClub);
    PendingTeams[1]=Squads.brand(Choice[Choice[0]==HomeClub?1:0]);
    EnterOverlay(EOverlay::Home);
}

void AYardHUD::BeginCoinToss()
{
    StartOnDefense=FMath::RandBool();
    EnterOverlay(EOverlay::CoinToss);
}

void AYardHUD::StartSelectedGame()
{
    Training={};
    Squads=PendingSquads;Squads.active=true;
    FromHome=false;PackageIndex=0;
    Choice[0]=Squads.clubs[int(StartOnDefense)];
    Choice[1]=Squads.clubs[int(!StartOnDefense)];
    PlayCorner=StartOnDefense;CoverageMode=1;TwoDeep=true;Linebacker=false;UserCorner=9;
    CallingPlay=false;BreakTime=0;Practice.ended=false;
    EnterOverlay(EOverlay::Off);
    StartFixture();
}

bool AYardHUD::FrontInput()
{
    using Page=EOverlay;
    auto Key=[this](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    const bool Home=Overlay==Page::Home,Teams=Overlay==Page::Teams,Draft=Overlay==Page::Draft;
    const int Unit=Overlay==Page::StopUnit;
    const bool Picking=EditingRole>=0;
    const bool IsLineupPage=Overlay==Page::AttackUnit || Overlay==Page::StopUnit;
    if(Overlay==Page::CoinToss)
    {
        if(MenuAge>=1.85f)StartSelectedGame();
        return true;
    }
    if(Draft)
    {
        if(Key(EKeys::Escape)||Key(EKeys::Gamepad_FaceButton_Right))
        {
            EnterOverlay(Page::Home,1);
            return true;
        }
        LocalDraft.advance(GetWorld()->GetDeltaSeconds());
        if(LocalDraft.Phase==Yard::DraftFlow::Picking)
        {
            const int Seat=LocalDraft.turn();
            const int Id=Seat==0?DraftInput(PendingSquads):LocalDraft.Age>=.65f?PendingSquads.draftCpu(Seat):-1;
            if(PendingSquads.draftPlayer(Seat,Id))LocalDraft.picked(Id);
        }
        DraftAudio(LocalDraft);
        if(LocalDraft.Phase==Yard::DraftFlow::Lineups)EnterOverlay(Page::AttackUnit);
        return true;
    }
    const bool Drills=Overlay==Page::Drills;
    const int Count=Home?7:Drills?4:Teams?3:Picking?10:Backfield.eight?9:8;
    const float Top=Home?313:Drills?299:244,Height=Home?68:Drills?108:55;
    if(Key(EKeys::Gamepad_DPad_Down)||Key(EKeys::Gamepad_LeftStick_Down)||Key(EKeys::Gamepad_RightStick_Down)||Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_LeftStick_Up)||Key(EKeys::Gamepad_RightStick_Up)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_LeftStick_Left)||Key(EKeys::Gamepad_RightStick_Left)||Key(EKeys::Gamepad_DPad_Right)||Key(EKeys::Gamepad_LeftStick_Right)||Key(EKeys::Gamepad_RightStick_Right))UsingPad=true;
    if(Key(EKeys::Escape)||Key(EKeys::Gamepad_FaceButton_Right)||Key(EKeys::RightMouseButton))
    {
        if(Picking){MenuRow=EditingRole;EditingRole=-1;CueField(TEXT("Back"),.5f);}
        else if(Home)
        {
            if(CanResume){FromHome=false;EnterOverlay(Page::Pause,0);}
            else EnterOverlay(Page::Quit);
        }
        else if(Drills)EnterOverlay(Page::Home,2);
        else if(Teams || DraftMode)EnterOverlay(Page::Home,int(DraftMode));
        else EnterOverlay(Page::Teams,LocalSide);
        return true;
    }
    if(IsLineupPage)
    {
        if(LineupInput(Unit))BeginCoinToss();
        return true;
    }
    const bool LeftClick=Key(EKeys::LeftMouseButton);
    bool Click=false;
    float MX=0,MY=0;
    if(PlayerOwner->GetMousePosition(MX,MY) && HudScale>0)
    {
        MX=(MX-LeftEdge)/HudScale;MY=(MY-TopEdge)/HudScale;
        const int Hover=Teams?(MY<176 || MY>790?-1:MY<665?int(MX<800):2):FMath::FloorToInt((MY-Top)/Height);
        if(MX>=75 && MX<=(Home?640:Teams?1525:Drills?825:986) && Hover>=0 && Hover<Count)
        {
            Click=LeftClick;
            if(Click || (PointerX>=0 && (MX!=PointerX || MY!=PointerY)))MenuRow=Hover;
        }
        PointerX=MX;PointerY=MY;
    }
    if(Teams)
    {
        const bool Away=Key(EKeys::Gamepad_LeftTrigger)||Key(EKeys::Q);
        const bool HomeSide=Key(EKeys::Gamepad_RightTrigger)||Key(EKeys::E);
        if(Away || HomeSide || (Click && MenuRow<2))
        {
            if(Away || HomeSide)MenuRow=int(Away);
            LocalSide=MenuRow;
            CueField(TEXT("Tick"),.4f);
        }
        if(!Click)MenuRow=LocalSide;
    }
    const int Move=Teams?0:int(Key(EKeys::Down)||Key(EKeys::S)||Key(EKeys::Gamepad_DPad_Down)||Key(EKeys::Gamepad_LeftStick_Down)||Key(EKeys::Gamepad_RightStick_Down))-
        int(Key(EKeys::Up)||Key(EKeys::W)||Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_LeftStick_Up)||Key(EKeys::Gamepad_RightStick_Up));
    if(Move){MenuRow=(MenuRow+Move+Count)%Count;CueField(TEXT("Tick"),.4f);}
    int Change=int(Key(EKeys::Right)||Key(EKeys::D)||Key(EKeys::Gamepad_DPad_Right)||Key(EKeys::Gamepad_LeftStick_Right)||Key(EKeys::Gamepad_RightStick_Right)||Key(EKeys::Gamepad_RightShoulder))-
        int(Key(EKeys::Left)||Key(EKeys::A)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_LeftStick_Left)||Key(EKeys::Gamepad_RightStick_Left)||Key(EKeys::Gamepad_LeftShoulder));
    const bool Select=Click || Key(EKeys::Enter)||Key(EKeys::SpaceBar)||Key(EKeys::Gamepad_FaceButton_Bottom);
    if(Teams && MenuRow<2 && (Key(EKeys::R) || Key(EKeys::Gamepad_FaceButton_Left)))
    {
        int& Club=PendingTeams[MenuRow];
        Club=(Club+FMath::RandRange(1,Yard::ClubCount-1))%Yard::ClubCount;
        CueField(TEXT("Tick"),.5f);return true;
    }
    if(!Select && !Change)return true;
    if(Drills)
    {
        if(!MenuRow && Click && MX>388)DrillDefense=!DrillDefense;
        else if(MenuRow<2 && Select)
            StartTraining(MenuRow?Yard::TrainingSet::Pass:DrillDefense?Yard::TrainingSet::Stop:Yard::TrainingSet::Run);
        else if(!MenuRow && Change)DrillDefense=!DrillDefense;
        else if(MenuRow>=2)
        {
            int& Club=PendingTeams[MenuRow-2];
            Club=(Club+(Change?Change:MX<580?-1:1)+Yard::ClubCount)%Yard::ClubCount;
        }
        CueField(TEXT("Tick"),.45f);
        return true;
    }
    if(Home && Select)
    {
        if(MenuRow==1)
        {
            DraftMode=true;LocalSide=0;
            PendingTeams[0]=FMath::RandRange(0,Yard::ClubCount-1);
            PendingTeams[1]=(PendingTeams[0]+FMath::RandRange(1,Yard::ClubCount-1))%Yard::ClubCount;
            LocalDraft.begin(int(FMath::RandBool()),FGuid::NewGuid().A);
            PendingSquads.reset(PendingTeams[0],PendingTeams[1],true,LocalDraft.Seed);
            PoolPage=0;DraftCue=-1;DraftAudio(LocalDraft);
            EnterOverlay(Page::Draft);
        }
        else if(!MenuRow){DraftMode=false;EnterOverlay(Page::Teams);}
        else if(MenuRow==3){MatchNet.State=FMatchLink::Menu;MatchNet.Row=0;CueField(TEXT("Choose"),.5f);}
        else EnterOverlay(MenuRow==2?Page::Drills:MenuRow==4?Page::Settings:MenuRow==5?Page::Controls:Page::Quit);
    }
    else if(Teams)
    {
        if(MenuRow<2 && (Click || !Select))
        {
            if(!Change)Change=Click && MX<(MenuRow==0?1175:425)?-1:1;
            int& Club=PendingTeams[MenuRow];
            Club=(Club+Change+Yard::ClubCount)%Yard::ClubCount;
            CueField(TEXT("Tick"),.5f);
        }
        else if(Select)
        {
            PendingSquads.reset(PendingTeams[LocalSide],PendingTeams[1-LocalSide],false);
            EnterOverlay(Page::AttackUnit);
        }
    }
    return true;
}

namespace
{
const FVector2D Formation[2][8]={
    {{501,379},{88,238},{915,238},{501,238},{301,379},{301,238},{701,238},{501,483}},
    {{88,238},{915,238},{308,351},{680,351},{386,464},{394,238},{596,238},{588,464}}};
constexpr float PositionWidth=168,PositionHeight=95;
const FVector2D LineupFinish(1145,454);
}

bool AYardHUD::LineupInput(int Unit)
{
    const int Count=Backfield.eight?8:7;
    const bool Picking=EditingRole>=0;
    auto Key=[this](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    const int H=int(Key(EKeys::Right)||Key(EKeys::D)||Key(EKeys::Gamepad_DPad_Right)||Key(EKeys::Gamepad_LeftStick_Right)||Key(EKeys::Gamepad_RightStick_Right))-
        int(Key(EKeys::Left)||Key(EKeys::A)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_LeftStick_Left)||Key(EKeys::Gamepad_RightStick_Left));
    const int V=int(Key(EKeys::Down)||Key(EKeys::S)||Key(EKeys::Gamepad_DPad_Down)||Key(EKeys::Gamepad_LeftStick_Down)||Key(EKeys::Gamepad_RightStick_Down))-
        int(Key(EKeys::Up)||Key(EKeys::W)||Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_LeftStick_Up)||Key(EKeys::Gamepad_RightStick_Up));
    const bool Back=Key(EKeys::Escape)||Key(EKeys::Gamepad_FaceButton_Right)||Key(EKeys::RightMouseButton);
    const bool Offense=Key(EKeys::Gamepad_LeftTrigger)||Key(EKeys::Q);
    const bool Defense=Key(EKeys::Gamepad_RightTrigger)||Key(EKeys::E);
    auto SwitchUnit=[&](int Next)
    {
        if(Unit==Next)return;
        MenuRow=Picking?EditingRole:MenuRow;
        EditingRole=-1;
        if(OnlineLineupUnit>=0)OnlineLineupUnit=Next;
        else Overlay=Next?EOverlay::StopUnit:EOverlay::AttackUnit;
        CueField(TEXT("Page"),.5f);
    };
    if(Offense || Defense){SwitchUnit(int(Defense));return false;}
    if(Back && Picking)
    {
        MenuRow=EditingRole;EditingRole=-1;
        CueField(TEXT("Back"),.5f);
        return false;
    }

    int Hit=-1;
    float X=0,Y=0;
    if(PlayerOwner->GetMousePosition(X,Y) && HudScale>0)
    {
        X=(X-LeftEdge)/HudScale;Y=(Y-TopEdge)/HudScale;
        if(Key(EKeys::LeftMouseButton) && Y>=94 && Y<168 && X>=78 && X<1100)
        {
            SwitchUnit(int(X>=588));return false;
        }
        if(Picking && X>=78 && X<1528 && Y>=595 && Y<795)
            Hit=int((X-78)/145);
        else if(!Picking)
        {
            for(int I=0;I<Count;++I)
            {
                const auto At=Formation[Unit][I];
                if(X>=At.X && X<At.X+PositionWidth && Y>=At.Y && Y<At.Y+PositionHeight)Hit=I;
            }
            if(X>=LineupFinish.X && X<1528 && Y>=LineupFinish.Y && Y<527)Hit=Count;
        }
        if(Hit>=0 && ((PointerX>=0 && (X!=PointerX || Y!=PointerY)) || Key(EKeys::LeftMouseButton)))
            MenuRow=Hit;
        PointerX=X;PointerY=Y;
    }
    if(H || V)
    {
        if(Picking)MenuRow=(MenuRow+10+(H?H:V))%10;
        else
        {
            auto Center=[&](int I){
                return I==Count?LineupFinish+FVector2D(191,36):Formation[Unit][I]+FVector2D(84,47);
            };
            const auto Origin=Center(MenuRow);
            double Best=1.e10;
            int Next=MenuRow;
            for(int I=0;I<=Count;++I)
            {
                const auto Delta=Center(I)-Origin;
                const double Along=H?H*Delta.X:V*Delta.Y,Cross=H?Delta.Y:Delta.X;
                if(Along<=20)continue;
                const double Cost=Along+2.5*FMath::Abs(Cross);
                if(Cost<Best){Best=Cost;Next=I;}
            }
            MenuRow=Next;
        }
        CueField(TEXT("Tick"),.4f);
    }
    const bool Select=(Hit>=0 && Key(EKeys::LeftMouseButton))||Key(EKeys::Enter)||
        Key(EKeys::SpaceBar)||Key(EKeys::Gamepad_FaceButton_Bottom);
    if(!Select)return false;
    if(Picking)
    {
        PendingSquads.assign(Unit,EditingRole,MenuRow);
        MenuRow=EditingRole;EditingRole=-1;
        CueField(TEXT("Lock"),.55f);
    }
    else if(MenuRow==Count)return true;
    else
    {
        EditingRole=MenuRow;MenuRow=PendingSquads.starter[0][Unit][EditingRole];
        CueField(TEXT("Choose"),.45f);
    }
    return false;
}

void AYardHUD::DrawLineup(int Unit,bool Online)
{
    const int Count=Backfield.eight?8:7;
    const bool Picking=EditingRole>=0;
    const int Club=PendingSquads.clubs[0];
    const int SelectedRole=Picking?EditingRole:FMath::Min(MenuRow,Count-1);
    const int SelectedPlayer=Picking?MenuRow:PendingSquads.starter[0][Unit][SelectedRole];
    const auto Muted=Ink(TEXT("213040"));
    const TCHAR* ShortRoles[2][8]={
        {TEXT("QB"),TEXT("WR"),TEXT("WR"),TEXT("C"),TEXT("RB"),TEXT("LG"),TEXT("RG"),TEXT("FB")},
        {TEXT("CB 1"),TEXT("CB 2"),TEXT("OLB"),TEXT("MLB"),TEXT("S"),TEXT("LDT"),TEXT("RDT"),TEXT("FS")}};
    for(int Tab=0;Tab<2;++Tab)
    {
        const float Left=78+Tab*510;
        Slab(Left,94,502,74,10,Tab==Unit?Volt:Muted);
        const TCHAR* Text=UsingPad && YardSony::Active()?(Tab?TEXT("SET DEFENSE  >  R2"):TEXT("L2  <  SET OFFENSE")):
            UsingPad?(Tab?TEXT("SET DEFENSE  >  RT"):TEXT("LT  <  SET OFFENSE")):
            (Tab?TEXT("SET DEFENSE  >  E"):TEXT("Q  <  SET OFFENSE"));
        Caption(Text,Left+251,131,34,Tab==Unit?Coal:Paper,true);
    }
    Caption(City[Club],1518,139,25,Volt,true,true);
    Caption(TEXT("FORMATION"),78,184,19,Dim,true,false);
    Panel(78,216,1022,362,Ink(TEXT("132C2A")));
    for(int Y=233;Y<578;Y+=55)Panel(90,Y,993,1,Ink(TEXT("35504A")));
    Panel(564,216,1,362,Ink(TEXT("35504A")));
    for(int R=0;R<Count;++R)
    {
        const float X=Formation[Unit][R].X,Y=Formation[Unit][R].Y;
        const bool Hot=SelectedRole==R && (Picking || MenuRow!=Count);
        const int Id=PendingSquads.pool[0][PendingSquads.starter[0][Unit][R]];
        const FString Name=RosterName(Id).ToUpper();
        Slab(X,Y,PositionWidth,PositionHeight,7,Hot?Volt:Muted);
        const auto Color=Hot?Coal:Paper;
        Caption(ShortRoles[Unit][R],X+13,Y+23,29,Color,true,false);
        Caption(Name,X+13,Y+66,FMath::Clamp(228.f/FMath::Max(1,Name.Len()),10.f,19.f),Color,true,false);
    }
    const int Id=PendingSquads.pool[0][SelectedPlayer];
    const auto& Player=Yard::Players[Id/10][Id%10];
    Slab(1145,205,383,226,18,Coal);
    if(!DrawPortrait(Id,1220,335,139))Crest(Id/10,1220,300,109);
    const FString PlayerName=RosterName(Id).ToUpper();
    Caption(FString::Printf(TEXT("#%02d   %s"),Player.jersey,UTF8_TO_TCHAR(Yard::NativePosition[Id])),
        1297,268,20,Volt,true,false);
    Caption(PlayerName,1297,309,FMath::Clamp(310.f/FMath::Max(1,PlayerName.Len()),13.f,24.f),White,true,false);
    Caption(FString::Printf(TEXT("SPEED %d   POWER %d"),FMath::RoundToInt(Player.pace*100),
        FMath::RoundToInt(Player.power*100)),1297,350,17,Paper,true,false);
    const bool Ready=!Picking && MenuRow==Count;
    Slab(1145,454,383,73,10,Ready?Volt:Muted);
    Caption(Online?TEXT("READY UP"):TEXT("READY FOR KICKOFF"),
        1336,491,25,Ready?Coal:Paper,true);
    const FString RosterTitle=Picking?FString(TEXT("CHOOSE A PLAYER FOR "))+UTF8_TO_TCHAR(Yard::MatchSquads::Roles[Unit][EditingRole]):
        FString(TEXT("YOUR ROSTER"));
    Caption(RosterTitle,78,564,24,Picking?Volt:Paper,true,false);
    for(int I=0;I<10;++I)
    {
        const float X=78+I*145;
        const int PlayerId=PendingSquads.pool[0][I];
        const auto& Entry=Yard::Players[PlayerId/10][PlayerId%10];
        const bool Hot=Picking && I==MenuRow;
        const bool Starter=I==PendingSquads.starter[0][Unit][SelectedRole];
        const auto Color=Hot?Coal:Paper;
        Slab(X,595,137,194,9,Hot?Volt:Muted);
        if(!DrawPortrait(PlayerId,X+68.5f,673,95))Crest(PlayerId/10,X+68.5f,660,65);
        const FString Name=RosterName(PlayerId).ToUpper();
        Caption(FString::Printf(TEXT("#%02d   %s"),Entry.jersey,UTF8_TO_TCHAR(Yard::NativePosition[PlayerId])),
            X+68.5f,714,16,Color,true);
        Caption(Name,X+68.5f,742,FMath::Clamp(215.f/FMath::Max(1,Name.Len()),11.f,17.f),Color,true);
        if(Starter)Caption(TEXT("CURRENT"),X+68.5f,769,13,Hot?Coal:Volt,true);
    }
    if(UsingPad && YardSony::Active())
        Caption(Picking?TEXT("LS / RS   Browse roster      CROSS   Assign      CIRCLE   Cancel"):
            TEXT("LS / RS   Pick position      CROSS   Select      CIRCLE   Back"),78,851,20,Paper,false,false);
    else Caption(Picking?(UsingPad?TEXT("LS / RS   Browse roster      A   Assign      B   Cancel"):
        TEXT("LEFT / RIGHT   Browse roster      ENTER   Assign      ESC   Cancel")):
        (UsingPad?TEXT("LS / RS   Pick position      A   Select      B   Back"):
        TEXT("ARROWS   Pick position      ENTER   Select      ESC   Back")),78,851,20,Paper,false,false);
}

void AYardHUD::DrawDraftCoin(int Winner,bool Tails,float Age,bool Draft)
{
    const float Flight=FMath::Clamp(Age/1.2f,0.f,1.f);
    const float Spin=Flight*(Tails?7.f:8.f)*PI;
    const float Face=FMath::Cos(Spin);
    const float Width=111.f,Height=Width*FMath::Max(.06f,FMath::Abs(Face));
    const float Y=439.f-211.f*4.f*Flight*(1.f-Flight);
    auto Oval=[&](float Offset,float Scale,FLinearColor Color)
    {
        Canvas->K2_DrawPolygon(nullptr,{LeftEdge+800*HudScale,TopEdge+(Y+Offset)*HudScale},
            FVector2D(Width,Height)*HudScale*Scale,64,Color);
    };
    Caption(Draft?TEXT("DRAFT ORDER"):TEXT("OPENING KICKOFF"),800,144,72,White,true);
    Oval(10,1.f,Ink(TEXT("8C5018")));
    Oval(4,1.f,Ink(TEXT("BD7926")));
    Oval(0,1.f,Ink(TEXT("F7C967")));
    Oval(0,.89f,Ink(TEXT("9D581F")));
    Oval(0,.83f,Ink(TEXT("E2AB45")));
    Oval(0,.68f,Ink(TEXT("F7CC71")));
    for(int I=0;I<26;++I)
    {
        const float Angle=2.f*PI*I/26;
        const float X=FMath::Cos(Angle)*Width,Z=FMath::Sin(Angle)*Height;
        Stroke(800+.91f*X,Y+.91f*Z,800+.98f*X,Y+.98f*Z,Ink(TEXT("AB6924")),2);
    }
    if(FMath::Abs(Face)>.45f)
    {
        if(Face<0)
        {
            for(int N=-2;N<=2;++N)
                Stroke(765,Y+Height*(.10f*N-.16f),835,Y+Height*(.10f*N+.16f),Ink(TEXT("8E4B20")),4);
        }
        else
        {
            for(int I=0;I<5;++I)
            {
                const float A=2.f*PI*I/5-PI*.5f, B=A+4.f*PI/5;
                Stroke(800+45*FMath::Cos(A),Y+.42f*Height*FMath::Sin(A),
                    800+45*FMath::Cos(B),Y+.42f*Height*FMath::Sin(B),Ink(TEXT("925522")),6);
            }
        }
    }
    if(Flight>=1.f)
    {
        Caption(Tails?TEXT("TAILS"):TEXT("HEADS"),800,589,30,Gold,true);
        Caption(FString::Printf(TEXT("%s %s"),City[Winner],Draft?TEXT("PICKS FIRST"):TEXT("RECEIVES")),
            800,660,49,White,true);
    }
}

void AYardHUD::DrawCoinToss(int Receiving,int Kicking,bool Tails,float Age)
{
    Panel(-2400,-1600,6400,4100,Coal);
    if(Art[0])DrawTexture(Art[0].Get(),LeftEdge,TopEdge,1600*HudScale,900*HudScale,0,0,1,1);
    Panel(0,0,1600,900,FLinearColor(.002f,.005f,.012f,.87f));
    DrawDraftCoin(Receiving,Tails,Age,false);
    if(Age>=1.2f)Caption(FString(City[Kicking])+TEXT(" KICKS OFF"),800,731,27,Dim,true);
}

int AYardHUD::DraftInput(const Yard::MatchSquads& Pool)
{
    auto Press=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    const int H=int(Press(EKeys::Right)||Press(EKeys::D)||Press(EKeys::Gamepad_DPad_Right)||Press(EKeys::Gamepad_LeftStick_Right)||Press(EKeys::Gamepad_RightStick_Right))-
        int(Press(EKeys::Left)||Press(EKeys::A)||Press(EKeys::Gamepad_DPad_Left)||Press(EKeys::Gamepad_LeftStick_Left)||Press(EKeys::Gamepad_RightStick_Left));
    const int V=int(Press(EKeys::Down)||Press(EKeys::S)||Press(EKeys::Gamepad_DPad_Down)||Press(EKeys::Gamepad_LeftStick_Down)||Press(EKeys::Gamepad_RightStick_Down))-
        int(Press(EKeys::Up)||Press(EKeys::W)||Press(EKeys::Gamepad_DPad_Up)||Press(EKeys::Gamepad_LeftStick_Up)||Press(EKeys::Gamepad_RightStick_Up));
    using PoolType=Yard::MatchSquads;
    const int Step=H?H:int(Press(EKeys::Gamepad_RightShoulder)||Press(EKeys::E))-int(Press(EKeys::Gamepad_LeftShoulder)||Press(EKeys::Q));
    if(Step || V)
    {
        PoolPage=(PoolPage+Step+PoolType::Groups)%PoolType::Groups;
        const int N=PoolType::depth(PoolPage);
        MenuRow=Step?0:(MenuRow+V+N)%N;
        CueField(TEXT("Tick"),.4f);
    }
    bool ClickPick=false;
    float X=0,Y=0;
    if(HudScale>0 && Press(EKeys::LeftMouseButton) && PlayerOwner->GetMousePosition(X,Y))
    {
        X=(X-LeftEdge)/HudScale;Y=(Y-TopEdge)/HudScale;
        if(X>=80 && X<976 && Y>=244 && Y<244+55*PoolType::depth(PoolPage))
        {MenuRow=int((Y-244)/55);ClickPick=true;}
        else if(X>=80 && X<976 && Y>=188 && Y<232){PoolPage=int((X-80)/112);MenuRow=0;}
        else if(X>=490 && X<=725 && Y>=111 && Y<=164)
        {PoolPage=(PoolPage+PoolType::Groups+(X<608?-1:1))%PoolType::Groups;MenuRow=0;}
    }
    if(Press(EKeys::R)||Press(EKeys::Gamepad_FaceButton_Top)||
       (Press(EKeys::LeftMouseButton) && X>=80 && X<376 && Y>=715 && Y<775))
    {
        int Candidates[PoolType::BoardSize],N=0;
        for(int I=0;I<PoolType::depth(PoolPage);++I)
            if(Pool.owner(Pool.board[PoolType::Offset[PoolPage]+I])<0)Candidates[N++]=I;
        if(N)MenuRow=Candidates[FMath::RandRange(0,N-1)];
    }
    MenuRow=FMath::Clamp(MenuRow,0,PoolType::depth(PoolPage)-1);
    const int Id=Pool.board[PoolType::Offset[PoolPage]+MenuRow];
    if(Pool.owner(Id)>=0)return -1;
    return ClickPick || Press(EKeys::Enter)||Press(EKeys::SpaceBar)||Press(EKeys::Gamepad_FaceButton_Bottom)?Id:-1;
}

void AYardHUD::DraftAudio(const Yard::DraftFlow& Flow)
{
    const int Event=Flow.Count*6+Flow.Phase;
    if(Event==DraftCue)return;
    DraftCue=Event;
    if(Flow.Phase==Yard::DraftFlow::Coin)CueField(TEXT("Choose"),.8f);
    else if(Flow.Phase==Yard::DraftFlow::Round)CueField(TEXT("Page"),.9f,.78f);
    else if(Flow.Phase==Yard::DraftFlow::Reveal)CueField(TEXT("Lock"),.85f);
}

void AYardHUD::DrawDraft(const Yard::DraftFlow& Flow,const Yard::MatchSquads& Teams,int Seat)
{
    using D=Yard::DraftFlow;
    Panel(-2400,-1600,6400,4100,Coal);
    if(Art[0])DrawTexture(Art[0].Get(),LeftEdge,TopEdge,1600*HudScale,900*HudScale,0,0,1,1);
    Panel(0,0,1600,900,FLinearColor(.002f,.005f,.012f,.91f));
    const auto Club=[&](int Side){return Teams.brand(Teams.clubs[Side]);};
    if(Flow.Phase==D::Coin){DrawDraftCoin(Club(Flow.First),Flow.First==1,Flow.Age,true);return;}
    const bool MyPick=Flow.Phase==D::Picking && Flow.turn()==Seat;
    using Board=Yard::MatchSquads;
    const bool Watching=Flow.Phase==D::Picking && !MyPick;
    int Group=PoolPage,RowIndex=MenuRow;
    const int Focus=Watching?(MatchNet.State==FMatchLink::Lobby?MatchNet.View.Highlight:Teams.draftCpu(Flow.turn())):
        Flow.Phase==D::Reveal?Flow.Last:-1;
    if(Focus>=0 && Teams.offered(Focus))
    {
        Group=Board::groupOf(Focus);
        for(int I=0;I<Board::depth(Group);++I)
            if(Teams.board[Board::Offset[Group]+I]==Focus)RowIndex=I;
    }
    RowIndex=FMath::Clamp(RowIndex,0,Board::depth(Group)-1);
    const int Selected=Teams.board[Board::Offset[Group]+RowIndex];
    const auto Muted=Ink(TEXT("233142"));
    Caption(TEXT("PLAYER DRAFT"),80,134,61,White,true,false);
    Caption(TEXT("<"),510,138,24,Volt,true);
    Caption(TEXT("POOL OF 40"),608,138,23,Dim,true);
    Caption(TEXT(">"),704,138,24,Volt,true);
    Caption(FString::Printf(TEXT("ROUND %02d / 10"),FMath::Min(10,Flow.round())),874,139,26,Volt,true);
    for(int I=0;I<Board::Groups;++I)
    {
        Slab(80+112*I,188,105,43,6,Group==I?Volt:Muted);
        Caption(UTF8_TO_TCHAR(Board::GroupNames[I]),134+112*I,209,21,Group==I?Coal:Paper,true);
    }
    for(int Row=0;Row<Board::depth(Group);++Row)
    {
        const int Id=Teams.board[Board::Offset[Group]+Row],DraftingSeat=Teams.owner(Id);
        const float Y=244+55*Row;
        const bool Hot=Row==RowIndex && (MyPick || Watching);
        const auto Color=Hot?Coal:DraftingSeat<0?Paper:Dim;
        Slab(80,Y,890,50,7,Hot?Volt:Muted);
        Caption(FString::Printf(TEXT("#%02d"),Yard::Players[Id/10][Id%10].jersey),114,Y+25,22,Color,true,false);
        Caption(RosterName(Id).ToUpper(),208,Y+25,23,Color,true,false);
        Caption(UTF8_TO_TCHAR(Yard::NativePosition[Id]),696,Y+25,20,Color,true);
        Caption(DraftingSeat<0?TEXT("AVAILABLE"):DraftingSeat==Seat?TEXT("YOURS"):TEXT("OPPONENT"),851,Y+25,18,Color,true);
    }
    Panel(1018,188,510,606,Coal);
    Slab(1018,188,510,118,10,ClubInk[Selected/10]);
    if(!DrawPortrait(Selected,1100,316,124))Crest(Selected/10,1095,245,93);
    const auto Name=RosterName(Selected).ToUpper();
    Caption(Name,1180,246,FMath::Clamp(470.f/FMath::Max(1,Name.Len()),13.f,25.f),White,true,false);
    const auto& Mark=Yard::Scouting[Selected/10][Selected%10];
    const int Ratings[]={Mark.pass,Mark.hands,Mark.cover,Mark.tackle,Mark.secure,Mark.jump};
    const TCHAR* Labels[]={TEXT("PASS"),TEXT("HANDS"),TEXT("COVER"),TEXT("TACKLE"),TEXT("SECURITY"),TEXT("JUMP")};
    for(int I=0;I<6;++I)
    {
        const float Y=337+42*I;
        Caption(Labels[I],1050,Y,18,Dim,true,false);
        Panel(1190,Y-4,220,8,Muted);Panel(1190,Y-4,2.2f*Ratings[I],8,Volt);
        Caption(FString::FromInt(Ratings[I]),1466,Y,22,Paper,true);
    }
    for(int I=0;I<2;++I)
    {
        const float Y=645+74*I;
        Caption(FString::Printf(TEXT("%s   /   %s %s     %d / 10"),I==Seat?TEXT("YOU"):TEXT("RIVAL"),City[Club(I)],Nick[Club(I)],Teams.picks[I]),1050,Y,18,I==Seat?Volt:Dim,true,false);
        if(Teams.picks[I])Caption(RosterName(Teams.pool[I][Teams.picks[I]-1]).ToUpper(),1050,Y+28,20,Paper,true,false);
    }
    if(MyPick || Watching)
    {
        Caption(MyPick?TEXT("YOUR PICK"):TEXT("OPPONENT PICKING    /    LIVE"),80,677,30,MyPick?Volt:Gold,true,false);
        if(MyPick)
        {
            Slab(80,715,296,60,8,Muted);
            Caption(YardSony::Active()?TEXT("TRIANGLE   RANDOM"):TEXT("R / Y   RANDOM"),228,745,21,White,true);
            Caption(TEXT("Highlight an available player in this position"),405,745,19,Dim,false,false);
        }
        else Caption(RosterName(Selected).ToUpper(),80,745,34,Paper,true,false);
        Caption(MyPick?(YardSony::Active()?TEXT("LEFT / RIGHT   Position      UP / DOWN   Player      CROSS   Draft"):TEXT("LEFT / RIGHT   Position      UP / DOWN   Player      ENTER / A   Draft")):
            TEXT("Follow the highlighted player and ratings as your opponent browses."),80,842,20,Paper,false,false);
    }
    else
    {
        const bool Round=Flow.Phase==D::Round,Reveal=Flow.Phase==D::Reveal;
        Panel(0,0,1600,900,FLinearColor(.002f,.004f,.008f,Round?.91f:.78f));
        if(Round)Caption(FString::Printf(TEXT("ROUND %d"),Flow.round()),800,425,141,Volt,true);
        else if(Reveal)
        {
            const int Team=Club(Flow.picker());
            Crest(Team,800,290,140);
            Caption(FString(City[Team])+TEXT(" PICKED"),800,433,46,Volt,true);
            Caption(RosterName(Flow.Last).ToUpper(),800,521,66,White,true);
        }
    }
}
void AYardHUD::DrawFront()
{
    using Page=EOverlay;
    if(Overlay==Page::Draft){DrawDraft(LocalDraft,PendingSquads,0);return;}
    if(Overlay==Page::CoinToss)
    {
        DrawCoinToss(PendingSquads.brand(PendingSquads.clubs[int(StartOnDefense)]),
            PendingSquads.brand(PendingSquads.clubs[int(!StartOnDefense)]),StartOnDefense,MenuAge);
        return;
    }
    const bool Home=Overlay==Page::Home,Teams=Overlay==Page::Teams;
    const int Unit=Overlay==Page::StopUnit;
    const auto MutedInk=Ink(TEXT("213040"));
    Panel(-2400,-1600,6400,4100,Coal);
    auto Photo=[&](int Index,float X,float Y,float W,float H,float U=0.f,float Span=1.f)
    {
        if(Art[Index])DrawTexture(Art[Index].Get(),LeftEdge+X*HudScale,TopEdge+Y*HudScale,W*HudScale,H*HudScale,U,0,Span,1);
    };
    Photo(0,0,0,1600,900);
    Panel(0,0,1600,900,FLinearColor(.002f,.005f,.012f,Home?.26f:.83f));
    if(Home || Overlay==Page::Drills)
    {
        Slab(-200,-10,Home?855:1025,930,122,Coal);
        Slab(Home?655:825,-10,6,930,122,Volt);
    }
    for(int K=0;K<3;++K)Slab(85+K*18,53,11,31,11,Volt);
    Caption(Home?TEXT("AFD    /    16 CLUBS"):TEXT("RUSHYARD"),155,69,25,Paper,true,false);
    Caption(Backfield.eight?TEXT("8 V 8    /    NARROW FIELD"):TEXT("7 V 7    /    STANDARD FIELD"),1368,70,22,Volt,true);
    if(Overlay==Page::AttackUnit || Overlay==Page::StopUnit)
    {
        DrawLineup(Unit,false);
        return;
    }
    auto Row=[&](int I,float Top,float Height,float Width,const FString& Label)
    {
        const float Y=Top+I*Height;
        const bool Hot=MenuRow==I;
        if(Hot)Slab(80,Y,Width,Height-6,12,Volt);
        else Panel(90,Y+Height-4,Width-10,1,MutedInk);
        Caption(Label,106,Y+Height*.5f-3,Home?37:Teams?27:22,Hot?Coal:Paper,true,false);
        return Hot?Coal:Paper;
    };
    FString Help=UsingPad?TEXT("D-PAD   Navigate          A   Select          B   Back"):TEXT("ARROWS   Navigate          ENTER   Select          ESC   Back");
    if(Home)
    {
        Caption(TEXT("RUSHYARD"),80,185,133,White,true,false);
        Caption(TEXT("GAME MODE"),91,276,19,Volt,true,false);
        const TCHAR* Labels[]={TEXT("KICKOFF"),TEXT("DRAFT"),TEXT("TRAINING"),TEXT("MULTIPLAYER"),TEXT("SETTINGS"),TEXT("CONTROLS"),TEXT("EXIT TO DESKTOP")};
        for(int I=0;I<7;++I)Row(I,313,68,541,Labels[I]);
        const int Club=PendingTeams[0];
        const int Frame[]={1,3,0,2};
        Slab(941,172,389,705,109,ClubInk[Club]);
        for(int I=0;I<3;++I)Slab(906-I*27,410,13,440,68,Volt);
        Crest(Club,1190,Club<4?314:430,444);
        if(Club<4)Photo(1,872,132,570,760,Frame[Club]*.25f,.25f);
        Slab(782,717,772,116,17,Coal);
        const TCHAR* Tips[]={TEXT("Pick a club and set both starting units."),TEXT("Draft ten from 40 players across eight position groups."),
            TEXT("Ten attempts. Run, tackle or throw for points."),TEXT("Host a game or join a friend with a code."),TEXT("Adjust cameras, sound and field markers."),TEXT("View gamepad controls and keyboard bindings."),TEXT("Return to the desktop.")};
        Caption(Labels[MenuRow],825,752,27,Volt,true,false);
        Caption(Tips[MenuRow],825,799,25,Paper,false,false);
        if(CanResume)Help=UsingPad?TEXT("D-PAD   Navigate       A   Select       B   Return to pause"):TEXT("ARROWS   Navigate       ENTER   Select       ESC   Return to pause");
    }
    else if(Overlay==Page::Drills)
    {
        Caption(TEXT("TRAINING"),80,184,100,White,true,false);
        Caption(TEXT("SKILL GAMES    /    10 ATTEMPTS"),89,257,21,Volt,true,false);
        const TCHAR* Rows[]={TEXT("RUNNING BACK"),TEXT("PASSING"),TEXT("YOUR CLUB"),TEXT("OPPONENT")};
        for(int I=0;I<4;++I)
        {
            const auto Color=Row(I,299,108,722,Rows[I]);
            if(I==1)Caption(TEXT("QUARTERBACK"),602,456,27,Color,true);
            else
            {
                Caption(TEXT("<"),433,350+I*108,27,Color,true);
                Caption(I?City[PendingTeams[I-2]]:DrillDefense?TEXT("DEFENSE"):TEXT("OFFENSE"),602,350+I*108,29,Color,true);
                Caption(TEXT(">"),774,350+I*108,27,Color,true);
            }
        }
        const bool Passing=MenuRow==1;
        const int Club=PendingTeams[MenuRow==3];
        Crest(Club,1170,308,310);
        Slab(851,501,673,229,22,Coal);
        Caption(Passing?TEXT("THREAD THE NEEDLE"):DrillDefense?TEXT("OPEN FIELD"):TEXT("BEAT THE ZONE"),909,554,54,White,true,false);
        Caption(Passing?TEXT("Pick a play and complete the pass."):DrillDefense?TEXT("One on one. Bring down the back."):TEXT("Beat five defenders to the end zone."),911,620,24,Paper,false,false);
        Caption(Passing?TEXT("100  CATCH     /     250  TIGHT COVERAGE"):DrillDefense?TEXT("200  TAKEDOWN"):TEXT("100  DODGE     /     150  BREAK     /     300  TD"),913,678,24,Volt,true,false);
        Help=UsingPad?TEXT("D-PAD   Select / change side          A   Start          B   Back"):TEXT("ARROWS   Select / change side          ENTER   Start          ESC   Back");
    }
    else if(Teams)
    {
        Caption(DraftMode?TEXT("DRAFT"):TEXT("KICKOFF"),800,119,75,White,true);
        DrawClubCards(PendingTeams,false);
        const bool Hot=MenuRow==2;
        Slab(466,691,668,84,12,Hot?Volt:MutedInk);
        Caption(DraftMode?TEXT("DRAFT PLAYERS   >"):TEXT("SET LINEUP   >"),800,733,33,Hot?Coal:Paper,true);
        Help=UsingPad && YardSony::Active()?TEXT("L2 / R2   Away / Home      LS / RS   Change team      SQUARE   Random      CROSS   Continue      CIRCLE   Back"):
            UsingPad?TEXT("LT / RT   Away / Home      LS / RS   Change team      X   Random      A   Continue      B   Back"):
            TEXT("Q / E   Away / Home      LEFT / RIGHT   Change team      R   Random      ENTER   Continue      ESC   Back");
    }
    Caption(Help,87,851,20,Paper,false,false);
}

void AYardHUD::DrawTraining()
{
    using Session=Yard::TrainingSet;
    const auto& T=Training;
    const TCHAR* Mode=T.kind==Session::Run?TEXT("BEAT THE ZONE"):T.kind==Session::Stop?TEXT("OPEN FIELD"):TEXT("PASSING");
    if(T.stage==Session::Results)
    {
        Panel(-2000,-1000,6000,4000,FLinearColor(.007f,.015f,.03f,.8f));
        Slab(355,135,860,625,54,Coal);
        Slab(409,135,860,10,1,Volt);
        Caption(Mode,800,220,41,Paper,true);
        Caption(TEXT("10 ATTEMPTS COMPLETE"),800,275,22,Dim,true);
        Caption(FString::Printf(TEXT("%d PTS"),T.points),800,397,127,Volt,true);
        const TCHAR* Label=T.kind==Session::Run?TEXT("TOUCHDOWNS"):T.kind==Session::Stop?TEXT("TAKEDOWNS"):TEXT("COMPLETIONS");
        Caption(FString::Printf(TEXT("%d / 10   %s"),T.successes,Label),800,525,37,Paper,true);
        if(T.kind!=Session::Stop)Caption(FString::Printf(TEXT("%d   %s"),T.awards,T.kind==Session::Run?
            TEXT("DODGES & BREAKS"):TEXT("TIGHT WINDOW PASSES")),800,586,26,Dim,true);
        Caption(UsingPad?TEXT("A   PLAY AGAIN          B   TRAINING"):TEXT("ENTER   PLAY AGAIN          BACKSPACE   TRAINING"),800,692,23,Volt,true);
        return;
    }
    const float Y=T.running()?839.f:65.f;
    Slab(430,Y-33,720,66,13,Coal);
    Caption(Mode,583,Y,29,Paper,true);
    Caption(FString::Printf(TEXT("REP   %02d / 10"),T.rep),803,Y,27,Dim,true);
    Caption(FString::Printf(TEXT("%d PTS"),T.points),1030,Y,31,Volt,true);
    if(T.stage==Session::Countdown)
    {
        Disc(800,310,75,Coal);
        Caption(FString::FromInt(FMath::CeilToInt(T.time)),800,310,98,Volt,true);
    }
    else if(T.flash>0 || T.stage==Session::Between)
    {
        const TCHAR* Labels[]={TEXT(""),TEXT("DODGE"),TEXT("BROKEN TACKLE"),TEXT("TOUCHDOWN"),TEXT("TAKEDOWN"),
            TEXT("COMPLETE"),TEXT("TIGHT COVERAGE"),TEXT("NO SCORE"),TEXT("INTERCEPTED"),TEXT("SACKED")};
        Slab(580,129,430,60,10,Coal);
        Caption(FString::Printf(TEXT("%s    +%d"),Labels[T.last],T.added),800,159,32,Volt,true);
    }
}

void AYardHUD::DrawClubCards(const int* Clubs,bool Online)
{
    const int Count=Backfield.eight?8:7;
    Yard::MatchSquads Preview;
    Preview.reset(Clubs[0],Clubs[1],false);
    for(int T=0;T<2;++T)
    {
        const bool Hot=Online?T==MatchNet.Seat():MenuRow==T;
        const int Club=Clubs[T];
        const float X=T?432:1168, Sign=T?1.f:-1.f;
        const auto Accent=Hot?Volt:Dim;
        const auto& Kit=South::Colors[Club];
        auto Swatch=[](const char* Code){return Ink(UTF8_TO_TCHAR(Code));};
        Slab(X-343,181,686,469,27,Coal);
        Slab(X-341,183,682,369,25,ClubInk[Club]);
        Slab(X-343,177,686,Hot?9:3,1,Accent);
        if(Online)
        {
            const TCHAR* Name=T?TEXT("AWAY"):TEXT("HOME");
            Caption(FString::Printf(TEXT("%s    /    %s"),Name,Hot?TEXT("YOU"):MatchNet.State==FMatchLink::Waiting?
                TEXT("OPEN SEAT"):TEXT("OPPONENT")),X,221,25,White,true);
            if(!Hot && MatchNet.State==FMatchLink::Waiting)
            {
                Panel(X-330,256,660,286,Coal);
                Caption(TEXT("WAITING FOR A FRIEND"),X,390,34,Paper,true);
                Caption(TEXT("Send the lobby code above"),X,595,23,Dim,true);
                continue;
            }
        }
        else if(UsingPad && YardSony::Active())
            Caption(T?(LocalSide?TEXT("L2    AWAY    /    YOU"):TEXT("L2    AWAY    /    CPU")):
                (LocalSide?TEXT("HOME    /    CPU    R2"):TEXT("HOME    /    YOU    R2")),X,221,25,White,true);
        else Caption(T?(LocalSide?TEXT("LT    AWAY    /    YOU"):TEXT("LT    AWAY    /    CPU")):
            (LocalSide?TEXT("HOME    /    CPU    RT"):TEXT("HOME    /    YOU    RT")),X,221,25,White,true);
        // Mirror the shell, keeping the printed club mark readable.
        if(Art[7])
        {
            const float U=(Club%4+int(!T))*.25f,V=(Club/4)*.25f;
            DrawTexture(Art[7].Get(),LeftEdge+(X-170)*HudScale,TopEdge+244*HudScale,
                340*HudScale,255*HudScale,U,V,.25f*Sign,.25f);
            Crest(Club,X-55*Sign,356,111);
        }
        else Crest(Club,X,375,240);
        if(Online && MatchNet.View.DraftMode)
        {
            Caption(City[Club],X,575,20,Accent,true);
            Caption(Nick[Club],X,615,FMath::Min(48.f,820.f/FCString::Strlen(Nick[Club])),White,true);
            continue;
        }
        const float Edge=X-Sign*226;
        int Off=0,Def=0;
        for(int I=0;I<Count;++I)
        {
            const auto& A=Yard::Scouting[Club][Preview.starter[T][0][I]];
            const auto& D=Yard::Scouting[Club][Preview.starter[T][1][I]];
            Off+=!I?A.pass:I<4?A.hands:I==4?A.secure:A.impact;
            Def+=(D.tackle+D.cover+D.impact)/3;
        }
        const int Grades[]={(Off+Def)/(Count*2),Off/Count,Def/Count};
        const TCHAR* Units[]={TEXT("OVR"),TEXT("OFF"),TEXT("DEF")};
        for(int I=0;I<3;++I)
        {
            Panel(Edge-40,264+I*78,80,70,Coal);
            Caption(FString::FromInt(Grades[I]),Edge,289+I*78,34,I?White:Volt,true);
            Caption(Units[I],Edge,319+I*78,15,Paper,true);
        }
        const auto Base=Swatch(T?Kit.Light:Kit.Jersey),Trim=Swatch(T?Kit.RoadTrim:Kit.Trim);
        Panel(X-76,510,152,19,Coal);
        Panel(X-74,512,87,15,Base);
        Panel(X+13,512,20,15,Trim);
        Panel(X+33,512,41,15,Swatch(T?Kit.RoadPants:Kit.Pants));
        Caption(City[Club],X,575,20,Accent,true);
        if(Club==14)VegasName(X-80,615,45);
        else Caption(Nick[Club],X,615,FMath::Min(48.f,820.f/FCString::Strlen(Nick[Club])),White,true);
        if(Online && (!Hot || MatchNet.View.DraftMode || MatchNet.Local.Ready))continue;
        Caption(TEXT("<"),X-299,600,36,Accent,true);
        Caption(TEXT(">"),X+299,600,36,Accent,true);
    }
    Disc(800,396,50,Coal);
    Caption(TEXT("AT"),800,396,39,Volt,true);
}
