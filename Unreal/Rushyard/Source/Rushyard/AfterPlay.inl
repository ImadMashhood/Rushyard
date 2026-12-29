        // The whistle releases the contact constraints before an athlete
        // pushes up. Keep the scripted impact sequence on its own time line.
        const bool Whistle = !Fourth && Dead;
        const float Since = Whistle ? Game.after : 0;
        const float WhistleCue = Ease(.1f,.42f,Since)*(1-Ease(1.30f,2.08f,Since));
        const bool Hurt = Whistle && !Game.late && !Game.collision.confirmed && I==Game.patient && Game.injury>0 && !Game.treated;
        const float InjuryGuard = Hurt ? Ease(.36f,.73f,Since) : 0;
        const int Region = Game.clash.zone>=0 ? Game.bodyGroup(Game.clash.zone) : 0;
        const float Pain = InjuryGuard*(.83f+.17f*FMath::Sin(Since*11));
        const bool Sideline = !Fourth && IsHome && Game.resultTime>0 && P.id==Game.boostId;
        const float Response = Sideline ? FMath::Sin(PI*Game.resultTime/1.45f) : 0;
        const bool Better = Game.change>0;
        const float Breathless = !Fourth && !Dead && Carry ? (1-Ease(.04f,.32f,Game.energy))*(1-Run*.65f) : 0;
        const float GettingUp = !Fourth && !PassLab ? FMath::Sin(PI*Fall)*M.Rise : 0.f;
        if (InjuryGuard>0)
        {
            Lean -= (Region==2 ? 47 : 26)*Pain;
            Roll += (Region==1 ? 31 : 12)*Pain;
            High += (Region==2 ? 8 : 4)*Pain;
            Twist += 12*Pain;
        }
        if (!Fourth)
        {
            Lean -= 36*GettingUp+18*Breathless+(Better ? -7 : 14)*Response;
            High -= 11*GettingUp+6*Breathless+(Better ? -4 : 9)*Response;
            Roll += 13*GettingUp;
            if (Whistle && !Down && !Swinging)
            {
                if (Game.call==Yard::First && Carry) Twist -= 24*WhistleCue;
                if (Game.call==Yard::Incomplete && I==Game.receiver) Lean += 13*WhistleCue;
                if (Game.call==Yard::Turnover && Yard::offense(I)) Lean -= 14*WhistleCue;
                if (Game.call==Yard::Touchdown && Yard::defense(I)) Lean -= 15*WhistleCue;
            }
        }

        // Stagger the limbs for falls outside the physical pair. Support
        // transfers from the outside hand to the front foot through kneeling.
        const float RiseProgress=M.RiseDepth>0 ? 1-M.Fall/M.RiseDepth : 0;
        const float WeightShift=Ease(.21f,.65f,RiseProgress);
        const float BraceUp=PassLab && M.Rise>0 ? Ease(.22f,.8f,M.RiseDepth)*
            Ease(0,.30f,RiseProgress)*(1-Ease(.56f,1,RiseProgress)) : 0;
        if(BraceUp>0)
        {
            const float BraceSide=(P.id&1)?1.f:-1.f;
            High=Mix(High,Mix(Forward?43.f:31.f,61.f,WeightShift),BraceUp);
            Lean=Mix(Lean,Mix(Forward?-57.f:16.f,-25.f,WeightShift),BraceUp);
            Roll=Mix(Roll,BraceSide*Mix(Forward?15.f:44.f,8.f,WeightShift),BraceUp);
            Twist=Mix(Twist,BraceSide*Mix(24.f,9.f,WeightShift),BraceUp);
        }
