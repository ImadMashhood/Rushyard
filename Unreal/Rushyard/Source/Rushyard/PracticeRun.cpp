#include "YardMode.h"
#include "TackleBalance.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

int AYardHUD::UserSlot() const
{
    if(KickActive)return KickUser;
    if(Backfield.fumbled && LooseSelection>=0)return LooseSelection;
    if(!PlayCorner && AirSelection>=0 && Game.passing && Practice.airborne)return AirSelection;
    if(MatchNet.Active() && HasPick())return Game.carrier;
    if(HasPick()) return PlayCorner ? Game.carrier : Backfield.chosen;
    if(PlayCorner) return UserCorner;
    if(Practice.phase==Yard::PassPractice::Miss && Game.receiver>0 && Game.receiver<Yard::lineupSize())
        return Game.receiver;
    return Game.passing && Practice.airborne ? Game.receiver : Game.carrier;
}

void AYardHUD::LiveRun(int Carrier,bool Picked,int Rusher)
{
    Backfield.sackEligible=Carrier==0 && !Picked && RunCall<0 && !Game.committed &&
        !Practice.airborne && !Backfield.spills && Game.m[0].p.y<Game.spot &&
        (Practice.phase==Yard::PassPractice::Reading || Practice.phase==Yard::PassPractice::Flight);
    if(Rusher>=0 && Practice.phase==Yard::PassPractice::Flight)
    {
        // The windup counts as an attempt only after release.
        if(Practice.attempts>0)--Practice.attempts;
        Game.travel=Game.duration=0;
    }
    if(Picked || MatchClock.kickRun || Backfield.spills)
        Recap.ReturnStart=Game.m[Carrier].p.y;
    if(Picked && !Backfield.spills)Backfield.interceptedBy=Carrier;
    Backfield.pickInGoal=Picked && !MatchClock.kickRun && !Backfield.spills &&
        Game.m[Carrier].p.y>=Yard::FieldLength;
    Backfield.run=true;
    Backfield.draw=-1; Backfield.burst=Backfield.diveContact=false;
    Backfield.afterWhistle=0;
    for(int J : Yard::Scrimmage::PlayersOnField)
    {
        // Preserve a live seal through the handoff. On a turnover all
        // blocking assignments must flip immediately.
        if(Picked || J==Carrier || Game.block[J].other==Carrier || !Yard::Scrimmage::line(J))
            Game.detach(J,0);
        Backfield.seek[J]=0;
    }
    for(float& RestTime:Backfield.cooldown)RestTime=0;
    Backfield.exchange=false;
    Practice.phase=Yard::PassPractice::Complete;
    Practice.since=Game.after=0;
    Practice.intent=Yard::PassPractice::AutoCatch;
    Practice.ended=Game.passing=Practice.airborne=Practice.charging=false;
    Practice.jump=0;
    Game.committed=true;
    Game.phase=Yard::Live;Game.call=Yard::None;
    Game.carrier=Carrier;Game.ball=Game.m[Carrier].p;
    ControlSeat=MatchNet.Active()?0:PlayCorner!=Picked?1:0;
    const bool KeepHit=!Picked && Physical.Actor[0]==Carrier && Physical.Tick>=0;
    // A rebound can go to the safety while the first pair is still down.
    // Retire their solved poses before choosing the new opponent. Otherwise
    // the old upright reference is swept through the grounded athlete.
    if(!KeepHit && Physical.Tick>=0)
    {
        for(int K=0;K<2;++K)
        {
            const int J=Physical.Actor[K];
            if(J<0)continue;
            const auto& Last=Physical.Result.Body[K];
            auto& Sample=Physical.Samples[J];
            Sample.Last=Sample.Older=Last;
            if((K?Physical.DefenderDown:Physical.Grounded) && Last.Hip[2]<.64f)
            {
                Game.m[J].down=.96f;
                Game.m[J].v={};
                if(J!=Carrier)Physical.Detach(J);
                if(!Physical.Recovery[J].Active()) Movers[J].Fall=1;
                if(J==Carrier){RepCall=Yard::Tackle;Practice.ended=true;}
            }
        }
    }
    const int Opp=Rusher>=0?Rusher:Picked?Backfield.pursuer(Game):Backfield.nearest(Game,Carrier,DeepCorner.active);
    if(Picked)
    {
        ReturnYaw=ViewYaw;
        DuelMoves[0]=DuelMoves[1]=CoverMove={};
        Backfield.chosen=Backfield.returnControl(Game);
    }
    if(!KeepHit)
    {
        Physical.ResetOne(Carrier,Opp,true);
        // The offline balance fallback has no sampled SOMA poses to carry over.
        if(Picked && Physical.Socket>=0)
            for(int J : {Carrier,Opp})
                Physical.Samples[J].Older=Physical.Samples[J].Last;
    }
    if(MatchNet.Active() && Yard::defense(UserCorner)==Picked)UserCorner=Opp;
    if(Rusher>=0 && (PlayCorner || MatchNet.Active()) && UserCorner==Rusher && CoverMove.Kind)
    {
        // The live tackle pair now owns the airborne defender's pose.
        if(CoverMove.Diving())Physical.Recovery[Rusher]={};
        DuelMoves[1]=CoverMove;CoverMove={};
    }
    Game.ctrl=UserSlot();
    RepStarted=true;
    DefenderReady=0;
    LastBallEdge=0;
    UE_LOG(LogTemp,Display,TEXT("Scrimmage carrier=%d user=%d pursuer=%d return=%d"),Carrier,Game.ctrl,Opp,int(Picked));
}

void AYardHUD::Pursuit(float Dt)
{
    Backfield.gather=FMath::Max(0.f,Backfield.gather-Dt);
    const bool Return=HasPick();
    if(Return && Backfield.turn<1)
    {
        Backfield.turn=FMath::Min(1.f,Backfield.turn+Dt/.68f);
        if(Backfield.turn<1) ViewYaw=ReturnYaw+FMath::FindDeltaAngleDegrees(ReturnYaw,180.f)*FMath::SmoothStep(0.f,1.f,Backfield.turn);
        else ViewYaw=180.f;
    }
    if(RepCall)return;
    for(int I : Yard::Scrimmage::PlayersOnField) if(PracticeActive(I) && Game.m[I].down>0)
    {
        Game.m[I].down=FMath::Max(0.f,Game.m[I].down-Dt);
        Game.m[I].v={};
    }
    const int Old=Physical.Actor[1];
    // Share the protection rules across handoffs, scrambles, catches and picks.
    int Busy=0, Claimed=0;
    for(int I : Yard::Scrimmage::PlayersOnField)
    {
        Game.block[I].shed=FMath::Max(0.f,Game.block[I].shed-Dt);
        Game.m[I].contact=FMath::Max(0.f,Game.m[I].contact-Dt);
        if(!PracticeActive(I) || Physical.Recovery[I].Active() || I==Physical.Helper) Busy|=1<<I;
    }
    const auto& Chase=DuelMoves[1];
    const bool Plant=Chase.Diving() && Chase.Frame<Chase.Windup;
    if(Physical.Tick>=0 || (Chase.Kind && !Plant) || Physical.ProneFrames) Busy|=1<<Old;
    if(CoverMove.Kind) Busy|=1<<CoverSlot();
    int Guards[8]{};
    float Priority[16]{};
    int Count=0;
    for(int J:Yard::Scrimmage::PlayersOnField)
    {
        if((Yard::defense(J))!=Return || J==Game.carrier || !PracticeActive(J))continue;
        // Let the teammate already in the pursuit lane claim the block.
        // A back beside the QB cannot screen a defender four yards upfield
        // as quickly as a receiver already shoulder to shoulder with him.
        float Best=1.e6f;
        const auto& Runner=Game.m[Game.carrier];
        const auto& Ally=Game.m[J];
        if(Ally.down<=0 && Game.block[J].other<0 && Game.block[J].shed<=0 && !(Busy&(1<<J)))
        {
            for(int K:Yard::Scrimmage::PlayersOnField)
            {
                if((Yard::defense(K))==Return || (Busy&(1<<K)) || Game.m[K].down>0 ||
                   Game.block[K].other>=0 || Game.block[K].shed>0)continue;
                const auto& Threat=Game.m[K];
                const auto Meet=Threat.p+Threat.v*.16f;
                const float Reach=(Meet-Ally.p-Ally.v*.10f).length();
                const float Danger=(Meet-Runner.p-Runner.v*.16f).length();
                Best=FMath::Min(Best,Reach+.55f*Danger);
            }
        }
        Priority[J]=Best;
        int K=Count++;
        while(K && Priority[Guards[K-1]]>Best){Guards[K]=Guards[K-1];--K;}
        Guards[K]=J;
    }
    for(int GIndex=0;GIndex<Count;++GIndex)
    {
        const int Guard=Guards[GIndex];
        const float Pace=Guard==0?7.f:Yard::offense(Guard)?8.35f:CoverFor(Guard).speedFor(Game);
        if(Guard==2 && Practice.script>=0 && Yard::Calls::Off[Practice.script].action==Yard::Calls::Lateral &&
           !RelayStep && Game.carrier==1 && Practice.since<1.15f && Game.m[2].down<=0 &&
           Game.block[2].other<0 && !(Busy&(1<<2)))
        {
            Backfield.approach(Game.m[2],Game.m[1].p+Yard::V{Practice.side*1.2f,-1.05f},8.65f,30,Dt);
            continue;
        }
        int Fallen=-1;
        const int Joined=Backfield.escortStep(Game,Guard,Busy,Pace,Dt,&Claimed,&Fallen);
        if(GameFlow && !Return && RunCall>=0 && Practice.script>=0 && !Backfield.spills && Practice.since<1.15f)
            Backfield.sealLane(Game,Guard,Yard::Calls::lane(Practice.script)*Practice.side,Dt);
        if(Fallen>=0)
        {
            Busy|=1<<Fallen;
            if(Fallen==Old)DuelMoves[1]={};
            if(Fallen==CoverSlot())CoverMove={};
            Physical.Detach(Fallen,FMath::RoundToInt(60*Game.m[Fallen].down));
            auto& Drop=Physical.Recovery[Fallen];
            if(Drop.Mode==2)
            {
                // Seed measured displacement with the pad impulse. Without
                // it a losing rusher would keep travelling through the guard.
                const auto Recoil=Game.m[Fallen].v;
                Drop.Previous.Hip[0]=Drop.Pose.Hip[0]-Recoil.y/60.f;
                Drop.Previous.Hip[1]=Drop.Pose.Hip[1]+Recoil.x/60.f;
            }
        }
        if(Joined==Old && Plant) DuelMoves[1]={};
        if(Joined>=0)
            UE_LOG(LogTemp,Display,TEXT("Return block escort=%d pursuer=%d carrier=%d duration=%.2f"),
                Guard,Joined,Game.carrier,Game.block[Guard].duration);
    }
    // A user diving from the second pursuit lane may already be flying
    // independently. The live pair can sweep that pose until it lands.
    const int User=CoverSlot();
    const auto& Solo=Physical.Recovery[User];
    const bool Reaching=(ControlSeat==1 || MatchNet.Active()) && Old!=User && CoverMove.Diving() &&
        !CoverMove.Landed() && !Solo.Ground && !Solo.Fade && !Solo.Released &&
        Game.block[User].other<0 && Physical.Tick<0 &&
        (Game.m[User].p-Game.m[Game.carrier].p).length()<2.15f &&
        (Game.m[Old].p-Game.m[Game.carrier].p).length()>.95f;
    const int Next=Reaching?User:Return?Backfield.pursuer(Game,Old):
        Backfield.nearest(Game,Game.carrier,DeepCorner.active,Old);
    const auto Near=(Game.m[Next].p-Game.m[Game.carrier].p).length();
    const auto Far=(Game.m[Old].p-Game.m[Game.carrier].p).length();
    const bool LateDive=DuelMoves[1].Diving() && DuelMoves[1].AirTick()>17;
    // Preserve airborne hurdle recovery. Once upright and free of the
    // original tackler, a nearby opponent can reach the runner mid-stumble.
    const bool FollowUp=Yard::followUpReady(Physical.Tick,Physical.Grounded,
        Physical.Resumed,LateDive,Far,Near) ||
        (Physical.Tick>=12 && Physical.Recovering && !Physical.Grounded && Far>1.55f && Near<1.15f &&
         Physical.Result.Body[0].Hip[2]>.74f && !DuelMoves[0].Hurdling());
    if(Old!=Next && !Physical.Grounded && !Backfield.fumbled && Game.m[Next].down<=0 &&
       (Reaching || !Physical.Recovery[Next].Active()) &&
       ((!Physical.ProneFrames && Physical.Tick<0 && !DuelMoves[1].Kind) || FollowUp) &&
       (Contest.Beat<0 || Contest.Released) && !Contest.Racing)
    {
        if(FollowUp)
        {
            if(LateDive || Physical.DefenderDown || Physical.Result.Body[1].Hip[2]<.78f)
            {
                Physical.Detach(Old);
                Game.m[Old].down=.72f;
                if(Physical.Socket<0) Movers[Old].Fall=1.f;
            }
            DuelMoves[1]={};
            Backfield.draw=-1;Backfield.diveContact=Backfield.burst=false;
            UE_LOG(LogTemp,Display,TEXT("Live pursuit handoff %d to %d distance=%.2f"),Old,Next,Near);
        }
        if(Contest.Released)Contest={};
        Physical.ProtectExit(Game.clock);
        Physical.ResetOne(Game.carrier,Next,true);
        DefenderReady=0;
    }
    if(Backfield.recoverySteps>0)--Backfield.recoverySteps;

    Game.ctrl=UserSlot();
    const auto& Carrier=Game.m[Game.carrier];
    // Reserve one supporting shoulder. Rank remaining pursuers once so
    // their assignments do not depend on who moved first this tick.
    int ChaseOrder[8]{},Rank[16]{},Total=0;
    float Cost[16]{};
    for(int J:Yard::Scrimmage::PlayersOnField)
    {
        const auto& M=Game.m[J];
        if(J==Physical.Actor[1] || J==Physical.Helper || !PracticeActive(J) ||
            Yard::defense(J)==Return || M.down>0 || Physical.Recovery[J].Active() ||
            Game.block[J].other>=0)continue;
        const auto Gap=Carrier.p-M.p;
        Cost[J]=(Gap+(Carrier.v-M.v)*.15f).length()-(J==Game.ctrl && Gap.length()<3.f?2.f:0.f);
        int K=Total++;
        while(K && Cost[ChaseOrder[K-1]]>Cost[J]){ChaseOrder[K]=ChaseOrder[K-1];--K;}
        ChaseOrder[K]=J;
    }
    for(int K=0;K<Total;++K)Rank[ChaseOrder[K]]=K+(Physical.Helper>=0);
    for(int J : Yard::Scrimmage::PlayersOnField)
    {
        if(J==Game.carrier || J==Physical.Helper || J==Physical.Actor[1] || !PracticeActive(J))continue;
        auto& M=Game.m[J];
        if(M.down>0 || Physical.Recovery[J].Active() || Game.block[J].other>=0 || (Yard::defense(J))==Return)continue;
        if((Yard::offense(J))==Return)
        {
            const auto Gap=Carrier.p-M.p;
            if(J!=Game.ctrl && !(MatchNet.Active() && J==UserCorner))
            {
                const float Lead=FMath::Clamp((Gap.length()-.8f)/13.f,0.f,.44f);
                const float Speed=Yard::defense(J)?CoverFor(J).speedFor(Game):J==0?6.7f:7.95f;
                const bool LastMan=!Return && (J==9 || J==Yard::DeepSlot) && M.p.y>Carrier.p.y;
                auto Aim=Backfield.spread?Backfield.cutoff(Carrier,M,Speed,Return?-1:1,LastMan):Carrier.p+Carrier.v*Lead;
                if(Rank[J] && Backfield.spread)
                {
                    const int ChaseRank=Rank[J];
                    const float Side=(ChaseRank&1?1.f:-1.f)*(Game.m[ChaseOrder[0]].p.x<Carrier.p.x?1.f:-1.f);
                    const float Across=Side*(1.6f+.48f*((ChaseRank-1)/2));
                    const float Up=(Return?-1.f:1.f)*(ChaseRank<3?.7f:ChaseRank<5?2.4f:-1.2f);
                    const float Blend=1.f-FMath::SmoothStep(4.f,10.f,Gap.length());
                    Aim=Aim*(1-Blend)+(Carrier.p+Carrier.v*.23f+Yard::V{Across,Up})*Blend;
                    Aim.x=FMath::Clamp(Aim.x,-Yard::Sideline+.4f,Yard::Sideline-.4f);
                }
                if(Return && MatchClock.kickRun && Kicks.kind==Yard::SpecialTeams::Kickoff &&
                   Gap.y>3.f && Rank[J] && (J==0 || J==1 || J==2))
                {
                    // Maintain two outside shoulders and a deeper safety until closing.
                    const float Weight=FMath::SmoothStep(3.f,8.f,Gap.y);
                    const float Edge=J==0?0.f:J==1?-4.3f:4.3f;
                    const Yard::V Lane{Yard::limit(Carrier.p.x+Carrier.v.x*.55f+Edge,-Yard::Sideline+.5f,Yard::Sideline-.5f),
                        Carrier.p.y-(J==0?6.f:3.5f)};
                    Aim=Aim*(1-Weight)+Lane*Weight;
                }
                if(Training.running() && Gap.length()>6.f)
                {
                    const auto Zone=Training.zone[J];
                    const float Move=FMath::Clamp(Zone.y-Carrier.p.y-4.f,0.f,3.f)/3.f;
                    Aim=Aim*(1-Move)+(Zone+Yard::V{FMath::Clamp(-Gap.x*.32f,-2.3f,2.3f),0})*Move;
                }
                const auto Pad=(M.p-Aim).unit()*.20f;
                Backfield.approach(M,Aim+Pad,Speed,29,Dt);
            }
            // A second shoulder can contribute while the first wrap is live.
            // The solver still owns the hips, grips and down determination.
            if((!Rank[J] || J==Game.ctrl) && Physical.Tick>=0 && !Physical.Grounded && !Physical.Resumed &&
                Gap.length()<(Physical.Recovering?1.13f:.92f) && Backfield.cooldown[J]<=0)
            {
                const auto Axis=Gap.unit();
                const float Closing=Yard::Drive::dot(M.v-Carrier.v,Axis);
                if(Closing>(Physical.Recovering?.25f:.85f))
                {
                    Physical.HelpImpulse=Axis*FMath::Clamp(Closing*.48f*Game.ability(J).driveHit(),1.35f,5.4f);
                    M.v=M.v*.34f;
                    Backfield.cooldown[J]=.65f;
                    UE_LOG(LogTemp,Display,TEXT("Assisted tackle actor=%d closing=%.2f"),J,Closing);
                }
            }
            Backfield.cooldown[J]=FMath::Max(0.f,Backfield.cooldown[J]-Dt);
        }

    }
}

// Collision for the rest of the drill, including players arriving while
// the main pair is already wrestling. Never displace a solved hip by hand.
void AYardHUD::Traffic(float Dt)
{
    auto& B=Backfield;
    const auto& Slots=Yard::Scrimmage::PlayersOnField;
    bool Fixed[16]{},Low[16]{};
    Yard::V Spine[16]{};
    float Weight[16]{},Width[16]{};
    for(int I:Slots)
    {
        if(!PracticeActive(I))continue;
        auto& M=Game.m[I];
        B.bump[I]=FMath::Max(0.f,B.bump[I]-Dt);
        const bool Pair=Physical.Tick>=0 && ((I==Physical.Actor[0] && !Physical.Resumed) ||
                    I==Physical.Actor[1] || I==Physical.Helper);
        Fixed[I]=Pair || M.down>0 || Physical.Recovery[I].Weight>.05f || (Physical.Securing && I==Game.receiver);
        auto& BalanceState=B.stability[I];
        const auto& Motion=Movers[I];
        const int Supports=int(Motion.Planted[0] || Motion.Supporting[0]) + 2*int(Motion.Planted[1] || Motion.Supporting[1]);
        Width[I]=CapWidth[I]>0?CapWidth[I]:1.f;
        Weight[I]=Yard::Pads::resistance(Width[I],Game.force[Yard::defense(I)][M.id],
            int(bool(Supports&1))+int(bool(Supports&2)));
        BalanceState.step(Dt,Supports,Fixed[I]);
        const int Mark=Game.block[I].other;
        if(Mark>=0 && Mark!=BalanceState.opponent)
        {
            const auto Away=(M.p-Game.m[Mark].p).unit();
            BalanceState.disturb(Away,FMath::Max(1.f,Yard::Drive::dot(Game.m[Mark].v-M.v,Away)),Game.ability(I).secure,true);
        }
        BalanceState.opponent=Mark;
        if(Pair && !BalanceState.paired)
        {
            const int OtherId=Physical.Actor[0]==I?Physical.Actor[1]:Physical.Actor[0];
            if(OtherId>=0)
                BalanceState.disturb((M.p-Game.m[OtherId].p).unit(),(M.v-Game.m[OtherId].v).length(),Game.ability(I).secure,false);
        }
        BalanceState.paired=Pair;
        if(!Fixed[I] && BalanceState.load>.06f && M.v.length()>BalanceState.speedLimit() &&
            !AirMoves[I].Diving() && Motion.Dive<.1f)
            M.v=M.v.unit()*BalanceState.speedLimit();
        const FVector Axis=Crown[I]-Landmarks[I][14];
        Low[I]=M.down>0 || (Fixed[I] && Axis.Size2D()>39 && Axis.Z<49);
        if(Low[I])Spine[I]=Yard::V{float(Axis.Y),float(Axis.X)}.unit();
        if(!Fixed[I] && B.havePrior && (M.p-B.prior[I]).length()<1.f)
        {
            // A clamped sideline position must not retain an outward stride.
            if(FMath::Abs(M.p.x)>=Yard::Sideline+5.48f && M.v.x*M.p.x>0)M.v.x=0;
        }
    }
    for(int Iter=0;Iter<3;++Iter)for(int I:Slots)for(int J:Slots)
    {
        if(J<=I || !PracticeActive(I) || !PracticeActive(J) ||
           Game.block[I].other==J)continue;
        auto& A=Game.m[I];auto& D=Game.m[J];
        const auto Delta=D.p-A.p;
        if(Yard::Pads::sq(Delta)>2.7f*2.7f)continue;
        const bool Primary=(Physical.Actor[0]==I && Physical.Actor[1]==J) ||
                           (Physical.Actor[1]==I && Physical.Actor[0]==J);
        const bool Released=Primary && Physical.Releases[Physical.Actor[1]].Runner==Physical.Actor[0] &&
                            Physical.Releases[Physical.Actor[1]].Until>Game.clock;
        // Preserve the solver's approach distance, including legal hurdles.
        const bool RouteBump=!PassDuel() && !B.fumbled && !RepCall &&
            (Practice.phase==Yard::PassPractice::Reading || Practice.phase==Yard::PassPractice::Flight) &&
            ((Game.eligible(I) && Yard::defense(J)) || (Game.eligible(J) && Yard::defense(I)));
        // An independent launch is marked fixed while the pair still tests
        // its glove sweep. A second separation here pushes the runner past it.
        if(Primary && PassDuel() && Physical.Socket>=0 && Physical.Tick<0 &&
           DuelMoves[1].AirTick()>0 && !DuelMoves[1].Landed() && !RepCall && !B.fumbled &&
           !Physical.Recovery[Physical.Actor[1]].Ground)continue;
        if(Primary && !RouteBump && !Released && !RepCall && !B.fumbled && Physical.Tick<0 &&
           (Physical.Socket>=0 || PassDuel()) && !Fixed[I] && !Fixed[J] &&
           (PassDuel() || Practice.phase==Yard::PassPractice::Reading || Game.passing) &&
           Game.block[I].other<0 && Game.block[J].other<0 &&
           ((Delta.length()>.42f && (!B.havePrior || Yard::Drive::dot(Delta,B.prior[J]-B.prior[I])>0)) ||
            DuelMoves[0].Hurdling() || DuelMoves[1].Hurdling()))continue;
        auto Closest=[&](int K,Yard::V Gap){
            return Spine[K]*FMath::Clamp(Yard::Drive::dot(Gap,Spine[K]),-.66f,.55f);
        };
        // A prone player occupies the line from shins to shoulder pads.
        const auto Gap=Delta+Closest(J,Delta*(-1.f))-Closest(I,Delta);
        const bool Pile=Low[I] || Low[J];
        const float Radius=Pile?.64f:RouteBump?.74f:Primary && !Released && !RepCall && !B.fumbled?.44f:.73f;
        const auto Prior=B.prior[J]-B.prior[I];
        const auto DA=A.p-PadShapes[I].root, DD=D.p-PadShapes[J].root;
        const bool Volumes=B.havePrior && PadShapes[I].count && PadShapes[J].count &&
            Yard::Pads::sq(DA)<1 && Yard::Pads::sq(DD)<1;
        const bool Sweep=Volumes && !Iter && Yard::Pads::sq(EarlierPads[I].root-PadShapes[I].root)<1 &&
            Yard::Pads::sq(EarlierPads[J].root-PadShapes[J].root)<1;
        const auto Touch=Volumes?Yard::Pads::test(PadShapes[I],PadShapes[J],DA,DD,Sweep?&EarlierPads[I]:nullptr,
            Sweep?&EarlierPads[J]:nullptr):Yard::Pads::Touch{};
        // Leave space between standing players. A dive, pile or hurdle needs
        // actual overlap in height before arresting a moving athlete.
        const bool Airborne=Low[I] || Low[J] || Movers[I].Dive>.12f || Movers[J].Dive>.12f ||
            AirMoves[I].Diving() || AirMoves[J].Diving() ||
            (DuelMoves[0].Hurdling() && (I==Game.carrier || J==Game.carrier)) ||
            (DuelMoves[1].Hurdling() && (I==Physical.Actor[1] || J==Physical.Actor[1]));
        const float Size=.5f*(Width[I]+Width[J]);
        const float Buffer=Volumes?(Airborne?0.f:FMath::Min(.52f,Radius)*Size):Radius*Size;
        const auto Entry=(!Iter && !Airborne && B.havePrior && Yard::Pads::sq(Prior-Delta)<2.25f)?
            Yard::Pads::intercept(Prior,Delta,Buffer):Yard::Pads::Touch{};
        const float Core=FMath::Max(Entry.depth,Buffer-Gap.length());
        const bool Direct=Entry.depth<=0 && Touch.depth>0 && Touch.depth>Core;
        if(!Direct && Core<=0)continue;
        const bool Brush=Direct && Touch.brush;
        const auto N=Entry.depth>0?Entry.normal:Direct?Touch.normal:Gap.length()>.005f?Gap.unit():B.havePrior && Prior.length()>.005f?Prior.unit():Yard::V{1,0};
        const float Depth=Direct?FMath::Min(.125f,Touch.depth):Core;
        if(!Iter && !Brush && Physical.Adaptive)
        {
            // A real pad hit during a previously assisted rise re-engages the
            // same independent world without stealing the carrier's tackle.
            const float Approach=Yard::Drive::dot(A.v-D.v,N);
            Physical.Recovery[I].OnRiseHit(N*(-1.f),Approach);
            Physical.Recovery[J].OnRiseHit(N,Approach);
        }
        if(Fixed[I] && Fixed[J])
        {
            // Keep paired bodies in the same simulation. Only translate
            // separate recovery worlds, without reapplying a hit each tick.
            if(Iter)continue;
            const bool MoveI=Physical.Recovery[I].Weight>.05f, MoveJ=Physical.Recovery[J].Weight>.05f;
            if(!MoveI && !MoveJ)continue;
            const auto SeparateBy=N*(FMath::Min(.045f,Depth)/(MoveI && MoveJ?2.f:1.f));
            auto ShiftBody=[&](int Id,Yard::V Change){
                auto& R=Physical.Recovery[Id];
                auto& P=Game.m[Id].p;
                Change.x=FMath::Clamp(P.x+Change.x,-Yard::Sideline-5.5f,Yard::Sideline+5.5f)-P.x;
                Change.y=FMath::Clamp(P.y+Change.y,-Yard::BackLine,Yard::FieldLength+Yard::BackLine)-P.y;
                P=P+Change;
                R.Offset=R.Offset+Change;
                R.Pose.Hip[0]+=Change.y;
                R.Pose.Hip[1]-=Change.x;
            };
            if(MoveI)ShiftBody(I,SeparateBy*(-1.f));
            if(MoveJ)ShiftBody(J,SeparateBy);
            continue;
        }
        const float Closing=Yard::Drive::dot(A.v-D.v,N);
        const float WA=Fixed[I]?0.f:Fixed[J]?1.f:Weight[J]/(Weight[I]+Weight[J]);
        const auto Separation=N*Depth;
        A.p=A.p-Separation*WA; D.p=D.p+Separation*(1-WA);
        if(Closing>0)
        {
            const auto Brake=N*(Closing*(Brush?.19f:1.04f));
            // Give an upright route runner a shoulder to slip around instead of
            // driving both players into the same head-on contact next frame.
            if(RouteBump && !Pile && !Iter && !Brush && Closing>1.25f)
            {
                const Yard::V Across{-N.y,N.x};
                const float Side=Yard::Drive::dot(A.v-D.v,Across)<0?-1.f:1.f;
                const auto Slip=Across*(Side*FMath::Min(2.8f,Closing*.42f));
                A.v=A.v+Slip*WA;D.v=D.v-Slip*(1-WA);
            }
            A.v=A.v-Brake*WA;D.v=D.v+Brake*(1-WA);
        }
        if(Brush || Iter || Closing<1.25f || (B.bump[I]>0 && B.bump[J]>0))continue;
        ++B.impacts;
        const bool Friendly=(Yard::offense(I))==(Yard::offense(J));
        if(Friendly)++B.friendly;
        if(Pile)++B.pile;
        const bool Diving=AirMoves[I].Diving() || AirMoves[J].Diving() ||
            Movers[I].Dive>.18f || Movers[J].Dive>.18f ||
            (DuelMoves[1].Diving() && (I==Physical.Actor[1] || J==Physical.Actor[1])) ||
            (CoverMove.Diving() && (I==UserSlot() || J==UserSlot()));
        for(int K:{I,J})
        {
            if(Fixed[K])continue;
            auto& M=Game.m[K];
            M.contact=.14f;
            B.bump[K]=.19f;
            auto& BalanceState=B.stability[K];
            BalanceState.disturb(N*(K==I?-1.f:1.f),Closing,Game.ability(K).secure,Movers[K].Block>.25f);
            // Keep primary tackle ownership and the dead-ball rules intact.
            const bool Trip=(Pile && Closing>4.f) || (!RepCall && !Game.passing && !Friendly &&
                BalanceState.reserve<.06f && Closing>4.2f && K!=Physical.Actor[1]);
            if(!RouteBump && (Trip || (Diving && Closing>4.6f)) && K!=Game.carrier && !Physical.Recovery[K].Active())
            {
                // The arriving player takes a separate fall. Keep the
                // original tackle alive, including during the whistle.
                Physical.Detach(K,Trip?26:40);
                M.down=.64f;
                if(K==Physical.Actor[1])DuelMoves[1]={};
                if(K==UserSlot())CoverMove={};
            }
        }
        if(!Friendly && Game.passing && Practice.airborne && !Practice.loose &&
           (Game.eligible(I) || Game.eligible(J)) && (Yard::offense(I))!=(Yard::offense(J)) && Practice.left(Game)>.065f) B.flag=true;
        if(PassCheck)UE_LOG(LogTemp,Display,TEXT("Traffic pair=%d/%d pile=%d friendly=%d speed=%.2f"),I,J,int(Pile),int(Friendly),Closing);
    }
    for(int I:Slots)if(PracticeActive(I))
    {
        auto& M=Game.m[I];
        if(!Fixed[I])
        {
            const float Edge=Yard::Sideline+5.5f;
            M.p.x=FMath::Clamp(M.p.x,-Edge,Edge);
            if(FMath::Abs(M.p.x)>=Edge-.01f && M.v.x*M.p.x>0)M.v.x=0;
            if(!PassDuel() && B.bump[I]<=0)M.contact=FMath::Max(0.f,M.contact-Dt);
        }
        if(B.havePrior && !Fixed[I])
        {
            float Z=.72f,Up=0;
            Yard::Arena.resolve(B.prior[I],Z,M.p,Z,M.v,Up,.32f*Width[I],true);
        }
        B.prior[I]=M.p;
    }
    B.havePrior=true;
}

void AYardHUD::ChaseSpill(float Dt)
{
    auto& B=Backfield;
    Game.clock+=Dt;
    B.looseStep(Game,Dt);
    // A free teammate gets immediate control after the ball pops out.
    // With no input, keep the existing assisted pursuit and scoop.
    if(LooseSelection<0 || Game.m[LooseSelection].down>0 || Physical.Recovery[LooseSelection].Active())
    {
        LooseSelection=NearestSelectable(B.spill,LooseSelection,PlayCorner);
        Game.ctrl=UserSlot();
    }
    const uint8 Keys=MoveHeld|MovePending;
    Yard::V Direction{float(!!(Keys&8))-float(!!(Keys&2)),float(!!(Keys&1))-float(!!(Keys&4))};
    if(!Keys)Direction={AxisValue(EKeys::Gamepad_LeftX),
                        AxisValue(EKeys::Gamepad_LeftY)};
    Direction=ViewToField(Direction);

    // A loose ball can outlast the original tackle. Once separated, both
    // participants finish their own get-ups and rejoin the chase.
    if(B.age>1.2f && Physical.Tick>=0)
    {
        for(int Id:Physical.Actor)
            if(Id!=Physical.Actor[0] || !Physical.Resumed)Physical.Detach(Id,18);
        Physical.ResetOne(Game.carrier,Physical.Actor[1],true);
    }
    DuelRequests[0]=DuelRequests[1]=FDuelMove::Idle;
    MovePending=0;
    for(int J:Yard::Scrimmage::PlayersOnField)
    {
        if(!PracticeActive(J))continue;
        auto& M=Game.m[J];
        M.down=FMath::Max(0.f,M.down-Dt);
        M.contact=FMath::Max(0.f,M.contact-Dt);
        if(M.down>0 || Physical.Recovery[J].Active() ||
           (Physical.Tick>=0 && !Physical.Resumed && (J==Physical.Actor[0] || J==Physical.Actor[1])))continue;
        const auto Lead=B.spill+B.velocity*FMath::Clamp((M.p-B.spill).length()*.07f,0.f,.22f);
        B.intercept[J]=B.spill;
        B.reachZ[J]=B.height;
        const auto Gap=M.p-B.spill;
        B.seek[J]=FMath::Clamp((1.72f-Gap.length())/1.05f,0.f,1.f);
        const auto Steer=J==LooseSelection?Direction:MatchNet.Active() && J==UserCorner?RoomStick(true):Yard::V{};
        const auto Goal=Steer.length()>.19f?M.p+Steer.unit()*3.f:Lead+Gap.unit()*.34f;
        B.approach(M,Goal,J==0?6.7f:8.3f,32.f,Dt);
    }
}

void AYardHUD::SpillCheck(float Dt)
{
    auto& B=Backfield;
    const int Runner=Physical.Actor[0], Other=Physical.Actor[1];
    if(RepCall)return;
    if(!B.fumbled)
    {
        if(Physical.Tick<0){B.draw=-1;B.burst=B.diveContact=false;return;}
        if(Physical.Tick>6 || B.gather>0 || Practice.downOnCatch())return;
        B.diveContact|=Physical.DiveMask!=0 || DuelMoves[0].Diving() || DuelMoves[1].Diving();
        B.burst|=B.diveContact || Physical.DriveHit || (BigHit.Fired && BigHit.Event!=FHitStick::Cooked);
        // A single random draw per contact, evaluated against growing shock.
        if(B.draw<0)B.draw=PassCheck || PassFilm ?
            (!B.spills && FParse::Param(FCommandLine::Get(),TEXT("ForceSpill"))?0.f:.5f) : FMath::FRand();
        B.velocityChange=FMath::Max(B.velocityChange,(B.entrySpeed-Game.m[Runner].v).length());
        B.chance=B.fumbleRisk(Game.ability(Runner),Game.ability(Other),Runner==0,B.burst,B.closing,B.velocityChange);
        if((GameFlow || FootballPad()) && Runner==UserSlot())B.chance*=1.f-.50f*BallCover;
        if(FootballPad() && Other==CoverSlot() && Other==StripSlot && Game.clock<StripUntil)
            B.chance=FMath::Min(1.f,B.chance*1.45f);
        B.chance=B.contactChance(B.chance,Runner==0);
        if(Physical.Tick==1 || Physical.Tick==6 || B.draw<B.chance)
            UE_LOG(LogTemp,Display,TEXT("Spill check risk=%.4f big=%d roll=%.3f closing=%.2f change=%.2f"),
                   B.chance,int(B.burst),B.draw,B.closing,B.velocityChange);
        if(B.draw>=B.chance)return;
        const FVector At=BallMesh->GetComponentLocation();
        LooseSelection=-1;
        B.drop({float(At.Y*.01),float(At.X*.01)},float(At.Z*.01),Game.m[Runner].v,Game.m[Runner].p.x<Game.m[Other].p.x?-1:1);
        for(int J:Yard::Scrimmage::PlayersOnField){Game.detach(J,0); B.seek[J]=0;}
        Gloves={};Contest={};CoverMove={};DuelMoves[0]=DuelMoves[1]={};
        B.run=true;
        LooseSelection=NearestSelectable(B.spill,-1,PlayCorner);
        if(LooseSelection>=0)Game.ctrl=LooseSelection;
        B.highlight=1.8f;B.crowded=false;
    }
    if(FMath::Abs(B.spill.x)>Yard::Sideline || B.spill.y<0 || B.spill.y>Yard::FieldLength)
    {
        RepCall=Yard::Out;Practice.ended=true;
    }
    else if(B.age>.18f)
    {
        int Winner=-1;
        float Best=.94f;
        for(int J:Yard::Scrimmage::PlayersOnField)
        {
            if(!PracticeActive(J) || Game.m[J].down>0 || Physical.Recovery[J].Active() ||
               (Physical.Tick>=0 && (J==Runner || J==Other)))continue;
            const float Range=(Game.m[J].p-B.spill).length();
            if(Range>=Best || B.height>1.32f)continue;
            const FVector Point(B.spill.y*100,B.spill.x*100,B.height*100);
            const double Reach=FMath::Min(FVector::Dist(Point,Landmarks[J][12]),FVector::Dist(Point,Landmarks[J][13]));
            if(Reach>35 && (B.seek[J]<.78f || Range>.61f))continue;
            Best=Range;Winner=J;
        }
        if(Winner!=B.scoop){B.scoop=Winner;B.pickup=0;}
        if(Winner>=0 && (B.pickup+=Dt)>=.083f)
        {
            B.recovered=Winner;B.fumbled=false;B.gather=.32f;
            B.pickupPoint=B.spill;B.pickupHeight=B.height;
            B.highlight=0;B.rare=false;
            const bool Turn=HasPick()!=(Yard::defense(Winner));
            if(Physical.Tick>=0)
                for(int J:{Runner,Other})if(J!=Winner)Physical.Detach(J,26);
            Physical.ResetOne(-1,-1,true);
            for(int K:Yard::Scrimmage::Defense)CoverFor(K).result=Yard::Cornerback::Open;
            if(Yard::defense(Winner))CoverFor(Winner).result=Yard::Cornerback::Interception;
            Practice.loose=Practice.dropped=Practice.tipped=false;
            LiveRun(Winner,Yard::defense(Winner));
            if(!Turn)B.turn=1;
            else if(Yard::offense(Winner))ViewYaw=0;
            UE_LOG(LogTemp,Display,TEXT("Live fumble recovery slot=%d turn=%d time=%.2f"),Winner,int(Turn),B.age);
            return;
        }
    }
    BallMesh->SetWorldLocationAndRotation(FVector(B.spill.y*100,B.spill.x*100,B.height*100),
        FRotator(B.looseBall.tumble,B.looseBall.yaw,B.looseBall.spiral));
}

void AYardHUD::RoutePaint()
{
    if(!FieldGuide)return;
    // Independent ground sections keep the endpoints in field coordinates.
    for(int Layer=0;Layer<3;++Layer)
    {
        if(Layer==1 && (MatchNet.Active()?Squads.team(Choice[0])!=MatchNet.Seat():PlayCorner)){FieldGuide->ClearMeshSection(1);continue;}
        TArray<FVector> Vertices,Normals;
        TArray<int32> Indices;
        auto Strip=[&](Yard::V A,Yard::V B,float Width)
        {
            const auto D=(B-A).unit();
            const Yard::V Across{D.y*Width,-D.x*Width};
            const int First=Vertices.Num();
            for(auto Q : {A-Across,A+Across,B+Across,B-Across})
            {
                Vertices.Add({100*Q.y,100*Q.x,3.0+Layer});
                Normals.Add(FVector::UpVector);
            }
            for(int J : {0,1,2,0,2,3,2,1,0,3,2,0})Indices.Add(First+J);
        };
        auto Arrow=[&](Yard::V Tip,Yard::V Dir)
        {
            const Yard::V Across{Dir.y,-Dir.x};
            const int First=Vertices.Num();
            for(auto Q:{Tip+Dir*.32f,Tip-Dir*.97f+Across*.57f,Tip-Dir*.97f-Across*.57f})
            {
                Vertices.Add({100*Q.y,100*Q.x,4.2});
                Normals.Add(FVector::UpVector);
            }
            for(int J:{0,1,2,2,1,0})Indices.Add(First+J);
        };
        if(!Layer)
            Strip({-Yard::Sideline,Game.spot},{Yard::Sideline,Game.spot},.082f);
        else if(Layer==2)
            Strip({-Yard::Sideline,Game.goal},{Yard::Sideline,Game.goal},.078f);
        else if(GameFlow && RunCall>=0 && Practice.script>=0)
        {
            const float Side=Practice.side*Yard::Calls::lane(Practice.script)/8.f;
            const Yard::V Lane{Side*3.1f,Game.spot+1.f};
            const Yard::V Finish{Side*8.f,Game.spot+8.5f};
            const auto Dir=(Finish-Lane).unit();
            Strip(Game.m[Yard::Calls::Off[Practice.script].first].p,Lane,.135f);
            Strip(Lane,Finish,.135f);
            Arrow(Finish,Dir);
        }
        else for(int J:{1,2,3})
        {
            if(J!=1 && !Backfield.spread)continue;
            auto End=Practice.routeFor(J,.23f);
            Yard::V Direction{0,1};
            for(int K=6;K<=108;++K)
            {
                const auto Next=Practice.routeFor(J,K*.05f);
                if((Next-End).length()<.001f){if(K<14)continue;break;}
                Direction=(Next-End).unit();
                Strip(End,Next,.105f);
                End=Next;
            }
            Arrow(End,Direction);
        }
        FieldGuide->CreateMeshSection(Layer,Vertices,Indices,Normals,{}, {}, {},false);
    }
}
