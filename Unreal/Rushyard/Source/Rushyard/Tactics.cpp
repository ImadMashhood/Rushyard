#include "YardMode.h"
namespace Scheme=Yard::Calls;

void AYardHUD::SetScheme(int Index)
{
    DefenseCall=Index;
    const auto& D=Scheme::Def[Index];
    const float Side=(MatchNet.Active() || !PlayCorner?RoomFlipDefense:Flipped)?-1.f:1.f;
    for(int J:Yard::Scrimmage::Defense)if(PracticeActive(J))
    {
        auto& Cover=CoverFor(J);
        auto& A=Game.m[J];
        if(J==7 || J==8)
        {
            const auto Start=Game.m[Cover.mark].p;
            const float Shade=Start.x<0?-1.f:1.f;
            A.p={Start.x+Shade*(D.shade==2?.94f:-.74f),Start.y+(D.shade==3?4.65f:2.7f)};
            for(auto& R:Cover.history)R={Start,{}};
            Cover.zone=(Index>=3 && Index<=5)||Index==11;
        }
        if(J==13)
        {
            Cover.mark=3;Cover.zone=true;
            A.p={Side*3.35f,Game.spot+3.7f};
        }
        if(J==10)
        {
            Cover.mark=3;
            Cover.zone=Index==3 || Index==4 || Index==5 || Index==11;
            const auto Back=Game.m[3].p;
            for(auto& R:Cover.history)R={Back,{}};
            A.p.x=Practice.splitBack && !Cover.zone?Back.x-Side*.55f:Yard::limit(Back.x,-4.f,4.f);
        }
        if(Index==6 && J==10)A.p={.6f*Side,Game.spot+3.05f};
        if(Index==4 && (J==9 || J==(Backfield.eight?15:10)))A.p={Side*(J==9?-6.f:6.f),Game.spot+10.f};
        if(Index==5 && (J==7||J==8))A.p.y=Game.spot+6.3f;
        if(Index==7 && (J==10||J==13))A.p={Side*(J==10?5.5f:-5.5f),Game.spot+2.4f};
        if(J==D.rush || (Index==15 && J==10))
        {
            const float X=Index==14?2.95f:J==8?5.6f:J==13?3.8f:J==9?-.77f:.56f;
            A.p={Side*X,Game.spot+(D.delay>.4f?4.2f:2.1f)};
            if((PlayCorner || MatchNet.Active()) && UserCorner==J){UserCorner=7;Linebacker=false;}
        }
        if((PlayCorner || MatchNet.Active()) && Index!=4 && Index!=7 && J==10 && D.rush!=10 && Index!=15)A.p.x=-2.25f*Side;
        A.p.y=Yard::limit(A.p.y,Game.spot+.55f,Yard::FieldLength+Yard::EndZone-1.f);
        Cover.face=(Game.m[0].p-A.p).unit();
    }
    Game.ctrl=UserSlot();
}

bool AYardHUD::SchemeStep(int Slot,float Dt)
{
    if(!GameFlow || ((PlayCorner || MatchNet.Active()) && Slot==UserCorner) || Yard::Scrimmage::line(Slot) ||
       Game.block[Slot].other>=0 || Game.m[Slot].down>0 || Physical.Recovery[Slot].Active())return false;
    const int Plan=DefenseCall;
    const auto& D=Scheme::Def[Plan];
    auto& A=Game.m[Slot];
    const auto& QB=Game.m[0];
    auto& CoverageState=CoverFor(Slot);
    Yard::V Goal;
    const float Side=(MatchNet.Active() || !PlayCorner?RoomFlipDefense:Flipped)?-1.f:1.f;
    if(D.rush==Slot || Slot==ExtraBlitz || (Plan==15 && Slot==10))
    {
        Goal=QB.p+QB.v*.15f;
        if(Game.clock<D.delay)Goal=Lineup[Slot]+Yard::V{0,.8f};
        else if((Plan==9 || Plan==14) && A.p.y>Game.spot-1.1f && QB.p.y<Game.spot-1.f)
            Goal={Side*(Plan==9?4.15f:3.35f),Game.spot-1.65f};
        else if(Plan==15 && A.p.y>Game.spot-.2f)Goal.x+=(Slot==9?1.7f:-1.7f)*Side;
    }
    else if(Slot==10 && Plan==6)
    {
        const bool Break=QB.p.y>Game.spot-1.55f || (QB.v.y>2.f && FMath::Abs(QB.p.x)>2.5f);
        Goal=Break?QB.p+QB.v*.26f:Yard::V{QB.p.x+QB.v.x*.37f,Game.spot+1.2f};
    }
    else if(Plan==7 && (Slot==10||Slot==13))
        Goal={QB.p.x*.55f+Side*(Slot==10?5.9f:-5.9f),Game.spot+.72f};
    else if(Plan==3 || Plan==4 || Plan==5 || Plan==11)
    {
        const bool Half=Plan==4 && (Slot==9 || Slot==(Backfield.eight?15:10));
        const bool Third=Plan==5 && (Slot==7||Slot==8||Slot==9);
        const bool High=Half||Third||Slot==15||(Slot==9 && Plan!=4);
        const float Lane=Half?(Slot==9?-7.f:7.f):Slot==8?9.f:Slot==7?-9.f:Slot==13?4.f:Slot==10?-3.f:0.f;
        Goal={Lane*Side+QB.p.x*.14f,Game.spot+(Slot==15&&!Half?16.f:High?11.8f:Plan==3?3.6f:6.f)};
        float Best=8;
        for(int J:{1,2,3})
        {
            const auto Ahead=Game.m[J].p+Game.m[J].v*.18f;
            const float Gap=(Ahead-Goal).length();
            if(Gap<Best){CoverageState.mark=J;Best=Gap;}
        }
        if(Best<8)Goal=Goal*.38f+(Game.m[CoverageState.mark].p+Yard::V{0,High?2.f:.45f})*.62f;
    }
    else return false;
    Goal.y=FMath::Min(Yard::FieldLength+Yard::EndZone-.6f,Goal.y);
    Goal.x=Yard::limit(Goal.x,-Yard::Sideline+.45f,Yard::Sideline-.45f);
    Backfield.approach(A,Goal,CoverageState.speedFor(Game),27,Dt);
    CoverageState.face=(QB.p-A.p).unit();
    return true;
}

// The first slot always takes the snap. Handing off the passing role swaps
// the two athletes and their ongoing strides at the mesh, never their positions.
bool AYardHUD::MeshPlay(float Dt)
{
    const int I=Practice.script;
    if(I<0 || Practice.phase!=Yard::PassPractice::Reading || Practice.ended || Game.committed)return false;
    const auto Action=Scheme::Off[I].action;
    const float Side=Practice.side;
    if(Action==Scheme::Read && Game.clock>.18f && !RelayStep)
    {
        RelayStep=1;
        const auto& End=Game.m[Side>0?12:11];
        if(FMath::Abs(End.p.x+End.v.x*.24f)<2.3f){LiveRun(0);return true;}
        Backfield.exchange=true;
    }
    if(!Scheme::relay(I) || RelayStep<0)return false;
    // Respect broken exchanges. A runner who is down cannot take the ball.
    const int Next=Action==Scheme::Jet || Action==Scheme::SlotPass?1:
        RelayStep==0?3:Action==Scheme::Flicker?3:RelayStep==1?1:2;
    auto& A=Game.m[Next];
    const auto& QB=Game.m[0];
    if(Game.clock>2.65f || Physical.Tick>=0 || QB.down>0 || A.down>0 ||
       Game.block[Next].other>=0 || Physical.Recovery[Next].Active())
    {
        RelayStep=-1;
        if(Physical.Tick<0){LiveRun(0);return true;}
        return false;
    }
    if(Action==Scheme::Double && RelayStep<2)
    {
        // The trailing wideout must already be moving to the second
        // exchange while the first one is taking place.
        Backfield.approach(Game.m[2],QB.p+Yard::V{-1.55f*Side,-.48f},5.6f,23,Dt);
    }
    if(Action==Scheme::Flicker && RelayStep==1 && Game.clock-ExchangeTime<.32f)
    {
        Backfield.approach(A,{0,Game.spot-4.3f},4.8f,25,Dt);
        return false;
    }
    Backfield.approach(A,QB.p+QB.v*.07f,8.6f,34.f,Dt);
    const bool Pitch=Action==Scheme::Flicker && RelayStep==1 && A.p.y<QB.p.y;
    // When the pads meet during a reverse, lateral space for two
    // outstretched gloves can exceed the usual hip-to-hip threshold.
    const bool WideExchange=(Action==Scheme::Reverse || Action==Scheme::Double) && RelayStep>0;
    const float MeshReach=(WideExchange && Game.clock-ExchangeTime>.32f)
        ?1.28f:.95f;
#if !UE_BUILD_SHIPPING
    if(Action==Scheme::Double && FParse::Param(FCommandLine::Get(),TEXT("BookCheck")) && FMath::RoundToInt(Game.clock*60)%15==0)
        UE_LOG(LogTemp,Display,TEXT("Double handoff target=%d gap=%.2f qb=%.2f,%.2f wr=%.2f,%.2f"),Next,(QB.p-A.p).length(),QB.p.x,QB.p.y,A.p.x,A.p.y);
#endif
    if((QB.p-A.p).length()>(Pitch?3.5f:MeshReach) || Game.clock-ExchangeTime<.10f)return false;
    Game.pitchStart=QB.p;Game.pitchTime=.17f;
    ++RelayStep;ExchangeTime=Game.clock;
    UE_LOG(LogTemp,Display,TEXT("Mesh call=%d step=%d slot=%d"),I,RelayStep,Next);
    if(Action==Scheme::Jet || (Action==Scheme::Reverse && RelayStep==2) ||
       (Action==Scheme::Double && RelayStep==3))
    {
        RelayStep=-1;LiveRun(Next);return true;
    }
    Swap(Game.m[0],Game.m[Next]);
    Swap(Movers[0],Movers[Next]);
    Swap(Backfield.stability[0],Backfield.stability[Next]);
    if(Action==Scheme::SlotPass || Action==Scheme::HalfPass || (Action==Scheme::Flicker && RelayStep==2))RelayStep=-1;
    return false;
}

void AYardHUD::SupportPlay(float Dt)
{
    if(Practice.script<0 || HasPick() || Practice.ended || Backfield.fumbled || RepCall)return;
    const auto& Call=Scheme::Off[Practice.script];
    if(Call.action==Scheme::Lateral && Game.carrier==1 && !RelayStep && Physical.Tick<0 &&
        !DuelMoves[0].Kind && !Practice.downOnCatch() && Practice.since<1.15f)
    {
        auto& Trail=Game.m[2];
        const auto& Catcher=Game.m[1];
        if(Trail.down>0 || Physical.Recovery[2].Active() || Game.block[2].other>=0)return;
        const auto Gap=Trail.p-Catcher.p;
        if(Gap.y<-.1f && Gap.length()<4.2f && Practice.since>.11f)
        {
            RelayStep=1;Game.pitchStart=Catcher.p;Game.pitchTime=.22f;LiveRun(2);
        }
    }
}
