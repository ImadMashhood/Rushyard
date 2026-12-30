#pragma once
#include "DuelMove.h"
#include "ShowdownData.h"
#include "../../../../tools/review_skeleton/KickCandidates.h"

// Only the preflight lottery uses prediction. Normal tackles always require a
// collider hit. Use the same clocks, ratings and rules regardless of seat.
struct FDuelContest
{
    enum EStyle { Classic, Clothesline, Moss, Double };
    EStyle Style=Classic;
    int Actors[3]={-1,-1,-1}, Round=0;
    bool HighWon=false,LowWon=false,Released=false,AirRoll=false,RunRoll=false;
    float LowGain=0;
    Yard::V ThirdStart{},Entry{},Spot{};
    FVector BallStart{};
    bool Special() const { return Style!=Classic && Beat>=0 && !Released; }
    bool SlamWon() const { return Style==Classic && Beat>=0 && !DefenderWins; }
    // The clothesline reversal is the kick thrown by the ball carrier.
    // A defender's classic dropkick and its spinebuster counter are separate.
    bool StepThrough() const {return Style==Clothesline && !DefenderWins && Beat>=0;}
    bool HitHigh() const { return Style==Double ? HighWon : DefenderWins; }
    int EndBeat() const { return Style==Moss?111:Style==Double && !DefenderWins?50:StepThrough()?69:18; }
    int Cue() const { return Style==Moss?24:Style==Double && !DefenderWins?21:Style==Clothesline && !DefenderWins?Impact:17; }
    const TCHAR* Name() const
    {
        if(Style==Moss)return TEXT("MOSSED");
        if(Style==Double)return Round?TEXT("DOUBLE TROUBLE     2 / 2     LOW"):TEXT("DOUBLE TROUBLE     1 / 2     HIGH");
        return Style==Clothesline?TEXT("CLOTHESLINE"):TEXT("DROP KICK");
    }
    bool Racing=false, DefenderWins=false, ChoseAttack=false, DodgeRolled=false;
    int Beat=-1, LastCut=-1000;
    float Time=0, Progress[2]{}, Gain[2]{}, NextPress=.40f;
    float Pulse[2]{},Shown[2]{},HoldResult=0;
    bool WasHeld=false;
    int Inputs=0;
    float CpuTapsPerSecond=4.f;
    void CpuTempo()
    {
        // Pick a pace before the race starts. No adjustment to player input.
        const float Roll=FMath::FRand();
        CpuTapsPerSecond=Roll<.28f?FMath::FRandRange(6.6f,8.f):FMath::FRandRange(3.4f,5.6f);
        NextPress=FMath::FRandRange(.21f,.39f);
    }
    Yard::V Start[2]{}, Line{};
    static constexpr int Impact=36, Release=24;
    static constexpr int FallEnd=50, FallRelease=Impact+2;
    // 30 source intervals at 50 Hz are 36 simulation ticks. Stop sampling
    // at contact. All follow-through comes from the physical bodies.
    static bool UseGEM()
    {
        static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("KickGEM"));
        return Enabled;
    }
    float KickSample(int Column) const
    {
        const auto& Data=UseGEM()?KickGEM:KickRTM;
        const float T=30*Phase();
        const int A=FMath::Min(29,int(T));
        return FMath::Lerp(Data[A][Column],Data[A+1][Column],T-A);
    }
    float KickTravel() const
    {
        return FMath::Clamp(KickSample(1)/(UseGEM()?KickGEM[30][1]:KickRTM[30][1]),0.f,1.f);
    }
    float KickHeight() const {return 98+KickSample(2)+12*Stage(21,34);}
    int ContactBeat() const { return DefenderWins ? Impact : Release; }
    bool Striking() const { return Special() || (Style==Classic && Beat>=0 && Beat<=ContactBeat()); }
    bool Stunned() const { return SlamWon() && Beat>Release && Beat<Release+3600; }
    float Phase() const { return FMath::Clamp(float(Beat)/Impact,0.f,1.f); }
    float Stage(float A,float B) const { return FMath::SmoothStep(A,B,float(Beat)); }
    float Flex(int Column) const
    {
        const float T=FMath::Clamp(13.f*Beat/Release,0.f,13.f);
        const int J=FMath::Min(12,int(T));
        return FMath::Lerp(DriveFlex[J][Column],DriveFlex[J+1][Column],T-J);
    }
    float DriveDown() const { return Stage(11,26); }
    float BeltHeight() const { return 104.f-62.f*DriveDown(); }

    static bool Intercept(const FDuelMove& M,const Yard::Man& RB,const Yard::Man& DB)
    {
        const auto Delta=RB.p-DB.p;
        const auto Relative=M.Axis*M.Speed-RB.v;
        const float Closing=Relative.x*M.Axis.x+Relative.y*M.Axis.y;
        const float Along=Delta.x*Relative.x+Delta.y*Relative.y;
        const float T=Along/FMath::Max(.01f,Relative.x*Relative.x+Relative.y*Relative.y);
        return T>=.04f && T<.47f && Closing>=9.5f && Closing-M.Speed>=2.8f &&
               (Delta-Relative*T).length()<.64f;
    }

    // Test the projected closest approach in the field plane, independent
    // of the camera. A lateral crossing need not meet the head-on dive gate.
    static float Arrival(const Yard::Man& Runner,const Yard::Man& Defender,Yard::V Velocity)
    {
        const auto Delta=Runner.p-Defender.p,Rate=Velocity-Runner.v;
        const float Speed=Rate.length();
        if(Speed<7.5f)return -1;
        const float TimeTo=Yard::Drive::dot(Delta,Rate)/(Speed*Speed);
        return TimeTo>.025f && TimeTo<.48f && (Delta-Rate*TimeTo).length()<.78f?TimeTo:-1;
    }
    void StartRace(const Yard::Drive& Game,int Runner=3,int Defender=10,EStyle Move=Classic,int Help=-1)
    {
        Style=Move;Actors[0]=Runner;Actors[1]=Defender;Actors[2]=Help;
        Entry=Game.m[Runner].v;
        Racing=true;
        Beat=-1;Time=HoldResult=0;CpuTempo();
        Progress[0]=Progress[1]=Pulse[0]=Pulse[1]=Shown[0]=Shown[1]=0;
        Round=Inputs=0;HighWon=LowWon=Released=DefenderWins=WasHeld=false;
        Start[0]=Game.m[Runner].p; Start[1]=Game.m[Defender].p;
        Line=(Start[1]-Start[0]).unit();
        Gain[0]=.072f+.0007f*Game.ability(Runner).secure;
        Gain[1]=.072f+.0007f*Game.ability(Defender).tackle;
        if(Line.length()<.5f) Line={0,1};
        Spot=(Start[0]+Start[1])*.5f;
        if(Move==Double)
        {
            ThirdStart=Game.m[Help].p;
            Spot=Start[0]+Entry*.16f;
            LowGain=.072f+.0007f*Game.ability(Help).tackle;
        }
        if(Move==Moss)
        {
            const auto& A=Game.ability(Runner);
            const auto& B=Game.ability(Defender);
            Gain[0]=.072f+.0007f*(.62f*A.hands+.38f*A.jump);
            Gain[1]=.072f+.0007f*(.55f*B.cover+.25f*B.hands+.2f*B.jump);
            Spot=Game.ball;
        }
    }
    // Noninteractive footage and automated drills can resolve without a human.
    void Resolve()
    {
        auto Wins=[this](float DefenseGain)
        {
            return FMath::FRand() < DefenseGain/(DefenseGain+Gain[0]);
        };
        HighWon=Wins(Gain[1]);
        LowWon=Style==Double && Wins(LowGain);
        DefenderWins=HighWon || LowWon;
        Beat=0;
        Racing=false;
    }
    void Tap(float Dt,int Seat,bool X,bool Second)
    {
        for(int K=0;K<2;++K)Pulse[K]=FMath::Max(0.f,Pulse[K]-Dt*6.7f);
        if(HoldResult<=0)
        {
            Time+=Dt;
            bool Press[2]={Seat!=1 && X,Seat==1?X:Seat==2 && Second};
            if(Seat!=2 && Time>=NextPress)
            {
                Press[1-Seat]=true;
                NextPress+=1.f/CpuTapsPerSecond;
            }
            for(int K=0;K<2;++K)if(Press[K])
            {
                Pulse[K]=1;
                Progress[K]=FMath::Min(1.f,Progress[K]+Gain[K]);
            }
            if(X)++Inputs;
            if(Time>=2.25f || Progress[0]>=1 || Progress[1]>=1)
            {
                DefenderWins=Progress[1]>Progress[0] ||
                    (Progress[1]==Progress[0] && (Seat==0 || (Seat==2 && Gain[1]>Gain[0])));
                HoldResult=.20f;
            }
        }
        for(int K=0;K<2;++K)Shown[K]+=FMath::Min(1.f,Dt*28)*(Progress[K]-Shown[K]);
        if(HoldResult<=0)return;
        HoldResult-=Dt;
        if(HoldResult>0)return;
        if(Style==Double && !Round)
        {
            HighWon=DefenderWins;
            Round=1;Time=0;Progress[0]=Progress[1]=Shown[0]=Shown[1]=0;Pulse[0]=Pulse[1]=0;
            Gain[1]=LowGain; CpuTempo();
            return;
        }
        if(Style==Double){ LowWon=DefenderWins; DefenderWins=HighWon || LowWon; }
        Beat=0;
        Racing=false;
    }

    // Only the contested finisher is paired. Stage the strike on the actual
    // approach line, then let the carrier fly under the contact solver.
    void Strike(Yard::Man& RB,Yard::Man& DB)
    {
        ++Beat;
        const float U=DefenderWins?KickTravel():Stage(0,12);
        const auto Target=(Start[0]+Start[1])*.5f;
        const auto Offset=Line*(DefenderWins?.535f:.29f);
        auto Place=[&](Yard::Man& P,Yard::V From,Yard::V To){
            const auto Next=From+(To-From)*U;
            P.v=(Next-P.p)*60.f;
            P.p=Next;
        };
        if (DefenderWins)
        {
            Place(RB,Start[0],Target-Offset);
            Place(DB,Start[1],Target+Offset);
            return;
        }
        // Slip one boot, catch the lead thigh and drive through the hips.
        const auto Side=Yard::V{Line.y,-Line.x};
        const auto Base=Target-Offset+Line*(.78f*Stage(10,26));
        const auto Pocket=Base+Line*(.60f+.18f*DriveDown());
        Place(RB,Start[0],Base);
        Place(DB,Start[1],Pocket+Side*(.33f*Stage(2,10)*(1-Stage(10,21))));
    }
};
