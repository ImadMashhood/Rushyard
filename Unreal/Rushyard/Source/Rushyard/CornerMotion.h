#pragma once
#include "Cornerback.h"
namespace Yard
{
// Pads, weight transfer and arm carriage layered over the actual stride.
// Contact IK supplies the final glove targets. Never steer the pass to a pose.
struct CornerMotion
{
    struct Key { float load,pitch,yaw,bank,knee,fold,shoulder,width,elbow,weight; };
    static constexpr Key keys[]={
        {10,-18,  7, 0, 8,12, 13,14, 63,.86f}, // square
        { 8,-11,  5, 0, 7, 9, 13, 7, 81,.44f}, // backpedal
        {12,-14, 13, 8,11,16, 24,27, 67,.53f}, // lateral shuffle
        { 5,-12,-39,12,17,14, 31,24, 62,.40f}, // flip hips
        { 0,-16,-22, 2, 0, 0, 13, 6, 69,.09f}, // trail
        {13,-22, 28,13,17,21, 27,37, 48,.53f}, // brake
        { 3,-20,  6, 6, 9, 9, 19,11, 68,.19f}, // drive
        { 0,  3,  0, 0,33,30,134,10, 30,.91f}, // high catch
        {16,-29,  0, 2,19,21, 22,13, 44,.82f}, // low basket
        { 4, -7,  0, 0, 8,12, 79, 9, 23,.78f}, // hand catch
        { 2, -9, 18,11,16,23,109,19, 20,.92f}, // left tip
        { 2, -9, 18,11,16,23,109,19, 20,.92f}, // right tip
        { 7,-15,-12, 3,15,16, 18,15, 85,.36f}, // absorb
        { 0,-14,  7, 4, 3, 2, 10, 8, 87,.14f}, // turn upfield
        { 1,-18,  3, 3, 3, 3,  6, 9, 68,.10f}, // close
        {12,-29,  8, 6,13,16, 89,20, 36,.87f}  // two-hand stop
    };
    Key pose{};
    float side=1,load=0;
    void tick(const Cornerback& c,float dt)
    {
        auto target=keys[c.action];
        float s=c.action==Cornerback::Shuffle || c.action==Cornerback::Plant ?
            (c.face.x<0?-1.f:1.f):float(c.hand);
        if(c.action==Cornerback::Recover)
        {
            const float settle=limit(1-c.hold/.24f,0,1);
            target.load*=settle;target.bank*=settle;
            target.weight*=settle;target.knee*=settle;target.fold*=settle;
        }
        if(c.action==Cornerback::Wrap)
            target.weight*=limit(1-(c.hold-.14f)/.32f,0,1);
        const float w=c.action==Cornerback::Stance ? 1.f : limit(dt*(c.playingBall()?23:14),0,1);
        auto blend=[&](float& a,float b){a+=(b-a)*w;};
        blend(side,s);blend(pose.load,target.load);blend(pose.pitch,target.pitch);
        blend(pose.yaw,target.yaw);blend(pose.bank,target.bank);
        blend(pose.knee,target.knee);blend(pose.fold,target.fold);
        blend(pose.shoulder,target.shoulder);blend(pose.width,target.width);
        blend(pose.elbow,target.elbow);blend(pose.weight,target.weight);
        blend(load,c.action==Cornerback::Plant?1.f:0.f);
    }
};
static_assert(sizeof(CornerMotion::keys)/sizeof(CornerMotion::Key)==Cornerback::Wrap+1);
}
