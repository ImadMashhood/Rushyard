#pragma once
#include "DuelContest.h"
#include "AggressiveCatch.h"

// Shared with the after-play kick. The supporting knee takes the load
// while the striking leg folds, extends and recovers.
struct FPuntArc
{
    float Cock,Fire,Recover;
    float Thigh(int K)const{return K?25+7*Cock-13*Fire:15-37*Cock+112*Fire-71*Recover;}
    float Shin(int K)const{return K?-39-8*Cock+14*Fire:-26-59*Cock+77*FMath::SmoothStep(.33f,.51f,Time)-17*Recover;}
    float Toe(int K)const{return K?0:-6-59*Cock+67*Fire-7*Recover;}
    float Time;
    explicit FPuntArc(float Seconds):Cock(FMath::SmoothStep(.01f,.28f,Seconds)),Fire(FMath::SmoothStep(.28f,.51f,Seconds)),
        Recover(FMath::SmoothStep(.51f,.68f,Seconds)),Time(Seconds){}
};

// Angles are in the same world-facing leg and pad spaces as PlayerMotion.
struct FSignaturePose
{
    struct FLeg { float Hip=15,Knee=-27,Toe=0,Out=6; } Leg[2];
    struct FArm { float Lift=8,Width=16,Elbow=43,In=14; } Arm[2];
    float Weight=0,Height=100,Pitch=0,Bank=0,Turn=0;
    Yard::V Face{};
    FSignaturePose(const FDuelContest& C,int I)
    {
        using D=FDuelContest;
        if(!C.Special())return;
        const bool Carrier=I==C.Actors[0], High=I==C.Actors[1], Low=I==C.Actors[2];
        if(!Carrier && !High && !Low)return;
        // The high catch reaches its apex 12 video frames after the plant.
        // Play that at 30 Hz, then continue the landing at game speed.
        const auto S=[&](float A,float B){
            const float Time=C.Style==D::Moss?C.Beat-FMath::Min(12.f,.5f*C.Beat):float(C.Beat);
            return FMath::SmoothStep(A,B,Time);
        };
        Weight=S(0,8);
        Face=C.Line*(High?-1.f:1.f);
        if(C.Style==D::Moss)
        {
            const bool Won=Carrier!=C.DefenderWins;
            const float Jump=S(0,12)*(1-S(12,32)),Load=S(19,34)*(1-S(36,54));
            const float Reach=S(0,11)*(1-S(14,29)),Draw=S(12,25);
            const auto& Grab=RushCatch::Styles[C.DefenderWins?5:0];
            if(Won)
            {
                const FPuntArc Kick((C.Beat-60)*.01666667f);
                const float Punt=S(47,54)*(1-S(90,99));
                Height=100+58*Jump-44*Load-9*Kick.Cock+8*Kick.Fire;
                Pitch=Grab.pitch*Jump-41*Load-15*Kick.Cock+32*Kick.Fire-18*Kick.Recover;
                Turn=18*Jump-21*Draw+22*Kick.Cock-30*Kick.Fire+27*Kick.Recover;
                Bank=Grab.bank*Jump-16*Load-8*Punt;
                for(int K=0;K<2;++K)
                {
                    const float Bend=K?Grab.knee:Grab.kick;
                    auto& Foot=Leg[K];
                    Foot.Hip=FMath::Lerp(12+(K?Bend:-26.f)*Jump+(K?75:18)*Load,Kick.Thigh(K),Punt);
                    Foot.Knee=FMath::Lerp(-22-Bend*.8f*Jump-76*Load,Kick.Shin(K),Punt);
                    Foot.Toe=FMath::Lerp(-31*Jump-(K?0:65)*Load,Kick.Toe(K),Punt);
                }
                Arm[1]={14+138*Reach,14+15*Reach,105-92*Reach,39-28*Reach};
                Arm[0]={92*Reach+67*Load+44*Draw-87*Kick.Cock+94*Kick.Fire,21+32*Reach,31-20*Reach,13};
                Weight*=1-S(92,100);
            }
            else
            {
                const float Trip=S(14,33),Brace=S(35,67),Snap=S(78,88),Roll=S(80,99);
                Height=99+30*Jump-73*Trip+18*Brace+26*Snap-31*Roll;
                Pitch=-8*Jump-82*Trip+31*Brace+74*Snap-94*Roll;
                Bank=-17*Jump-14*Trip+18*Brace+90*Roll;
                Turn=-23*Jump+22*Trip;
                for(int K=0;K<2;++K)
                {
                    Leg[K]={14+(K?54:-11)*Jump-82*Trip+36*Brace+34*Roll,-29-44*Jump-48*Brace, -69*Trip,10+6*Trip};
                    Arm[K]={136*Reach+94*Trip-59*Snap,17+26*Trip,26+47*Brace,8};
                }
            }
            const float T=FMath::Clamp(.5f*C.Beat,0.f,20.f);
            const int Row=FMath::Min(19,int(T));
            auto Curve=[&](int Column) {
                const int Index=(Won?0:6)+Column;
                return FMath::Lerp(SkyFlex[Row][Index],SkyFlex[Row+1][Index],T-Row);
            };
            const float Fit=C.Stage(0,10)*(1-C.Stage(28,40));
            for(int K=0;K<2;++K)
            {
                auto& A=Arm[K];
                auto& F=Leg[K];
                const float NewKnee=FMath::Lerp(F.Knee,-Curve(K),.74f*Fit);
                F.Hip+=.54f*(F.Knee-NewKnee);
                F.Knee=NewKnee;
                A.Elbow=FMath::Lerp(A.Elbow,Curve(2+K*2),.76f*Fit);
                A.Lift=FMath::Lerp(A.Lift,Curve(3+K*2),Fit*(Won && K?.44f:.72f));
            }
            return;
        }
        if(C.StepThrough() && C.Beat>D::Impact)
        {
            const float Drop=S(D::Impact,D::FallEnd), Load=S(47,54), Push=S(54,64);
            if(High)
            {
                Height=97-79*Drop+4*S(50,53)-3*S(53,58);
                Pitch=8+77*Drop;
                Bank=-9*Drop;Turn=-12+13*Drop;
                Arm[0]={78+47*Drop,54,22,7};Arm[1]={-19+142*Drop,48,24,12};
                // These leg angles are world-facing. Let the shins follow the
                // fall so the next solver frame begins with both heels clear.
                const float Fold=S(36,46)*(1-S(48,62));
                for(int K=0;K<2;++K)Leg[K]={20+(K?72:77)*Drop+(K?26:14)*Fold,
                    -20+9*Drop-32*Fold,7+58*Drop,10+6*Drop};
            }
            else
            {
                // The planted leg drives through the mask as the defender
                // breaks free into physics, then compresses for push-off.
                const float Stamp=S(D::FallRelease-1,50)*(1-S(51,57));
                Height=FMath::Lerp(C.KickHeight(),114.f,Drop)-32*Load+26*Push-15*Stamp;
                Pitch=FMath::Lerp(C.KickSample(3),-14.f,Drop)-14*Load+19*Push-9*Stamp;
                Bank=9*Drop-13*Push;
                Turn=12*Drop-30*Push;
                for(int K=0;K<2;++K)
                {
                    const float Fold=K?S(36,46):Drop;
                    Leg[K]={FMath::Lerp(C.KickSample(4+2*K),K?-19.f:30.f,Fold)+(K?85:-49)*Push,
                        FMath::Lerp(C.KickSample(5+2*K),K?-83.f:-22.f,Fold)-34*Load+27*Push,
                        FMath::Lerp(C.KickSample(12+K),K?-78.f:0.f,Fold),K?14.f:3.f};
                }
                Arm[0]={FMath::Lerp(C.KickSample(8),78.f,Drop)-99*Push,46,48,9};
                Arm[1]={10,8,103,45};
                Weight*=1-S(60,69);
            }
            if(!High)
            {
                const float Trail=S(39,51), Cycle=S(51,64);
                Leg[1]={25-64*Trail+96*Cycle,-102+36*Trail+31*Cycle,-56-18*Trail+42*Cycle,16};
                Bank+=12*(1-Cycle);
                Arm[0]={-28+118*Trail-92*Cycle,47,32+19*Cycle,9};
            }
            return;
        }
        const bool Twin=C.Style==D::Double,Escape=Twin && !C.DefenderWins;
        const float Coil=S(0,10),Extend=S(9,18),Fall=S(17,33);
        if(Low)
        {
            Height=99-73*Extend;
            Pitch=14*Coil+65*Extend;
            Bank=34*Extend+24*Fall;
            for(int K=0;K<2;++K)
            {
                Leg[K]={32+61*Extend,-11-(K?30:5)*Coil,7+65*Extend,12};
                Arm[K]={48+(K?54:-15)*Extend,40+32*Extend,28,15};
            }
        }
        else if(High && (Twin || C.DefenderWins))
        {
            // Sweep the near arm across the facemask while the far arm trails.
            const float Miss=Twin && !C.HighWon ? S(14,29):0;
            Height=97-17*Coil+(Twin && C.HighWon && !C.LowWon?60:32)*Extend-57*Fall-31*Miss;
            Pitch=-20*Coil-12*Extend-44*Fall-13*Miss;
            Bank=13*Coil-19*Fall-41*Miss;
            Turn=38*Coil-66*Extend+24*Fall;
            Arm[1]={54+52*Extend-26*Fall,24+43*Coil-30*Extend,23-16*Extend,6};
            Arm[0]={-27-21*Extend+105*Fall,35,41,7};
            Leg[0]={25-85*Extend,-37-19*Extend,-60*Extend,8};
            Leg[1]={49-127*Extend,-64+47*Extend,-75*Extend,11};
        }
        else if(Escape)
        {
            const float Up=S(3,20),Out=S(21,38),Plant=S(33,44);
            Height=98-12*Coil+136*Up-117*Out-30*Plant+25*S(44,50);
            Pitch=-23*Up+17*Out;
            Bank=-14*Up+15*Out;
            Leg[0]={78*Coil-57*Up+32*Out,-80*Coil+53*Up-26*Out,7,14};
            Leg[1]={108*Up-132*Out,-97*Up+37*Out,-12*Up,16};
            Arm[0]={117*Up-143*Out,57,20,6};
            Arm[1]={13,7,101,42};
            Weight*=1-S(42,51);
        }
        else if(Carrier && (Twin || C.DefenderWins))
        {
            // Stay in stride up to the collision. Only drive a hurdle if
            // the low defender misses, never bake the subsequent fall.
            Weight*=Twin && !C.LowWon?1.f:Twin && !C.HighWon?.72f:0.f;
            if(C.HitHigh())
            {
                Height=98+36*Extend;
                Pitch=-9;
                Leg[0]={79*Extend,-74*Extend,-38*Extend,12};
                Leg[1]={-23*Extend,-36*Extend,-43*Extend,8};
            }
            else
            {
                Height=95-24*Extend;
                Pitch=-37*Extend;
                Turn=-27*Extend;
                Leg[0]={29,-38,-12,17};Leg[1]={-12,-65,-31,10};
            }
            Arm[0]={32,36,47,11};Arm[1]={8,8,105,45};
        }
        else if(Carrier)
        {
            Height=C.KickHeight();
            Pitch=C.KickSample(3);
            for(int K=0;K<2;++K)
                Leg[K]={C.KickSample(4+2*K),C.KickSample(5+2*K),C.KickSample(12+K),1};
            const float Chamber=S(9,24), Snap=S(25,35);
            Leg[1]={15+51*Chamber-41*Snap,-29-73*Chamber,-24-32*Chamber,16};
            Bank=12*Chamber;
            Turn=17*Chamber-17*Snap;
            Arm[0]={28+35*Chamber-91*Snap,47,32,9};
            Arm[1]={10,8,103,45};
        }
        else
        {
            Turn=36*Coil-48*Extend;Pitch=-14*Coil+22*S(16,21);
            Arm[0]={79,61,16,7};Arm[1]={-19,34,24,12};
        }
    }
};

