        // All action layers have contributed. Resolve their discontinuities
        // before cleat, grip and ball constraints, without delaying simulation.
        auto &History=PoseMemory[I];
        const bool ContinueArms=MixPoses && !Fourth && !Portrait && !Game.replayLock && !Lost && History.Valid && Dt<=.085f;
        if (Fourth || Portrait || Game.replayLock || !MixPoses)
            History.Valid=false;
        else
        {
            using namespace RushPose;
            uint32 Bits=0;
            auto Mark=[&](bool Condition,Layer Tag){ if (Condition) Bits|=Tag; };
            Mark(Ready,RushPose::Stance); Mark(Dead,RushPose::Whistle); Mark(Down,RushPose::Fall);
            Mark(M.Rise>0,Rise); Mark(OnPads,RushPose::Block); Mark(TiedUp,RushPose::Grip);
            Mark(Swinging,RushPose::Strike); Mark(Game.clash.wind>0 && Game.clash.actor==I,Charge);
            Mark(Reaction.age<.15f && Reaction.load>0,Hit); Mark(ReleasePair,RushPose::Release);
            Mark(Carry,Possession); Mark(Receiving || Contend>.01f,RushPose::Reach);
            Mark(I==0 && Game.passing,Pass); Mark(M.Pace>.65f,Moving);
            Mark(M.Pace>7,RushPose::Sprint); Mark(M.PlantTime>0,Cut);
            Mark(Vault,RushPose::Vault); Mark(Hop>.001f,Jump); Mark(TwistAway>.001f,RushPose::Spin);
            Mark(PalmOut>.001f,StiffArm); Mark(M.Landing>0,Landing);
            Mark(Juke>.001f,RushPose::Juke); Mark(M.Dive>.1f,Dive);
            const bool ResetHistory=Lost || !History.Valid || Dt>.085f;
            const uint32 Changed=History.Mask^Bits;
            if (ResetHistory)
            {
                History={};
                History.Valid=true;
                History.PreviousTargetZ=History.Height=Center.Z;
            }
            if (Dt>0 || ResetHistory) History.Mask=Bits;
            for (int J=0;J<=JointCount;++J)
            {
                auto &TrackState=History.Bones[J];
                const FQuat Desired=J==JointCount?Root:Local[JointIndex[J]].GetRotation();
                if (ResetHistory) { TrackState.PreviousTarget=TrackState.Last=Desired; continue; }
                const uint32 Event=Changed & History.Channels(J);
                const bool Lower=J>=6 && J<=11;
                const double AngularCap=Lower ? (Punting ? 53. : 32.) : J==JointCount ? 27. : 40.;
                // The pivot already has an eased yaw. Restarting a residual
                // every time speed crosses a gait threshold delays the turn.
                const bool Turning=J==JointCount && Skill.Spinning();
                if (Turning && Skill.Frame==1) TrackState.Offset.Omega=0;
                const FQuat Result=TrackState.Mix(Desired,Dt,!Turning && Event!=0,History.Duration(J,Event),AngularCap);
                if (J==JointCount) Root=Result;
                else Local[JointIndex[J]].SetRotation(Result);
            }
            if (Dt>0 && !ResetHistory)
            {
                const double IncomingZ=(Center.Z-History.PreviousTargetZ)/Dt;
                History.PreviousTargetZ=Center.Z;
                if (Changed && FMath::Abs(History.Height-Center.Z)>.4)
                    History.Lift.Start(FVector(0,0,History.Height-Center.Z),FVector(0,0,History.RiseSpeed-(FMath::Abs(IncomingZ)<275.?IncomingZ:0.)),
                                       History.Duration(JointCount,Changed));
                if (History.Lift.Omega) Center.Z+=History.Lift.Step(Dt).Z;
                History.RiseSpeed=FMath::Clamp((Center.Z-History.Height)/Dt,-275.,275.);
                History.Height=Center.Z;
            }
            else Center.Z=History.Height;
            Body->SetWorldLocationAndRotation(Center-Root.RotateVector(Hip),Root);
        }
