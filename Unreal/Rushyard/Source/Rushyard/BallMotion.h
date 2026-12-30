#pragma once
#include "Drive.h"
#include "Perimeter.h"

namespace Yard
{
// Horizontal components use field coordinates, vertical distances use metres.
// Angles are in degrees in the same convention as the ball mesh in Unreal.
// A visual dead pass and a live fumble deliberately use the same dynamics.
struct BallMotion
{
    // Mesh extents in Data/ball.bin after the .805 game scale.
    static constexpr float Radius=.0885f, Nose=.1562f;
    static constexpr float Rad=.01745329252f, Gravity=9.81f;
    float tumble=0, yaw=0, spiral=0;
    float rollRate=0, yawRate=0, spinRate=0;
    bool rolling=false;

    float surface() const
    {
        // Support function for a prolate spheroid. A vertical ball contacts
        // the turf with its centre higher than one lying across the grass.
        const float s=__builtin_sinf(tumble*Rad);
        return s==0 ? Radius : __builtin_sqrtf(Radius*Radius+(Nose*Nose-Radius*Radius)*s*s);
    }
    void resetMotion(){*this={};}
    void pointAxis(V v,float vertical)
    {
        yaw=__builtin_atan2f(v.x,v.y)/Rad;
        tumble=__builtin_atan2f(vertical,v.length())/Rad;
    }
    void flight(float dt)
    {
        tumble+=rollRate*dt;
        spiral+=spinRate*dt;
        yaw+=yawRate*dt;
    }
    void deflection(V incoming,V outgoing,float lift)
    {
        // Glancing contact imparts pitch and precession, without jumping
        // instantly to face the new trajectory.
        const float twist=incoming.y*outgoing.x-incoming.x*outgoing.y;
        rollRate=limit(95.f*outgoing.length()+70.f*mag(lift),185.f,870.f);
        spinRate*=.48f;
        yawRate=limit(twist*2.6f,-195.f,195.f);
    }
    void strip(V v,float side)
    {
        resetMotion();
        pointAxis(v,0);
        tumble=side*24;
        yaw+=side*16;
        rollRate=-480-22*lo(8.f,v.length());
        yawRate=110*side;
        spinRate=-310*side;
    }
    void impact(V& v,float& up,int& count)
    {
        ++count;
        const float speed=v.length(), fall=hi(0,-up);
        const float s=__builtin_sinf(tumble*Rad), c=__builtin_cosf(tumble*Rad);
        const float nose=mag(s);
        const V axis{__builtin_sinf(yaw*Rad),__builtin_cosf(yaw*Rad)};
        const V across{axis.y,-axis.x};
        // Lever arm from centre to the eccentric turf contact, projected
        // onto the plane. A transverse slip reverses with the spiral.
        const float lever=-(Nose*Nose-Radius*Radius)*s*c/surface();
        const float axial=Drive::dot(v,axis), lateral=Drive::dot(v,across);
        const float slip=lateral-spinRate*Rad*Radius*c;
        const float turn=limit(rollRate*Rad*Radius,-2.4f,2.4f);
        const float friction=lo(.42f*fall+.16f*speed,mag(slip)*.31f);
        const float bias=lever/Radius;
        const float stiffness=limit(.51f+.12f*nose-.004f*fall,.36f,.61f);
        const float hop=fall*stiffness+mag(axial)*nose*(count==1?.16f:.055f);
        const float kick=limit(.19f*fall*bias,-1.75f,1.75f);
        v=axis*(axial*(.79f-.28f*nose)+kick-.13f*turn)
           +across*(lateral*.87f-(slip<0?-friction:friction)+.09f*fall*nose*__builtin_sinf(spiral*Rad));
        up=lo(6.f,hop);
        // Rotation can redirect energy but cannot accelerate the ball on
        // successive rebounds, even under fast spiral or low-incidence hits.
        const float budget=.85f-.12f*nose;
        const float ratio=budget*budget*(fall*fall+speed*speed)/hi(.00001f,up*up+Drive::dot(v,v));
        if(ratio<1)
        {
            const float scale=__builtin_sqrtf(ratio);
            v=v*scale;up*=scale;
        }
        rollRate=limit(rollRate*.51f+fall*bias*61-axial*(17+22*nose),-1080.f,1080.f);
        yawRate=limit(yawRate*.55f+slip*bias*31+kick*28,-230.f,230.f);
        spinRate=spinRate*.51f+slip*62;
        rolling=up<.57f;
        if(rolling)up=0;
    }
    void rollOnTurf(V& v,float dt)
    {
        // Smoothly flatten the long axis. Friction drains lateral slip
        // while laces continue rotating with the remaining roll distance.
        const float flat=180.f*__builtin_roundf(tumble/180.f);
        rollRate+=(-190*(tumble-flat)-22*rollRate)*dt;
        yawRate*=hi(0,1-5*dt);
        const V across{__builtin_cosf(yaw*Rad),-__builtin_sinf(yaw*Rad)};
        const float speed=v.length();
        const float drag=2.4f+1.8f*speed;
        v=v*hi(0,1-drag*dt/hi(.0001f,speed));
        spinRate+=(Drive::dot(v,across)/(Radius*Rad)-spinRate)*lo(1,dt*12);
        flight(dt);
        if(v.length()<.02f && mag(rollRate)<2 && mag(tumble-flat)<.25f && mag(spinRate)<2 && mag(yawRate)<2)
        {
            tumble=flat;
            rollRate=yawRate=spinRate=0;
            v={};
        }
    }
    void integrateBall(V& pos,float& height,V& v,float& up,int& count,float seconds)
    {
        // Substeps bound tip travel even when a frame is late. Resolve
        // at the crossing, then integrate the rest of that substep once.
        while(seconds>0)
        {
            const float dt=lo(seconds,1.f/120.f);
            seconds-=dt;
            const V start=pos;
            const float z0=height;
            auto bounds=[&](){
                const V incoming=v;
                if(Arena.resolve(start,z0,pos,height,v,up,Radius))
                {
                    deflection(incoming,v,up);
                    if(up>.12f)rolling=false;
                }
            };
            if(rolling)
            {
                rollOnTurf(v,dt);
                pos=pos+v*dt;
                height=surface();
                bounds();
                continue;
            }
            const float gap=hi(0,height-surface());
            flight(dt);
            float next=height+dt*(up-.5f*Gravity*dt);
            const float after=next-surface();
            if(after<=0 && up<Gravity*dt)
            {
                const float rest=dt*limit(-after/hi(.000001f,gap-after),0,1);
                const float before=dt-rest;
                flight(-rest);
                pos=pos+v*before;
                up-=Gravity*before;
                impact(v,up,count);
                height=surface();
                if(rolling)rollOnTurf(v,rest);
                else flight(rest);
                height=hi(surface(),height+rest*(up-.5f*Gravity*rest));
                if(!rolling)up-=Gravity*rest;
                pos=pos+v*rest;
            }
            else
            {
                pos=pos+v*dt;
                up-=Gravity*dt;
                height=hi(surface(),next);
            }
            bounds();
        }
    }
};
}
