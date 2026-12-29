// Included in namespace Foundry. A walkable-looking open arcade under the
// sideline suites. Draw all shop graphics on a single atlas-backed section.
void MarketDeck(const Sector& S,Batch& Fin,Batch& Lit,Batch& Signs,Batch& Fans,int Side)
{
    FRandomStream Rand(9407+Side);
    const double Span=S.Width;
    const int N=12;
    const double W=Span/N;
    constexpr double Floor=1254;
    auto At=[&](double A,double D,double H){return S.At(A,D,Floor+H);};
    auto Box=[&](double A,double D,double H,double Wide,double Deep,double Tall,uint32 Tint)
    {
        Fin.Block(At(A,D,H),S.R*Wide,S.O*Deep,U*Tall,Tint);
    };
    auto StripLight=[&](double A,double D,double H,double Width,double Height,uint32 Tint,double Power)
    {
        Lit.Panel(At(A,D,H),S.R*Width,U*Height,Tint,{},Power);
    };
    constexpr uint32 Timber=0x874f31,Concrete=0x59616a;
    Box(0,1934,-20,Span,782,40,Concrete);
    Box(0,1557,-86,Span,32,117,Ink);
    Box(0,1934,386,Span,782,26,Coal);
    Box(0,2297,186,Span,21,375,Ink);
    Box(0,1544,376,Span,39,42,Steel);
    StripLight(0,1523,368,Span,4,0xffd59d,.18);
    for(int J=0;J<=N;J++)
    {
        const double Edge=(J-N*.5)*W;
        Box(Edge,1637,184,40,66,368,Coal);
        Box(Edge,1601,184,27,9,368,Steel);
        Box(Edge,1637,26,55,80,52,Concrete);
        Box(Edge,1637,345,59,82,58,Concrete);
        if(J==N)break;
        const double A=Edge+W*.5;
        // Safety rail, cable infill and drink ledge along the terrace.
        for(int K=0;K<6;K++)
        {
            const double L=Edge+K*W/6;
            Box(L,1548,54,5,5,108,Steel);
            Box(L,1548,6,12,12,12,Chrome);
        }
        for(double H:{29.,54.,79.,105.})
            Box(A,1547,H,W,4,H==105.?7:2,Chrome);
        Box(A,1575,101,W-24,32,7,Timber);
        Box(A,1831,358,W,24,35,Steel);
        Lit.Panel(At(A,1685,370),S.R*(W-88),S.O*14,0xffc077,{},.13);
        // Two exit aisles interrupt the food counters on each elevation.
        if(J==2 || J==9)
        {
            Box(A,2064,155,W-21,30,310,Steel);
            Box(A,2045,130,369,24,260,Ink);
            for(double D:{-1.,1.})
            {
                Box(A+195*D,2037,135,17,44,270,Chrome);
                StripLight(A+209*D,2012,137,6,244,Ice,.12);
                Box(A+D*312,2013,109,85,72,218,Coal);
                StripLight(A+D*312,1976,142,69,107,0x68c4ed,.046);
            }
            StripLight(A,2030,279,385,7,White,.20);
            StripLight(A,2024,244,78,26,0x40eb92,.11);
            for(int L=0;L<5;L++)Box(A,1962+L*14,3+L*7,330,14,7,Concrete);
        }
        else
        {
            const int Brand=(J+(J>=6?1:0)+Side)%4;
            constexpr uint32 Paint[]={0x9a3329,0x087257,0xd79124,0x22476b};
            const uint32 Hue=Paint[Brand];
            const double Awning=W-114;
            const auto Decal=[&](double L,double Depth,double H,double LengthCm,double Height,bool Menu)
            {
                Rect Region{(Brand%2)*.5+.002,(Brand/2)*.5+(Menu?.25:0)+.004,.496,.242};
                Signs.Panel(At(L,Depth,H),S.R*LengthCm,U*Height,White,Region,Menu?.72:1.);
            };
            Box(A,2197,148,W-61,30,296,Timber);
            Box(A,1932,48,Awning,78,96,Hue);
            Box(A,1922,99,Awning+17,87,9,Chrome);
            Box(A,1914,106,Awning+22,96,6,Timber);
            for(int L=0;L<29;L++)
                Box(A+Awning*((L+.5)/29.-.5),1890,45,9,7,82,Timber);
            StripLight(A,1886,88,Awning-6,5,0xffb971,.10);
            for(double D:{-1.,1.})
            {
                Box(A+D*(W*.5-46),2016,157,55,391,314,Ink);
                Box(A+D*(W*.5-46),1816,147,31,12,286,Hue);
                StripLight(A+D*(W*.5-46),1809,164,5,252,0xffcd8e,.15);
                // Menus, till and register displays.
                Box(A+D*183,2160,203,329,28,97,Ink);
                Decal(A+D*183,2143,204,313,78,true);
                Box(A+D*224,1915,120,33,14,24,Ink);
                StripLight(A+D*224,1906,123,28,14,Ice,.033);
                for(int K=0;K<4;K++)
                {
                    V Cup=At(A+D*(141+K*13),1907,109);
                    Fin.Tube(Cup,Cup+U*(13+K*4),5,K==0?Hue:White,6);
                }
                Fan(Fans,At(A+D*187,2039,39),S.R,S.O,Rand,false,Brand);
            }
            Box(A,1938,293,Awning+60,282,95,Coal);
            Box(A,1792,293,Awning+65,12,89,Hue);
            Decal(A,1784,294,358,89,false);
            for(double D:{-1.,1.})
            {
                for(int H:{270,282,294,306,318})
                    Box(A+D*278,1781,H,170,10,7,Timber);
            }
            StripLight(A,1784,248,Awning+60,5,0xffd987,.24);
            for(int K=-2;K<=2;K++)
            {
                V Light=At(A+K*145,1870,213+7*(K%2));
                Fin.Tube(Light,Light+U*46,1.2,Ink,5);
                Fin.Tube(Light,Light+U*13,15,Hue,8);
                Lit.Panel(Light-U*2,S.R*21,U*7,0xffbb69,{},.37);
            }
        }
        for(int K=0;K<12;K++)
        {
            if(Rand.FRand()<.35f)continue;
            double L=A+(K-5.5)*65+Rand.FRandRange(-9,9);
            bool Queue=Rand.FRand()<.57f;
            Fan(Fans,At(L,Queue?Rand.FRandRange(1765,1844):Rand.FRandRange(1612,1681),0),
                S.R,Queue?-S.O:S.O,Rand,false,J,true);
        }
    }
}
