#include "TurfWear.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTurfPathTest, "Rushyard.Field.ContactTrails",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTurfPathTest::RunTest(const FString&)
{
    using Field=FTurfWear;
    Field Wear;
    Wear.Map.SetNumZeroed(Field::Width*Field::Height);
    FVector Points[Field::Count];
    for(auto& P:Points)P=FVector(4572,0,90);
    FTransform Skin[Field::Count];
    auto Step=[&](int Serial=1){Wear.Step(0,0,Points,Skin,5.f,Serial,1.f/60.f);};
    auto Pixel=[&](float X,float Y)
    {
        const int I=Field::Width/2+FMath::FloorToInt(X/Field::Cell);
        const int J=Field::Height/2+FMath::FloorToInt(Y/Field::Cell);
        return Wear.Map[I+J*Field::Width];
    };
    Step();
    TestTrue(TEXT("Airborne pose leaves no pressure"),Wear.Active.IsEmpty());
    auto& Knee=Points[Field::KneeR];
    Knee.Z=10;
    Step();
    const auto Plant=Pixel(0,0);
    for(int I=0;I<120;I++) Step();
    TestTrue(TEXT("Resting does not tear the ground"),Plant.R && !Plant.G && Plant==Pixel(0,0));
    for(int I=1;I<=8;++I){Knee.X+=9;Step();}
    for(int I=1;I<=8;++I){Knee.Y+=9;Step();}
    TestTrue(TEXT("Slide presses in X"),Pixel(36,0).B>240 && Pixel(36,0).G>0);
    TestTrue(TEXT("Cut sweeps in Y"),Pixel(72,36).A>240 && Pixel(72,36).G>0);
    TestTrue(TEXT("No fill inside bend"),!Pixel(36,36).R);
    Knee.Z=70; Step();
    Knee.Y+=35;Knee.Z=10;Step();
    TestTrue(TEXT("No trail under a raised knee"),!Pixel(72,90).R);
    Knee.Y+=35; Step(2);
    TestTrue(TEXT("Never draw between plays"),!Pixel(72,125).R);
    Knee.Y+=380; Step(2);
    TestTrue(TEXT("Never draw across teleports"),!Pixel(72,300).R);
    for(int I=1;I<=8;++I){Knee.X-=9;Step(2);}
    TestTrue(TEXT("Backwards sweep flips the direction"),Pixel(36,522).R && Pixel(36,522).B<12);
    Knee.Z=80;
    Points[Field::HeelL]=FVector(4572,-70,0);
    Points[Field::ToeL]=FVector(4599,-70,21);
    Step(2);
    TestTrue(TEXT("Heel down while toe raised"),Pixel(5,-70).R && !Pixel(20,-70).R);
    Points[Field::ToeL].Z=0;
    Step(2);
    TestTrue(TEXT("Toe rolls onto the turf"),Pixel(20,-70).R>0);
    // A hurdle followed by a brief slide on the landing heel. No marks
    // between the takeoff point and the low part of the final foot sweep.
    auto Hurdle=[&](float X,float Z,bool Air)
    {
        Points[Field::HeelL]=FVector(4572+X,-200,Z);
        Points[Field::ToeL]=FVector(4599+X,-200,Z+18);
        Wear.Step(0,0,Points,Skin,5.f,3,1.f/60.f,false,false,Air);
    };
    Hurdle(0,17,true);
    Hurdle(12,11,true);
    TestTrue(TEXT("Air over grass"),!Pixel(5,-200).R && Wear.State[0].HurdleWindow>0);
    Hurdle(24,0,false);
    TestTrue(TEXT("Landing scuffs behind the heel"),Pixel(27,-200).G>0 && !Pixel(5,-200).R);
    TestTrue(TEXT("One landing per hurdle"),Wear.State[0].HurdleWindow==0 && Wear.State[0].HurdleMark);
    // A straight, loaded sweep should get progressively darker and
    // displace soil. Out-of-bounds slides continue through the white border.
    const FVector A(4500,750,0),B(4644,750,0);
    auto Slide=[&](){Wear.Trace(A,B,FVector::ForwardVector,12.f,15.f,.45f,.16f,false);};
    Slide();
    const int Streak=Pixel(0,750).G;
    for(int J=0;J<7;++J)Slide();
    TestTrue(TEXT("Repeated load deepens the streak"),Streak>0 && Pixel(0,750).G>Streak);
    Wear.Trace(FVector(4572,2410,0),FVector(4572,2490,0),FVector::RightVector,11,14,.55f,.34f,false);
    TestTrue(TEXT("A slide scuffs the paint beyond the sideline"),Pixel(0,2450).G>0);
    Wear.Reset();
    TestTrue(TEXT("New match clears wear"),!Pixel(0,750).G && Wear.Active.IsEmpty());
    return true;
}
#endif
