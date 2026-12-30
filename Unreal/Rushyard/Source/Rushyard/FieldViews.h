#pragma once
#include "CoreMinimal.h"

namespace FieldViews
{
enum View { Standard, Wide, All22, Broadcast, Zoom, Classic, Count };
struct Profile
{
    const TCHAR* Name;
    float Fov, Tilt, Pocket, Carry, Lead;
};
// Horizontal FOV, pitch below the horizon, two boom lengths and pocket lead in cm.
inline constexpr Profile Views[]={
    {TEXT("STANDARD"),  64, 25, 2020, 1270, 465},
    {TEXT("WIDE"),      69, 34, 2490, 1670, 540},
    {TEXT("ALL-22"),    61, 52, 2980, 2980,   0},
    {TEXT("BROADCAST"), 51, 26, 3180, 2320,   0},
    {TEXT("ZOOM"),      59, 19, 1520,  895, 290},
    {TEXT("CLASSIC"),   70, 29,    0,    0,   0}
};
static_assert(UE_ARRAY_COUNT(Views)==Count);
inline int step(int Current,int Delta){return (Current+Delta+Count)%Count;}

// Fit the ground and helmet at each end of a projected upright segment.
// X increases upfield and Y spans the sidelines. Protect the top HUD margin.
inline double fit(FVector Delta,const FVector& Forward,double Tilt,double TanHalf,double Aspect)
{
    const double Depth=Delta|Forward;
    const double Across=FMath::Abs(Delta.Y*Forward.X-Delta.X*Forward.Y);
    const double Along=Depth*FMath::Cos(Tilt)-Delta.Z*FMath::Sin(Tilt);
    const double Height=Depth*FMath::Sin(Tilt)+Delta.Z*FMath::Cos(Tilt);
    const double V=Height>0?.71:.88;
    return FMath::Max(Across/(.91*TanHalf),FMath::Abs(Height)*Aspect/(V*TanHalf))-Along;
}
}
