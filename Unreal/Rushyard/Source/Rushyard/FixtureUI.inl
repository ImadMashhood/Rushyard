// Stadium broadcast frame. All positions are in the same safe canvas as the playbook.
void AYardHUD::DrawPeriod()
{
    const auto& M=MatchClock;
    const int T=FMath::CeilToInt(M.seconds);
    Slab(1066,24,137,57,11,Coal);
    Caption(M.overtime()?FString::Printf(TEXT("OT %d"),M.period-4):FString::Printf(TEXT("Q%d"),M.period),
        1103,52,21,Volt,true);
    Caption(M.overtime()?FString::Printf(TEXT("%d / 2"),M.otLeg+1):FString::Printf(TEXT("%d:%02d"),T/60,T%60),
        1166,52,23,T<=30 && !M.overtime()?Gold:Paper,true);
    for(int Side=0;Side<2;++Side)
    {
        const int Club=Side?M.rival(Downs.home):Downs.home;
        for(int J=0;J<3;++J)Panel(545+Side*351+J*17,87,13,4,J<M.breaks[Club]?Paper:Ink(TEXT("243444")));
    }
    if(M.breaks[LocalClub]>0 && M.runoff>0 && !M.tryPlay && (CallingPlay || Practice.ended))
    {
        Slab(1065,90,224,32,7,Coal);
        Caption(UsingPad?TEXT("LS   SAVE 10 SEC"):TEXT("T   SAVE 10 SEC"),1179,106,16,Gold,true);
    }
    if(BreakNotice>0){Slab(685,121,224,38,7,Coal);Caption(TEXT("TIMEOUT"),800,140,22,Volt,true);}
}
void AYardHUD::DrawCallExtras()
{
    const bool Cpu=PlayCorner;
    if(!Cpu && !MatchClock.tryPlay)
    {
        Slab(878,375,648,50,10,Coal);
        Caption(UsingPad?TEXT("LT   PUNT"):TEXT("P   PUNT"),975,400,22,Paper,true);
        Panel(1068,386,2,27,Dim);
        const float Yds=Yard::yards(Yard::FieldLength-Downs.spot)+17.f;
        Caption(FString::Printf(TEXT("%s   FIELD GOAL    /    %d YDS"),UsingPad?TEXT("RS"):TEXT("K"),FMath::RoundToInt(Yds)),
            1292,400,22,Yds>62?Dim:Volt,true);
    }
    if(MatchClock.tryPlay){Slab(409,375,250,50,10,Coal);Caption(TEXT("2 PT FROM 5"),539,400,23,Volt,true);}
    else if(MatchClock.breaks[LocalClub]>0)
    {
        Slab(404,375,344,50,10,Coal);
        Caption(FString::Printf(TEXT("%s    TIMEOUT   /   %d LEFT"),UsingPad?TEXT("LS"):TEXT("T"),MatchClock.breaks[LocalClub]),580,400,19,Paper,true);
    }
}

void AYardHUD::DrawFixture()
{
    using R=Yard::MatchRules;
    using ST=Yard::SpecialTeams;
    const auto& M=MatchClock;
    const auto& K=Kicks;
    if(!KickActive)
    {
        const int A=M.openingReceiver,B=M.other;
        const bool Mirror=A==Yard::MirrorClub || B==Yard::MirrorClub;
        auto Label=[&](int Team){return Mirror?(Team==Downs.home?TEXT("HOME"):TEXT("AWAY")):ID3[Squads.brand(Team)];};
        const bool Final=M.screen==R::Final,Try=M.screen==R::Conversion;
        const int Best=Downs.points[A]>Downs.points[B]?A:B;
        Panel(-1600,-900,4900,2700,FLinearColor(0,0,.01,.64f));
        const int Top=Final?60:220;
        Slab(307,Top,966,66,20,Volt);
        FString Heading=Final?FString::Printf(TEXT("FINAL    /    %s WIN"),Mirror?Label(Best):City[Squads.brand(Best)]):
            Try?TEXT("TOUCHDOWN    /    TRY FOR POINTS"):
            M.overtime()?FString::Printf(TEXT("OVERTIME %d    /    %s BALL"),M.period-4,Label(M.otOffense())):
            M.period==3?TEXT("HALFTIME"):FString::Printf(TEXT("END OF QUARTER %d"),M.period-1);
        Caption(Heading,800,Top+33,34,Coal,true);
        for(int J=0;J<2;++J)
        {
            const int Club=J?B:A;
            const float X=290+J*490;
            Slab(X,Top+71,484,124,39,ClubInk[Squads.brand(Club)]);
            Crest(Club,X+95,Top+134,97);
            Caption(Label(Club),X+228,Top+134,51,White,true);
            Caption(FString::FromInt(Downs.points[Club]),X+394,Top+134,76,White,true);
            if(Final)
            {
                Panel(X+17,Top+203,482,438,Coal);
                Caption(TEXT("PLAYER"),X+46,Top+234,18,Dim,true,false);
                const TCHAR* Headings[]={TEXT("YDS"),TEXT("TD"),TEXT("C/A"),TEXT("SK"),TEXT("INT"),TEXT("FG")};
                for(int Col=0;Col<6;++Col)Caption(Headings[Col],X+221+Col*46,Top+234,17,Volt,true);
                for(int I=0;I<10;++I)
                {
                    const auto& S=Stats.Player[Club][I];
                    const FString Name=RosterName(Squads.player(Club,I)).ToUpper();
                    const float Y=Top+271+I*36;
                    if(I%2==0)Panel(X+34,Y-16,448,32,Ink(TEXT("14222E")));
                    Caption(Name,X+46,Y,FMath::Clamp(295.f/Name.Len(),11.f,17.f),White,true,false);
                    int Col=0;
                    for(int Value:{FMath::RoundToInt(S.Yards),S.TD,S.Completions,S.Sacks,S.Picks,S.FG})
                    {
                        Caption(Col==2?FString::Printf(TEXT("%d/%d"),Value,S.Attempts):FString::FromInt(Value),
                            X+221+Col*46,Y,16,Paper,true);
                        ++Col;
                    }
                }
            }
        }
        const int Y=Top+(Final?660:214);
        Slab(294,Y,994,66,16,Coal);
        const FString Tip=Final && MatchNet.Active()?(YardSony::Active()?TEXT("CROSS    RETURN TO LOBBY"):TEXT("ENTER / A    RETURN TO LOBBY")):Final?(UsingPad?TEXT("A    MAIN MENU               MENU    OPTIONS"):TEXT("ENTER    MAIN MENU              ESC    OPTIONS")):
            Try?(LocalClub!=M.scoring?TEXT("OPPONENT CHOOSING TRY"):UsingPad?TEXT("A   EXTRA POINT             Y   GO FOR TWO"):TEXT("ENTER   EXTRA POINT             2   GO FOR TWO")):
            UsingPad?TEXT("A    CONTINUE"):TEXT("ENTER    CONTINUE");
        Caption(Tip,800,Y+33,23,Paper,true);
        return;
    }
    DrawStrip();
    if(K.stage==ST::Done)
    {
        const TCHAR* Texts[]={TEXT(""),TEXT("RETURN"),TEXT("RECOVERY"),TEXT("FAIR CATCH"),TEXT("TOUCHBACK"),TEXT("OUT OF BOUNDS"),TEXT("DOWNED"),TEXT("GOOD"),TEXT("NO GOOD")};
        Slab(610,112,380,59,14,Coal);
        Caption(K.outcome==ST::Good?(K.kind==ST::ExtraPoint?TEXT("GOOD    +1"):TEXT("GOOD    +3")):K.blocked?TEXT("BLOCKED"):Texts[K.outcome],800,142,32,Volt,true);
        return;
    }
    if(MatchNet.Active()?(MatchNet.View.Flags&FMatchLink::Landing)!=0:K.stage==ST::Flight && K.fieldable() && !K.blocked && !K.hops)DrawLandingRing(K.landing);
    DrawSelection();
    if(K.blocked && K.stage==ST::Loose)
    {
        Slab(631,124,338,44,9,Coal);
        Caption(TEXT("BLOCKED   /   LIVE BALL"),800,146,22,Volt,true);
    }
    if(!PlayCorner && K.stage==ST::Ready)
    {
        // A dotted projected line stays in world space as the player aims.
        const Yard::V Land=K.preview(KickAim,KickPower);
        const float Span=(Land-K.place).length();
        const float Tilt=FMath::Tan(K.angle());
        for(int I=1;I<=40;++I)
        {
            const float T=I/40.f;
            const auto Q=K.place+(Land-K.place)*T;
            const FVector Pos=Project(FVector(Q.y*100,Q.x*100,13+100*T*(1-T)*Span*Tilt));
            const float X=(Pos.X-LeftEdge)/HudScale,Y=(Pos.Y-TopEdge)/HudScale;
            if(Y>92 && Y<830)Disc(X,Y,I==40?6:2.6f,I%4?Paper:Volt);
        }
        if(!KickPhase && K.goal())
        {
            Panel(56,526,418,49,Coal);
            Caption(UsingPad?TEXT("X   FAKE PASS        Y   FAKE RUN"):TEXT("1   FAKE PASS        2   FAKE RUN"),265,550,20,Volt,true);
        }
        Panel(56,582,418,236,Coal);
        Panel(56,582,7,236,Volt);
        Caption(KickPhase==0?TEXT("AIM"):KickPhase==1?TEXT("LOCK POWER"):TEXT("LOCK ACCURACY"),89,618,28,Paper,true,false);
        Caption(UsingPad?TEXT("A"):TEXT("SPACE"),416,618,19,Volt,true);
        for(int J=0;J<2;++J)
        {
            const float Y=680+J*66;
            Caption(J?TEXT("ACCURACY"):TEXT("POWER"),89,Y-20,16,Dim,true,false);
            Panel(89,Y,345,12,Ink(TEXT("384858")));
            if(J)
            {
                Panel(241,Y,41,12,Ink(TEXT("699040")));
                Panel(259,Y-3,4,18,Volt);
                if(KickPhase==2)Panel(258+170*KickAccuracy,Y-6,7,24,Paper);
            }
            else
            {
                Panel(89,Y,345*KickPower,12,KickPhase?Volt:Dim);
                Panel(87+345*K.cpuPower(),Y-4,4,20,Paper);
                Caption(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(KickPower*100)),410,Y-20,17,Paper,true);
            }
        }
        Caption(UsingPad?TEXT("LEFT STICK    /    DIRECTION"):TEXT("A   D    /    MOUSE    /    DIRECTION"),89,789,16,Dim,true,false);
    }
    else if(PlayCorner && !K.goal() && K.stage!=ST::Loose)
    {
        Slab(568,120,457,43,9,Coal);
        Caption(K.fair?TEXT("FAIR CATCH CALLED"):K.stage==ST::Ready?TEXT("RECEIVE KICK"):UsingPad?TEXT("Y   FAIR CATCH"):TEXT("F   FAIR CATCH"),800,141,20,Volt,true);
    }
    if(K.muffed && !K.blocked){Slab(674,176,244,43,9,Coal);Caption(TEXT("MUFFED"),800,197,22,Gold,true);}
}
