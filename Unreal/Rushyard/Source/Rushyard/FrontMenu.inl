// Keep the entire new match provisional until both units are confirmed.
void AYardHUD::OpenHome()
{
    ReadRoster();
    FromHome=true;EditingRole=-1;
    CanResume=Training.active() || (MatchClock.enabled && MatchClock.screen!=Yard::MatchRules::Final);
    StartOnDefense=MatchClock.enabled?OpeningDefense:PlayCorner;
    const int HomeClub=MatchClock.enabled?LocalClub:Choice[int(PlayCorner)];
    PendingTeams[0]=Squads.brand(HomeClub);
    PendingTeams[1]=Squads.brand(Choice[Choice[0]==HomeClub?1:0]);
    EnterOverlay(EOverlay::Home);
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
    const bool Drills=Overlay==Page::Drills;
    const int Count=Home?7:Drills?4:Teams?4:Draft || Picking?10:Backfield.eight?9:8;
    const float Top=Home?313:Drills?299:244,Height=Home?68:Drills?108:55;
    if(Key(EKeys::Gamepad_DPad_Down)||Key(EKeys::Gamepad_DPad_Up)||Key(EKeys::Gamepad_DPad_Left)||Key(EKeys::Gamepad_DPad_Right))UsingPad=true;
    if(Key(EKeys::Escape)||Key(EKeys::Gamepad_FaceButton_Right)||Key(EKeys::RightMouseButton))
    {
        if(Picking){MenuRow=EditingRole;EditingRole=-1;CueField(TEXT("Back"),.5f);}
        else if(Home)
        {
            if(CanResume){FromHome=false;EnterOverlay(Page::Pause,1);}
            else EnterOverlay(Page::Quit);
        }
        else if(Drills)EnterOverlay(Page::Home,2);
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
        const int Hover=Teams?(MY<176 || MY>790?-1:MY<665?int(MX<800):MX<800?2:3):FMath::FloorToInt((MY-Top)/Height);
        if(MX>=75 && MX<=(Home?640:Teams?1525:Drills?825:986) && Hover>=0 && Hover<Count)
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
        else if(MenuRow==3){MatchNet.State=FMatchLink::Menu;MatchNet.Row=0;CueField(TEXT("Choose"),.5f);}
        else EnterOverlay(MenuRow==2?Page::Drills:MenuRow==4?Page::Settings:MenuRow==5?Page::Controls:Page::Quit);
    }
    else if(Teams)
    {
        if(MenuRow<3)
        {
            if(!Change)Change=Click && MX<(MenuRow==0?1175:425)?-1:1;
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
    if(Home || Overlay==Page::Drills)
    {
        Slab(-200,-10,Home?855:1025,930,122,Coal);
        Slab(Home?655:825,-10,6,930,122,Volt);
    }
    for(int K=0;K<3;++K)Slab(85+K*18,53,11,31,11,Volt);
    if(!NowPlaying.IsEmpty())
    {
        Slab(563,45,474,48,9,Coal);
        Caption(TEXT("NOW PLAYING    /    ")+NowPlaying.ToUpper()+TEXT("      F6  /  RS   SKIP"),800,69,19,Paper,true);
    }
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
        const TCHAR* Labels[]={TEXT("KICKOFF"),TEXT("DRAFT"),TEXT("TRAINING"),TEXT("MULTIPLAYER"),TEXT("SETTINGS"),TEXT("CONTROLS"),TEXT("QUIT GAME")};
        for(int I=0;I<7;++I)Row(I,313,68,541,Labels[I]);
        const int Club=PendingTeams[0];
        const int Frame[]={1,3,0,2};
        Slab(941,172,389,705,109,ClubInk[Club]);
        for(int I=0;I<3;++I)Slab(906-I*27,410,13,440,68,Volt);
        Crest(Club,1190,Club<4?314:430,444);
        if(Club<4)Photo(1,872,132,570,760,Frame[Club]*.25f,.25f);
        Slab(782,717,772,116,17,Coal);
        const TCHAR* Tips[]={TEXT("Pick a club and set both starting units."),TEXT("Choose from all 160 players. The CPU drafts after you."),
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
        Yard::MatchSquads Preview;
        Preview.reset(PendingTeams[0],PendingTeams[1],false);
        for(int T=0;T<2;++T)
        {
            const bool Hot=MenuRow==T;
            const int Club=PendingTeams[T];
            const float X=T?432:1168, Sign=T?1.f:-1.f;
            const auto Accent=Hot?Volt:Dim;
            const auto& Kit=South::Colors[Club];
            auto Swatch=[](const char* Code){return Ink(UTF8_TO_TCHAR(Code));};
            Slab(X-343,181,686,469,27,Coal);
            Slab(X-341,183,682,369,25,ClubInk[Club]);
            Slab(X-343,177,686,Hot?9:3,1,Accent);
            Caption(T?TEXT("AWAY    /    CPU"):TEXT("HOME    /    YOU"),X,221,25,White,true);
            // Mirror the shell, keeping the printed club mark readable.
            if(Art[7])
            {
                const float U=(Club%4+int(!T))*.25f,V=(Club/4)*.25f;
                DrawTexture(Art[7].Get(),LeftEdge+(X-170)*HudScale,TopEdge+244*HudScale,
                    340*HudScale,255*HudScale,U,V,.25f*Sign,.25f);
                Crest(Club,X-55*Sign,356,111);
            }
            else Crest(Club,X,375,240);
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
            Caption(TEXT("<"),X-299,600,36,Accent,true);
            Caption(TEXT(">"),X+299,600,36,Accent,true);
        }
        Disc(800,396,50,Coal);
        Caption(TEXT("AT"),800,396,39,Volt,true);
        for(int T=0;T<2;++T)
        {
            const float X=T?1168:432;
            const bool Hot=MenuRow==T+2;
            Slab(X-334,691,668,84,12,Hot?Volt:MutedInk);
            Caption(T?(DraftMode?TEXT("DRAFT PLAYERS   >"):TEXT("SET LINEUP   >")):
                StartOnDefense?TEXT("<    KICK FIRST    >"):TEXT("<    RECEIVE FIRST    >"),X,733,33,Hot?Coal:Paper,true);
        }
        Help=UsingPad?TEXT("UP / DOWN   Focus      LEFT / RIGHT   Change      X   Random team      A   Select      B   Back"):
            TEXT("UP / DOWN   Focus      LEFT / RIGHT   Change      R   Random team      ENTER   Select      ESC   Back");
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
            const int Id=Identity(R),RosterOwner=PendingSquads.owner(Id);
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
                if(RosterOwner>=0)Caption(RosterOwner?TEXT("CPU"):TEXT("YOURS"),888,Y,20,MenuRow==R?Coal:Gold,true);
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
