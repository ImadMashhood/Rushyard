#pragma once
#include "Rosters.h"

namespace Yard
{
inline constexpr const TCHAR *ID3[] = {TEXT("HOU"), TEXT("IND"), TEXT("JAX"), TEXT("TEN"),
    TEXT("BUF"), TEXT("MIA"), TEXT("NE"), TEXT("NYJ"), TEXT("BAL"), TEXT("CIN"), TEXT("CLE"), TEXT("PIT"), TEXT("DEN"), TEXT("KC"), TEXT("LV"), TEXT("LAC")};
static_assert(UE_ARRAY_COUNT(ID3)==ClubCount);
}
