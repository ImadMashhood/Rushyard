#include "YardMode.h"
#include "GameFramework/PlayerController.h"

void AYardHUD::StepAirDives(float Dt)
{
    const bool Requested=AirDivePressed;
    AirDivePressed=false;
    if(!Game.passing || !Practice.airborne || Practice.ended || Practice.grid>=0)return;
    const int Selected=UserSlot();
    // One automatic layout per side. A user's own dive always has priority.
    bool Occupied[2]={};
    for(int I=0;I<Yard::lineupSize();++I)
        if(PracticeActive(I) && (AirMoves[I].Diving() || (Requested && I==Selected)))
            Occupied[Yard::offense(I)]=true;
    for(int J=0;J<Yard::lineupSize();++J)
    {
        if(!PracticeActive(J))continue;
        auto& P=Game.m[J];
        auto& M=AirMoves[J];
        auto& State=Gloves.diver[J];
        if(P.down>0 || Physical.Recovery[J].Active() ||
           (Physical.Tick>=0 && (J==Physical.Actor[0] || J==Physical.Actor[1])))
        {
            M={};continue;
        }
        if(!M.Diving())
        {
            const bool Manual=Requested && J==Selected;
            if(!Manual)
            {
                if(Occupied[Yard::offense(J)] || J==Selected || Game.block[J].other>=0 || PassFilm || (PassCheck &&
                   !FParse::Param(FCommandLine::Get(),TEXT("AirDiveCheck"))))continue;
                // Let ordinary receiving and coverage handle easy balls.
                // Keep teammates on their feet for the next deflection.
                if(!Practice.loose && Yard::offense(J) && J!=Game.receiver &&
                   Practice.left(Game)>.02f && (Game.m[Game.receiver].p-Practice.meet).length()<2.f)continue;
                if(!Practice.loose && J==Game.receiver &&
                   (Practice.heightAt(Practice.catchTime)>.85f || Practice.left(Game)>.4f))continue;
                if((DrillTick+J)%3 || Game.travel-Practice.originTime<.085f)continue;
            }
            const auto Plan=Yard::AirDivePlan::find(Game,Practice,J);
            if(!Manual && !Plan.autoReach(P.p,Practice.loose))continue;
            Occupied[Yard::offense(J)]=true;
            Yard::V Aim=Plan.axis;
            if(!Plan.assisted())
            {
                const int Keys=MoveHeld|MovePending;
                Yard::V Stick{float(!!(Keys&8))-float(!!(Keys&2)),float(!!(Keys&1))-float(!!(Keys&4))};
                if(!Keys)Stick={PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftX),
                                 PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)};
                Aim=ViewToField(Stick);
            }
            Game.detach(J,.18f);
            if(J==Selected)CoverMove={};
            State={};State.plan=Plan;
            M.Begin(FDuelMove::Dive,Aim,P.v,FieldHeading(),Movers[J].Yaw);
            if(Plan.assisted()){M.Speed=Plan.speed; M.Windup=Plan.plant;}
            if(J==Game.receiver)Practice.intent=Yard::PassPractice::LayoutCatch;
            UE_LOG(LogTemp,Display,TEXT("Air dive slot=%d user=%d assisted=%d ticks=%d height=%.2f"),
                J,int(Manual),int(Plan.assisted()),Plan.arrival,Plan.height);
            // This frame's normal locomotion has already been integrated.
            State.plan.lastRoot=P.p;
        }
        else
        {
            // Discard steering from route/coverage AI. lastRoot includes
            // the previous tick's actual crowd and collision displacement.
            P.p=State.plan.lastRoot;
            M.Advance(P,Dt);
            P.p.x=FMath::Clamp(P.p.x,-Yard::Sideline-5.5f,Yard::Sideline+5.5f);
            P.p.y=FMath::Clamp(P.p.y,-Yard::BackLine,Yard::FieldLength+Yard::BackLine);
            if(M.Landed())
            {
                Physical.Detach(J,34);
                P.down=.62f;
                M={};
            }
        }
    }
}
