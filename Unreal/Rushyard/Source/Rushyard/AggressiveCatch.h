#pragma once
namespace RushCatch
{
// Distances are centimetres from the receiver's hips, before mirroring.
// Entry is yaw relative to the incoming pass. The arm on the other side
// counterbalances before joining the ball. Heights are solved at run time.
struct Finish
{
    const char* name;
    int hand, entry, forward, across, pitch, bank, knee, kick, turn;
    float air;
    bool ground=false;
};
inline constexpr Finish Styles[]={
    // Lob
    {"Sky hook",             1, -65, 23, 43,   6,  12, 74, 38,  54,.62f},
    {"Cross-body climb",    -1,  38, 37,-36,  -8, -15, 42, 74, -68,.55f},
    {"Outside toe drag",     1, -32, 38, 51, -14,  22, 66, 13, -28,.34f},
    {"High point",           0,   0, 29,  0,  -3,   1, 36, 28,   0,.69f},
    {"Back shoulder",       -1,  92, 12,-54,  15, -18, 62, 42,  93,.55f},
    {"Scissor reach",        1, -48, 26, 47,  10,   8, 97, 55, -78,.66f},
    {"Turn and snatch",      1, -22, 39, 33, -12,  10, 30, 66, 110,.45f},
    {"Far-side pluck",      -1,  54, 38,-50, -14, -22, 47, 78, -37,.42f},
    {"Rising basket",        0,  28, 42, -6,  -6,  -5, 48, 35,  36,.44f},
    {"Statue",              -1,  12, 16,-24,   3,  -7, 82, 13,   0,.65f},
    // Touch
    {"Over the shoulder",    1,-111, 17, 54,  10,  19, 50, 43, -38,.37f},
    {"Twist and cradle",     0, -24, 45, 12, -17,  13, 59, 62, 116,.43f},
    {"Boundary lean",       -1,  51, 27,-70, -11, -29, 75, 14, -24,.31f},
    {"Trailing glove",       1,-103,  8, 65,   8,  24, 46, 37, -48,.32f},
    {"Split leap",           0,  30, 46, -8, -19,  -7, 89, 69,  48,.54f},
    {"Windmill",             1, -60, 18, 62,  12,  21, 71, 40, -97,.47f},
    {"Comeback clamp",       0,   0, 57,  0, -25,   0, 33, 45, -45,.31f},
    {"Sailing catch",       -1,  25, 67,-42, -39, -18, 18, 61,   0,.44f,true},
    {"One-handed spear",     1, -15, 60, 33, -17,   9, 33, 69,  35,.32f},
    {"Pivot and protect",    0, -19, 35, 15, -10,   7, 54,  9, 131,.39f},
    // Bullet
    {"Blind-side hook",     -1,  98, 15,-64,   4, -20, 58, 53,  39,.28f},
    {"Full extension",       0,   0, 91,  0, -54,   0, 14, 65,   0,.46f,true},
    {"Toe-tap steal",        1, -51, 34, 66, -16,  27, 23, 74,  41,.24f},
    {"Inside reverse",      -1,  56, 44,-46, -12,  -8, 71, 47,-128,.36f},
    {"Backhand stab",        1, -72, 22, 69,  -4,  24, 65, 28, -61,.29f},
    {"Diving hook",          1, -11, 82, 43, -48,  15, 10, 52,   0,.39f,true},
    {"Low drive",            0,  12, 62, -8, -30,  -7, 24, 38,  32,.24f},
    {"Flying snag",         -1,  40, 63,-59, -39, -20, 14, 47,   0,.41f,true},
    {"Reflex grab",         -1,  17, 47,-49, -14,  -7, 50, 24,  50,.23f},
    {"Spin-out",             1, -35, 48, 48, -16,  14, 62, 36,-144,.39f}
};
static_assert(sizeof(Styles)/sizeof(Styles[0])==30);
}
