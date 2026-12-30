#pragma once
#include <cmath>

// Shared by the field, the receiver discs and the controls panel.
namespace FieldPad
{
enum Button { X, B, Y, RB };
inline constexpr Button Target[] = {X,B,Y,RB};
inline constexpr int Slot[] = {1,2,6,3};
inline constexpr const char* Glyph[] = {"X","B","Y","RB"};

enum class Flick { None, Left, Right, Up, Down };
struct Stick
{
    bool armed=false;
    Flick sample(float x,float y,bool skills)
    {
        // Consume excursions even when the camera or another phase owns the stick.
        // A diagonal crossing cannot generate two moves before returning to center.
        if(x*x+y*y<.35f*.35f)armed=true;
        if(!armed || (std::abs(x)<.68f && std::abs(y)<.68f))return Flick::None;
        armed=false;
        if(!skills)return Flick::None;
        if(std::abs(x)>std::abs(y))return x<0?Flick::Left:Flick::Right;
        return y<0?Flick::Down:Flick::Up;
    }
};
inline float pace(bool sprint,bool precision,bool pocket)
{
    return precision?.62f:sprint?1.f:pocket?.68f:.83f;
}
}
