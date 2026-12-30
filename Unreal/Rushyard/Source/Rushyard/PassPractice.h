#pragma once
#include <cmath>
#include "ReceiverFilm.h"
#include "Drive.h"
#include "BallMotion.h"
#include "CallSheet.h"
#include "CatchWindows.h"
#include "CatchRead.h"

namespace Yard {
struct PassPractice : BallMotion
{
    enum Pattern { Go, Slant, Out, Dig, Post, Corner, Curl, Drag, Count };
    enum State { Ready, Reading, Flight, Complete, Miss };
    enum PassType { Lob, Touch, Bullet };
    enum Intent { AutoCatch, LayoutCatch };
    // One input starts the delivery immediately. The release edge chooses the
    // trajectory during the same windup, so a bullet never waits for key-up.
    static constexpr float Tap=.13333333f, Hold=.28333333f, Release=20.f/60;
    PassType type=Lob;
    Intent intent=AutoCatch;
    bool charging=false, airborne=false, ended=false;
    float chance=0;
    bool dropped=false,coasting=false;
    // A missed window is still a live forward pass. Only a new dive can
    // attempt a second grab, and only while the ball is above the surface.
    bool loose=false, tipped=false, chasing=false, shortPass=false;
    int hops=0;
    float lastImpact=-1;
    bool rebuildingStride=false;
    CatchRead read{};
    // Search each player's reachable flight, rather than chasing the last
    // receiver target after a tip. Return a time relative to this tick.
    float looseTarget(const Drive& g,const Man& player,float speed,V& aim) const
    {
        float best=1e6f,when=0;
        aim=g.ball;
        for(int i=1;i<=32;++i)
        {
            const float t=i/60.f,z=heightAt(g.travel+t);
            if(z<Turf)break;
            const V point=pointAt(g,g.travel+t);
            const float miss=(point-player.p-player.v*lo(t,.11f)).length();
            const float cost=hi(0,miss-.59f-speed*hi(0,t-.09f))*2+.45f*mag(z-1.14f)+.17f*miss+.16f*t;
            if(cost<best){best=cost;aim=point;when=t;}
        }
        return when;
    }
    void bounce(Drive& g)
    {
        // The glove sweeps have already checked the time before this
        // contact. The pass becomes dead once, independent of later hops.
        if (!airborne || !g.passing || phase!=Flight)return;
        const float incoming=vz-Gravity*(g.travel-originTime);
        const float rest=limit((surface()-g.z)/hi(.01f,-incoming),0.f,1.f/60.f);
        flight(-rest);
        g.ball=g.ball-velocity*rest;
        vz=incoming+Gravity*rest;
        impact(velocity,vz,hops);
        incomplete(g);
        g.z=surface();
        integrateBall(g.ball,g.z,velocity,vz,hops,rest);
    }
    V handTravel(const Drive& g,float wait) const
    {
        if(wait<=0)return {};
        if(!chasing)
        {
            const V pending=contactShift-correction;
            return path(g.clock+wait)-path(g.clock)+pending.unit()*lo(pending.length(),wait*3.6f);
        }
        const auto& wr=g.m[g.receiver];
        const V residual=wr.v*wait;
        if(loose || !read.comeback)return residual;
        const V adjust=read.station-wr.p-residual;
        return residual+adjust.unit()*lo(adjust.length(),.5f*28.f*wait*wait);
    }
    void chase(Drive& g,float dt,V stick,bool physical)
    {
        auto& wr=g.m[g.receiver];
        if(loose)
        {
            catchTime=g.travel+looseTarget(g,wr,7.7f,meet);
            approach=(meet-wr.p).unit();
        }
        if(physical)return;
        const V gap=meet-wr.p;
        const V plantGap=!loose && read.comeback ? read.station-wr.p :
            gap.unit()*hi(0,gap.length()-(intent==LayoutCatch?.75f:.39f));
        wr.v=CatchRead::brake(plantGap,wr.v,left(g),stick,dt);
        wr.p=wr.p+wr.v*dt;
    }
    float originTime=Release, diveStart=0;
    static constexpr float Turf=BallMotion::Radius;
    // Geometry comes first. One roll at contact decides how securely
    // the gloves trap the ball. A higher grade cannot rescue a whiff.
    static float secureChance(Intent method,int hands,float gap=0)
    {
        const float base=method==LayoutCatch?.78f:.89f;
        return limit(base+.0015f*(hands-85)-.48f*hi(0,gap-.10f),.30f,.995f);
    }
    // A tipped spiral is tumbling. Keep the original skill and reach checks
    // on every path, then discount the chance of securing that contact once.
    float gripChance(float clean) const {return tipped?clean*.45f:clean;}
    float launchZ=0, targetZ=0, vz=0, catchTime=0;
    V velocity{}, correction{}, meet{}, approach{}, contactShift{};
    // A nonnegative grid index is used only by the isolated ball machine.
    float jump=0;
    int grid=-1;
    int requestedForm=-1;
    bool highPass=false;
    void requestCatch(const Drive& g,int form,float inputAge=0.f)
    {
        if(phase!=Flight || !airborne || discard || loose || intent!=AutoCatch ||
           tipped || hops || ended || !g.passing || grid>=0 || left(g)+limit(inputAge,0.f,.07f)<.09f || form<0 || form>=RushCatch::Window::Forms)return;
        requestedForm=form;
        planCatch(g);
    }
    float plant=0;
    RushCatch::Window window{};
    float preparation=0, releaseSpeed=0, releaseGrade=0;
    bool landsDown() const {return intent==LayoutCatch;}
    bool downOnCatch() const {return landsDown();}
    int pattern=Go, phase=Ready, attempts=0, catches=0, streak=0;
    int available=0;
    int receiverTrack() const
    {
        if(!airborne || discard || loose || landsDown())return -1;
        return window.index();
    }
    bool jumping() const {return receiverTrack()>=0 && window.variation==RushCatch::Window::Jump;}
    bool striding() const {return receiverTrack()>=0 && window.variation==RushCatch::Window::Stride;}
    float side=1, since=0, error=0, depth=0;
    static constexpr float Line=14.f;
    float scrimmage=Line;

    // Sample the same path for the preview, receiver and lead calculation.
    // Smooth out the break over two yards, including the curl's deceleration.
    int lane=1;
    int script=-1;
    bool splitBack=false,holderPass=false;
    V releasePoint[7]{};
    bool discard=false;
    float motionOffset=0;
    V swingOrigin{};
    float swingStart=0;
    int conceptFor(int player) const
    {
        if(script>=0)return Calls::Cuts[Calls::routeType(script,player,splitBack)].family;
        static constexpr int farSide[]={Dig,Go,Post,Corner,Out,Curl,Slant,Go};
        static constexpr int inside[]={Out,Corner,Go,Post,Drag,Dig,Go,Curl};
        return player==2?farSide[pattern]:player==6?inside[pattern]:pattern;
    }
    // Break back and work across the field in staggered lanes. Use the
    // same continuous path for the catch forecast and actual footwork.
    V extend(V end,int player,float elapsed) const
    {
        if(elapsed<=0)return end;
        const float cycleTime=elapsed*(player==3?1.07f:.86f);
        const float inward=end.x==0?side:(end.x>0?-1.f:1.f);
        const float breakDepth=limit((end.y-scrimmage)*.26f,1.4f,4.f);
        end.x+=inward*(2.85f*(1-std::cos(cycleTime)))+
            side*(player==2?-1.f:1.f)*.72f*std::sin(cycleTime);
        end.y-=breakDepth*(.5f-.5f*std::cos(cycleTime*1.37f));
        return {limit(end.x,-Sideline+.7f,Sideline-.7f),limit(end.y,-EndZone+.6f,FieldLength+EndZone-.8f)};
    }
    V routeFor(int player,float time) const
    {
        if(script>=0)
        {
            V target=Calls::route(script,player,time,side,scrimmage,splitBack);
            if(holderPass && player>=0 && player<7)
            {
                // Release from the actual kicking formation, even after the rush moves it.
                const float u=limit(time/2.6f,0,1);
                target=target+releasePoint[player]*(1-u*u*(3-2*u));
                target.y=limit(target.y,-EndZone+.4f,FieldLength+EndZone-.5f);
            }
            if(player==2)target.x=limit(target.x+motionOffset,-Sideline+.75f,Sideline-.75f);
            const auto cut=Calls::Cuts[Calls::routeType(script,player,splitBack)];
            return extend(target,player,time-cut.delay-.32f-cut.end/7.95f);
        }
        if(player==3)
        {
            // Pause briefly for the handoff, then run a swing into the flat.
            const float t=hi(0,time-swingStart);
            const float s=lo(14.f,7.6f*(t-.32f*(1-std::exp(-t/.32f))));
            return extend(swingOrigin+V{-side*.88f*s,.46f*s},player,t-.32f-14.f/7.6f);
        }
        const int route=conceptFor(player);
        static constexpr float cut[]={40,4,6,10,12,12,11,2};
        static constexpr V after[]={{0,1},{-0.76f,.65f},{1,.04f},{-1,.06f},
            {-.62f,.785f},{.48f,.877f},{-.23f,-.60f},{-.98f,.19f}};
        static constexpr float finish[]={36,29,14,32,36,30,17,25};
        const float s=lo(finish[route],7.95f*(time-.32f*(1-std::exp(-time/.32f))));
        const float turn=s-cut[route];
        const float beyond=turn<-1?0:turn>1?turn:.25f*(turn+1)*(turn+1);
        const float sign=player==2?-side:side;
        const float width=player==2?9.f:player==6?3.15f:7.f;
        return extend({limit(sign*(width+after[route].x*beyond),-Sideline+.65f,Sideline-.65f),
                lo(FieldLength+EndZone-1.f,scrimmage+s-beyond+after[route].y*beyond-(player==6?.85f:0.f))},player,time-.32f-finish[route]/7.95f);
    }
    V path(float time) const {return routeFor(lane,time);}
    void selectTarget(Drive& g,int player)
    {
        lane=g.receiver=player;
        if(player==3 && swingStart<=0){swingOrigin=g.m[3].p;swingStart=g.clock;}
        if(player!=1)rebuildingStride=true;
    }
    void setup(Drive& g,int which,float alignment)
    {
        script=-1;splitBack=holderPass=false;discard=false;motionOffset=0;
        swingStart=0;lane=1;pattern=which; side=alignment; phase=Ready;
        since=error=depth=chance=0;
        hops=0;lastImpact=-1;rebuildingStride=false;resetMotion();loose=tipped=chasing=shortPass=false; originTime=Release; diveStart=0;
        dropped=false; jump=0; grid=-1; requestedForm=-1; highPass=false; window={}; plant=0;read={};
        airborne=charging=ended=false;
        intent=AutoCatch; type=Lob;
        correction=meet=velocity=approach=contactShift={};
        coasting=false;
        preparation=releaseSpeed=releaseGrade=0;
        launchZ=targetZ=vz=catchTime=0;
        g.travel=g.duration=0;
        g.side=0; g.spot=scrimmage; g.goal=lo(FieldLength,scrimmage+Series); g.set();
        g.receiver=1; g.m[g.receiver].p=path(0);
        for(int i=2;i<MaxPlayers;++i) g.m[i].p={-Boards-2,FieldLength+EndZone};
    }
    // A shuffled bag of routes avoids repeated calls within each set.
    void next(Drive& g,int draw,float alignment)
    {
        if (!available) available=(1<<Count)-1;
        int choices=available;
        if (choices & ~(1<<pattern)) choices&=~(1<<pattern);
        int n=0;
        for(int i=0;i<Count;++i) if (choices&(1<<i)) ++n;
        draw%=n;
        for(int i=0;i<Count;++i) if ((choices&(1<<i)) && draw--==0)
        {
            available&=~(1<<i);
            setup(g,i,alignment);
            return;
        }
    }
    void snap(Drive& g)
    {
        phase=Reading; g.phase=Live; ++g.serial;
    }
    static PassType select(float seconds)
    {
        return seconds+.00001f>=Hold ? Bullet : seconds+.00001f>=Tap ? Touch : Lob;
    }
    void fire(Drive& g)
    {
        if (phase!=Reading) return;
        requestedForm=-1; highPass=false;
        charging=true;
        g.from=g.m[0].p;
        g.aim=path(g.clock+Release+.5f);
        g.duration=Release+.5f; g.travel=0;
        g.passing=true; phase=Flight; ++attempts;
    }
    void button(const Drive& g,bool held)
    {
        if (!charging) return;
        type=select(g.travel);
        if (!held || type==Bullet) charging=false;
    }
    // Aim at a reachable point in front of the pads. On vertical routes
    // the receiver opens one shoulder to the incoming ball.
    V target(V origin,float time) const
    {
        const V hip=path(time);
        const V coming=(origin-hip).unit();
        const V stride=path(time+.02f)-path(time-.02f);
        if (stride.length()<.01f) return hip+coming*.49f;
        const V run=stride.unit(), across{run.y,-run.x};
        const float face=run.x*coming.x+run.y*coming.y;
        const float sideDot=across.x*coming.x+across.y*coming.y;
        // On a vertical route keep the incoming lane outside the near
        // shoulder. A crossing receiver can run through the window.
        const V shoulder=across*(sideDot<0?-1.f:1.f);
        const float open=limit((face+.35f)/.75f,0,1);
        const V placement=(shoulder*(1-open)+coming*open+run*.26f).unit();
        return hip+placement*.51f;
    }
    float seconds(float range) const
    {
        // Even a tap is a compact toss to a nearby teammate. Let the
        // difference between the three arcs grow downfield.
        const float deep=limit((range-7.f)/12.f,0,1);
        const float speed=type==Bullet ? 24.f : type==Touch ? 21.f-1.5f*deep : 18.f-3.f*deep;
        return limit(range/(speed*(.80f+.00225f*releaseGrade)),.23f,3.25f);
    }
    // The passing grade sets usable air yards. Imbalanced releases lose
    // some carry even for quarterbacks with good moving accuracy.
    float carryLimit() const
    {
        return YardMetres*(51.f+17.f*limit((releaseGrade-50.f)/50.f,0,1)
            -5.f*limit(releaseSpeed/6.6f,0,1));
    }
    void deepPlacement(V hand,V& aim,float& secondsInAir,float across,float along) const
    {
        const V delta=aim-hand;
        const float distance=delta.length(), cap=carryLimit();
        const float stretch=limit((distance-23*YardMetres)/(cap-23*YardMetres),0,1);
        if(stretch<=0)return;
        const float scatter=stretch*stretch*(2.f+.043f*(100-releaseGrade)+.21f*releaseSpeed);
        const V line=delta.unit();
        V offset=line*(lo(distance,cap)+along*scatter*1.35f)+V{line.y,-line.x}*(across*scatter);
        const float actual=lo(offset.length(),cap);
        aim=hand+offset.unit()*actual;
        secondsInAir=std::ceil(60.f*hi(seconds(actual),actual/24.f))/60.f;
    }
    void launch(Drive& g,V hand,float height,float across=0,float along=0)
    {
        if (airborne || phase!=Flight) return;
        airborne=true; charging=false;
        g.from=g.ball=hand;
        g.z=launchZ=height;
        releaseSpeed=g.m[0].v.length();
        releaseGrade=g.ability(0).throwGrade(releaseSpeed);
        float t=.6f;
        for(int i=0;i<12;++i) t=seconds((target(hand,g.clock+t)-hand).length());
        // Align the intended meeting with a physics tick. The receiver
        // may choose a different interception time after the ball leaves.
        t=std::ceil(t*60)/60.f;
        g.aim=target(hand,g.clock+t);
        const float depthFactor=limit(((g.aim-hand).length()-9.f)/16.f,0,1);
        targetZ=type==Bullet?1.41f:type==Touch?1.48f+.10f*depthFactor:1.54f+.21f*depthFactor;
        // A deeper loft can lead a receiver above his pads. Stay flat on
        // short throws. The catch read cannot change this after release.
        if(type==Lob)targetZ+=.36f*depthFactor;
        if(highPass)targetZ=limit(targetZ+.48f,1.92f,2.18f);
        // Calculate drift exactly once, before release. No midair homing.
        const float drift=limit(releaseSpeed/6.6f,0,1)*(100-releaseGrade)*.021f;
        g.aim=g.aim+g.m[0].v.unit()*(drift*limit((g.aim-hand).length()/18.f,.22f,1.f));
        if(grid<0 && !discard)deepPlacement(hand,g.aim,t,across,along);
        if (grid>=0)
        {
            // Diagnostic ball machine. The origin is on the same side as
            // the requested reach so the pass cannot cross the torso first.
            intent=AutoCatch;
            t=.65f;
            const float angle=(grid/RushCatch::Window::Forms%RushCatch::Window::Sectors)*.7853981634f;
            V direction{std::sin(angle),std::cos(angle)};
            targetZ=RushCatch::Window::ReviewHeight[grid%RushCatch::Window::Forms];
            g.aim=path(g.clock+t)+direction*.5f;
            g.from=g.ball=hand=g.aim+direction*13.f;
        }
        if(discard)
        {
            // Give the throw a real trajectory over the nearest boundary.
            // Glove and pad contact stay live until the ball crosses it.
            g.aim={hand.x<0 ? -Sideline-5.f:Sideline+5.f,hi(g.spot+1.f,hand.y+6.f)};
            targetZ=3.5f;
            t=hi(.34f,(g.aim-hand).length()/25.f);
        }
        velocity=(g.aim-hand)*(1.f/t);
        vz=(targetZ-height)/t+.5f*Gravity*t;
        pointAxis(velocity,vz);
        spinRate=limit(velocity.length()*94.f,1260.f,2520.f);
        g.duration=Release+t;
        catchTime=g.duration;
        meet=g.aim;
        if(!discard)planCatch(g);
        else {preparation=.25f;chasing=false;}
    }
    float heightAt(float clock) const
    {
        const float t=clock-originTime;
        return launchZ+t*(vz-.5f*Gravity*t);
    }
    V pointAt(const Drive& g,float clock) const { return g.from+velocity*(clock-originTime); }
    V landingPoint(const Drive& g) const
    {
        const float drop=hi(0,launchZ-Turf);
        return g.from+velocity*((vz+std::sqrt(vz*vz+2*Gravity*drop))/Gravity);
    }
    void planCatch(const Drive& g)
    {
        read={};
        // Decide where to intercept the fixed trajectory, including early high points.
        jump=0;
        contactShift={};
        preparation=limit(g.duration-g.travel,.001f,.58f);
        const float vertical=g.ability(g.receiver).vertical();
        const V incoming=(g.from-g.aim).unit();
        const float end=g.clock+g.duration-g.travel;
        const V stride=(path(end+.05f)-path(end-.05f)) * 10.f;
        const V run=stride.unit();
        // Work backwards along the immutable flight. A high-point
        // request cannot make a receiver teleport back down his route.
        int best=0;
        V shift{};
        float quality=100;
        const int early=grid<0 && intent==AutoCatch && type==Lob && targetZ>1.75f?4:0;
        for(int tick=0;tick<=early;++tick)
        {
            const float t=g.duration-tick/60.f;
            const float room=t-g.travel;
            const float z=heightAt(t);
            if (tick && (room<.26f || z<=targetZ || z>1.96f+.37f*vertical)) break;
            const V reach=pointAt(g,t)-path(g.clock+room);
            const float high=limit((z-1.73f)/.52f,0,1);
            // A high layout uses more vertical reach, so take a longer
            // last step under the pass before leaving the ground.
            const float expect=intent==LayoutCatch?.62f-.16f*high:.50f-.20f*high;
            const V move=reach-reach.unit()*expect;
            const float budget=lo(.63f,hi(.0f,room-.09f)*1.20f);
            if (tick && (move.length()>budget || reach.length()<.32f ||
                reach.x*incoming.x+reach.y*incoming.y<-.06f)) continue;
            const float goal=early?lo(targetZ+.19f,1.89f+.28f*vertical):targetZ;
            const float cost=mag(goal-z)+move.length()*.14f;
            if (cost<quality)
            {
                quality=cost; best=tick;
                shift=move.unit()*lo(move.length(),budget);
            }
        }
        catchTime=g.duration-best/60.f;
        meet=pointAt(g,catchTime);
        preparation=limit(catchTime-g.travel,.001f,.58f);
        contactShift=shift;
        const float z=heightAt(catchTime);
        const V station=path(g.clock+catchTime-g.travel);
        if(grid<0 && intent!=LayoutCatch)
        {
            read=CatchRead::read(g,meet,run,incoming,station+shift,catchTime-g.travel,z);
            // Stop in time to come back to an underthrow. Put the hands
            // in front of the pads, even after the stride reverses.
            if(read.comeback)
            {
                read.station=meet-incoming*.48f;
                read.station.x=limit(read.station.x,-Sideline+.33f,Sideline-.33f);
                shortPass=chasing=true;
            }
            shift=read.station-station;
        }
        const V nominal=meet-station-shift;
        window=RushCatch::Window::solve(run,nominal,z,stride.length(),preparation,plant,side,grid>=0?grid%3:requestedForm);
        if(intent==AutoCatch && window.variation==RushCatch::Window::Jump)
        {
            // Bound the ascent by vertical rating and actual time to plant.
            const float rise=lo(.39f*vertical,4.905f*(preparation-.06f)*(preparation-.06f));
            jump=limit((z-1.82f)*.87f,0,rise);
        }
        const V offset=nominal.unit()*(nominal.length()+window.pocket);
        if (intent!=LayoutCatch && preparation>.23f) contactShift=shift+nominal-offset;
        approach=offset.unit();
    }
    void choose(const Drive& g,Intent next)
    {
        if (phase!=Flight || intent==next) return;
        if (next==LayoutCatch && airborne)
        {
            if(g.z<=surface() || (loose && (g.ball-g.m[g.receiver].p).length()>2.6f)) return;
            if(loose || left(g)<.065f)
            {
                // Find a point still in reach along the existing flight.
                // Commit to one launch direction. Never steer the football.
                float best=1e6f, when=g.travel;
                for(int i=1;i<=16;++i)
                {
                    const float t=g.travel+i/60.f, z=heightAt(t);
                    if(z<=Turf)break;
                    const V offset=pointAt(g,t)-(chasing?g.m[g.receiver].p+g.m[g.receiver].v*(i/60.f):path(g.clock+i/60.f)+correction);
                    const float cost=mag(offset.length()-.77f)+.42f*mag(z-1.f)+.035f*i;
                    if(cost<best){best=cost;when=t;}
                }
                catchTime=when;
                meet=pointAt(g,when);
                preparation=hi(.001f,when-g.travel);
                const V offset=meet-(chasing?g.m[g.receiver].p+g.m[g.receiver].v*preparation:path(g.clock+preparation)+correction);
                approach=offset.unit();
                const V adjust=offset-approach*.74f;
                contactShift=correction+adjust.unit()*lo(adjust.length(),preparation*3.6f);
                jump=0;
                window=RushCatch::Window::solve(g.m[g.receiver].v.unit(),offset,heightAt(when),
                    g.m[g.receiver].v.length(),preparation,plant,side,-1);
                intent=LayoutCatch;loose=false;diveStart=g.travel;
                return;
            }
        }
        else if(loose || (airborne && (left(g)<.065f || (intent==LayoutCatch && left(g)<.24f)))) return;
        intent=next;
        if (airborne) planCatch(g);
    }
    // Rebase only on real contact with a glove. Preserve the route clock.
    void deflect(Drive& g,V speed,float lift,bool swat)
    {
        discard=false; loose=chasing=true; tipped=swat || tipped; dropped=!swat;read={}; shortPass=false;
        deflection(velocity,speed,lift);
        lastImpact=originTime=g.travel;g.from=g.ball;launchZ=g.z;velocity=speed;vz=lift;
        g.duration=g.travel+(lift+std::sqrt(lift*lift+2*Gravity*hi(0,g.z-Turf)))/Gravity;
        g.aim=pointAt(g,g.duration);
        intent=AutoCatch;jump=0;
        catchTime=g.travel;meet=g.ball;contactShift=correction;
    }
    // Glancing contact with a moving player in field coordinates.
    bool carom(Drive& g,V n,float nz,V player)
    {
        if(g.travel-lastImpact<.105f || g.z<=surface() || !g.passing)return false;
        const V relative=velocity-player;
        const float down=vz-Gravity*(g.travel-originTime);
        const float closing=-(relative.x*n.x+relative.y*n.y+down*nz);
        if(closing<.48f)return false;
        V outgoing=player+relative*.69f+n*(1.13f*closing);
        const float lift=limit(.69f*down+1.13f*closing*nz,-6.f,5.f);
        deflect(g,outgoing,lift,true);
        return true;
    }
    void secure(Drive& g)
    {
        // Keep the running stride through a leading catch. Gather on an
        // underthrow and keep the landing speed on a high ball.
        if(intent==AutoCatch)
        {
            auto& wr=g.m[g.receiver];
            if(jumping())wr.v=wr.v*.86f;
            else if(!striding())wr.v=wr.v*(.88f-.26f*read.trailing);
        }
        g.passing=false; dropped=loose=false;
        ++catches; ++streak; phase=Complete; g.carrier=g.ctrl=g.receiver; g.committed=true;
        depth=g.m[g.receiver].p.y-scrimmage;
    }
    void incomplete(Drive& g)
    {
        phase=Miss;streak=0;g.phase=Dead;g.call=Incomplete;g.passing=false;
        g.z=Turf;since=0;ended=true;airborne=loose=chasing=false;
    }
    float left(const Drive& g) const { return catchTime-g.travel; }
    void step(Drive& g,float dt,V stick={},bool physical=false)
    {
        if (phase==Ready) return;
        g.clock+=dt;
        auto& wr=g.m[g.receiver];
        if (phase>=Complete)
        {
            since+=dt; g.after=since;
            if (phase==Complete) g.ball=wr.p;
            else
            {
                if(!physical){wr.v=wr.v*hi(0,1-dt*5); wr.p=wr.p+wr.v*dt;}
                if(hops || coasting)
                {
                    g.travel+=dt;
                    integrateBall(g.ball,g.z,velocity,vz,hops,dt);
                }
                else if (g.z>.11f)
                {
                    g.travel+=dt;
                    if (dropped)
                    {
                        // The failed trap kills the spiral and sheds speed.
                        g.ball=meet+velocity*(.13f*since);
                        g.z=hi(.11f,heightAt(catchTime)-.65f*since-.5f*Gravity*since*since);
                    }
                    else { g.ball=pointAt(g,g.travel); g.z=hi(.11f,heightAt(g.travel)); }
                }
            }
            return;
        }
        if(physical)rebuildingStride=true;
        V nextPoint=path(g.clock);
        if (phase==Flight)
        {
            g.travel+=dt;
            if (airborne)
            {
                g.ball=pointAt(g,g.travel); g.z=heightAt(g.travel);
                // A clean spiral follows its tangent. Deflected balls
                // tumble about the original orientation until contact.
                if(!tipped && lastImpact<0)pointAxis(velocity,vz-Gravity*(g.travel-originTime));
                flight(dt);
                if((discard && mag(g.ball.x)>=Sideline) || mag(g.ball.x)>Sideline+.5f ||
                    g.ball.y>FieldLength+EndZone || g.ball.y<-EndZone)
                {
                    const float Z=hi(g.z,surface());
                    vz-=Gravity*(g.travel-originTime);
                    coasting=true;
                    incomplete(g);
                    g.z=Z;
                    return;
                }
                if(!discard && grid<0 && !chasing && intent!=LayoutCatch && left(g)>.06f)
                {
                    const V miss=meet-path(g.clock+left(g));
                    if(wr.v.length()>1.f && Drive::dot(miss,wr.v.unit())<-.84f)
                    {
                        shortPass=chasing=read.comeback=true;
                        approach=(g.from-meet).unit();
                        read.station=meet-approach*.48f;
                        read.station.x=limit(read.station.x,-Sideline+.33f,Sideline-.33f);
                    }
                }
                if(chasing || loose) {chase(g,dt,stick,physical);return;}
                // Normal route following supplies most of the movement.
                // Input shades the path, with a limited change per step.
                const float u=limit(1-left(g)/preparation,0,1);
                const V aim=contactShift*(u*u*(3-2*u))+stick*.145f;
                const V change=aim-correction;
                correction=correction+change.unit()*lo(change.length(),dt*3.6f);
                nextPoint=nextPoint+correction;
            }
        }
        if(!physical)
        {
            // A runner who shakes off contact has to close the gap back to
            // the route on foot. Never warp to the original catch spot.
            const V delta=nextPoint-wr.p;
            if(rebuildingStride)
            {
                // Rejoin a displaced route by accelerating out of the plant.
                // Holding the old 12 m/s catch-up rate made the steps slide.
                const V tangent=(path(g.clock+.08f)-path(g.clock))*(1.f/.08f);
                const V wish=tangent+delta*3.5f;
                const V target=wish.unit()*lo(8.4f,wish.length());
                const V change=target-wr.v;
                wr.v=wr.v+change.unit()*lo(change.length(),23.f*dt);
                wr.p=wr.p+wr.v*dt;
                if((nextPoint-wr.p).length()<.07f && change.length()<.6f)rebuildingStride=false;
            }
            else
            {
                wr.v=delta.unit()*lo(delta.length()/dt,12.f);
                wr.p=delta.length()<=12.f*dt?nextPoint:wr.p+wr.v*dt;
            }
        }
        if (!airborne) g.ball=g.m[0].p;
    }
    bool due(const Drive& g) const { return phase==Flight && airborne && !loose && left(g)<.0001f; }
    // Distances to the two solved glove centres, in metres. No award for
    // being close to the receiver's hips. A whiff continues to the ground.
    void resolve(Drive& g,float a,float b,float roll,bool live=false)
    {
        if (!due(g)) return;
        auto& wr=g.m[g.receiver];
        error=lo(a,b); depth=wr.p.y-scrimmage;
        const float tolerance=.135f;
        // A clean single glove may secure an extended pass. A second
        // near glove improves security. A miss still needs real contact.
        const bool oneHand=hi(a,b)>.165f;
        const bool reachable=error<=(oneHand?.105f:tolerance) && mag(wr.p.x)<=Sideline;
        const auto& skill=g.ability(g.receiver);
        const float crowd=read.pressure*(.052f+.0015f*(100-skill.secure));
        chance=reachable?gripChance(limit(secureChance(intent,skill.hands,error)-crowd-(oneHand?.105f:0.f),.03f,.995f)):0.f;
        dropped=reachable && roll>=chance;
        if (reachable && !dropped)
        {
            secure(g);
        }
        else if(live)
        {
            if (dropped)
            {
                const V normal=(g.ball-g.m[g.receiver].p).unit();
                const V axis{velocity.y,-velocity.x};
                const float sideSign=Drive::dot(normal,axis)<0?-1.f:1.f;
                deflect(g,velocity*.24f+g.m[g.receiver].v*.29f+axis*(.14f*sideSign),
                    limit(.20f*mag(vz-Gravity*(g.travel-originTime))+.6f,.6f,2.8f),false);
            }
            else loose=chasing=true;
        }
        else { g.passing=false; phase=Miss; streak=0; g.phase=Dead; g.call=Incomplete; }
    }
};
}
