#pragma once
#include "CoreMinimal.h"
#include "Drive.h"

// One clock drives displacement, the skeleton and the whistle at 60 Hz.
struct FDuelMove
{
    enum EKind : uint8 { Idle, CutLeft, Retreat, CutRight, Dive, Spin, Hurdle, HitStick };
    EKind Kind=Idle;
    int Frame=0, Windup=0;
    float Speed=0, SideSign=0, EntryYaw=0;
    int SpinFrames=43, ExtraFrames=0;
    float Burst=1.f;
    float Momentum=0, CarryHeight=0;
    static constexpr float ChainMultiplier=1.25f; // +25% speed and clearance
    bool Boosted=false, Threat=false, Stretch=false, SoloRise=false;
    int FlightEnd() const {return SoloRise?188:60;}
    float Extension() const
    {
        return Diving() && Stretch ? FMath::SmoothStep(.05f,.54f,Flight())*(1-Rise()) : 0.f;
    }
    void ReadLane(const Yard::Man& Runner,const Yard::Man& Defender)
    {
        // Sample both paths through the plant and flight. An opponent in
        // the lane means carry through the shoulder, otherwise reach ahead.
        const float Delay=Windup/60.f;
        const auto Gap=Defender.p-Runner.p+(Defender.v-Entry*.55f)*Delay;
        const auto V=Axis*Speed-Defender.v;
        const float T=FMath::Clamp((Gap.x*V.x+Gap.y*V.y)/FMath::Max(.01f,V.x*V.x+V.y*V.y),0.f,.48f);
        const auto Miss=Gap-V*T;
        const float Along=Miss.x*Axis.x+Miss.y*Axis.y;
        const float Across=Miss.x*Axis.y-Miss.y*Axis.x;
        Stretch=FMath::Square(Along/1.55f)+FMath::Square(Across/.84f)>1.f;
    }
    bool Chain() const { return Hurdling() && Frame>=5 && Frame<47; }
    int AirTick() const { return Diving() && Frame>Windup && Frame<Windup+FlightEnd() ? Frame-Windup : 0; }
    Yard::V ExitVelocity{};
    bool Spinning() const { return Kind==Spin; }
    float SpinPhase() const { return FMath::Clamp(float(Frame)/SpinFrames,0.f,1.f); }
    Yard::V Axis{}, Entry{}, Outside{};

    bool Hurdling() const { return Kind==Hurdle; }
    float AirPhase() const { return FMath::Clamp((Frame-5)/42.f,0.f,1.f); }
    bool Diving() const { return Kind==Dive; }
    bool Landed() const { return Diving() && Frame>=Windup+29; }
    float Flight() const { return FMath::Clamp((Frame-Windup)/29.f,0.f,1.f); }
    float Rise() const { return FMath::SmoothStep(38.f,70.f,float(Frame-Windup)); }
    // Left/right measures span 20 and 21 source intervals at 29.97 Hz.
    // The retreat has a quicker brake than a full quarterback drop-back.
    int CutFrames() const { return (Kind==Retreat?47:Kind==CutLeft?40:42)+ExtraFrames; }
    float Cut() const { return FMath::Min(1.f,float(Frame)/CutFrames()); }

    void Begin(EKind Request,Yard::V Stick,Yard::V Velocity,float ViewYaw,float StartYaw,float TurnSide=1.f,int Agility=95)
    {
        const bool ChainDive=Request==Dive && Chain();
        const float Arc=AirPhase();
        *this=FDuelMove{};
        Boosted=ChainDive;
        if (Boosted) CarryHeight=65*4*Arc*(1-Arc);
        Kind=Request;
        if(Spinning() || Kind==CutLeft || Kind==CutRight || Kind==Retreat)
        {
            // Make the plant slower AND shorter. A longer animation by itself
            // would give the least agile runners the most lateral travel.
            const float Cost=FMath::Clamp((95-Agility)/55.f,0.f,1.f);
            ExtraFrames=FMath::RoundToInt(10.f*Cost);
            Burst=1.f-.55f*Cost;
        }
        Frame=0;
        Entry=Velocity;
        EntryYaw=StartYaw;
        const float Rad=FMath::DegreesToRadians(ViewYaw);
        const Yard::V Forward{FMath::Sin(Rad),FMath::Cos(Rad)};
        const Yard::V Right{Forward.y,-Forward.x};
        if (Spinning())
        {
            SideSign=TurnSide;
            Outside=Right*SideSign;
            // Hold the actual entry heading even when coming off a diagonal.
            Momentum=FMath::Clamp(Entry.length()/6.6f,0.f,1.f);
            // Two support transfers plus the free leg crossing behind.
            SpinFrames=44+ExtraFrames-FMath::RoundToInt(6.f*Momentum);
            Axis=Stick.length()>.2f ? Stick.unit() : Forward;
            Speed=(4.2f+2.4f*Momentum)*Burst;
            ExitVelocity=Axis*Speed;
            return;
        }
        if (Hurdling())
        {
            // Take off along momentum. At rest a jump is a short hop forward.
            Axis=Entry.length()>1.f ? Entry.unit() : Stick.length()>.2f ? Stick.unit() : Forward;
            Speed=FMath::Clamp(Entry.length(),2.4f,6.85f);
            SideSign=TurnSide;
            return;
        }
        if (Diving())
        {
            // Lock the exact aim at the plant. A sidestep after this can beat the dive.
            Axis=Stick.length()>.2f ? Stick.unit() : Forward;
            // A turn to chase a runner behind you needs a longer plant.
            const float Angle=FMath::RadiansToDegrees(FMath::Atan2(Axis.x,Axis.y));
            Windup=8+FMath::RoundToInt(FMath::Abs(FMath::FindDeltaAngleDegrees(StartYaw,Angle))/15.f);
            Speed=6.1f+.33f*FMath::Max(0.f,Entry.x*Axis.x+Entry.y*Axis.y);
            if (Boosted) { Windup=4; Speed*=ChainMultiplier; }
        }
        else
        {
            SideSign=Kind==Retreat ? 0.f : Kind==CutLeft ? -1.f : 1.f;
            Axis=Kind==Retreat ? Forward*(-1.f) : Right*SideSign;
        }
    }

    bool Driving() const { return Kind==HitStick; }
    bool PowerHit() const { return Driving() && Momentum>0 && Frame<=13; }

    // Choose once at the button edge. Lead a crossing runner, then commit
    // to that line so a late change of direction can still beat the tackle.
    void BeginHit(const Yard::Man& Tackler,const Yard::Man& Target,Yard::V Stick,
                  float ViewYaw,float StartYaw,float Strength)
    {
        const auto Gap=Target.p-Tackler.p;
        const float Distance=Gap.length();
        const float Lead=FMath::Clamp((Distance-.55f)/12.f,0.f,.23f);
        const auto Aim=(Gap+Target.v*Lead).unit();
        // A trailing tackler needs closing speed even inside hit-stick range.
        // Commit once, without following a runner who cuts after the plant.
        const auto Along=Gap.unit();
        const float Pace=Target.v.length();
        const float Chase=Yard::Drive::dot(Tackler.v,Along);
        if(!Chain() && Distance<3.5f && Pace>2.5f && Chase>1.5f &&
           Yard::Drive::dot(Target.v,Along)>.68f*Pace &&
           (Stick.length()<.2f || Yard::Drive::dot(Stick.unit(),Aim)>.45f))
        {
            const float Reach=FMath::Clamp((Distance-.55f)/4.f,.09f,.32f);
            Begin(Dive,(Gap+Target.v*Reach).unit(),Tackler.v,ViewYaw,StartYaw);
            Windup=4;
            Speed=FMath::Clamp(7.9f+.45f*Chase,8.5f,11.6f);
            return;
        }
        if(Distance>1.95f || Chain())
        {
            if(Stick.length()<.2f)Stick=Aim;
            else if(Distance<4.5f && Yard::Drive::dot(Stick.unit(),Aim)>.55f)
                Stick=(Stick.unit()*.38f+Aim*.62f).unit();
            Begin(Dive,Stick,Tackler.v,ViewYaw,StartYaw);
            return;
        }
        *this=FDuelMove{};
        Kind=HitStick;
        Entry=Tackler.v;
        EntryYaw=StartYaw;
        Axis=Aim.length()>.5f?Aim:Gap.unit();
        const float Approach=Yard::Drive::dot(Entry,Axis);
        // A planted wrap gets a short step. A running hit drives through
        // the pads, with only forward momentum contributing to the burst.
        Momentum=FMath::SmoothStep(1.5f,5.8f,Approach);
        Speed=(Momentum>0?6.f+2.85f*Momentum:4.25f)*FMath::Clamp(.8f+.2f*Strength,.92f,1.1f);
    }

    void Advance(Yard::Man& Player,float Dt,Yard::V Steering={})
    {
        ++Frame;
        if (Driving())
        {
            const float Plant=FMath::SmoothStep(0.f,4.f,float(Frame));
            const float Exit=FMath::SmoothStep(12.f,22.f,float(Frame));
            Player.v=(Entry*(1-Plant)+Axis*(Speed*Plant))*(1-Exit)+Steering*(6.6f*Exit);
            if(Frame>=22) Kind=Idle;
        }
        else if (Spinning())
        {
            const float T=SpinPhase();
            // Carry momentum through the plant. Start moving off the
            // tackle line immediately and let live input pick the exit.
            const float Push=FMath::SmoothStep(.05f,.44f,T);
            const float Exit=FMath::SmoothStep(.48f,.96f,T);
            const Yard::V Forward{-Outside.y*SideSign,Outside.x*SideSign};
            const float Along=Axis.x*Forward.x+Axis.y*Forward.y;
            const float Carry=Entry.x*Forward.x+Entry.y*Forward.y;
            const float Escape=FMath::Lerp(.95f,3.35f+.75f*Momentum,Push);
            const float Drift=Along*(1.1f+Momentum)+Carry*.2f-1.25f;
            const float Transfer=FMath::SmoothStep(0.f,.3f,T);
            const Yard::V Plant=Entry*(.72f*(1-Transfer))+Outside*(Escape*Burst)+
                Forward*(Drift*Transfer);
            if (T>.25f)
            {
                const Yard::V Change=Steering*(6.6f*FMath::Lerp(Burst,1.f,Exit*Exit))-ExitVelocity;
                ExitVelocity=ExitVelocity+Change.unit()*FMath::Min(Change.length(),Dt*44.f*Burst);
            }
            Player.v=Plant*(1-Exit)+ExitVelocity*Exit;
            if (Player.v.length()>6.6f) Player.v=Player.v.unit()*6.6f;
            if (Frame>=SpinFrames) Kind=Idle;
        }
        else if (Hurdling())
        {
            const float Plant=FMath::SmoothStep(0.f,5.f,float(Frame));
            const float Recover=FMath::SmoothStep(47.f,56.f,float(Frame));
            const Yard::V Launch=Entry*(1-Plant)+Axis*(Speed*Plant);
            Player.v=Launch*(1-Recover)+Steering*(6.6f*Recover);
            if (Frame>=56) Kind=Idle;
        }
        else if (Diving())
        {
            const float Load=FMath::SmoothStep(0.f,float(Windup),float(Frame));
            const float Launch=FMath::SmoothStep(float(Windup-4),float(Windup),float(Frame));
            const float Slide=1.f-FMath::SmoothStep(28.f,44.f,float(Frame-Windup));
            // Transfer the last running step directly into takeoff. A
            // forward layout should never nearly stop before launching.
            const float Along=FMath::Max(0.f,Entry.x*Axis.x+Entry.y*Axis.y);
            const auto Approach=Entry*(1-Load)+Axis*(Along*.84f*Load);
            Player.v=Approach*(1-Launch)+Axis*(Speed*Launch*Slide);
            if (Frame>=Windup+(SoloRise?190:70)) Kind=Idle;
        }
        else
        {
            const bool Back=Kind==Retreat;
            const float T=Cut();
            // Brake on the outside foot, push, then gather. Carry some of
            // the incoming speed through a cut but kill it on a step back.
            const float Plant=FMath::SmoothStep(0.f,.24f,T);
            const float Push=FMath::SmoothStep(.16f,.41f,T)*(1-FMath::SmoothStep(.61f,1.f,T));
            const auto Through=Entry-Axis*(Axis.x*Entry.x+Axis.y*Entry.y);
            const auto BreakStep=Entry*(1-Plant)+Through*(Back?0.f:.50f*Plant)
                +Axis*((Back?4.45f:5.72f)*Push*Burst-.72f*FMath::Sin(PI*FMath::Min(T/.2f,1.f)));
            // Drive off the final planted cleat into held steering. Let a
            // player who released the controls settle rather than coasting.
            const float Exit=FMath::SmoothStep(Back?.63f:.66f,1.f,T);
            Player.v=BreakStep*(1-Exit)+Steering*(6.6f*Exit);
            if (T>=1) Kind=Idle;
        }
        Player.p=Player.p+Player.v*Dt;
    }
};
