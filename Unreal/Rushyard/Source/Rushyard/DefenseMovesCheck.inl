// -DefenseMovesCheck in safety practice, fixed 30 fps. Use the same key paths
// as the window, including the Slate modifier preprocessor. Do not set moves.
    if (CheckDefenseMoves)
    {
        const int Step=++PassFrame;
        auto KeyEdge=[&](int At,FKey K)
        {
            if(Step!=At && Step!=At+2)return;
            PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                K,Step==At ? IE_Pressed : IE_Released,Step==At ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
        };
        auto HoldKey=[&](int At,int Until,FKey K)
        {
            const FKeyEvent Event(K,FModifierKeysState(),0,false,0,0);
            if(Step==At) FSlateApplication::Get().ProcessKeyDownEvent(Event);
            if(Step==Until) FSlateApplication::Get().ProcessKeyUpEvent(Event);
        };
        if(Step==1 || Step==146 || Step==228 || Step==272 || Step==320)
        {
            Practice.pattern=Yard::PassPractice::Go;
            Practice.side=1;
            UserCorner=9;
            PassReset(true);
            Backfield.autoRelease=Step==146?.75f:3.75f;
            Backfield.hold=.12f;
        }
        KeyEdge(10,EKeys::SpaceBar);
        HoldKey(16,19,EKeys::LeftShift); HoldKey(17,20,EKeys::A);
        KeyEdge(38,EKeys::SpaceBar);
        KeyEdge(59,EKeys::RightMouseButton);
        KeyEdge(94,EKeys::LeftMouseButton);
        KeyEdge(149,EKeys::Tab);
        KeyEdge(154,EKeys::SpaceBar);
        KeyEdge(188,EKeys::LeftMouseButton);
        // Isolate a completion with a different defender nearest, then
        // re-run it with the user's dive already in flight at possession.
        if(Step==228 || Step==272)
        {
            Practice.snap(Game);
            Game.m[1].p={0,40};
            Game.m[8].p={-6,42};
            Game.m[9].p=Step==228?Yard::V{15,48}:Yard::V{3,47};
            if(Step==228) LiveRun(1);
        }
        KeyEdge(231,EKeys::SpaceBar);
        KeyEdge(249,EKeys::LeftMouseButton);
        KeyEdge(275,EKeys::LeftMouseButton);
        if(Step==287)
        {
            Game.m[1].p={0,40};
            Game.m[8].p={-15,48};
            LiveRun(1);
        }
        // Keep the receiver in front so only the ball triggers the turn.
        if(Step==320)
        {
            Game.m[9].p.y=Yard::PassPractice::Line+6.f;
            Practice.snap(Game);
            Practice.fire(Game);
        }
        if(Step>=321 && Step<360 && Practice.airborne) Practice.velocity.y=32.f;
        // From downfield coverage turn back toward the return end zone.
        if(Step==360)
        {
            Game.m[9].p={-8,49}; Game.m[1].p={7,40};
            DeepCorner.pick(Game,Practice);
            LiveRun(9,true);
        }
        if(Step==390) { Linebacker=true;PassReset(true);Backfield.autoRelease=3.f; }
        KeyEdge(392,EKeys::SpaceBar);
        HoldKey(396,401,EKeys::D); HoldKey(397,399,EKeys::RightShift);
        HoldKey(417,422,EKeys::LeftShift); HoldKey(418,420,EKeys::S);
        KeyEdge(441,EKeys::Gamepad_FaceButton_Top);
        KeyEdge(462,EKeys::Gamepad_RightShoulder);
        // Stay clear of the receiver and let two separate missed dives
        // finish, including the last frame of both get-ups and a fresh spin.
        if(Step==490)
        {
            PassReset(true);
            Practice.snap(Game);
            Backfield.autoRelease=8.f;
            Game.m[9].p={-9,20};Game.m[8].p={-16,22};
        }
        KeyEdge(493,EKeys::LeftMouseButton);
        KeyEdge(522,EKeys::Tab);
        KeyEdge(526,EKeys::LeftMouseButton);
        KeyEdge(650,EKeys::SpaceBar);
        if(Step>670) {FPlatformMisc::RequestExit(false);return;}
    }
