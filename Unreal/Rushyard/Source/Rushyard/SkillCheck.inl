// Exercise the game bindings in the same practice scene as a local player.
        const bool Edge=FParse::Param(FCommandLine::Get(),TEXT("EdgeCheck"));
        const int Span=Edge?460:218;
        // Leave the first tackle on screen beyond the old 780 tick limit,
        // then force a socket disconnect just before the next snap.
        const int Extra=Edge?660:0;
        const int Frame=PassFrame++;
        const int Test=Frame<Span+Extra?0:(Frame-Extra)/Span;
        const int Step=Test?(Frame-Extra)%Span:Frame;
        // A turnover late in a scripted rep still has to finish its shot.
        // Hold the test clock only. The live camera and physics keep ticking.
        if(!Edge && Step==Span-1 && PickShot.active() &&
           FParse::Param(FCommandLine::Get(),TEXT("AirDiveCheck")))--PassFrame;
        if(Edge && Test>=6){UE_LOG(LogTemp,Display,TEXT("Edge reps complete"));FPlatformMisc::RequestExit(false);return;}
        if(Test>=14){UE_LOG(LogTemp,Display,TEXT("Skill reps complete"));FPlatformMisc::RequestExit(false);return;}
        if(!Step)
        {
            PlayCorner=!Edge && (Test==4 || Test==5);
            if(Test>=10)
            {
                Choice[0]=Test-10;Choice[1]=(Choice[0]+1)%4;ResetMatch();
            }
            UserCorner=9;CoverageMode=Test==8?3:1;TwoDeep=true;Linebacker=false;
            Practice.pattern=Test==5?P::Dig:Test==3?P::Slant:P::Go;Practice.side=Test%2?-1:1;
            if(Edge && Test==1)Physical.Close();
            PassReset(true);
            MoveHeld=0;
        }
        auto Input=[&](int At,FKey K,int Duration=2)
        {
            if(Step==At || Step==At+Duration)
                PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                    K,Step==At?IE_Pressed:IE_Released,Step==At?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Edge)
        {
            Input(25,Test>=4?EKeys::H:EKeys::SpaceBar);
            const int SideKey=Test%2?8:2;
            MoveHeld=Step<26?0:Step>=188?1:Step<120 && Test<2?SideKey:SideKey|1;
            if(Step==100 || Step==185 || Step==310 || Step==450 || Step==1100)
            {
                const auto& QB=Game.m[0];
                UE_LOG(LogTemp,Display,TEXT("Edge rep=%d frame=%d seals=%d qb=%.2f,%.2f back=%.2f,%.2f carrier=%d call=%d tick=%d connected=%d"),
                    Test,Step,Backfield.seals,QB.p.x,QB.p.y,Game.m[3].p.x,Game.m[3].p.y,Game.carrier,RepCall,Physical.Tick,int(Physical.Socket>=0));
            }
        }
        else
        {
            // Replay a live tip across the user's path in open field. Drive
            // both bindings through the same input events as normal play.
            // No forced catch, tip, hand position or selected dive direction.
            if(Test<6 && FParse::Param(FCommandLine::Get(),TEXT("AirDiveCheck")))
            {
                const int ReachFrame=Test>=4?117:105;
                if(Step==ReachFrame && Game.passing && Practice.airborne)
                {
                    const int Diver=UserSlot();
                    auto& Body=Game.m[Diver];
                    Body.p={0,70}; Body.v={}; Game.detach(Diver,0);
                    Game.ball={Test==3?10.f:Test%2?-1.95f:2.15f,64.f};
                    Game.z=Test==2?1.43f:1.74f;
                    Practice.deflect(Game,{0,20},0,true);
                    UE_LOG(LogTemp,Display,TEXT("Air dive rep=%d slot=%d"),Test,Diver);
                }
                Input(ReachFrame,Test%2 ? EKeys::Gamepad_RightShoulder : EKeys::LeftMouseButton);
            }
            if((Test==8 || Test==9) && Step==105 && Game.passing && Practice.airborne &&
               FParse::Param(FCommandLine::Get(),TEXT("AirDiveCheck")))
            {
                // Non-target teammate, then opposing players converging
                // on the same tipped pass. Let the CPU choose whether to go.
                for(int K:{1,9})
                {
                    if(Test==8 && K==9)continue;
                    Game.m[K].p={K==1?-2.35f:2.35f,70};Game.m[K].v={};
                    Game.detach(K,0);
                }
                Game.ball={0,62};Game.z=1.96f;
                Practice.deflect(Game,{0,20},0,true);
                UE_LOG(LogTemp,Display,TEXT("Air dive rep=%d cpu slots=%d"),Test,Test==8?1:2);
            }
            if(Test==4)for(int At:{1,4,7,10,13,16,19,22})if(At<22 || Backfield.eight)Input(At,EKeys::Tab);
            Input(25,Test==6?EKeys::H:EKeys::SpaceBar);
            if(Test<4 || Test==8 || Test==9)Input(81,PassKeys[Test<4?Test:Test-7],18);
            if(Test>=10)
            {
                if(!Modern && Test>10)Input(35,EKeys::Gamepad_LeftTrigger,66);
                Input(74,PadKeys[Test-10],18);
            }
            if(Test==8 || Test==12)Input(109,EKeys::R);
            if(Test==9)Input(110,EKeys::Q);
            if(Test==6 || Test==7)MoveHeld=Step>=26?1:0;
            if(Step==23 || Step==75 || Step==105 || Step==183 || Step==210 || (Test==4 && Step<22 && Step%3==2))
            {
                int Visible=0,Off=0,Def=0,Active=0,Moving=0;
                for(int J=0;J<Yard::lineupSize();++J)
                {
                    if(Bodies[J]->IsVisible())Visible|=1<<J;
                    if(!PracticeActive(J))continue;
                    Active|=1<<J;
                    if(Game.m[J].v.length()>.2f)Moving|=1<<J;
                    (Yard::offense(J)?Off:Def)|=1<<Game.m[J].id;
                }
                UE_LOG(LogTemp,Display,TEXT("Skills test=%d frame=%d active=%d visible=%d offense=%d defense=%d moving=%d user=%d target=%d carrier=%d phase=%d"),
                    Test,Step,Active,Visible,Off,Def,Moving,UserSlot(),Game.receiver,Game.carrier,Practice.phase);
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("LineupShots")) && (Step==22 || Step==72 || Step==119))
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Lineup-%d-%d.png"),Test,Step),true,false);
        }
