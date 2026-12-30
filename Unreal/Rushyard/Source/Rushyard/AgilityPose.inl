        // The drive, joint samples, and flight all use the fixed-step action
        // clock. Entry pivots are relative to the athlete, not the camera.
        const bool Layout=Skill.Diving();
        const float FlightT=Skill.Flight(), RiseT=Skill.Rise();
        const float LoadT=Layout?Ease(0,Skill.Windup,float(Skill.Frame)):0;
        const float LaunchT=Layout?Ease(Skill.Windup-2,Skill.Windup+12,float(Skill.Frame)):0;
        const float Flat=LaunchT*(1-RiseT);
        const float CutT=Skill.Cut();
        const float DodgeT=Skill.Kind && !Skill.Driving() && !Layout && !Skill.Spinning() && !Skill.Hurdling()?Ease(0,.22f,CutT)*(1-Ease(.74f,1,CutT)):0;
        const float SideCut=Skill.SideSign*((FieldControl && !IsRunner && ControlSeat==2)?-1.f:1.f);
        const float SideWeight=SideCut*DodgeT;
        const bool Retreat=Skill.Kind==FDuelMove::Retreat;
        // Keep both limb chains and the trunk on one measured clock.
        // The rotation of a spin is still a gameplay pivot, not a captured spin.
        FieldSequence::Action BreakForm;
        if (Layout)
        {
            if (Skill.Frame<Skill.Windup)
                BreakForm.load(FieldSequence::Plant,-6,33084,.27f+.32f*LoadT,.46f*FMath::Sin(PI*LoadT));
            else
                BreakForm.load(FieldSequence::Layout,-7,4217,FlightT,Ease(0,.18f,FlightT)*(1-Ease(.72f,1.f,FlightT)));
        }
        else if (Skill.Hurdling())
        {
            const float H=float(Skill.Frame);
            BreakForm.load(FieldSequence::Hurdle,-8,233,H/52.f,.72f*Ease(0,9,H)*(1-Ease(37,53,H)));
        }
        else if(Retreat)
            BreakForm.load(FieldSequence::Retreat,-4,55922,CutT,.82f*DodgeT);
        else if (DodgeT>0 && SideCut<0)
            BreakForm.load(FieldSequence::Left,-2,47577,CutT,.86f*DodgeT);
        else if (DodgeT>0)
            BreakForm.load(FieldSequence::Right,-3,8661,CutT,.86f*DodgeT);
        else if (!Skill.Kind && GroundMove && !TiedUp && !OnPads && !QB &&
                 !Receiving && !Game.passing && !Whistled && Airborne<.01f && Fall<.001f)
        {
            // Use the braking half of the shuttle through the last few
            // metres per second. At rest the normal two-foot stance wins.
            const float StopWeight=.31f*Ease(.11f,.57f,M.Pace-Speed)*Ease(.4f,1.9f,M.Pace);
            if (StopWeight>.01f)
                BreakForm.load(FieldSequence::Brake,-5,32850,.54f*(1-Ease(.45f,7.f,M.Pace)),StopWeight);
        }
        if (Skill.Kind || BreakForm.weight>0)
        {
            M.SourceTake=BreakForm.take; M.SourceFrame=BreakForm.frame;
            M.SourceWeight=BreakForm.weight;
        }
        const float MirrorAction=Skill.Hurdling() && Skill.SideSign>0 ? -1.f : 1.f;
        const float WrapReach=Skill.Driving()?Ease(0,5,float(Skill.Frame))*(1-Ease(13,22,float(Skill.Frame))):0.f;
        if(WrapReach>0)
        {
            Lean=Mix(Lean,-22.f-14.f*Skill.Momentum,WrapReach);
            High-=WrapReach*(8.f+7.f*Skill.Momentum);
            Twist+=WrapReach*Skill.Momentum*12.f;
        }
        if (DodgeT>0)
        {
            High-=DodgeT*(Retreat?11:14)*(1-.65f*Ease(.31f,.62f,CutT));
            High+=DodgeT*7*FMath::Sin(PI*Ease(.28f,.79f,CutT));
            Lean=Mix(Lean,Retreat?-4.f:-22.f,DodgeT);
            Roll+=SideWeight*(15-24*Ease(.44f,.81f,CutT));
            Twist-=SideWeight*17;
        }
        if (Layout)
        {
            const float Dip=FMath::Sin(PI*LoadT);
            const float Height=Mix(84,27,FlightT)+4*FlightT*(1-FlightT)*45;
            if (Skill.Boosted)
            {
                // Preserve the hurdle height through launch. Peak clearance
                // uses the same small bonus as launch speed.
                const float Apex=97+65*Game.ability(I).vertical()*FDuelMove::ChainMultiplier;
                const float T=FMath::Clamp(float(Skill.Frame)/(Skill.Windup+29),0.f,1.f);
                const float Arc=T<.38f ? (97+Skill.CarryHeight*Game.ability(I).vertical()-Apex)*FMath::Square(1-T/.38f)
                                       : (27-Apex)*FMath::Square((T-.38f)/.62f);
                High=Mix(Apex+Arc,High,RiseT);
            }
            else High=Mix(Mix(High-14*Dip,Height,LoadT),High,RiseT);
            Lean=Mix(Lean,Mix(-32,-86,LaunchT),LoadT*(1-RiseT));
            Twist*=1-LoadT*(1-RiseT);
            Roll=Mix(Roll,Carry?-8.f:0.f,Flat);
        }
        if (BreakForm.weight>.001f)
        {
            const float ActionMix=BreakForm.weight*(1-Fall);
            Lean=Mix(Lean,-BreakForm.v[0],ActionMix*(Layout?.18f:.65f));
            Twist=Mix(Twist,BreakForm.v[2]*MirrorAction,ActionMix*.63f);
            Roll=Mix(Roll,BreakForm.v[1]*MirrorAction,ActionMix*.63f);
        }
        if(Layout && Skill.Landed() && !Skill.SoloRise)
        {
            // Keep one forearm under the chest, turn over the opposite
            // hip, and gather the leg underneath before standing.
            const float T=float(Skill.Frame-Skill.Windup);
            const float DiveSettle=Ease(29,37,T)*(1-Ease(45,65,T));
            const float Knee=Ease(37,51,T)*(1-Ease(54,70,T));
            Roll+=DiveSettle*(Carry?-19.f:16.f);
            Twist+=18*Knee;
            Lean-=15*Knee;
            High-=9*Knee;
        }
