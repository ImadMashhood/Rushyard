#pragma once
#include "Drive.h"
#include "AirData.h"

// Pure controls shared by presentation and CPU tests. Distances in the
// simulation are yards. Shoulder offsets and grip spacing below are cm.
namespace RushAir
{
inline float Ramp(float A, float B, float V)
{
    const float T = Yard::limit((V-A)/(B-A),0,1);
    return T*T*(3-2*T);
}
inline float Blend(float A,float B,float W) { return A+(B-A)*W; }
inline float ReleaseTime(const Yard::Drive& G, bool Showcase)
{
    if (!G.passing) return 0.f;
    if (Showcase) return Yard::lo(.14f, G.duration * .29f);
    // Clamp the measured plant-to-release interval for dump-offs and keep
    // enough flight time for the ball to reach its original simulation cue.
    return G.releaseSeconds();
}
inline Yard::V Landing(const Yard::Drive& G)
{
    Yard::V Result = G.aim;
    if (G.bankIntent) Result.x = 2 * G.wall - Result.x;
    return Result;
}
struct Pass
{
    float rush = 0, side = 0, retreat = 0, roll = 0;
    float depth = 0, cock = 0, extend = 0, finish = 0;
    float sidearm = 0, crowded = 0, release = 0;
};
inline Pass ReadPass(const Yard::Drive& G, bool Showcase)
{
    Pass C;
    const auto& QB = G.m[0];
    Yard::V Lane = G.passing ? (G.aim-G.from).unit() : Yard::V{0,float(G.dir())};
    const Yard::V Right{Lane.y,-Lane.x};
    auto Dot = [](Yard::V A,Yard::V B){return A.x*B.x + A.y*B.y;};
    const Yard::V Rush = G.releaseHit.active() ? G.releaseHit.grip.normal : G.m[G.nearest(QB.p)].p-QB.p;
    C.rush = G.pressuredRelease ? 1.f : 1-Ramp(.9f,3.4f,Rush.length());
    C.side = Dot(Rush.unit(),Right);
    C.crowded = C.rush * Ramp(.05f,.82f,C.side);
    C.retreat = Ramp(.25f,4.8f,-Dot(QB.v,Lane));
    C.roll = Yard::limit(Dot(QB.v,Right)/5.f,-1,1);
    if (G.passing)
    {
        C.release = ReleaseTime(G,Showcase);
        C.depth = Ramp(.43f,1.02f,G.duration);
        C.cock = Ramp(0,.46f*C.release,G.travel);
        C.extend = Ramp(.45f*C.release,C.release,G.travel);
        // Keep the throwing hand moving across the lead shoulder after release.
        C.finish = Ramp(C.release,C.release+Blend(.162f,.222f,C.depth),G.travel);
        // An open throwing side permits a lower slot around interior pressure.
        C.sidearm = C.rush*(1-C.crowded)*(1-.75f*C.depth);
    }
    return C;
}
// Normalized time from contact to a free off-hand. Low catches fold at the
// elbows earlier. An overhead catch has farther to travel before the tuck.
inline float SecureTime(float Height)
{
    return .325f + .043f*Ramp(8,High,Height) - .035f*Ramp(5,19,-Height);
}
struct Gather
{
    float pull, tuck;
};
inline Gather ReadGather(float Age01,float Height)
{
    const float HighBall=Ramp(8,High,Height);
    const float Early=Yard::hi(HighBall,Ramp(5,19,-Height));
    const float Start=Blend(.16f,.0f,Early);
    return {Ramp(Start,Blend(.75f,.61f,Early),Age01),Ramp(.52f,.91f,Age01)};
}
struct Catch
{
    float reach = 0, pressure = 0, lift = 0, height = 0, lateral = 0;
    float missed = 0, challenge = 0;
    int defender = -1;
};
inline Catch ReadCatch(const Yard::Drive& G)
{
    Catch C;
    if (!G.passing || G.receiver<1 || G.receiver>6) return C;
    const Yard::Man& R = G.m[G.receiver];
    const auto Goal = Landing(G);
    const float Left = Yard::hi(0,G.duration-G.travel);
    const Yard::V Error = Goal - (R.p + R.v*Left);
    const int N = G.arcade && G.side && G.airChoice ? G.ctrl+7 : G.nearest(Goal);
    C.defender = N;
    const Yard::V Marker = G.m[N].p + G.m[N].v*Left - Goal;
    C.pressure = 1-Ramp(.68f,2.24f,Marker.length());
    C.challenge = C.pressure * (1-Ramp(.01f,.18f,Left));
    C.reach = 1-Ramp(.030f,.295f,Left);
    C.missed = (!G.side && G.plays) ? 0 : Ramp(1.75f,2.3f,Error.length());
    C.lateral = Yard::limit((Error.x-.21f*Marker.x*C.pressure)*G.dir(),-1,1);
    // Elevation is an authored response to the lane. Bands are drawn from
    // event-aligned mean wrist heights relative to the shoulder midpoint.
    const float Up = Yard::hi(C.pressure*.76f, Ramp(.66f,1.32f,G.duration));
    C.height = G.receiver == 3 ? Low - 9*C.missed : Blend(Mid,High,Up);
    C.lift = Ramp(.66f,1.f,Up)*C.reach;
    return C;
}
}
