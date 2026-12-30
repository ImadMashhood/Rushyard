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
        if((L.State==R::Lobby || L.State==R::Waiting) && OnlineLineupUnit>=0)
        {
            DrawLineup(OnlineLineupUnit,true);
            return;
        }
        const bool DraftLineups=S.DraftMode && S.Draft.Phase==Yard::DraftFlow::Lineups;
        const bool Lobby=L.State==R::Lobby || L.State==R::Waiting;
        if(!Lobby)Caption(L.State==R::Menu?TEXT("PLAY A FRIEND"):L.State==R::Enter?TEXT("JOIN GAME"):TEXT("CONNECTING"),800,183,77,White,true);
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
                TEXT("Random uniforms. Pick ten players each, then set your starters."):TEXT("Create a private game and share the join code."),800,691,26,Paper);
        }
        else if(Lobby)
        {
            const bool Wait=L.State==R::Waiting;
            const bool PS=YardSony::Active();
            Caption(S.DraftMode?(DraftLineups?TEXT("SET STARTERS"):TEXT("DRAFT LOBBY")):TEXT("KICKOFF LOBBY"),85,134,43,White,true,false);
            if(Wait)
            {
                Caption(L.Entry.IsEmpty()?TEXT("CREATING CODE"):L.Entry,800,134,39,Volt,true);
                Slab(938,106,282,57,9,Ink(TEXT("223047")));
                Caption(PS?TEXT("R1   COPY CODE"):TEXT("C / RB   COPY CODE"),1079,135,20,White,true);
            }
            else Caption(TEXT("2 / 2    CONNECTED"),800,135,25,Volt,true);
            Caption(Wait?TEXT("1 / 2"):DraftLineups?TEXT("LINEUPS"):S.DraftMode?TEXT("40 PLAYERS"):TEXT("TEAMS"),1390,135,22,Paper,true);
            DrawClubCards(S.Club,true);
            for(int I=0;I<2;++I)
            {
                const float X=I?432:1168;
                if(I!=Me || L.Local.Ready)
                    Button(X-324,656,648,I==Me?(PS?TEXT("READY    /    CROSS TO UNDO"):TEXT("READY    /    A TO UNDO")):
                        Wait?TEXT("WAITING FOR PLAYER"):S.Locked[I]?TEXT("READY"):TEXT("NOT READY"),I==Me);
                else if(S.DraftMode && !DraftLineups)
                    Button(X-324,656,648,PS?TEXT("CROSS   READY TO DRAFT"):TEXT("ENTER / A   READY TO DRAFT"),true);
                else
                {
                    Button(X-324,656,314,PS?TEXT("SQ   LINEUP"):TEXT("X   LINEUP"),false);
                    Button(X+5,656,319,PS?TEXT("CROSS  READY"):TEXT("A   READY"),true);
                    if(!S.DraftMode)
                    {
                        Slab(X-154,765,308,48,9,Ink(TEXT("223047")));
                        Caption(PS?TEXT("TRIANGLE   RANDOM"):TEXT("R / Y   RANDOM"),X,790,21,Volt,true);
                    }
                }
            }
            if(S.DraftMode && !DraftLineups)
                Caption(TEXT("Uniforms are assigned randomly. Both players draft from the same 40 athletes."),800,790,21,Dim,true);
            Caption(PS?TEXT("CIRCLE   BACK"):TEXT("ESC / B   BACK"),180,855,20,Dim,true);
            Caption(L.Notice.IsEmpty()?(S.DraftMode?TEXT("Both players must be ready to continue."):PS?TEXT("LEFT / RIGHT   Change team       SQUARE   Lineup       CROSS   Ready"):TEXT("LEFT / RIGHT   Change team       X   Lineup       ENTER / A   Ready")):L.Notice,800,855,19,Paper,true);
            return;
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
    // Simulation is always offense-first. Only the display follows this seat.
    // Keep these overrides scoped so drawing can never hand control to the CPU.
    TGuardValue<bool> DefenseView(PlayCorner,S.Role!=Me);
    TGuardValue<int> SeatView(ControlSeat,int(S.Role!=Me));
    TGuardValue<int> ClubView(LocalClub,Squads.clubs[Me]);
    TGuardValue<bool> PadView(UsingPad,RoomUsingPad || YardSony::Active());
    DrawMatch();
    if(S.PhaseId==R::Book)
    {
        Slab(65,313,728,53,9,Coal);
        Caption(L.Local.Pick>=0?(S.Locked[1-Me]?TEXT("BOTH READY"):TEXT("LOCKED    /    B OR BACKSPACE TO CHANGE")):
            S.Locked[1-Me]?TEXT("OPPONENT READY"):TEXT("OPPONENT CHOOSING"),429,340,21,Volt,true);
    }
    if(L.Leaving)
    {
        Slab(355,342,890,178,28,Coal);
        Caption(TEXT("END GAME FOR BOTH PLAYERS?"),800,404,42,Paper,true);
        Caption(TEXT("ENTER / A   LEAVE        ESC / MENU   KEEP PLAYING"),800,467,26,Volt,true);
    }
}
