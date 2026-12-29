#pragma once

// Frame indices in the 2997/100 fps PS2 recording (7yh0OLOpGOg).
// Zero is the first fully open playbook. Only the common football actions
// use this clock. The post-play sequence has its own unscaled choreography.
namespace FourthPace
{
inline constexpr double SecondsPerFrame = 100.0 / 2997.0;
inline constexpr int Start = 6732, Lineup = 6841 - Start, Snap = 6924 - Start;
inline constexpr int Release = 6974 - Start, Windup = Release - 6, Catch = 7002 - Start;
inline constexpr int Wrap = 7015 - Start, Fight = 7028 - Start, Escape = 7045 - Start;
inline constexpr int Tackle = 7076 - Start, Result = 7098 - Start;
inline constexpr int Shift = Result - 172;
static_assert(Tackle - Shift == 150);

inline constexpr int Scale(int F, int A, int B, int From, int To)
{
    return From + (F - A) * (To - From) / (B - A);
}

// Translate to the original pose and UI cue numbers. Never resample the scan.
inline constexpr int Cue(int F)
{
    return F < 0 ? -1
         : F < Lineup ? Scale(F, 0, Lineup, 0, 48)
         : F < Snap ? Scale(F, Lineup, Snap, 48, 82)
         : F < Windup ? Scale(F, Snap, Windup, 82, 118)
         : F < Release ? Scale(F, Windup, Release, 118, 124)
         : F < Catch ? Scale(F, Release, Catch, 124, 136)
         : F < Tackle ? Scale(F, Catch, Tackle, 136, 150)
         : F - Shift;
}

inline constexpr int Tick(int F)
{
    return F < Snap ? -1
         : F < Windup ? Scale(F, Snap, Windup, 0, 60)
         : F < Release ? Scale(F, Windup, Release, 60, 67)
         : F < Catch ? Scale(F, Release, Catch, 67, 84)
         : F < Tackle ? Scale(F, Catch, Tackle, 84, 99)
         : 99;
}
}
