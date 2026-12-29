#pragma once
#include "../Unreal/Rushyard/Source/Rushyard/Drive.h"
#include "../Unreal/Rushyard/Source/Rushyard/Rosters.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace Yard;
static constexpr float Step = 1.f / 60;
void configure(Drive& d, int a, int b)
{
    d.init();
    for (int t = 0; t < 2; t++)
    {
        int c = t ? b : a;
        for (int i = 0; i < 10; i++)
        {
            if (i < 7)
                d.picks[t][i] = Slots[c][i];
            d.pace[t][i] = Players[c][i].pace;
            d.force[t][i] = Players[c][i].power;
            d.skill[t][i] = Scouting[c][i];
        }
        for (int j = 0; j < 7; j++)
            for (int k = 0; k < j; k++)
                assert(d.picks[t][j] != d.picks[t][k]);
    }
    d.set();
}
