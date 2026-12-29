#pragma once
#include "BallGesture.h"
#include "BallMotion.h"

namespace Yard::Emotion
{
// A dead-ball prop, isolated from possession, scoring and catch detection.
// The next reaction sequence discards the entire flight, including its spin.
struct CelebrationBall
{
    BallMotion physics{};
    V position{},velocity{};
    float height=0,up=0;
    int hops=0;
    bool released=false,sampled=false;

    bool step(BallAct action,float t,V grip,float z,float pitch,float yaw,float roll,float dt)
    {
        if(released)
        {
            if(dt>0)physics.integrateBall(position,height,velocity,up,hops,dt);
            return true;
        }
        if(sampled && dt>0)
        {
            const float mix=limit(dt*17.f,0.f,1.f);
            velocity=velocity*(1-mix)+(grip-position)*(mix/dt);
            up+=(limit((z-height)/dt,-10.f,8.f)-up)*mix;
        }
        sampled=true;
        position=grip;
        physics.tumble=pitch;physics.yaw=yaw;physics.spiral=roll;
        height=hi(z,physics.surface());
        if(releaseAt(action)>1 || t<releaseAt(action))return false;

        released=true;
        const float cap=action==BallAct::Drop?1.25f:2.8f;
        if(velocity.length()>cap)velocity=velocity.unit()*cap;
        if(action==BallAct::Spike)
        {
            up=limit(up-4.7f,-8.f,-5.5f);
            physics.rollRate=-570;physics.spinRate=180;
        }
        else if(action==BallAct::Toss)
        {
            up=limit(up+2.45f,3.6f,5.3f);
            physics.rollRate=310;physics.spinRate=240;
        }
        else
        {
            up=limit(up,-.85f,.12f);
            physics.rollRate=-113;physics.spinRate=48;
        }
        physics.yawRate=37;
        return true;
    }
};
}
