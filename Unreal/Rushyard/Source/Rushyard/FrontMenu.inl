// Keep the entire new match provisional until both units are confirmed.
void AYardHUD::OpenHome()
{
    ReadRoster();
    FromHome=true;EditingRole=-1;
    CanResume=MatchClock.enabled && MatchClock.screen!=Yard::MatchRules::Final;
    StartOnDefense=MatchClock.enabled?OpeningDefense:PlayCorner;
    const int HomeClub=MatchClock.enabled?LocalClub:Choice[int(PlayCorner)];
    PendingTeams[0]=Squads.brand(HomeClub);
    PendingTeams[1]=Squads.brand(Choice[Choice[0]==HomeClub?1:0]);
    EnterOverlay(EOverlay::Home);
}

void AYardHUD::StartSelectedGame()
{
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
    const int Count=Home?5:Teams?4:Draft || Picking?10:Backfield.eight?9:8;
    const float Top=Home?313:Teams?281:244,Height=Home?82:Teams?101:55;
    if(Key(EKeys::Gamepad_DPad_Down)||Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_DPad_Right))UsingPad=true;
    if(Key(EKeys::Escape)||Key(EKeys::Gamepad_FaceButton_Right)||Key(EKeys::RightMouseButton))
    {
        if(Picking){MenuRow=EditingRole;EditingRole=-1;CueField(TEXT("Back"),.5f);}
        else if(Home)
        {
            if(CanResume){FromHome=false;EnterOverlay(Page::Pause,1);}
            else EnterOverlay(Page::Quit);
        }
        else if(Teams)EnterOverlay(Page::Home,int(DraftMode));
        else if(Draft)EnterOverlay(Page::Teams,3);
        else if(Unit)EnterOverlay(Page::AttackUnit,Count-1);
        else if(DraftMode){--PendingSquads.round;EnterOverlay(Page::Draft);}
        else EnterOverlay(Page::Teams,3);
        return true;
    }
    const bool LeftClick=Key(EKeys::LeftMouseButton);
    bool Click=false;
    float MX=0,MY=0;
    if(PlayerOwner->GetMousePosition(MX,MY) && HudScale>0)
    {
        MX=(MX-LeftEdge)/HudScale;MY=(MY-TopEdge)/HudScale;
        const int Hover=FMath::FloorToInt((MY-Top)/Height);
        if(MX>=75 && MX<=(Home?640:Teams?725:986) && Hover>=0 && Hover<Count)
        {
            Click=LeftClick;
            if(Click || (PointerX>=0 && (MX!=PointerX || MY!=PointerY)))MenuRow=Hover;
        }
        PointerX=MX;PointerY=MY;
        if(Draft && LeftClick && MY>=188 && MY<234 && MX>=80 && MX<980)
            PoolPage=PoolPage/4*4+int((MX-80)/225);
        if(Draft && LeftClick && MY>=112 && MY<166 && MX>=491 && MX<=725)
            PoolPage=(PoolPage+Yard::ClubCount+(MX<608?-4:4))%Yard::ClubCount;
    }
    const int Move=int(Key(EKeys::Down)||Key(EKeys::S)||Key(EKeys::Gamepad_DPad_Down))-
        int(Key(EKeys::Up)||Key(EKeys::W)||Key(EKeys::Gamepad_DPad_Up));
    if(Move){MenuRow=(MenuRow+Move+Count)%Count;CueField(TEXT("Tick"),.4f);}
    int Change=int(Key(EKeys::Right)||Key(EKeys::D)||Key(EKeys::Gamepad_DPad_Right)||Key(EKeys::Gamepad_RightShoulder))-
        int(Key(EKeys::Left)||Key(EKeys::A)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_LeftShoulder));
    const bool Select=Click || Key(EKeys::Enter)||Key(EKeys::SpaceBar)||Key(EKeys::Gamepad_FaceButton_Bottom);
    if(Draft && (Key(EKeys::BackSpace)||Key(EKeys::Gamepad_FaceButton_Left)) && PendingSquads.round>0)
    {
        const int Id=PendingSquads.pool[0][--PendingSquads.round];
        PoolPage=Id/10;MenuRow=Id%10;CueField(TEXT("Back"),.5f);return true;
    }
    if(!Select && !Change)return true;
    if(Picking)
    {
        if(Select)
        {
            PendingSquads.assign(Unit,EditingRole,MenuRow);
            MenuRow=EditingRole;EditingRole=-1;
            CueField(TEXT("Lock"),.55f);
        }
        return true;
    }
    if(Home && Select)
    {
        if(MenuRow<2){DraftMode=MenuRow==1;EnterOverlay(Page::Teams);}
        else EnterOverlay(MenuRow==2?Page::Settings:MenuRow==3?Page::Controls:Page::Quit);
    }
    else if(Teams)
    {
        if(MenuRow<3)
        {
            if(!Change)Change=Click && MX<450?-1:1;
            if(MenuRow==2)StartOnDefense=!StartOnDefense;
            else
            {
                int& Club=PendingTeams[MenuRow];
                Club=(Club+Change+Yard::ClubCount)%Yard::ClubCount;
            }
            CueField(TEXT("Tick"),.5f);
        }
        else if(Select)
        {
            PendingSquads.reset(PendingTeams[0],PendingTeams[1],DraftMode);
            PoolPage=PendingTeams[0];
            EnterOverlay(DraftMode?Page::Draft:Page::AttackUnit);
        }
    }
    else if(Draft)
    {
        if(Change)PoolPage=(PoolPage+Yard::ClubCount+Change)%Yard::ClubCount;
        if(Select && PendingSquads.choose(PoolPage*10+MenuRow,FMath::RandRange(0,Yard::PoolCount-2-2*PendingSquads.round)))
        {
            CueField(TEXT("Lock"),.55f);
            if(PendingSquads.round==10)EnterOverlay(Page::AttackUnit);
            else for(int K=0;K<10;++K)
            {
                MenuRow=(MenuRow+1)%10;
                if(PendingSquads.owner(PoolPage*10+MenuRow)<0)break;
            }
        }
    }
    else if(!Home)
    {
        if(MenuRow==Count-1)
        {
            if(Select){if(Unit)StartSelectedGame();else EnterOverlay(Page::StopUnit);}
        }
        else if(Change || (Click && (MX<435 || MX>890)))
        {
            PendingSquads.cycle(Unit,MenuRow,Change?Change:MX<440?-1:1);
            CueField(TEXT("Tick"),.45f);
        }
        else if(Select)
        {
            EditingRole=MenuRow;MenuRow=PendingSquads.starter[0][Unit][EditingRole];
            CueField(TEXT("Choose"),.45f);
        }
    }
    return true;
}

void AYardHUD::DrawFront()
{
    using Page=EOverlay;
    const bool Home=Overlay==Page::Home,Teams=Overlay==Page::Teams,Draft=Overlay==Page::Draft;
    const int Unit=Overlay==Page::StopUnit;
    const int Count=Backfield.eight?8:7;
    const auto MutedInk=Ink(TEXT("213040"));
    Panel(-2400,-1600,6400,4100,Coal);
    auto Photo=[&](int Index,float X,float Y,float W,float H,float U=0.f,float Span=1.f)
    {
        if(Art[Index])DrawTexture(Art[Index].Get(),LeftEdge+X*HudScale,TopEdge+Y*HudScale,W*HudScale,H*HudScale,U,0,Span,1);
    };
    Photo(0,0,0,1600,900);
    Panel(0,0,1600,900,FLinearColor(.002f,.005f,.012f,Home?.26f:.83f));
    if(Home || Teams)
    {
        Slab(-200,-10,Home?855:944,930,122,Coal);
        Slab(Home?655:744,-10,6,930,122,Volt);
    }
    for(int K=0;K<3;++K)Slab(85+K*18,53,11,31,11,Volt);
    Caption(Home?TEXT("AFD    /    16 CLUBS"):TEXT("RUSHYARD"),155,69,25,Paper,true,false);
    Caption(Backfield.eight?TEXT("8 V 8    /    NARROW FIELD"):TEXT("7 V 7    /    STANDARD FIELD"),1368,70,22,Volt,true);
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
        const TCHAR* Labels[]={TEXT("STANDARD"),TEXT("DRAFT"),TEXT("SETTINGS"),TEXT("CONTROLS"),TEXT("QUIT GAME")};
        for(int I=0;I<5;++I)Row(I,313,82,541,Labels[I]);
        const int Club=PendingTeams[0];
        const int Frame[]={1,3,0,2};
        Slab(941,172,389,705,109,ClubInk[Club]);
        for(int I=0;I<3;++I)Slab(906-I*27,410,13,440,68,Volt);
        Crest(Club,1190,Club<4?314:430,444);
        if(Club<4)Photo(1,872,132,570,760,Frame[Club]*.25f,.25f);
        Slab(782,717,772,116,17,Coal);
        const TCHAR* Tips[]={TEXT("Pick a club and set both starting units."),TEXT("Choose from all 160 players. The CPU drafts after you."),
            TEXT("Adjust cameras, sound and field markers."),TEXT("View gamepad controls and keyboard bindings."),TEXT("Return to the desktop.")};
        Caption(Labels[MenuRow],825,752,27,Volt,true,false);
        Caption(Tips[MenuRow],825,799,25,Paper,false,false);
        if(CanResume)Help=UsingPad?TEXT("D-PAD   Navigate       A   Select       B   Return to pause"):TEXT("ARROWS   Navigate       ENTER   Select       ESC   Return to pause");
    }
    else if(Teams)
    {
        Caption(DraftMode?TEXT("DRAFT"):TEXT("STANDARD"),80,172,95,White,true,false);
        const TCHAR* Labels[]={TEXT("YOUR TEAM"),TEXT("OPPONENT"),TEXT("OPENING DRIVE"),DraftMode?TEXT("DRAFT PLAYERS"):TEXT("SET LINEUP")};
        for(int I=0;I<4;++I)
        {
            const auto C=Row(I,281,101,624,Labels[I]);
            if(I==3)break;
            const float Y=328+101*I;
            Caption(TEXT("<"),389,Y,25,C,true);
            Caption(I==2?(StartOnDefense?TEXT("DEFENSE"):TEXT("OFFENSE")):City[PendingTeams[I]],530,Y,26,C,true);
            Caption(TEXT(">"),667,Y,25,C,true);
        }
        for(int T=0;T<2;++T)
        {
            const int Club=PendingTeams[T];
            const float Y=220+T*233;
            Slab(893-34*T,Y,591,219,33,ClubInk[Club]);
            Crest(Club,1015-34*T,Y+110,188);
            Caption(T?TEXT("CPU   /   AWAY"):TEXT("YOU   /   HOME"),1143-34*T,Y+41,20,Volt,true,false);
            Caption(City[Club],1143-34*T,Y+88,27,Paper,true,false);
            if(FCString::Strlen(Nick[Club])>20)
            {
                const FString Full=Nick[Club];
                Caption(Full.Left(17),1140-34*T,Y+132,29,White,true,false);
                Caption(Full.Mid(18),1140-34*T,Y+171,26,White,true,false);
            }
            else if(Club==14)VegasName(1140-34*T,Y+152,53);
            else Caption(Nick[Club],1140-34*T,Y+152,FMath::Min(53.f,610.f/FCString::Strlen(Nick[Club])),White,true,false);
        }
        Caption(TEXT("LEFT / RIGHT    CHANGE SELECTION"),91,733,20,Dim,true,false);
    }
    else
    {
        const bool Picking=EditingRole>=0;
        Caption(Picking?UTF8_TO_TCHAR(Yard::MatchSquads::Roles[Unit][EditingRole]):Draft?TEXT("PLAYER DRAFT"):Unit?TEXT("DEFENSE"):TEXT("OFFENSE"),81,135,62,White,true,false);
        const int Total=Draft || Picking?10:Count;
        if(Draft)
        {
            const TCHAR* Division[]={TEXT("SOUTH"),TEXT("EAST"),TEXT("NORTH"),TEXT("WEST")};
            Caption(TEXT("<"),510,138,24,Volt,true);
            Caption(Division[PoolPage/4],608,138,24,Paper,true);
            Caption(TEXT(">"),704,138,24,Volt,true);
            for(int K=0;K<4;++K)
            {
                const int Club=PoolPage/4*4+K;
                const bool Hot=Club==PoolPage;
                Slab(80+225*K,188,218,43,6,Hot?ClubInk[Club]:MutedInk);
                Caption(City[Club],190+225*K,210,21,Hot?White:Dim,true);
                if(Hot)Panel(82+225*K,230,218,4,Volt);
            }
            Caption(FString::Printf(TEXT("ROUND   %02d / 10"),PendingSquads.round+1),861,138,26,Volt,true);
            Help=UsingPad?TEXT("LEFT / RIGHT   Club      UP / DOWN   Player      A   Draft      X   Undo      B   Back"):
                TEXT("LEFT / RIGHT   Club      UP / DOWN   Player      ENTER   Draft      BACKSPACE   Undo      ESC   Back");
        }
        else
        {
            Caption(Picking?TEXT("CURRENT ROLE"):TEXT("POSITION"),101,211,20,Dim,true,false);
            Caption(TEXT("LISTED POS."),773,211,18,Dim,true);
            Caption(Picking?TEXT("CHOOSE PLAYER"):TEXT("STARTER"),457,211,20,Dim,true,false);
            Caption(Unit?TEXT("02    /    02"):TEXT("01    /    02"),861,138,26,Volt,true);
            Help=UsingPad?TEXT("LEFT / RIGHT   Quick swap      UP / DOWN   Position      A   Select      B   Back"):
                TEXT("LEFT / RIGHT   Quick swap      UP / DOWN   Position      ENTER   Select      ESC   Back");
        }
        if(Picking)Help=UsingPad?TEXT("UP / DOWN   Player       A   Assign       B   Cancel"):
            TEXT("UP / DOWN   Player       ENTER   Assign       ESC   Cancel");
        auto Name=[this](int Id){return RosterName(Id).ToUpper();};
        auto Identity=[&](int R){return Draft?PoolPage*10+R:PendingSquads.pool[0][Picking?R:PendingSquads.starter[0][Unit][R]];};
        for(int R=0;R<Total;++R)
        {
            const int Id=Identity(R),Owner=PendingSquads.owner(Id);
            FString Label=Draft?FString::Printf(TEXT("#%02d"),Yard::Players[Id/10][Id%10].jersey):Picking?FString():FString(UTF8_TO_TCHAR(Yard::MatchSquads::Roles[Unit][R]));
            if(Picking)
            {
                Label=TEXT("BENCH");
                for(int K=0;K<Count;++K)if(PendingSquads.starter[0][Unit][K]==R)
                    Label=UTF8_TO_TCHAR(Yard::MatchSquads::Roles[Unit][K]);
            }
            const auto C=Row(R,244,55,890,Label);
            const float Y=269+R*55;
            const auto PlayerName=Name(Id);
            Caption(PlayerName,Draft?219:457,Y,FMath::Min(24.f,560.f/PlayerName.Len()),C,true,false);
            Caption(UTF8_TO_TCHAR(Yard::NativePosition[Id]),Draft?762:773,Y,18,C,true);
            if(Draft)
            {
                if(Owner>=0)Caption(Owner?TEXT("CPU"):TEXT("YOURS"),888,Y,20,MenuRow==R?Coal:Gold,true);
                else Caption(TEXT("AVAILABLE"),888,Y,18,MenuRow==R?Coal:Volt,true);
            }
            else if(Picking)
            {
                if(PendingSquads.starter[0][Unit][EditingRole]==R)Caption(TEXT("STARTER"),892,Y,17,MenuRow==R?Coal:Volt,true);
            }
            else
            {
                Caption(TEXT("<"),395,Y,22,C,true);
                Caption(TEXT(">"),931,Y,22,C,true);
            }
        }
        if(!Draft && !Picking)Row(Count,244,55,890,Unit?TEXT("START GAME"):TEXT("SET DEFENSE"));
        const int Id=Identity(FMath::Min(MenuRow,Total-1));
        const auto& Mark=Yard::Scouting[Id/10][Id%10];
        const auto& Athlete=Yard::Players[Id/10][Id%10];
        Panel(1018,179,510,613,Coal);
        Slab(1018,179,510,107,12,ClubInk[Id/10]);
        if(!DrawPortrait(Id,1086,286,124))Crest(Id/10,1084,233,97);
        Caption(FString::Printf(TEXT("%s     /     #%02d    %s"),ID3[Id/10],Athlete.jersey,UTF8_TO_TCHAR(Yard::NativePosition[Id])),1158,208,18,Paper,true,false);
        Caption(Name(Id),1158,251,FMath::Min(26.f,615.f/Name(Id).Len()),White,true,false);
        const int Values[]={Mark.pass,Mark.hands,Mark.cover,Mark.tackle,Mark.secure,Mark.jump,
            FMath::RoundToInt(100*Athlete.pace),FMath::RoundToInt(100*Athlete.power)};
        const TCHAR* StatsNames[]={TEXT("PASS"),TEXT("HANDS"),TEXT("COVER"),TEXT("TACKLE"),TEXT("SECURITY"),TEXT("JUMP"),TEXT("SPEED"),TEXT("POWER")};
        for(int K=0;K<8;++K)
        {
            const float Y=320+38*K;
            Caption(StatsNames[K],1052,Y,19,Dim,true,false);
            Panel(1183,Y-5,235,10,MutedInk);
            Panel(1183,Y-5,235*Values[K]/(K>=6?130.f:100.f),10,Volt);
            Caption(FString::FromInt(Values[K]),1470,Y,22,Paper,true);
        }
        Panel(1050,624,437,1,MutedInk);
        if(Draft)
        {
            for(int T=0;T<2;++T)
            {
                const float Y=671+71*T;
                Caption(T?TEXT("CPU PICK"):TEXT("YOUR PICK"),1050,Y,19,Volt,true,false);
                const auto Last=PendingSquads.round?Name(PendingSquads.pool[T][PendingSquads.round-1]):FString(TEXT("—"));
                Caption(Last,1180,Y,FMath::Min(22.f,570.f/Last.Len()),Paper,true,false);
            }
        }
        else
        {
            Caption(TEXT("BENCH"),1052,661,19,Volt,true,false);
            int N=0;
            for(int J=0;J<10;++J)
            {
                bool Playing=false;
                for(int R=0;R<Count;++R)Playing|=PendingSquads.starter[0][Unit][R]==J;
                if(Playing)continue;
                const FString Reserve=Name(PendingSquads.pool[0][J]);
                Caption(Reserve,1177,662+39*N++,FMath::Min(21.f,570.f/Reserve.Len()),Paper,true,false);
            }
            if(CanResume && Unit && !Picking)Caption(TEXT("Starting this game clears your current score."),96,773,23,Gold,false,false);
        }
    }
    Caption(Help,87,851,20,Paper,false,false);
}
