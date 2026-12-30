#pragma once
#include <cmath>
#include "BallMotion.h"
#include "PadSweep.h"

namespace Yard
{
// Use the scrimmage coordinate system throughout the kick. Offense travels
// toward +Y. Only the next down is spotted in the new offense's coordinates.
struct SpecialTeams
{
    enum Kind { Kickoff, Punt, FieldGoal, ExtraPoint };
    enum Stage { Ready, Snap, Approach, Flight, Loose, Done };
    enum Outcome { Pending, Return, Recovered, FairCatch, Touchback, Out, Downed, Good, Miss };
    Kind kind=Kickoff;
    Stage stage=Ready;
    Outcome outcome=Pending;
    int kicker=0,holder=3,returner=9,center=6,winner=-1;
    float age=0,elapsed=0,aim=0,power=0,accuracy=0,spot=0,nextSpot=0,pitch=0,yaw=0,roll=0;
    bool fair=false,blocked=false,muffed=false,bounced=false,receiving=false;
    V landing{},velocity{},place{};
    float up=0;
    V start{},blockPoint{};
    float strikeAt=-1,blockAt=-1,blockHeight=0;
    int blocker=-1;
    struct Attempt { float at=0,height=0; V point{}; };
    Attempt rushAttempt[MaxPlayers]{};
    V axis() const {return V{slope(aim,accuracy),1}.unit();}
    V side() const {const V d=axis();return {d.y,-d.x};}
    // Snap and run-up round independently to simulation steps. Once the
    // ball leaves the boot, keep the actual launch tick even on a deflection.
    float strikeTime() const
    {
        if(strikeAt>=0)return elapsed-strikeAt;
        return (stage==Approach?age:kind==Kickoff?0.f:age-snapTime())-approachTime();
    }
    V snapEnd() const {return kind==Punt?start+V{.08f,.42f}:place+V{.20f,.22f};}

    int hops=0;
    bool landedInZone=false,insideGoal=false,hitFrame=false;
    float touchSpot() const {return (kind==Kickoff && !landedInZone?35.f:20.f)*YardMetres;}
    bool fieldable() const {return !goal() || (kind==FieldGoal && landing.y<GoalLine && !hitFrame);}
    unsigned seed=17;
    BallMotion rotation{};
    static constexpr float GoalLine=FieldLength+EndZone, HalfPosts=2.8194f, Bar=3.048f;
    bool goal() const{return kind==FieldGoal || kind==ExtraPoint;}
    float distanceYards() const{return yards(GoalLine-place.y);}
    float approachTime() const{return kind==Kickoff?.87f:kind==Punt?1.14f:.78f;}
    float snapTime() const{return kind==Punt?.62f:.43f;}
    float cpuPower() const
    {
        if(kind==Kickoff)return .818f;
        if(goal())return limit(.61f+(distanceYards()-26)*.012f,.61f,1.f);
        const float range=limit(FieldLength-place.y-8,13.f,57.f);
        return limit((std::sqrt(range*10.2f)-11.5f)/13.f,.15f,1.f);
    }
    float slope(float offset,float error=0) const
    {
        return limit(offset,-1,1)*(goal()?.16f:.5f)+limit(error,-1,1)*.14f;
    }
    float speed(float strength) const
    {
        const float p=limit(strength,0,1);
        return goal()?14.f+p*11.8f:kind==Punt?11.5f+p*13.f:14.f+12.3f*p;
    }
    float angle() const{return (goal()?37.f:kind==Punt?54.f:43.f)*BallMotion::Rad;}
    float initialZ() const{return kind==Punt?.71f:.16f;}
    V preview(float offset,float strength) const
    {
        const float vz=speed(strength)*std::sin(angle());
        const float t=(vz+std::sqrt(vz*vz+2*BallMotion::Gravity*(initialZ()-BallMotion::Radius)))/BallMotion::Gravity;
        return place+V{slope(offset),1}.unit()*(t*speed(strength)*std::cos(angle()));
    }
    void setup(Drive& g,Kind what,float spotMetres,unsigned randomSeed=17)
    {
        *this={};
        seed=randomSeed;kind=what;spot=spotMetres;
        g.resetContacts();
        g.spot=spot;g.side=0;g.clock=0;g.phase=Huddle;g.passing=g.committed=false;
        g.call=None;g.carrier=kicker;g.after=0;
        center=lineupSize()==16?CenterSlot:6;
        place={0,hi(-EndZone+1.9f,spot-(goal()?7*YardMetres:kind==Punt?10.6f:0))};
        power=cpuPower();landing=preview(0,power);
        for(int j=0;j<lineupSize();++j)
        {
            auto& a=g.m[j];a.v={};a.contact=a.down=a.effort=a.dodge=0;
            if(kind==Kickoff)
            {
                static constexpr float lane[]={0,-.86f,.86f,-.30f,-.60f,.60f,.30f,-.78f,.78f,0,-.12f,-.45f,.45f,.24f,0,.32f};
                const float y=offense(j)?(j==kicker?-4.35f:-2.35f):
                    j==returner?FieldLength-4.f-spot:j==10 || j==DeepSlot?31.f:j==13?20.f:11.f;
                a.p={j==kicker?-1.22f:lane[j]*Sideline,spot+y};
            }
            else
            {
                const float sign=(j==1 || j==4 || j==7 || j==11 || j==10)?-1.f:1.f;
                if(j==kicker)a.p=place+(goal()?V{-1.3f,-2.55f}:V{0,-1.7f});
                else if(j==holder)a.p=goal()?place+V{.68f,0}:V{-.8f,spot-3.1f};
                else if(j==center)a.p={0,spot-.48f};
                else if(j==returner)a.p={0,goal()?lo(spot+7,GoalLine-.8f):limit(landing.y,spot+1,FieldLength-1)};
                else if(j==1 || j==2)a.p={sign*(goal()?1.85f:Sideline*.66f),spot-.86f};
                else if(j==4 || j==5)a.p={sign*(goal()?.93f:1.19f),spot-.58f};
                else if(j==6)a.p={1.35f,spot-2.6f};
                else if(j==11 || j==12)a.p={1.38f*sign,spot+.65f};
                else if(j==7 || j==8)a.p={sign*(goal()?3.1f:Sideline*.64f),spot+1.f};
                else if(j==DeepSlot)a.p={0,lo(spot+8,GoalLine-.5f)};
                else if(goal() && (j==10 || j==13))
                    a.p={sign*3.f,spot+(lineupSize()==16?4.30f:4.50f)};
                else a.p={sign*3.f,spot+(goal()?2.6f:j==13?1.75f:4.f)};
            }
        }
        g.ball={0,spot};g.z=.16f;pitch=90;
    }
    void transition(Stage s){stage=s;age=0;}
    void kick(Drive& g,float offset,float strength,float error)
    {
        if(stage!=Ready)return;
        aim=limit(offset,-1,1);power=limit(strength,0,1);accuracy=limit(error,-1,1);
        start=g.m[kicker].p;
        transition(kind==Kickoff?Approach:Snap);
        g.phase=Live;++g.serial;
    }
    void finish(Outcome result,float next,bool receive=true,int player=-1)
    {
        outcome=result;receiving=receive;winner=player;nextSpot=limit(next,.1f,FieldLength-.1f);transition(Done);
    }
    void miss(){finish(Miss,hi(20*YardMetres,FieldLength-place.y));}
    void launch(Drive& g)
    {
        strikeAt=elapsed;
        g.ball=place;g.z=initialZ();transition(Flight);
        velocity=V{slope(aim,accuracy),1}.unit()*(speed(power)*std::cos(angle()));
        up=speed(power)*std::sin(angle());
        landing=place+velocity*((up+std::sqrt(up*up+2*BallMotion::Gravity*(g.z-BallMotion::Radius)))/BallMotion::Gravity);
        rotation.pointAxis(velocity,up);
        rotation.rollRate=kind==Punt?-62.f:-815.f;
        rotation.spinRate=kind==Punt?1390.f:238.f;
        g.m[kicker].v=velocity.unit()*1.6f;
        if(!goal())for(int j=0;j<lineupSize();++j)g.detach(j,.15f);
    }
    static void jog(Man& player,V to,float pace,float dt)
    {
        const V gap=to-player.p;
        const V target=gap.unit()*lo(pace,6*gap.length());
        const V diff=target-player.v;
        player.v=player.v+diff.unit()*lo(30*dt,diff.length());
        player.p=player.p+player.v*dt;
    }
    void athletes(Drive& g,float dt,int user,V stick,int second=-1,V other={})
    {
        const bool before=stage==Snap || stage==Approach;
        const bool rush=before && kind!=Kickoff;
        const V chase=(stage==Loose?g.ball+velocity*.1f:landing);
        const bool manual=stick.length()>.1f;
        V previous[MaxPlayers]{};
        for(int j=0;j<lineupSize();++j)previous[j]=g.m[j].p;
        for(int j=0;j<lineupSize();++j)
        {
            auto& a=g.m[j];
            a.contact=hi(0,a.contact-dt);
            g.block[j].shed=hi(0,g.block[j].shed-dt);
            if(a.down>0){a.down=hi(0,a.down-dt);continue;}
            if(g.block[j].other>=0){a.p=a.p+a.v*dt;continue;}
            if(j==kicker && before)
            {
                if(stage==Approach)
                {
                    const V target=place-axis()*(kind==Punt?.70f:.27f)-side()*.16f;
                    const float u=limit(age/approachTime(),0,1);
                    const float travel=u*u*(2.48f-1.48f*u);
                    const V next=start+(target-start)*travel;
                    a.v=(next-a.p)*(1/hi(dt,.00001f));
                    a.p=next;
                }
                continue;
            }
            if(j==holder && goal() && strikeTime()<.46f)continue;
            if(j==kicker && stage==Flight && strikeTime()<.35f)
            {
                a.v=axis()*(1.6f*(1-strikeTime()/.49f));
                a.p=a.p+a.v*dt;
                continue;
            }
            const float pace=7.3f+.014f*(g.ability(j).cover-60);
            if(j==second && other.length()>.1f){jog(a,a.p+other*3,pace,dt);continue;}
            if(j==user && manual){jog(a,a.p+stick*3,pace,dt);continue;}
            if(rush)
            {
                if(defense(j))
                {
                    if(j!=returner && (goal() || j==11 || j==12 || j==10 || j==13))
                    {
                        // Edge rushers bend outside engaged blockers. A user
                        // can instead attack the interior with the stick.
                        // Occasionally send the unmarked linebacker inside
                        // instead. He still has to beat the snap and the seal.
                        const bool inside=(seed%29==0 && (goal()?j==10:j==13));
                        const bool edge=(j==10 || j==13) && !inside && a.p.y>spot-1.2f;
                        const V bend={(j==10?-1.f:1.f)*3.85f,spot-1.65f};
                        jog(a,edge?bend:place,pace+(inside?.75f:0.f),dt);
                    }
                    else if(kind==Punt && (j==7 || j==8))
                        jog(a,g.m[j-6].p+V{0,1.6f},6,dt);
                }
                else if(goal() && j==center)
                {
                    // Keep the long snapper between the uprights of the pocket.
                    V stop={0,spot-.64f};
                    float nearest=4.2f;
                    for(int k:{11,12,10,13,7,8})
                    {
                        if(g.block[k].other>=0 || g.m[k].down>0)continue;
                        const V threat=g.m[k].p+g.m[k].v*.10f;
                        const float gap=(threat-a.p).length();
                        if(mag(threat.x)>1.55f || gap>=nearest)continue;
                        nearest=gap;
                        stop={limit(threat.x,-.78f,.78f),limit(threat.y-.68f,spot-2.f,spot-.48f)};
                    }
                    jog(a,stop,5.5f,dt);
                }
                else if(!goal() && (j==1 || j==2))
                    jog(a,{a.p.x,FieldLength},pace,dt);
                else
                {
                    const int mark=j==4 || j==5?j+7:j==1 || j==2?j+6:j==holder?10:13;
                    const auto& p=g.m[mark].p;
                    if((p-a.p).length()<4.f)jog(a,p+(place-p).unit()*.7f,5.5f,dt);
                }
            }
            else if(stage==Loose)jog(a,chase,pace,dt);
            else if(before)
            {
                if(offense(j))jog(a,{a.p.x,spot-.2f},4,dt);
            }
            else if(goal() && (j!=returner || !fieldable()))jog(a,a.p,3,dt);
            else if(j==returner)
            {
                // Arrive under the descending spiral at chest height.
                const float dz=up*up+2*BallMotion::Gravity*(g.z-1.25f);
                const float eta=dz>0?hi(0,(up+std::sqrt(dz))/BallMotion::Gravity):0;
                const V glove=g.ball+velocity*eta;
                jog(a,{limit(glove.x,-Sideline+.3f,Sideline-.3f),limit(glove.y,0,GoalLine-.35f)},pace+.55f,dt);
            }
            else if(offense(j))
            {
                static constexpr float lane[]={0,-1.f,1.f,-.36f,-.68f,.68f,.36f,0,0,0,0,0,0,0,0};
                const float spread=limit((chase.y-a.p.y)*.42f,1.2f,Sideline*.82f);
                const bool wide=kind==Kickoff && (j==1 || j==2);
                const float x=limit(chase.x+lane[j]*(wide?hi(5.f,spread):spread),-Sideline+.5f,Sideline-.5f);
                const float cushion=j==kicker?10.f:wide?3.5f:0.f;
                jog(a,{x,chase.y-cushion},j==kicker?6:pace+.54f,dt);
            }
            else
            {
                const int mark=j==7?1:j==8?2:j==11?4:j==12?5:j==10?3:j==13?6:CenterSlot;
                const auto& b=g.m[mark];
                const V meet=b.p+b.v*.36f;
                const V screen=meet+(chase-meet).unit()*.55f;
                jog(a,screen,pace,dt);
            }
        }
        // Blockers must physically reach a free opponent. Use scrimmage's
        // normal leverage, release and cooldown rather than fixed outcomes.
        for(int j=0;j<lineupSize();++j)
        {
            const int partner=g.block[j].other;
            if(partner>=0){if(rush?offense(j):defense(j))g.resolveBlocks(dt,j);continue;}
            if(stage==Loose || (before && !rush) || j==returner || j==kicker || (goal() && j==holder) ||
                (rush?defense(j):offense(j)) || g.m[j].down>0 || g.block[j].shed>0)continue;
            for(int k=0;k<lineupSize();++k)
            {
                if(defense(j)==defense(k) || k==kicker || k==returner || g.m[k].down>0 || g.block[k].other>=0)continue;
                if((g.m[j].p-g.m[k].p).length()<.94f){g.punch(j,k);break;}
            }
        }
        // Coverage players still occupy space while the kick is in
        // flight. Leave the kick sequence and engaged blocks in control.
        if(!before)for(int j=0;j<lineupSize();++j)for(int k=0;k<j;++k)
        {
            auto& a=g.m[j];auto& b=g.m[k];
            if(g.block[j].other==k || a.down>0 || b.down>0)continue;
            const V gap=b.p-a.p;
            if(Pads::sq(gap)>1.5f)continue;
            const float wa=limit(g.force[offense(j)?0:1][a.id],.7f,1.4f);
            const float wb=limit(g.force[offense(k)?0:1][b.id],.7f,1.4f);
            const float width=.28f*(wa+wb);
            const auto entry=Pads::intercept(previous[k]-previous[j],gap,width);
            const float depth=hi(entry.depth,width-gap.length());
            if(depth<=0)continue;
            const V n=entry.depth>0?entry.normal:gap.length()>.001f?gap.unit():V{1,0};
            const float weight=wb/(wa+wb);
            a.p=a.p-n*(depth*weight);b.p=b.p+n*(depth*(1-weight));
            const float hit=hi(0,Drive::dot(a.v-b.v,n));
            a.v=a.v-n*(hit*weight);b.v=b.v+n*(hit*(1-weight));
        }
        for(int j=0;j<lineupSize();++j)
        {
            auto& p=g.m[j].p;
            p.x=limit(p.x,-Sideline+.08f,Sideline-.08f);
            p.y=limit(p.y,-EndZone+.3f,GoalLine-.3f);
        }
    }
    // Project an unengaged rusher and the rising ball to closest
    // approach. Commit once so missing the ball still has a landing.
    void anticipate(const Drive& g)
    {
        const float t=strikeTime();
        if(kind==Kickoff || stage!=Approach || t<-.25f)return;
        const V flight=axis()*(speed(power)*std::cos(angle()));
        for(int j=0;j<lineupSize();++j)
        {
            const auto& a=g.m[j];
            if(offense(j) || a.down>0 || g.block[j].other>=0 || rushAttempt[j].at>0)continue;
            const V gap=a.p-a.v*t-place, relative=flight-a.v;
            const float dt=limit(Drive::dot(gap,relative)/hi(1,Drive::dot(relative,relative)),.01f,.22f);
            const float z=initialZ()+dt*(speed(power)*std::sin(angle())-.5f*BallMotion::Gravity*dt);
            if(dt-t>.275f || z>2.82f || (gap-relative*dt).length()>1.65f)continue;
            rushAttempt[j]={elapsed+dt-t,z,place+flight*dt};
        }
    }
    void tryBlock(Drive& g,V prev,float prevZ)
    {
        if(kind==Kickoff || stage!=Flight || blocked || up<0 || age>.3f)return;
        const V path=g.ball-prev;
        for(int j=0;j<lineupSize();++j)
        {
            if(offense(j) || g.m[j].down>0 || g.block[j].other>=0)continue;
            const V gap=g.m[j].p-prev;
            const float u=limit(Drive::dot(gap,path)/hi(.00001f,Drive::dot(path,path)),0,1);
            const float height=prevZ+(g.z-prevZ)*u;
            if((path*u-gap).length()>.58f || height>1.94f+.005f*g.ability(j).jump)continue;
            g.ball=prev+path*u;g.z=height;blocked=true;
            blocker=j;blockPoint=g.ball;blockHeight=g.z;blockAt=elapsed;
            g.m[j].contact=.3f;
            if(kind==ExtraPoint){miss();return;}
            const V rebound={gap.x<0?4.5f:-4.5f,-4.8f};
            rotation.deflection(velocity,rebound,3.1f);
            up=3.1f;velocity=rebound;transition(Loose);
            for(int k=0;k<lineupSize();++k)g.detach(k,.18f);
            return;
        }
    }
    void take(Drive& g,int j)
    {
        g.detach(j,0);
        g.carrier=j;g.ball=g.m[j].p;g.z=1.2f;
        const bool other=defense(j);
        insideGoal=other && g.ball.y>=FieldLength;
        finish(other?Return:Recovered,insideGoal?touchSpot():other?FieldLength-g.ball.y:g.ball.y,other,j);
    }
    void receive(Drive& g)
    {
        if(g.m[returner].down>0 || up>0 || g.z>1.84f || g.z<.4f || (g.m[returner].p-g.ball).length()>.91f)return;
        if(g.ball.y>=FieldLength || g.m[returner].p.y>=FieldLength)
        {
            if(fair){g.ball=g.m[returner].p;g.z=1.2f;finish(Touchback,touchSpot());return;}
        }
        const float stretch=(g.m[returner].p-g.ball).length();
        float threat=0;
        if(!fair)for(int j=0;j<lineupSize();++j)
            if(offense(j) && g.block[j].other<0)threat=hi(threat,limit(1-(g.m[j].p-g.ball).length()*.36f,0,1));
        const float risk=.05f+.08f*hi(0.f,stretch-.65f)+.12f*hi(0.f,threat-.55f);
        seed=1664525u*seed+1013904223u;
        if((seed>>8)*(1.f/16777216)<risk)
        {
            if(g.ball.y>=FieldLength-20*YardMetres && g.ball.y<FieldLength)landedInZone=true;
            muffed=true;fair=false;transition(Loose);
            const V rebound={seed&1?3.1f:-3.1f,-1.6f};
            rotation.deflection(velocity,rebound,2.1f);velocity=rebound;up=2.1f;
            for(int j=0;j<lineupSize();++j)g.detach(j,.12f);
            return;
        }
        if(fair)
        {
            const float here=FieldLength-g.ball.y;
            finish(FairCatch,kind==Kickoff?hi(25*YardMetres,here):here);
            return;
        }
        take(g,returner);
    }
    void recover(Drive& g)
    {
        if(g.z>1.02f || age<(muffed || blocked?.33f:.08f))return;
        float best=1.02f;
        int nearest=-1;
        for(int j=0;j<lineupSize();++j)
        {
            if(g.m[j].down>0 || g.block[j].other>=0 || (kind!=Kickoff && !blocked && !muffed && g.m[j].p.y>=FieldLength))continue;
            const bool kickSide=offense(j);
            if(kind==Kickoff && kickSide && !muffed && (g.ball.y<spot+10*YardMetres || g.ball.y>=FieldLength))continue;
            if(kind==Punt && !blocked && !muffed && defense(j) && j!=returner)continue;
            const float d=(g.ball-g.m[j].p).length();
            if(d<best){nearest=j;best=d;}
        }
        if(nearest>=0)
        {
            if(kind==Punt && !blocked && !muffed && offense(nearest))finish(Downed,FieldLength-g.ball.y);
            else take(g,nearest);
        }
        else if((rotation.rolling && velocity.length()<.18f && !muffed && !blocked && kind==Punt) || age>8.f)
            finish(Downed,FieldLength-g.ball.y);
    }
    // Sweep the centre along the kick segment against both uprights and the crossbar.
    void frame(Drive& g,V prev,float z0)
    {
        if(hitFrame || hi(prev.y,g.ball.y)<GoalLine-.22f || lo(prev.y,g.ball.y)>GoalLine+.22f)return;
        const V path=g.ball-prev;
        const float dz=g.z-z0;
        for(int part=-1;part<=1;++part)
        {
            const V rel={part?prev.x-HalfPosts*part:z0-Bar,prev.y-GoalLine};
            const V d={part?path.x:dz,path.y};
            const float dd=Drive::dot(d,d),b=Drive::dot(rel,d);
            const float disc=b*b-dd*(Drive::dot(rel,rel)-.18f*.18f);
            if(dd<.000001f || b>=0 || disc<0)continue;
            const float t=hi(0,(-b-std::sqrt(disc))/dd);
            if(t>1)continue;
            const V at=prev+path*t;
            const float z=z0+dz*t;
            if(part?(z<Bar || z>Bar+10.7f):mag(at.x)>HalfPosts+.06f)continue;
            const V n=(rel+d*t).unit(),old=velocity;
            const float impulse=-1.57f*((part?velocity.x:up)*n.x+velocity.y*n.y);
            if(impulse<=0)continue;
            if(part)velocity.x+=impulse*n.x;else up+=impulse*n.x;
            velocity.y+=impulse*n.y;
            g.ball=at;g.z=z;hitFrame=true;
            rotation.deflection(old,velocity,up);
            return;
        }
    }
    void coast(Drive& g,float dt)
    {
        if(outcome==FairCatch || (fair && outcome==Touchback))return;
        while(dt>0)
        {
            const float h=lo(dt,1.f/60);dt-=h;
            const V prev=g.ball;const float z0=g.z;
            rotation.integrateBall(g.ball,g.z,velocity,up,hops,h);
            frame(g,prev,z0);
            for(int i=0;i<lineupSize();++i)jog(g.m[i],g.m[i].p,3,h);
            pitch=rotation.tumble;yaw=rotation.yaw;roll=rotation.spiral;
            g.clock+=h;elapsed+=h;
        }
    }
    void track(Drive& g,float dt)
    {
        const V prev=g.ball;
        const float prevZ=g.z;
        rotation.integrateBall(g.ball,g.z,velocity,up,hops,dt);
        pitch=rotation.tumble;yaw=rotation.yaw;roll=rotation.spiral;
        frame(g,prev,prevZ);
        tryBlock(g,prev,prevZ);
        if(stage==Done)return;
        if(goal() && !blocked && !muffed)
        {
            if(g.ball.y>=GoalLine)
            {
                // Grade the actual interpolated crossing, not the next sample.
                const float u=limit((GoalLine-prev.y)/hi(.00001f,g.ball.y-prev.y),0,1);
                const float z=prevZ+(g.z-prevZ)*u;
                const float x=prev.x+(g.ball.x-prev.x)*u;
                if(!hops && z>=Bar && mag(x)<HalfPosts)finish(Good,0,false);
                else miss();
            }
            else if(hops || mag(g.ball.x)>=Sideline || (hitFrame && velocity.y<=0))miss();
            else if(fieldable())receive(g);
            return;
        }
        if(mag(g.ball.x)>=Sideline)
        {
            const float t=limit((Sideline-mag(prev.x))/hi(.00001f,mag(g.ball.x)-mag(prev.x)),0,1);
            const float y=prev.y+(g.ball.y-prev.y)*t;
            if(y>=FieldLength)finish(Touchback,touchSpot());
            else finish(Out,kind==Kickoff && !muffed?hi(40*YardMetres,FieldLength-y):FieldLength-y);
            return;
        }
        if(hops && !bounced && g.ball.y>=FieldLength-20*YardMetres && g.ball.y<FieldLength)landedInZone=true;
        if(g.ball.y>=GoalLine || (g.ball.y>=FieldLength && (hitFrame || (hops && !muffed && !blocked &&
            (kind==Punt || velocity.length()<.3f || age>6)))))
        {
            finish(Touchback,touchSpot());
            return;
        }
        if(g.ball.y<=-EndZone){finish(Out,.1f);return;}
        if(stage==Flight && hops)
        {
            bounced=true;fair=false;transition(Loose);
            for(int j=0;j<lineupSize();++j)g.detach(j,.15f);
        }
        if(hops)bounced=true;
        if(stage==Flight)receive(g);
        else if(stage==Loose)recover(g);
    }
    void step(Drive& g,float dt,int user=-1,V stick={},bool callFair=false,int second=-1,V other={})
    {
        if(stage==Ready || stage==Done || dt<=0)return;
        if(!goal() && callFair && stage!=Loose)fair=true;
        while(dt>0 && stage!=Done)
        {
            const float h=lo(1.f/60.f,dt);
            age+=h;elapsed+=h;g.clock+=h;dt-=h;
            athletes(g,h,user,stick,second,other);
            anticipate(g);
            if(stage==Snap)
            {
                const float t=limit(age/snapTime(),0,1);
                const V to=snapEnd();
                g.ball=V{0,spot}*(1-t)+to*t;
                g.z=.16f+t*(kind==Punt?1.12f:.38f)+1.65f*t*(1-t);
                pitch=90-270*t;roll=t*565;
                if(t>=1)transition(Approach);
            }
            else if(stage==Approach)
            {
                const float t=limit(age/approachTime(),0,1);
                if(kind==Punt)
                {
                    // Extend over the instep then let gravity take the drop.
                    const float drop=limit(1-(approachTime()-age)/.341f,0,1);
                    const V grip=g.m[kicker].p+V{.08f,.42f}*(1-t)+
                        (axis()*.57f+side()*.16f)*t;
                    g.ball=grip*(1-drop)+place*drop;
                    g.z=1.28f-.57f*drop*drop;
                    pitch=180.f+32*t;
                }
                else if(goal())
                {
                    const float set=limit(age/.23f,0,1), w=set*set*(3-2*set);
                    g.ball=snapEnd()*(1-w)+place*w;g.z=.16f+.38f*(1-w);
                    pitch=-180.f-90*lo(1,t*4);
                }
                if(t>=1)launch(g);
            }
            else track(g,h);
        }
    }
};
}
