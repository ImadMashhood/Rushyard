#if !UE_BUILD_SHIPPING
if(GameFlow && FParse::Param(FCommandLine::Get(),TEXT("SwitchCheck")) &&
   FParse::Param(FCommandLine::Get(),TEXT("unattended")) && FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir=")))
{
    static int F=0,Errors=0;
    ++F;
    auto Tap=[&](FKey K,int At,int Duration=1)
    {
        if(F==At || F==At+Duration)PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,
            FInputDeviceId::CreateFromInternalId(0),K,F==At?IE_Pressed:IE_Released,F==At?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto CheckSlot=[&](int Expected,const TCHAR* Test)
    {
        const bool Ok=UserSlot()==Expected && Game.ctrl==Expected;
        if(!Ok)++Errors;
        UE_LOG(LogTemp,Display,TEXT("SwitchCheck %s %s expected=%d selected=%d ctrl=%d"),
            Ok?TEXT("PASS"):TEXT("FAIL"),Test,Expected,UserSlot(),Game.ctrl);
    };
    auto ResetSide=[&](bool Def)
    {
        CallingPlay=false;BreakTime=0;SetMenu(false);
        PlayCorner=Def;Downs={};UserCorner=9;Linebacker=false;CoverageMode=1;
        Practice.pattern=Yard::PassPractice::Go;Practice.side=1;
        PassReset(true);
    };
    if(F==12)
    {
        ResetSide(true);
        Game.m[7].p={0,Game.spot+.62f};
        Game.m[8].p={0,Game.spot+.41f};Game.m[8].down=2;
    }
    if(F==13 || F==14)
        PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            EKeys::Gamepad_RightX,IE_Axis,F==13?.85f:0.f,true,FPlatformTime::Cycles64()));
    Tap(EKeys::Tab,13);
    if(F==17)
    {
        CheckSlot(7,TEXT("presnap skip down"));
        if(FMath::Abs(ViewYaw)>=179)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("SwitchCheck FAIL pre-snap defense free camera"));
        }
        Game.m[13].p={-.35f,Game.spot+.5f};
    }
    Tap(EKeys::Gamepad_FaceButton_Right,18);
    if(F==22)CheckSlot(9,TEXT("pad cycles past down defender"));
    if(F==26)
    {
        ResetSide(true);Practice.snap(Game);Practice.fire(Game);
        Game.travel=Yard::PassPractice::Release;
        Practice.launch(Game,Game.m[0].p,1.8f);
        for(int J:Yard::Scrimmage::Defense)Game.m[J].p={float(J)-10,Game.spot+18.f};
        Game.m[8].p=Practice.meet;
        Game.m[7].p=Game.m[Game.receiver].p+Yard::V{.65f,0};
    }
    Tap(EKeys::Tab,27);
    if(F==30)CheckSlot(7,TEXT("closest to intended receiver"));
    if(F==31)
    {
        // Receiver, next roster slot and ball are deliberately separated.
        for(int J:Yard::Scrimmage::Defense)Game.m[J].p=Game.ball+Yard::V{float(J)-10,12.f};
        Game.m[13].p=Game.ball+Yard::V{1.6f,0};
    }
    Tap(EKeys::Gamepad_FaceButton_Right,31);
    if(F==34)CheckSlot(13,TEXT("B tracks the live pass instead of cycling"));
    if(F==36)
    {
        ResetSide(false);Practice.snap(Game);
        CoverFor(8).result=Yard::Cornerback::Interception;
        Game.m[8].p={0,Game.spot+23};
        Game.m[2].p={3,Game.spot+19};
        LiveRun(8,true);Backfield.chosen=1;
    }
    Tap(EKeys::Gamepad_FaceButton_Right,37);
    if(F==41)CheckSlot(2,TEXT("pick return"));
    if(F==46)
    {
        ResetSide(false);Practice.snap(Game);LiveRun(3);
        Backfield.drop({4,Game.spot+14},1.1f,{},1.f);
        Game.m[2].p={4,Game.spot+12};Game.m[6].p={1,Game.spot+11};
        LooseSelection=2;
    }
    Tap(EKeys::Tab,47);
    if(F==51)CheckSlot(6,TEXT("fumble chase"));
    auto TestCamera=[&](bool Ok,const TCHAR* Test)
    {
        if(!Ok)++Errors;
        UE_LOG(LogTemp,Display,TEXT("SwitchCheck %s %s yaw=%.1f"),Ok?TEXT("PASS"):TEXT("FAIL"),Test,ViewYaw);
    };
    if(F==56)
    {
        ResetSide(true);Practice.snap(Game);
        Game.m[1].p={0,Game.spot+32};
        Game.m[9].p={1,Game.spot+5};
        for(int J:Yard::Scrimmage::Defense)if(J!=9) Game.m[J].p={float(J)-8,Game.spot-12};
        LiveRun(1);Practice.releaseGrade=83;
    }
    if(F==65)TestCamera(!ChaseView && FMath::Abs(ViewYaw)<.1f,TEXT("fixed angle after catch"));
    Tap(EKeys::Tab,66);
    if(F==93)TestCamera(!ChaseView && ChaseTurn<=0 && FMath::Abs(ViewYaw)<.1f,TEXT("keep downfield orientation on switch"));
    if(F==94)
    {
        ResetSide(true);Practice.snap(Game);LiveRun(3);
        Game.m[3].p={0,Game.spot+28};
        Game.m[12].p={0,Game.spot+20};
    }
    Tap(EKeys::Gamepad_FaceButton_Right,95);
    if(F==97)CheckSlot(12,TEXT("B selects nearest after handoff"));
    Tap(EKeys::Gamepad_FaceButton_Right,98);
    if(F==101)CheckSlot(12,TEXT("B retains closest defender"));
    if(F==101)TestCamera(!ChaseView && FMath::Abs(ViewYaw)<.1f,TEXT("normal handoff holds angle"));
    // Exercise real input edges through the field dispatcher, with a clean
    // play for each press. A wrong phase can fire two actions on one button.
    using Play=Yard::PassPractice;
    const FKey Face[]={EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_RightShoulder};
    for(int I=0;I<4;++I)
    {
        const int At=104+I*9;
        if(F==At){ResetSide(false);Practice.snap(Game);}
        Tap(Face[I],At+2);
        if(F==At+5)TestCamera(Practice.phase==Play::Flight && Game.receiver==FieldPad::Slot[I] &&
            !DuelMoves[0].Kind && !Practice.landsDown(),TEXT("single-button pass without running move"));
    }
    auto Run=[&](bool Def)
    {
        ResetSide(Def);Practice.snap(Game);LiveRun(3);
        Game.m[3].p.y=Game.spot+18;
    };
    if(F==141)Run(false);
    Tap(EKeys::Gamepad_FaceButton_Right,143);
    if(F==146)TestCamera(DuelMoves[0].Spinning() && StyleBeat<=0,TEXT("B spins after possession"));
    if(F==149)Run(false);
    Tap(EKeys::Gamepad_FaceButton_Top,151);
    if(F==154)TestCamera(DuelMoves[0].Hurdling(),TEXT("Y hurdle"));
    if(F==157)Run(false);
    Tap(EKeys::Gamepad_FaceButton_Left,159);
    if(F==162)TestCamera(DuelMoves[0].Diving(),TEXT("X dive"));
    if(F==165)Run(false);
    Tap(EKeys::Gamepad_RightShoulder,167,4);
    if(F==170)TestCamera(ProtectHeld && BallCover>0 && !DuelMoves[0].Kind,TEXT("RB guard without dive"));
    if(F==173){ResetSide(false);Practice.snap(Game);}
    Tap(EKeys::Gamepad_RightTrigger,175);
    if(F==178)TestCamera(!Backfield.exchange && Practice.phase==Play::Reading,TEXT("RT leaves QB in pocket"));
    Tap(EKeys::Gamepad_RightThumbstick,180);
    if(F==183)TestCamera(Practice.discard && Practice.phase==Play::Flight,TEXT("RS throwaway"));
    auto Flight=[&](bool Def)
    {
        ResetSide(Def);Practice.snap(Game);Practice.fire(Game);
        Game.travel=Play::Release;
        Practice.launch(Game,Game.m[0].p,1.8f);
    };
    if(F==186)Flight(true);
    Tap(EKeys::Gamepad_FaceButton_Left,188);
    if(F==191)TestCamera(CoverFor(UserCorner).playIntent<0 && !CoverMove.Diving(),TEXT("X swat without dive"));
    if(F==195)Flight(true);
    Tap(EKeys::Gamepad_FaceButton_Top,197);
    if(F==200)TestCamera(CoverFor(UserCorner).playIntent>0 && CoverFor(UserCorner).two && !CoverMove.Diving() && !AirMoves[UserCorner].Diving(),TEXT("Y two-hand pick without dive"));
    if(F==203)Flight(false);
    Tap(EKeys::Gamepad_FaceButton_Top,205);
    if(F==208)TestCamera(Practice.jumping(),TEXT("Y aggressive catch"));
    if(F==211)Run(true);
    Tap(EKeys::Gamepad_FaceButton_Left,213);
    if(F==216)TestCamera(CoverMove.Diving() || DuelMoves[1].Diving(),TEXT("X dive on pursuit"));
    if(F==219)Run(false);
    Tap(EKeys::Gamepad_FaceButton_Bottom,221);
    if(F==224)TestCamera(Game.shove>0,TEXT("A stiff arm on run"));
    if(F==227)Run(false);
    auto Axis=[&](FKey K,float Value)
    {
        PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            K,IE_Axis,Value,true,FPlatformTime::Cycles64()));
    };
    if(F>=230 && F<=233)Axis(EKeys::Gamepad_RightX,F==230?.95f:0.f);
    if(F==234)TestCamera(DuelMoves[0].Kind==FDuelMove::CutRight && FMath::Abs(ViewYaw)<.5f,TEXT("RS juke without camera drift"));
    if(F==237){ResetSide(false);Practice.snap(Game);}
    Tap(EKeys::Gamepad_LeftShoulder,239,6);
    Tap(EKeys::Gamepad_FaceButton_Left,241);
    if(F==244)TestCamera(Practice.highPass && Practice.phase==Play::Flight,TEXT("LB high throw"));
    if(F==247)Flight(false);
    Tap(EKeys::Gamepad_FaceButton_Left,249);
    if(F==252)TestCamera(Practice.striding(),TEXT("X catch in stride"));
    if(F==255)Flight(false);
    Tap(EKeys::Gamepad_FaceButton_Bottom,257);
    if(F==260)TestCamera(Practice.requestedForm==RushCatch::Window::Gather,TEXT("A possession catch"));
    if(F==263){ResetSide(false);Practice.snap(Game);}
    Tap(EKeys::Gamepad_FaceButton_Bottom,265);
    if(F==268)TestCamera(Backfield.exchange || Game.carrier==3,TEXT("A optional handoff"));
    if(F==271){PadLayout=1;ResetSide(false);Practice.snap(Game);}
    Tap(EKeys::Gamepad_LeftTrigger,273,7);
    Tap(EKeys::Gamepad_FaceButton_Top,275);
    if(F==278)TestCamera(Practice.phase==Play::Flight && Game.receiver==3,TEXT("classic LT+Y back"));
    // The original dive spawn is now the snapping center's position.
    // Test his pickup first. Then isolate the open-lane dive with him outside.
    if(F==279)
    {
        PadLayout=0;ResetSide(true);Practice.snap(Game);Backfield.autoRelease=8.f;
        Game.m[UserCorner].p=Game.m[0].p+Yard::V{.1f,3.4f};
        Game.m[UserCorner].v={0,-5.8f};
    }
    if(F==281)TestCamera(Game.block[6].other==UserCorner,TEXT("center stops an inside blitz"));
    if(F==282)
    {
        PadLayout=0;ResetSide(true);Practice.snap(Game);
        Backfield.autoRelease=8.f;
        Game.m[6].p.x=-2.5f;
        Game.m[UserCorner].p=Game.m[0].p+Yard::V{.1f,2.85f};
        Game.m[UserCorner].v={0,-5.8f};
    }
    Tap(EKeys::Gamepad_FaceButton_Left,283);
    if(F==286)TestCamera(CoverMove.Diving() || DuelMoves[1].Diving(),TEXT("X starts pocket dive"));
    if(F==305)TestCamera(Backfield.sackEligible && Game.carrier==0 && Physical.Actor[1]==UserCorner,TEXT("dive reaches passer"));
    if(F==308)
    {
        ResetSide(true);Practice.snap(Game);
        Backfield.autoRelease=8.f;
        auto& WR=Game.m[Game.receiver];
        WR.v={0,7.9f};Game.m[8].p=WR.p+Yard::V{0,.54f};Game.m[8].v={0,-6.8f};
    }
    if(F==319)TestCamera(Game.m[Game.receiver].down<=0 && !Physical.Recovery[Game.receiver].Active() &&
        !PassImpact(),TEXT("upright through route contact"));
    if(F==323 || F==338)
    {
        ResetSide(true);Practice.snap(Game);
        Backfield.autoRelease=8.f;
        Game.m[UserCorner].p=Game.m[0].p+Yard::V{.05f,1.68f};
        Game.m[UserCorner].v={0,F==323?-6.4f:0.f};
    }
    Tap(EKeys::Gamepad_FaceButton_Left,324);
    Tap(EKeys::Gamepad_FaceButton_Left,339);
    if(F==327 || F==342)
    {
        const auto& Hit=CoverMove.Driving()?CoverMove:DuelMoves[1];
        TestCamera(Hit.Driving() && Hit.PowerHit()==(F==327),
            F==327?TEXT("X running shoulder drive"):TEXT("X planted wrap"));
    }
    if(F==350)ResetSide(true);
    for(int I=0;I<(Backfield.eight?8:7);++I)
    {
        const int At=353+I*4;
        Tap(EKeys::Gamepad_FaceButton_Right,At);
        if(F==At+2)
        {
            constexpr int Order7[]={10,11,12,13,7,8,9};
            constexpr int Order8[]={10,11,12,13,15,7,8,9};
            CheckSlot(Backfield.eight?Order8[I]:Order7[I],TEXT("full defensive rotation"));
        }
    }
    if(F==389)
    {
        for(int Seat:{0,1,2})
        {
            int CpuWins=0;
            for(int N=0;N<300;++N)
            {
                FDuelContest Race;
                Race.StartRace(Game);
                for(int Tick=0;Tick<180 && Race.Racing;++Tick)
                    Race.Tap(1.f/60,Seat,Tick%10==9,false);
                if(Race.Racing)++Errors;
                CpuWins+=Race.DefenderWins==(Seat!=1);
            }
            UE_LOG(LogTemp,Display,TEXT("SwitchCheck QTE seat=%d opposing wins=%d / 300"),Seat,CpuWins);
            if(Seat==2?CpuWins!=0:CpuWins==0 || CpuWins==300)++Errors;
        }
        ResetSide(true);
        Practice.script=0;Practice.snap(Game);Game.clock=.98f;
        for(int J:{1,2,3})Game.m[J].p=Practice.routeFor(J,Game.clock);
        for(int J:Yard::Scrimmage::Defense)Game.m[J].p={0,Game.spot+23.f};
        TestCamera(ReadPocket(true)>0,TEXT("open hot outlet"));
        for(int J:{1,2,3})
        {
            const float Air=FMath::Clamp((Game.m[J].p-Game.m[0].p).length()/25.f+.21f,.34f,1.15f);
            Game.m[J+6].p=Practice.routeFor(J,Game.clock+Air);Game.m[J+6].v={};
        }
        TestCamera(ReadPocket(true)==-2,TEXT("covered hot outlet holds ball"));
        // Exercise the real network pad decoder, role routing and snapshot
        // without needing a socket in unattended test environments.
        ResetSide(false);
        MatchClock.screen=Yard::MatchRules::Field;
        MatchNet.State=FMatchLink::Playing;MatchNet.Host=true;
        for(int Attack:{0,1})
        {
            Squads.reset(0,1,false);
            Choice[0]=Attack;Choice[1]=1-Attack;
            UserCorner=9;
            auto& Pad=Attack?MatchNet.Local.Keys:MatchNet.Remote.Keys;
            Pad.Edge=1ull<<31; // face right in MatchLink.cpp
            TestCamera(Pad.Press(EKeys::Gamepad_FaceButton_Right),TEXT("network B mapping"));
            for(int I=0;I<(Backfield.eight?8:7);++I)
            {
                RoomDefense();
                RoomPublish();
                constexpr int Rotation[]={10,11,12,13,15,7,8,9};
                const int Expected=Rotation[I+int(!Backfield.eight && I>=4)];
                TestCamera(UserCorner==Expected && MatchNet.View.Slot[1-Attack]==Expected &&
                    MatchNet.View.Slot[Attack]==0,TEXT("network B rotates defender only"));
            }
            Practice.snap(Game);
            for(int J:Yard::Scrimmage::Defense)Game.m[J].p=Game.m[0].p+Yard::V{float(J)-10,12.f};
            Game.m[11].p=Game.m[0].p+Yard::V{1.f,0};
            RoomDefense();RoomPublish();
            TestCamera(UserCorner==11 && MatchNet.View.Slot[1-Attack]==11,TEXT("network B finds nearest after snap"));
            RoomDefense();
            TestCamera(UserCorner==11,TEXT("network B holds nearest"));
            Game.block[11].other=4;
            Game.m[12].p=Game.m[0].p+Yard::V{2.f,0};
            RoomDefense();
            TestCamera(UserCorner==12,TEXT("network B skips engaged defender"));
            Game.block[11].other=-1;
            // The guest flick and stick release can be delivered together.
            // Preserve the edge and its direction without prolonging movement.
            const auto Across=ViewToField({1,0});
            const auto UpField=ViewToField({0,1});
            const auto Origin=Game.m[0].p+UpField*3.f;
            for(int J:Yard::Scrimmage::Defense)Game.m[J].p=Origin-UpField*8.f;
            Game.m[9].p=Origin;
            Game.m[7].p=Origin+Across*5.f;
            Game.m[8].p=Origin-Across*5.f;
            Game.m[11].p=Game.m[0].p;
            UserCorner=9;SwitchGesture={};
            Pad.KeepFlick(32767,0);
            Pad.KeepFlick(0,0);
            RoomDefense();RoomPublish();
            TestCamera(UserCorner==7 && MatchNet.View.Slot[1-Attack]==7 && Pad.X==0,TEXT("B plus right flick from either seat"));
            Pad.ClearEdges();RoomDefense();
            UserCorner=9;Pad.Edge=1ull<<31;
            RoomDefense();
            Pad.ClearEdges();Pad.KeepFlick(-32767,0);
            RoomDefense();RoomPublish();
            TestCamera(UserCorner==8 && MatchNet.View.Slot[1-Attack]==8,TEXT("B then left flick from original defender"));
            Pad.ClearEdges();SwitchGesture={};Pad.Edge=1ull<<31;
            Practice.fire(Game);
            Game.travel=Yard::PassPractice::Release;
            Practice.launch(Game,Game.m[0].p,1.8f);
            Game.ball=Game.m[7].p+Yard::V{0,1.f};
            RoomDefense();RoomPublish();
            TestCamera(UserCorner==7 && MatchNet.View.Slot[1-Attack]==7,TEXT("network B follows live ball"));
            Pad.Edge=0;
            // Same catch request with 120 ms on screen. The guest's command
            // reaches the host 70 ms later, still before actual glove contact.
            auto TryForm=[&](float Seen,float Remaining,bool Compensate,bool Stale=false)
            {
                auto TrialPass=Practice;
                TrialPass.requestedForm=-1;
                ++MatchNet.Published;
                MatchNet.RecordFlight(Seen);
                MatchNet.Remote.Ack=MatchNet.Remote.CatchFrame=MatchNet.Published;
                if(Stale)++MatchNet.View.Stage;
                Game.travel=TrialPass.catchTime-Remaining;
                const float Allowance=Compensate?MatchNet.GuestCatchAge(TrialPass.left(Game)):0.f;
                TrialPass.requestCatch(Game,RushCatch::Window::Gather,Allowance);
                if(Stale)--MatchNet.View.Stage;
                return TrialPass.requestedForm==RushCatch::Window::Gather;
            };
            TestCamera(TryForm(.12f,.12f,true) && !TryForm(.12f,.05f,false) &&
                TryForm(.12f,.05f,true)==bool(Attack),TEXT("catch request 120ms with 70ms guest delay"));
            TestCamera(!TryForm(.07f,.05f,true) && !TryForm(.12f,.05f,true,true) &&
                !TryForm(.19f,.01f,true) && !TryForm(.12f,-.01f,true),TEXT("late, stale and post-contact catches rejected"));
            Game.travel=Practice.catchTime;
            Practice.read={};
            auto Clean=Practice;
            Clean.resolve(Game,.06f,.08f,.99f);
            Game.passing=true;
            auto Tipped=Practice;
            Tipped.tipped=true;
            Tipped.resolve(Game,.06f,.08f,.99f);
            TestCamera(Clean.chance>.7f && FMath::IsNearlyEqual(Tipped.chance,.45f*Clean.chance),
                TEXT("deflected two-hand contact discount"));
            UE_LOG(LogTemp,Display,TEXT("CatchTrial seat=%d clean=%.3f tip=%.3f"),Attack,Clean.chance,Tipped.chance);
            ResetSide(false);
        }
        for(const auto ActionKind:{FDuelMove::CutRight,FDuelMove::Spin})
        {
            auto DistanceFor=[&](int Agility)
            {
                Yard::Man Athlete{};
                FDuelMove Attempt;
                Attempt.Begin(ActionKind,{0,1},{0,6},0,0,1.f,Agility);
                while(Attempt.Kind && Attempt.Frame<90)Attempt.Advance(Athlete,1.f/60.f,{0,1});
                return FMath::Abs(Athlete.p.x);
            };
            const float Pocket=DistanceFor(Yard::Scouting[0][3].agility);
            const float Mobile=DistanceFor(Yard::Scouting[8][0].agility);
            const float Heavy=DistanceFor(Yard::Scouting[0][9].agility);
            TestCamera(Heavy<Pocket && Pocket<.85f*Mobile,TEXT("agility scales lateral travel"));
            UE_LOG(LogTemp,Display,TEXT("AgilityTrial move=%d OL=%.3f HOU_QB=%.3f BAL_QB=%.3f"),int(ActionKind),Heavy,Pocket,Mobile);
        }
        // Render the transmitted pose, including a new player's kit. Moving
        // the spine must also move all six mesh sections on the guest.
        RoomPublish();
        MatchNet.Host=false;
        auto& Replica=MatchNet.View.Players[0];
        Replica.Visible=0;
        RoomApply();
        TestCamera(!Print[0]->IsVisible(),TEXT("guest hides jersey with player"));
        Replica.Visible=1;
        Replica.Id=(Replica.Id+1)%10;
        RoomApply();
        TestCamera(Print[0]->IsVisible() && KitIDs[0]==Replica.Id,TEXT("guest restores new player's jersey"));
        // Exercise the actual presentation barrier. Off-camera work stays
        // dirty, then the latest pose must be ready on the first visible frame.
        const auto ViewBefore=Follow->GetActorTransform();
        const auto ChestAt=Bodies[0]->GetComponentLocation();
        Follow->SetActorLocationAndRotation(ChestAt+FVector(1000,0,0),FRotator::ZeroRotator);
        FlushShirts();
        TestCamera(!DeferShirts || (DirtyShirts&1u),TEXT("behind-camera print stays pending"));
        Follow->SetActorLocation(ChestAt-FVector(1000,0,0));
        FlushShirts();
        TestCamera(!(DirtyShirts&1u),TEXT("camera reentry updates jersey"));
        Follow->SetActorTransform(ViewBefore);
        FVector PreviousInk[6]{};
        for(int S=0;S<6;++S)
            if(Shirt[0][S].Deformed.Num())PreviousInk[S]=Shirt[0][S].Deformed[0];
        auto Spine=Replica.Bones[12].Load();
        Spine.AddToTranslation(FVector(8,0,0));
        Replica.Bones[12].Store(Spine);
        RoomApply();
        Follow->SetActorLocationAndRotation(ChestAt-FVector(1000,0,0),FRotator::ZeroRotator);
        FlushShirts();
        Follow->SetActorTransform(ViewBefore);
        for(int S=0;S<6;++S)
        {
            const auto* Section=Print[0]->GetProcMeshSection(S);
            TestCamera(Section && Section->ProcVertexBuffer.Num()>0 &&
                FVector::Dist(Section->ProcVertexBuffer[0].Position,PreviousInk[S])>5.f,
                TEXT("guest jersey section follows spine"));
        }
        if(Tracks)
        {
            // Place the received chest at ground level. A real guest only
            // gets the pose and contact flags, never the host's wear maps.
            TurfWear.Reset();
            SetMenu(false);
            auto& Snapshot=MatchNet.View;
            for(auto& Bits:Snapshot.Wear)Bits=0;
            const int DirtyPlayer=Snapshot.Possession*10+Replica.Id;
            const auto ChestLocal=Bodies[0]->GetComponentSpaceTransforms()[JointIndex[14]].GetLocation();
            auto GroundPose=Replica.Body.Load();
            GroundPose.AddToTranslation(FVector(4500,0,19)-GroundPose.TransformPosition(ChestLocal));
            Replica.Body.Store(GroundPose);
            Snapshot.Wear[0]=FTurfWear::Sampled|FTurfWear::DivingPose|FTurfWear::WetField;
            RoomApply();
            TestCamera(TurfWear.Marked && TurfWear.State[0].LandingMark &&
                TurfWear.Kit.BoundPlayer(0)==DirtyPlayer,TEXT("guest landing marks turf and binds jersey mud"));
            Snapshot.Wear[0]=0;
            Snapshot.Possession^=1;
            RoomApply();
            TestCamera(TurfWear.State[0].Player<0 && TurfWear.Kit.BoundPlayer(0)==-1,
                TEXT("guest opposing roster stays clean after possession change"));
            Snapshot.Possession^=1;
            RoomApply();
            TestCamera(TurfWear.Kit.BoundPlayer(0)==DirtyPlayer,TEXT("guest mud survives possession changes"));
            TurfWear.Reset();
            RoomApply();
            TestCamera(!TurfWear.Marked && TurfWear.Kit.BoundPlayer(0)==-1,TEXT("guest resets mud between matches"));
        }
        MatchNet.Host=true;MatchNet.View.PlayingNow=1;
        MatchNet.View.DraftMode=1;MatchNet.View.TossReceiver=0;
        MatchNet.View.Locked[0]=MatchNet.View.Locked[1]=1;
        MatchNet.Local.Ready=MatchNet.Remote.Ready=1;
        const uint32 PriorStage=MatchNet.View.Stage;
        const uint32 PriorCount=MatchNet.Published;
        RoomRematch();
        TestCamera(MatchNet.State==FMatchLink::Lobby && MatchNet.View.DraftMode &&
            !MatchNet.View.PlayingNow && MatchNet.View.Stage==PriorStage+1 && MatchNet.Published==PriorCount &&
            MatchNet.View.TossReceiver<0 && !MatchNet.Local.Ready && !MatchNet.Remote.Ready,
            TEXT("rematch resets readiness without resetting connection"));
        MatchNet.State=FMatchLink::Offline;MatchNet.Host=false;
        UE_LOG(LogTemp,Display,TEXT("SwitchCheck complete failures=%d"),Errors);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
