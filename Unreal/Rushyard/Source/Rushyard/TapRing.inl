// Outside is always the user, inside is the other side, including returns.
        const int Mine=ControlSeat==1?1:0;
        const auto Blue=Ink(TEXT("48BFFF")),Red=Ink(TEXT("FF7159")),Track=Ink(TEXT("384655"));
        constexpr float X=1280,Y=676;
        const float Hit=Contest.Pulse[Mine];
        const bool Result=Contest.HoldResult>0;
        const bool Won=Contest.DefenderWins==(Mine==1);
        auto Ring=[&](float Radius,float Fraction,float Width,const FLinearColor& Tint)
        {
            constexpr int Steps=96;
            const float Angle=2*PI*FMath::Clamp(Fraction,0.f,1.f);
            for(int K=0;K<Steps && K*2*PI/Steps<Angle;++K)
            {
                const float A=K*2*PI/Steps;
                const float B=FMath::Min(Angle,(K+1)*2.f*float(PI)/Steps);
                Stroke(X+Radius*FMath::Sin(A),Y-Radius*FMath::Cos(A),
                    X+Radius*FMath::Sin(B),Y-Radius*FMath::Cos(B),Tint,Width);
            }
        };
        const float Radius=89+Hit*3;
        Disc(X,Y,102,Coal);
        Ring(Radius,1,11,Track);
        Ring(Radius,Contest.Shown[Mine],11,Volt);
        Ring(73,1,5,Track);
        Ring(73,Contest.Shown[1-Mine],5+Contest.Pulse[1-Mine]*3,Red);
        Ring(59,1-FMath::Min(1.f,Contest.Time/2.25f),2,Paper);
        if(Hit>0)
        {
            auto Flash=Volt;Flash.A=Hit;
            Ring(104+(1-Hit)*21,1,2+Hit*3,Flash);
        }
        // Use the local input device, independent of the attacking seat.
        const bool Sony=YardSony::Active();
        const bool Pad=Sony || UsingPad;
        const auto Fill=Result?(Won?Volt:Red):Sony?Ink(TEXT("252737")):Pad?Blue:Paper;
        if(Sony)
        {
            Disc(X,Y,41+8*Hit,Fill);
            const float R=17+4*Hit;
            const auto SquareColor=Result?Coal:Ink(TEXT("FFA7DA"));
            for(float Side:{-1.f,1.f})
            {
                Stroke(X-R-2,Y+Side*R,X+R+2,Y+Side*R,SquareColor,5);
                Stroke(X+Side*R,Y-R,X+Side*R,Y+R,SquareColor,5);
            }
        }
        else
        {
            if(Pad)Disc(X,Y,41+8*Hit,Fill);
            else Panel(X-33-4*Hit,Y-33-4*Hit,66+8*Hit,66+8*Hit,Fill);
            Caption(TEXT("X"),X,Y,49+15*Hit,Coal,true);
        }
        Slab(X-162,Y-144,315,34,9,Coal);
        Caption(Contest.Name(),X,Y-127,Contest.Style==FDuelContest::Double?16:21,Paper,true);
        Slab(X-95,Y+113,181,35,8,Coal);
        Caption(Result?(Won?TEXT("WON"):TEXT("LOST")):Sony?TEXT("TAP  SQUARE"):TEXT("TAP  X"),X,Y+130,22,Result&&!Won?Red:Volt,true);
        for(int K=0;K<2;++K)
        {
            const float Left=X+(K?128:-257);
            Slab(Left,Y-21,122,42,7,Coal);
            Caption(FString::Printf(TEXT("%s  %d%%"),K?(MatchNet.Active()?TEXT("RIVAL"):TEXT("CPU")):TEXT("YOU"),
                FMath::RoundToInt(Contest.Progress[K?1-Mine:Mine]*100)),Left+64,Y,19,K?Red:Volt,true);
        }
