void AYardHUD::RoomDraw()
{
    using R=FMatchLink;
    auto& L=MatchNet;
    const auto& S=L.View;
    const int Me=L.Seat();
    if(!L.Active())
    {
        if(L.State==R::Lobby && S.TossReceiver>=0)
        {
            DrawCoinToss(S.Club[S.TossReceiver],S.Club[1-S.TossReceiver],S.TossReceiver==1,S.TossAge);
            return;
        }
        if(L.State==R::Lobby && S.DraftMode && S.Draft.Phase>Yard::DraftFlow::Off &&
            S.Draft.Phase<Yard::DraftFlow::Lineups)
        {
            Yard::MatchSquads Teams;
            if(Teams.loadDraft(S.Club[0],S.Club[1],S.Draft.First,S.Draft.Count,S.DraftPool,S.Draft.Seed))
                DrawDraft(S.Draft,Teams,Me);
            return;
        }
        Panel(-2400,-1600,6400,4100,Coal);
        if(Art[0])DrawTexture(Art[0].Get(),LeftEdge,TopEdge,1600*HudScale,900*HudScale,0,0,1,1);
        Panel(0,0,1600,900,FLinearColor(.003,.006,.013,.92));
        for(int K=0;K<3;++K)Slab(85+K*18,53,11,31,11,Volt);
        Caption(TEXT("RUSHYARD    /    ONLINE"),155,69,25,Paper,true,false);
        Caption(Backfield.eight?TEXT("8 V 8"):TEXT("7 V 7"),1470,69,25,Volt,true);
        if(L.State==R::Lobby && OnlineLineupUnit>=0)
        {
            DrawLineup(OnlineLineupUnit,true);
            return;
        }
        const bool DraftLineups=S.DraftMode && S.Draft.Phase==Yard::DraftFlow::Lineups;
        const TCHAR* Title=L.State==R::Menu?TEXT("PLAY A FRIEND"):L.State==R::Lobby?
            (DraftLineups?TEXT("SET YOUR STARTERS"):TEXT("CHOOSE TEAMS")):
            L.State==R::Waiting?TEXT("INVITE A FRIEND"):L.State==R::Enter?TEXT("JOIN GAME"):TEXT("CONNECTING");
        Caption(Title,800,183,77,White,true);
        auto Button=[&](float X,float Y,float W,const TCHAR* Label,bool Hot)
        {
            Slab(X,Y,W,92,13,Hot?Volt:Ink(TEXT("223047")));
            Caption(Label,X+W*.5f,Y+46,33,Hot?Coal:Paper,true);
        };
        if(L.State==R::Menu)
        {
            Button(305,315,990,TEXT("HOST KICKOFF"),L.Row==0);
            Button(305,425,990,TEXT("HOST DRAFT"),L.Row==1);
            Button(305,535,990,TEXT("JOIN GAME"),L.Row==2);
            Caption(L.Row==2?TEXT("Paste your friend's join code."):L.Row==1?
                TEXT("Pick clubs, draft ten players each, then set your starters."):TEXT("Create a private game and share the join code."),800,691,26,Paper);
        }
        else if(L.State==R::Lobby)
        {
            for(int I=0;I<2;++I)
            {
                const float X=445+710*I;
                const int C=S.Club[I];
                Slab(X-325,263,650,374,27,ClubInk[C]);
                Caption(I?TEXT("AWAY"):TEXT("HOME"),X,302,25,White,true);
                Crest(C,X,434,205);
                Caption(City[C],X,575,40,White,true);
                if(I==Me && !L.Local.Ready && !DraftLineups)
                {
                    Caption(TEXT("<"),X-244,434,61,Volt,true);
                    Caption(TEXT(">"),X+244,434,61,Volt,true);
                }
                if(I==Me && !L.Local.Ready && (!S.DraftMode || DraftLineups))
                {
                    Button(X-319,650,312,TEXT("X   SET LINEUP"),false);
                    Button(X+7,650,312,TEXT("A   READY"),true);
                }
                else if(I==Me && !L.Local.Ready)
                    Button(X-319,650,638,TEXT("A   LOCK CLUB"),true);
                else Button(X-319,650,638,I==Me?TEXT("READY   /   A TO UNDO"):
                    S.Locked[I]?TEXT("READY"):TEXT("CHOOSING..."),I==Me);
            }
        }
        else if(L.State==R::Connecting)Caption(TEXT("Joining your friend's game..."),800,435,33,Volt);
        else
        {
            const bool Hosting=L.State==R::Waiting;
            Caption(Hosting?TEXT("Share this 10-character code privately. Keep this screen open."):TEXT("Type or paste the 10-character code from your host."),800,308,27,White);
            Panel(302,365,996,151,Coal);
            const FString Code=L.Code();
            if(Code.IsEmpty())Caption(Hosting?TEXT("Creating your game..."):TEXT("Waiting for a code"),800,440,32,Dim);
            else Caption(Code,800,440,56,Volt,true);
            if(Hosting)Button(305,571,990,TEXT("C  /  A     COPY CODE"),Code.Len()==R::CodeLength);
            else
            {
                Button(305,571,481,TEXT("CTRL+V  /  Y     PASTE"),Code.Len()!=R::CodeLength);
                Button(814,571,481,TEXT("ENTER  /  A     JOIN"),Code.Len()==R::CodeLength);
            }
        }
        Caption(L.Notice,800,763,24,Gold);
        Caption(TEXT("ESC  /  B     BACK"),205,841,21,Dim,true);
        return;
    }
    const bool Attack=S.Role==Me;
    const int Phase=S.PhaseId;
    Slab(404,31,792,68,12,Coal);
    for(int I=0;I<2;++I)
    {
        const int C=S.Club[I],X=421+I*551;
        Slab(X,36,207,58,10,ClubInk[C]);
        Crest(C,X+35,64,50);
        Caption(ID3[C],X+97,65,25,Paper,true);
        Caption(FString::FromInt(S.Score[I]),X+167,65,35,White,true);
        if(I==Me)Panel(X+5,94,197,4,Volt);
    }
    Caption(FString::Printf(TEXT("Q%d   %d:%02d     %d & %d"),S.Period,S.Clock/60,S.Clock%60,S.Down,S.Need),800,64,26,Paper,true);
    auto Mark=[&](int I,const FString& Label,FLinearColor Color)
    {
        if(!Bodies[I] || !Bodies[I]->IsVisible())return;
        const auto At=Project(Bodies[I]->GetComponentLocation()+FVector(0,0,215));
        if(At.Z<=0)return;
        const float X=(At.X-LeftEdge)/HudScale,Y=(At.Y-TopEdge)/HudScale;
        Slab(X-30,Y-17,60,34,6,Coal);
        Caption(Label,X,Y,20,Color,true);
    };
    if(Phase==R::Live || Phase==R::Ready || Phase==R::Kick)Mark(S.Slot[Me],TEXT("YOU"),Volt);
    if(Attack && S.Passing)
    {
        const int Slots[]={1,2,3};
        for(int I=0;I<3;++I)Mark(Slots[I],FString::FromInt(I+1),White);
    }
    auto Prompt=[&](const FString& Label)
    {
        Slab(306,786,988,68,12,Coal);
        Caption(Label,800,820,26,Volt,true);
    };
    if(Phase==R::Book)
    {
        const int Count=Yard::Calls::size(!Attack),Page=L.Row/8;
        Slab(381,161,838,584,20,Coal);
        Caption(FString::Printf(TEXT("%s    /    %d OF %d"),Attack?TEXT("OFFENSE"):TEXT("DEFENSE"),Page+1,(Count+7)/8),800,213,35,Volt,true);
        for(int J=Page*8;J<FMath::Min(Page*8+8,Count);++J)
        {
            const int Y=278+(J%8)*54;
            if(J==L.Row)Slab(430,Y-25,740,49,9,Volt);
            const char* Name=Attack?Yard::Calls::Off[J].name:Yard::Calls::Def[J].name;
            Caption(UTF8_TO_TCHAR(Name),800,Y,28,J==L.Row?Coal:Paper,true);
        }
        Caption(S.Locked[1-Me]?TEXT("OPPONENT READY"):TEXT("OPPONENT CHOOSING"),800,710,20,Dim,true);
        Prompt(L.Local.Pick>=0?TEXT("LOCKED    /    BACKSPACE OR B TO CHANGE"):Attack?
            TEXT("LEFT / RIGHT   PAGE      ENTER / A   PICK      K   FIELD GOAL      P   PUNT"):TEXT("LEFT / RIGHT   PAGE      ENTER / A   PICK"));
    }
    else if(Phase==R::Kick && S.KickStep>=0)
    {
        if(Attack)
        {
            const int Value=S.KickStep==1?2*S.Power-100:S.KickStep==2?S.Accuracy:S.Aim;
            Panel(540,738,520,37,Coal);Panel(550,753,500,7,Dim);
            Panel(S.KickStep==1?1000:779,747,44,19,Volt);
            Panel(795+2.5f*FMath::Clamp(Value,-100,100),741,10,31,White);
            Prompt(S.KickStep==0?TEXT("AIM LEFT / RIGHT      SPACE OR A TO START"):S.KickStep==1?
                TEXT("SPACE OR A    /    SET POWER"):TEXT("SPACE OR A    /    LOCK ACCURACY"));
        }
        else Prompt(TEXT("WAITING FOR KICK"));
    }
    else if(Phase==R::Ready)Prompt(Attack?TEXT("SPACE OR A    /    SNAP"):TEXT("TAB OR B    /    SWITCH DEFENDER"));
    else if(Phase==R::Try)Prompt(Attack?TEXT("SPACE OR A    /    KICK       2 OR Y    /    GO FOR TWO"):TEXT("TOUCHDOWN    /    AWAITING CONVERSION"));
    else if(Phase==R::Dead)
    {
        if(S.Power>=0 && S.Power<Yard::PoolCount && S.Accuracy>=FPlayRecap::Recovery && S.Accuracy<=FPlayRecap::Takeaway)
        {
            const FString Result=S.Accuracy==FPlayRecap::Interception?TEXT("INTERCEPTION BY "):TEXT("FUMBLE RECOVERED BY ");
            const FString Gain=S.Accuracy==FPlayRecap::Recovery?FString::Printf(TEXT("   /   %+d YDS"),S.Aim):FString();
            Prompt(Result+RosterName(S.Power).ToUpper()+Gain);
            if(Attack)Caption(TEXT("SPACE OR A    /    NEXT PLAY"),800,872,17,White,true);
        }
        else Prompt(Attack?TEXT("SPACE OR A    /    NEXT PLAY"):TEXT("PLAY OVER"));
    }
    else if(Phase==R::Interval)Prompt(TEXT("END OF PERIOD"));
    else if(Phase==R::Final)Prompt(S.Score[Me]==S.Score[1-Me]?TEXT("FINAL    /    TIE       ENTER OR A TO EXIT"):S.Score[Me]>S.Score[1-Me]?TEXT("FINAL    /    YOU WIN       ENTER OR A TO EXIT"):TEXT("FINAL    /    YOU LOSE       ENTER OR A TO EXIT"));
    else if(S.Contest[0]>=0)
    {
        Prompt(TEXT("TAP X TO WIN THE TACKLE"));
        for(int I=0;I<2;++I)Panel(540,734+I*20,520*FMath::Clamp(S.Contest[I],0,100)/100.f,14,I==int(!Attack)?Volt:Gold);
    }
    if(L.Leaving)
    {
        Slab(355,342,890,178,28,Coal);
        Caption(TEXT("END GAME FOR BOTH PLAYERS?"),800,404,42,Paper,true);
        Caption(TEXT("ENTER / A   LEAVE        ESC / MENU   KEEP PLAYING"),800,467,26,Volt,true);
    }
}
