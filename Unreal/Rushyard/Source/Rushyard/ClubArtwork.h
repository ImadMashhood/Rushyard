#pragma once
#include "Rosters.h"

namespace Yard
{
inline constexpr const TCHAR* Divisions[]={TEXT("South"),TEXT("East"),TEXT("North"),TEXT("West")};
struct FClubRegion { int X,Y,W,H; };
inline constexpr FClubRegion ClubRegion[]={
    {2,65,632,523}, // HOU
    {635,65,618,538}, // IND
    {2,643,625,602}, // JAX
    {627,718,625,479}, // TEN
    {8,8,599,624}, // BUF
    {612,18,631,617}, // MIA
    {1,655,614,589}, // NE
    {618,649,635,561}, // NYJ
    {7,69,631,563}, // BAL
    {641,20,612,611}, // CIN
    {8,646,623,571}, // CLE
    {636,634,616,602}, // PIT
    {16,12,617,619}, // DEN
    {642,15,604,617}, // KC
    {12,640,608,600}, // LV
    {630,637,618,609}, // LAC
};
static_assert(UE_ARRAY_COUNT(ClubRegion)==ClubCount);
static_assert(UE_ARRAY_COUNT(Divisions)*4==ClubCount);
}
