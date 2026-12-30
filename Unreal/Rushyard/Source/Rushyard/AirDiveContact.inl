Yard::FlightGloves::Touch FirstDive;
        for(int J=0;J<Yard::lineupSize();++J)
        {
            if(!AirMoves[J].Diving())continue;
            auto Offset=[&](const FVector& GlovePoint)
            {
                return Yard::FlightGloves::Gap{
                    Game.ball-Yard::V{float(GlovePoint.Y*.01),float(GlovePoint.X*.01)},Game.z-float(GlovePoint.Z*.01)};
            };
            Gloves.sweepDive(J,Offset(Other[J]),Offset(Palm[J]),Game.ability(J),FirstDive);
            if(PassCheck && AirMoves[J].Frame==Gloves.diver[J].plan.arrival)
                UE_LOG(LogTemp,Display,TEXT("Air dive target slot=%d gap=%.3f/%.3f"),
                    J,Offset(Other[J]).distance(),Offset(Palm[J]).distance());
        }
        const bool DiveTouch=FirstDive.player>=0 && (PalmHit<0 || FirstDive.time<Gloves.entry(PalmHit));
        if(DiveTouch)
        {
            const int J=FirstDive.player;
            auto& State=Gloves.diver[J];
            State.touched=true;
            Practice.chance=Practice.gripChance(FirstDive.probability);
            const bool Won=DrawRoll()<Practice.chance;
            UE_LOG(LogTemp,Display,TEXT("Air dive contact slot=%d caught=%d two=%d chance=%.3f"),
                J,int(Won),int(FirstDive.pocket),Practice.chance);
            if(Won)
            {
                Practice.catchTime=Game.travel;
                if(Yard::defense(J))CoverFor(J).pick(Game,Practice);
                else if(J==Game.receiver)
                {
                    Opponent.result=Yard::Cornerback::Open;
                    Practice.intent=PassDrill::LayoutCatch;
                    Practice.secure(Game);
                }
                else
                {
                    ++Practice.catches;++Practice.streak;
                    LiveRun(J);
                }
            }
            else
            {
                // Rebase the trajectory at actual contact, even when the next
                // sample would already be on the ground. Do not home it in.
                const float At=Game.travel-(1-FirstDive.time)*Dt;
                Game.ball=Practice.pointAt(Game,At);
                Game.z=FMath::Max(Practice.surface()+.001f,Practice.heightAt(At));
                const Yard::V Side={AirMoves[J].Axis.y,-AirMoves[J].Axis.x};
                const Yard::V Redirect=Practice.velocity*.28f+Game.m[J].v*.32f+Side*(FirstDive.hand?2.f:-2.f);
                Practice.deflect(Game,Redirect,FirstDive.pocket?1.35f:2.35f,true);
                Ball=FVector(Game.ball.y*100,Game.ball.x*100,Game.z*100);
                Gloves.sampled=false;
                for(int K:Yard::Scrimmage::Defense)CoverFor(K).tracking=false;
                for(auto& D:Gloves.diver)D.sampled=false;
            }
        }
