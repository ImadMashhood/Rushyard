            if (!Fourth)
            {
                if (Fit>0)
                    A.Blend({56+12*NearPad*Sign,32,39,8},Fit*.81f);
                if (LiveRunner)
                {
                    if (!K)
                    {
                        A.Blend({92,22,22,24},Hop);
                        A.Blend({26,14,104,52},TwistAway);
                        if (Skill.Spinning())
                        {
                            const float Sweep=Skill.SideSign>0 ? SpinCoil : SpinUnwind;
                            A.Blend({-34,34,82,28},Sweep);
                            A.Blend({45,18,95,44},Skill.SideSign>0 ? SpinUnwind : SpinCoil);
                        }
                        A.Blend({86,21,4,5},PalmOut);
                        A.Blend({65,26,42,9},Absorb);
                        A.Blend({28,0,86,65},WrapWeight);
                    }
                    else
                        A.Blend({-19,3,109,22},FMath::Max3(Hop,TwistAway,PalmOut));
                }
                if (!Carry && !Receiving && !OnPads && !TiedUp)
                {
                    A.Blend({33,24,57,9},Open*.36f*(1-M.Drive));
                    A.Blend({19,22,51,9},Brake*.55f);
                }
                if (!K || !Carry)
                {
                    A.Blend({40,14,39,23},Breathless);
                    A.Blend({Forward ? 68.f : -30.f,34,32,7},GettingUp);
                    A.Blend(Better ? FArmCue{35,18,121,15}:FArmCue{14,19,37,8},Response);
                }
                if (Whistle && !Swinging && !Game.late)
                {
                    if (Game.call==Yard::First && Carry && !K && !Down) A.Blend({99,6,6,4},WhistleCue);
                    if (Game.call==Yard::Incomplete && I==Game.receiver) A.Blend({8,12,47,10},WhistleCue*.35f);
                    if (Game.call==Yard::Sack && I==Game.hit) A.Blend({133,28,42,8},WhistleCue*(1-Fall));
                    if (Game.call==Yard::Touchdown && Yard::offense(I) && !Carry && (P.p-Game.ball).length()<8)
                        A.Blend({146,34,14,5},WhistleCue);
                    if (Game.call==Yard::Touchdown && Yard::defense(I)) A.Blend({12,12,17,0},WhistleCue);
                }
                if (I==Game.victim && Game.late)
                    A.Blend({69,18,112,46},Ease(0,.28f,Game.follow)*(1-Smash));
                if (Hurt && !Game.late)
                {
                    A.Blend(Region==0 ? FArmCue{55,9,124,58} : Region==1 ?
                        FArmCue{9,6,98,61} : FArmCue{66,5,33,21},InjuryGuard);
                }
            }
