#pragma once
#include <cmath>

namespace Yard::Emotion
{
// Local space. Arms are absolute rotations mixed into locomotion. All
// remaining channels are additive. Index 1 is the right (carrying) side.
struct Arm {float lift=0,spread=0,elbow=0,inward=0,weight=0;};
struct Leg {float thigh=0,shin=0,toe=0,out=0;};
struct Pose
{
    Arm arm[2]{};
    Leg leg[2]{};
    float lean=0,twist=0,roll=0,headYaw=0,headPitch=0;
    float height=0,side=0,forward=0;
};
struct Context
{
    float t=0,stride=0,speed=0,energy=1,turn=0,look=0,sign=1;
    int role=0,count=1;
    bool ball=false;
};
}
