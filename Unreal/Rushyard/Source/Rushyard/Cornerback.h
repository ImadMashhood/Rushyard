#pragma once
#include <cmath>
#include "PassPractice.h"

namespace Yard
{
// One coverage assignment for the throwing drill. The defender sees a
// delayed sample of the receiver and the football only after its release.
struct Cornerback
{
    static constexpr int Slot=8;
    enum Result { Open, Breakup, Interception };
    enum Phase { Stance, Pedal, Shuffle, OpenHip, Trail, Plant, DriveOnBall,
                 HighPoint, Basket, Pluck, SwatLeft, SwatRight, Recover, Return, Chase, Wrap };
    struct Read { V p,v; };
    Read history[16]{};
    int slot=Slot, mark=1;
    int playIntent=0; // -1 bat away, 0 read naturally, +1 attempt a two-hand pick
    bool zone=false;
    int tick=0, shade=0,hand=1;
    Phase action=Stance;
    Result result=Open;
    float age=0, hold=0, wave=0, leap=0, air=0, meetZ=0, until=0;
    float burst=0, contactReach=0;
    V meet{},face{},oldBall{},oldHands[2]{};
    float oldZ=0, oldHandZ[2]{};
    bool active=false,readBall=false,two=false,tracking=false;
    bool stolen() const {return result==Interception;}
    bool stopped() const {return stolen() || result==Breakup;}
    bool playingBall() const {return active && readBall && result==Open && wave>0;}
    void reset(Drive& g,int mode,int who=Slot)
    {
        *this={};slot=who;zone=who!=Slot;
        if (!mode) return;
        active=true; shade=mode;
        Man &cb=g.m[slot];
        for(int j=0;j<10;++j)
            if((slot==Slot || j!=g.m[Slot].id) && ((slot!=Slot && cb.id==g.m[Slot].id) || g.skill[1][j].cover>g.ability(slot).cover)) cb.id=j;
        const auto& wr=g.m[1];
        const float side=wr.p.x<0?-1.f:1.f;
        cb.p=wr.p+V{side*(mode==1?-.78f:mode==2?.93f:-.32f),mode==3?4.6f:mode==2?1.75f:2.65f};
        if(slot!=Slot) cb.p={side*1.7f,g.spot+8.f};
        cb.v={};
        for(auto& r:history) r={wr.p,{}};
        face=(wr.p-cb.p).unit();
        hand=int(side);
    }
    void pose(Phase next,float dt)
    {
        hold=next==action ? hold+dt : 0;
        action=next;
    }
    float speedFor(const Drive& g) const
    {
        return 7.9f+.025f*(g.ability(slot).cover-70)+1.4f*(g.pace[1][g.m[slot].id]-1);
    }
    void advance(Drive& g,PassPractice& p,float dt,const V* manual=nullptr,bool skillMoving=false)
    {
        if(!active || p.phase==PassPractice::Ready) return;
        auto& cb=g.m[slot];auto& wr=g.m[mark];
        const auto& skill=g.ability(slot);
        const float speed=speedFor(g);
        history[tick%16]={wr.p,wr.v};
        // Difficulty knob. A better coverage grade reduces the read delay.
        const int delay=int(limit(10-(skill.cover-70)*.13f,5,12));
        const auto read=history[(tick+16-delay)%16];
        ++tick;
        
        auto move=[&](V wanted,float acceleration)
        {
            // Continue tracking the pass during a user move, without integrating twice.
            if(skillMoving)return;
            if(manual) wanted=*manual*speed;
            V change=wanted-cb.v;
            cb.v=cb.v+change.unit()*lo(change.length(),acceleration*dt);
            cb.p=cb.p+cb.v*dt;
            cb.p.x=limit(cb.p.x,-Sideline+.23f,Sideline-.23f);
            cb.p.y=limit(cb.p.y,-BackLine,FieldLength+BackLine);
        };
        if(g.passing && p.airborne && p.loose && g.z>PassPractice::Turf)
        {
            // After a swat, re-arm only after the ball separates from the glove.
            if(result==Breakup && (age+=dt)>.11f) { result=Open;tracking=false; }
            const float wait=p.looseTarget(g,cb,speed,meet);
            until=g.travel+wait;meetZ=p.heightAt(until);
            const V delta=meet-cb.p;
            const float span=delta.length();
            if(span>lo(4.f,1.65f+wait*speed))
            {
                wave=leap=0;two=readBall=false;
                move({},18);pose(Recover,dt);return;
            }
            const V line=delta.unit();
            move(line*limit((span-.43f)/hi(.06f,wait),0,speed+.4f),32);
            if(span>.1f)face=line;
            two=readBall=true;
            wave=limit((.34f-wait)/.23f,0,1)*limit((2.95f-span)/1.95f,0,1);
            leap=limit((meetZ-1.77f)*.88f,0,.44f*skill.vertical())*wave;
            pose(wave<.1f?DriveOnBall:meetZ>1.72f?HighPoint:meetZ<1.15f?Basket:Pluck,dt);
            return;
        }
        if(result!=Open)
        {
            age+=dt;
            wave=contactReach*hi(0,1-age/(stolen()?.34f:.21f));
            leap=hi(0,air-4.905f*age*age);
            if(stolen())
            {
                pose(age<.22f?Recover:Return,dt);
                const V exit=V{float(hand)*.38f,-1}.unit();
                move(age>.98f?V{}:exit*limit((age-.12f)*17.f,0,7.8f),22);
                if(age>.14f) face=exit;
                g.ball=cb.p;g.z=1.25f;
            }
            else
            {
                move({},22);
                pose(Recover,dt);
            }
            return;
        }
        if(p.ended || p.phase==PassPractice::Miss ||
           p.phase==PassPractice::Complete)
        {
            wave=hi(0,wave-dt*6);leap=hi(0,leap-dt*2);
            readBall=false;
            move({},24);pose(Recover,dt);return;
        }
        {
            const bool flight=p.phase==PassPractice::Flight && p.airborne;
            // Looking over the trailing shoulder costs a few frames.
            const float reaction=.245f-.0018f*(skill.cover-70)+(face.y>.45f?.085f:0.f);
            if(flight && !readBall && (playIntent || g.travel-PassPractice::Release>=reaction))
            {
                // Choose an interception point on the descending trajectory.
                // Don't read the receiver's catch selection or future route.
                readBall=true;
                float best=1e6f;
                const float ceiling=1.98f+.38f*skill.vertical();
                for(int i=0;i<=14;++i)
                {
                    const float t=g.duration-i/60.f, room=t-g.travel;
                    if(room<.018f) break;
                    const float height=p.heightAt(t);
                    if(height>ceiling) continue;
                    const V point=p.pointAt(g,t);
                    const float gapToBall=(point-cb.p).length();
                    const float cost=hi(0,gapToBall-speed*room-.48f)*2+
                        .29f*(point-(cb.p+cb.v*room)).length()+.06f*mag(height-1.62f)-.065f*i;
                    if(cost<best)
                    {
                        best=cost; meet=point; meetZ=height;until=t;
                    }
                }
                if(best>1e5f) {until=g.duration;meet=g.aim;meetZ=p.targetZ;}
                const float window=hi(.01f,until-g.travel);
                const V to=meet-cb.p;
                const float miss=(to-cb.v*window).length();
                // On a late read or hard reversal, stay in the play with
                // one arm rather than turning every touch into a pick.
                const bool reversal=to.x*cb.v.x+to.y*cb.v.y<-.65f;
                two=window>(reversal?.40f:.19f) && miss<.52f+window*window*5.f &&
                    meetZ<2.04f+.19f*skill.vertical();
                hand=to.x*cb.v.y-to.y*cb.v.x>=0?1:-1;
                air=limit((meetZ-1.84f)*.82f,0,.42f*skill.vertical())*limit((window-.06f)*5,0,1);
            }
            if(readBall)
            {
                if(playIntent)two=playIntent>0;
                const float left=until-g.travel;
                const V to=meet-cb.p;
                const float range=to.length();
                const V aim=to.unit();
                const float rate=limit((range-.48f)/hi(.07f,left),0,speed+.35f);
                move(left<-.05f?cb.v*.86f:aim*rate,29);
                if(range>.25f && left>-.02f)face=aim;
                wave=limit((.28f-left)/.24f,0,1)*limit((left+.14f)/.10f,0,1)*limit((2.6f-range)/1.32f,0,1);
                wave=wave*wave*(3-2*wave);
                leap=hi(0,air-4.905f*left*left)*limit((3.3f-range)/1.25f,0,1);
                pose(wave<.06f ? DriveOnBall : !two ? (hand>0?SwatRight:SwatLeft) :
                    meetZ>1.85f?HighPoint:meetZ<1.32f?Basket:Pluck,dt);
            }
            else
            {
                const float side=mark==2?-p.side:p.side;
                if(zone)
                {
                    const auto& qb=g.m[0];
                    const float rollout=limit((mag(qb.p.x+qb.v.x*.36f)-.9f)/3.8f,0.f,1.f);
                    V middle=slot==10?
                        V{limit(read.p.x*.56f,-6.f,6.f),limit(read.p.y+2.f,g.spot+3.2f,g.spot+8.f)}:
                        V{limit(read.p.x*.42f,-5.f,5.f),limit(read.p.y+3.f,g.spot+6.f,g.spot+17.f)};
                    if(!flight && slot==10)
                    {
                        const V edge{limit(qb.p.x+qb.v.x*.65f,-Sideline+.45f,Sideline-.45f),
                                     g.spot+1.4f};
                        middle=middle+(edge-middle)*rollout;
                    }
                    else if(!flight && slot==9)
                    {
                        // Stay above a potential scramble instead of following
                        // the first vertical route downfield.
                        const float edge=limit(qb.p.x+qb.v.x*1.04f,-Sideline+.75f,Sideline-.75f);
                        middle.x=middle.x*(1-rollout)+edge*rollout;
                        middle.y=limit(middle.y,g.spot+9.f,g.spot+12.5f-2.6f*rollout);
                    }
                    else if(slot==DeepSlot)
                    {
                        // Hold a second level above the routes. The strong
                        // safety can now close the alley without vacating depth.
                        const float zoneShade=limit(.5f*read.p.x,-6.f,6.f);
                        const float runLane=limit(qb.p.x+qb.v.x*1.32f,-Sideline+1.f,Sideline-1.f);
                        middle={zoneShade+(runLane-zoneShade)*rollout*.90f,
                                g.spot+limit(read.p.y-g.spot+4,15.f,21.f)-rollout*2.f};
                    }
                    middle.y=lo(middle.y,FieldLength+(slot==DeepSlot?5.2f:2.55f));
                    const V delta=middle-cb.p;
                    move(delta.unit()*lo(speed,delta.length()*2.8f),21);
                    face=(g.m[0].p-cb.p).unit();
                    pose(cb.v.length()>4?Trail:Shuffle,dt);
                }
                else
                {
                // Run alongside the route with a pad of clearance. On a cut,
                // rotate the shade with the receiver instead of crossing him.
                const V course=read.v.length()>.8f?read.v.unit():V{0,1};
                const V cross{course.y,-course.x};
                const V shadow=read.p+read.v*(delay*dt+.07f)+course*.32f+
                    cross*(side*(shade==2?1.26f:-1.24f));
                const V offset=shadow-cb.p;
                const bool retreat=read.p.y<cb.p.y-.92f && read.v.y>-.2f;
                V want=read.v+offset*(retreat?2.5f:4.25f);
                if(retreat && want.y<0) want.y=0;
                const V room=cb.p-read.p-read.v*(delay*dt);
                if(room.length()<1.36f)
                    want=want+room.unit()*((1.36f-room.length())*8.f);
                if(tick<delay) want={};
                want=want.unit()*lo(want.length(),retreat?5.25f:speed);
                const float cut=(want.unit()-cb.v.unit()).length();
                if(cb.v.length()>3.5f && cut>.84f) burst=.16f;
                burst=hi(0,burst-dt);
                move(want,retreat?18.f:22.f);
                const bool flip=retreat || cb.v.length()<1;
                face=flip ? (read.p-cb.p).unit():cb.v.unit();
                pose(burst>0?Plant:flip?(mag(cb.v.x)>1.35f?Shuffle:Pedal):
                    (action==Pedal || action==Shuffle || (action==OpenHip && hold<.17f))?OpenHip:Trail,dt);
                }
            }
        }
        // Keep the pads separated without moving the user-controlled runner.
        const V away=cb.p-wr.p;
        if(!skillMoving && away.length()<.64f)
        {
            const V n=away.length()>.001f?away.unit():V{-p.side,0};
            cb.p=wr.p+n*.64f;
            cb.p.x=limit(cb.p.x,-Sideline,Sideline);
            const float inward=cb.v.x*n.x+cb.v.y*n.y;
            if(inward<0)cb.v=cb.v-n*inward;
        }
    }
    // Use the closest point along the relative hand/ball sweep so fast
    // bullets cannot skip through the palm between two 60 Hz updates.
    float sweep(V a,float z,V b,float h) const
    {
        const V d=b-a; const float dz=h-z;
        const float u=limit(-(a.x*d.x+a.y*d.y+z*dz)/hi(.000001f,d.x*d.x+d.y*d.y+dz*dz),0,1);
        const V diff=a+d*u;
        return std::sqrt(diff.x*diff.x+diff.y*diff.y+(z+dz*u)*(z+dz*u));
    }
    void contact(Drive& g,PassPractice& p,const V (&hands)[2],const float (&z)[2],float roll,bool diving=false)
    {
        if(!active || !g.passing || !p.airborne || result!=Open) return;
        float nearest=99,far=0;
        for(int j=0;j<2;j++)
        {
            const V now=g.ball-hands[j];
            const float dz=g.z-z[j];
            const float d=tracking?sweep(oldBall-oldHands[j],oldZ-oldHandZ[j],now,dz):
                std::sqrt(now.x*now.x+now.y*now.y+dz*dz);
            nearest=lo(nearest,d);far=hi(far,d);
            oldHands[j]=hands[j];oldHandZ[j]=z[j];
        }
        tracking=true;oldBall=g.ball;oldZ=g.z;
        // A manual layout can play the ball outside the automatic reach window.
        // Still require the actual glove sweep, including height.
        if(nearest>.146f || (!diving && (!playingBall() || wave<.44f))) return;
        const auto& ability=g.ability(slot);
        const bool caught=playIntent>=0 && (two || diving) && far<.17f && nearest<.134f &&
            roll<p.gripChance(limit(.57f+.008f*(ability.hands-70)+.004f*(ability.cover-70),.3f,.92f));
        if(caught) pick(g,p);
        else
        {
            result=Breakup; contactReach=wave; air=leap; age=0;
            p.deflect(g,p.velocity*.15f+V{hand*2.6f,0},1.75f,true);
        }
    }
    void pick(Drive& g,PassPractice& p)
    {
        result=Interception; contactReach=wave; air=leap; age=0;
        p.ended=true;p.phase=PassPractice::Miss;p.since=0;p.streak=0;
        p.catchTime=g.travel;g.passing=false;g.committed=true;
        g.call=Pick;g.hit=g.carrier=slot;g.ball=g.m[slot].p;
    }
};
}
