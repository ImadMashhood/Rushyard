#pragma once

namespace Yard::Emotion
{
enum class BallAct { Carry, Present, Spike, Toss, Drop };

// These are choreographed cues rather than new gameplay random draws.
// An action is keyed to the same normalized clock as the scorer's hand.
constexpr BallAct scoreProp(int move)
{
    switch(move)
    {
    case 0: case 6: return BallAct::Present;
    case 2: case 7: return BallAct::Drop;
    case 3: case 9: return BallAct::Spike;
    case 4: case 8: return BallAct::Toss;
    default: return BallAct::Carry;
    }
}
constexpr float releaseAt(BallAct act)
{
    return act==BallAct::Spike?.32f:act==BallAct::Toss?.29f:act==BallAct::Drop?.126f:2.f;
}
}
