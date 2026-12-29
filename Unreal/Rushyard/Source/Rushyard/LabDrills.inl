    // Each exercise starts with a reproducible lineup and uses the actual
    // Drive inputs. Additional defenders are isolated during the approach.
    if (LabDrill==6 || LabDrill==7)
    {
        Game.phase = Yard::Live;
        Game.clock = F/60.f;
        Game.committed = LabDrill==6;
        auto& Athlete = Game.m[LabPlayer];
        Yard::V Intent{};
        if (LabDrill==6)
        {
            const float Sprint = FMath::SmoothStep(16.f,46.f,float(F));
            const float Stop = FMath::SmoothStep(58.f,69.f,float(F));
            Intent={0, (1.8f+8.5f*Sprint)*(1-Stop)};
            if (F>83) Intent={-7.f,4.f};
        }
        else
        {
            Intent = F<43 ? Yard::V{0,-4.6f} : F<83 ? Yard::V{4.4f,0} : Yard::V{1.6f,8};
        }
        Athlete.v = Athlete.v+(Intent-Athlete.v)*.29f;
        Athlete.p = Athlete.p+Athlete.v*(1.f/60);
    }
    else if (LabDrill>=8)
    {
        const bool BlockDrill = LabDrill==11;
        const bool PassDrill = LabDrill==15;
        const bool Helper = LabDrill==13;
        const bool HitDrill = LabDrill==10 || (LabDrill>=12 && !PassDrill);
        if (!F)
        {
            if (PassDrill) Game.play=2;
            Game.m[3].p={0,14};
            Game.m[10].p={.62f,25};
            if (LabDrill==16)
            {
                Game.m[10].p={-2.6f,23};
                Game.serial=3;
            }
            Game.m[10].v={0,-8};
            Game.m[9].p={-5,21};
        }
        for (int J=0;J<14;++J)
        {
            if (J==LabPlayer || (HitDrill && J==10) || (Helper && J==9) ||
                (BlockDrill && (J==11 || J==0)) || (PassDrill && (J==2 || J==11))) continue;
            Game.m[J].p={-16.f+J*2,52};
        }
        int Cmd = F==0 ? (BlockDrill || PassDrill ? Yard::Snap : Yard::Handoff) : 0;
        if (LabDrill==8 && F==42) Cmd=Yard::SpinMove;
        if (LabDrill==9 && F==43) Cmd=Yard::HurdleMove;
        if (LabDrill==10 && F==29) Cmd=Yard::ShoveMove;
        if (LabDrill==12 && Game.engaged(3) && Game.wrap.age>.055f) Cmd=Yard::SpinMove;
        if (Helper && Game.wrap.lead==10 && Game.wrap.help<0 && Game.wrap.age>.022f && Game.phase==Yard::Live)
            Game.m[9].p=Game.m[3].p+Yard::V{-.84f,0};
        if (LabDrill==14 && Game.phase==Yard::Dead)
        {
            if (Game.canHit() && Game.after>.38f) Cmd=Yard::Move;
            else if (Game.counterWindow()) Cmd=Yard::Move;
        }
        if (PassDrill && (Game.engaged(0) || F==48) && !Game.passing) Cmd=Yard::RightPass;
        if (LabDrill==17 && Game.phase==Yard::Dead && Game.injury && !Game.treated)
        {
            if (!Game.timing && Game.after>.20f) Cmd=Yard::Juice;
            if (Game.timing && Game.meter>=.635f) Cmd=Yard::Juice;
        }
        const Yard::V Direction = Game.timing || BlockDrill ? Yard::V{} :
            PassDrill ? Yard::V{-.22f,-.39f} : Yard::V{0,1};
        Game.step(1.f/60,Direction,Cmd,PassDrill ? 0 : Yard::Boost);
    }
    else
