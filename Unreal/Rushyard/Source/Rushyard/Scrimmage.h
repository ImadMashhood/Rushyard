#pragma once
#include "Cornerback.h"
#include "BodyStability.h"

namespace Yard
{
// Shared by live practice runs, handoffs and recoveries.
struct Scrimmage
{
    static constexpr int Back=3, Help=9;
    static constexpr int Offense[]={1,2,6,3,0,4,5,CenterSlot};
    static constexpr int Defense[]={8,7,13,10,9,11,12,DeepSlot};
    static constexpr int PlayersOnField[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,CenterSlot,DeepSlot};
    static bool line(int j){return j==4 || j==5 || j==6 || j==11 || j==12;}
    bool spread=false,eight=false;
    // Ordinary running only. A catch retains entry momentum through the
    // gather and collisions still use the measured velocity at contact.
    static constexpr float CarryFactor=.96f;
    static constexpr float carrySpeed(float freePace){return CarryFactor*freePace;}
    bool defender(int j) const
    {
        return !(inactive&(1<<j)) && (j!=DeepSlot || eight);
    }
    int inactive=0;
    int seals=0;
    // One opportunity per half-second at the 60 Hz simulation rate.
    int protectionTicks=0;
    template<class Draw> int tripProtection(Drive& g,int busy,Draw rollIndex)
    {
        if(++protectionTicks<30)return -1;
        protectionTicks=0;
        if(rollIndex(4)!=0)return -1;
        int eligible[3],count=0;
        for(int j:{4,5,6})
            if(enabled(j) && !(busy&(1<<j)) && g.m[j].down<=0)eligible[count++]=j;
        if(!count)return -1;
        const int j=eligible[rollIndex(count)];
        g.detach(j,.18f);
        g.m[j].down=.85f;
        g.m[j].v={};
        return j;
    }
    // Do not use the offense's play or flip. The three rows sum to 100.
    static int defenseFor(int down,float need,int roll)
    {
        static constexpr int calls[][16]={
            {14,11,9,10,12,9,7,7,4,5,2,3,3,1,2,1},
            {10,9,4,15,5,3,12,14,8,6,2,3,3,1,3,2},
            {9,8,12,6,19,15,6,4,3,4,2,5,3,1,2,1}};
        const int row=need<=3.1f?1:down>=3 && need>=7?2:0;
        for(int j=0;j<16;++j)if((roll-=calls[row][j])<0)return j;
        return 0;
    }
    void sealLane(Drive& g,int guard,float lane,float dt) const
    {
        const int mark=g.block[guard].other;
        if(mark<0 || !line(guard))return;
        auto& a=g.m[guard];auto& b=g.m[mark];
        if(a.p.y<g.m[g.carrier].p.y-.5f || mag(a.p.y-g.spot)>3.f)return;
        const float side=a.p.x<lane?-1.f:1.f;
        const float room=lo(side*(a.p.x-lane),side*(b.p.x-lane));
        const float shift=side*limit(1.42f-room,0,dt*1.85f);
        a.p.x+=shift;b.p.x+=shift;
    }
    int laneTicks=0;
    V returnPath{};
    V readReturn(const Drive& g)
    {
        if(laneTicks>0){--laneTicks;return returnPath;}
        laneTicks=8;
        const auto& runner=g.m[g.carrier];
        float best=-1.e9f;
        V bestPath{0,-1};
        for(int cut=-3;cut<=3;++cut)
        {
            const V path=V{cut*.39f,-1.f}.unit();
            float score=3.f*(-path.y)+1.25f*Drive::dot(path,returnPath);
            for(int k=1;k<=4;++k)
            {
                const float t=k*.30f;
                const V point=runner.p+path*(8.f*t);
                score-=3.f*hi(0,mag(point.x)-Sideline+1.7f);
                for(int j:Offense)
                {
                    if(!enabled(j) || g.m[j].down>t)continue;
                    const auto& chaser=g.m[j];
                    const float room=(point-(chaser.p+chaser.v*lo(t,.65f))).length();
                    score-=hi(0,4.4f-room)*(g.block[j].other<0?1.f:.23f)/(1+t);
                }
            }
            if(score>best){best=score;bestPath=path;}
        }
        return returnPath=bestPath;
    }
    float lunge[16]{};
    int escortTarget[16]{};
    // Two guards and one nose tackle. The old eighth center slot is a
    // fullback off the line, with the second end playing linebacker.
    void alignLine(Drive& g) const
    {
        g.m[4].p={-1.32f,g.spot-.55f};
        g.m[5].p={ 1.32f,g.spot-.55f};
        g.m[6].p={0,g.spot-.55f};
        g.m[11].p={-1.08f,g.spot+.79f};
        g.m[12].p={1.08f,g.spot+.79f};
        if(eight)g.m[CenterSlot].p={1.85f,g.spot-2.35f};
    }
    void pocket(Drive& g,float dt,int user,int busy,bool released,bool cpuPocket=false)
    {
        const auto& qb=g.m[0];
        for(int j:{4,5,6})g.m[j].down=hi(0,g.m[j].down-dt);
        auto blockSide=[&](int j,int end)
        {
            auto& guard=g.m[j];auto& rush=g.m[end];
            for(int k:{j,end})
            {
                g.block[k].shed=hi(0,g.block[k].shed-dt);
                g.m[k].contact=hi(0,g.m[k].contact-dt);
            }
            const float sign=j==4?-1.f:1.f;
            const bool occupied=(busy&(1<<end)) || rush.down>0 || (g.block[end].other>=0 && g.block[end].other!=j);
            if(occupied || guard.down>0 || (busy&(1<<j)))g.detach(j,.15f);
            if(g.block[j].other>=0)
            {
                guard.p=guard.p+guard.v*dt;
                rush.p=rush.p+rush.v*dt;
                g.resolveBlocks(dt,j);
                // Steer the engaged pair off the advancing QB's line while
                // there is room to turn the block. Keep both pads together.
                if(!released && g.block[j].other==end && qb.v.y>3.f &&
                   guard.p.y>qb.p.y && guard.p.y-qb.p.y<3.2f)
                {
                    const float lane=qb.p.x+qb.v.x*.18f;
                    const float side=guard.p.x<lane?-1.f:1.f;
                    const float slide=side*limit(.95f-mag(guard.p.x-lane),0.f,dt*2.2f);
                    guard.p.x+=slide;
                    rush.p.x+=slide;
                }
                return;
            }
            const V arm=qb.p+qb.v*.31f;
            const V gap=rush.p-qb.p;
            const bool edge=sign*arm.x>1.65f;
            const bool beaten=rush.p.y<guard.p.y-.38f;
            if(!occupied && user!=end && !released)
            {
                V aim=arm;
                if(!beaten && gap.length()>2.2f)
                {
                    aim.x+=sign*(edge?1.65f:.58f);
                    aim.y+=edge?1.24f:.42f;
                }
                approach(rush,aim,7.25f+.016f*(g.ability(end).impact-70),24,dt);
            }
            if(guard.down>0 || (busy&(1<<j)))return;
            // Slide into the lane between the pads and the passer. No lock
            // from behind, after a shed, or on a player already in flight.
            const V point=rush.p+rush.v*.085f+(arm-rush.p).unit()*.68f;
            V screen=point;
            if(!beaten && !released) screen.y=lo(g.spot-.3f,point.y);
            if(released)screen=g.ball+V{sign*2.f,-1.4f};
            approach(guard,screen,beaten?6.75f:5.95f,30,dt);
            if(!occupied && !released && !beaten && (rush.p-guard.p).length()<.98f &&
               (rush.p-qb.p).length()>.85f)
            {
                g.punch(j,end);
                if(g.block[j].other==end)
                {
                    ++seals;
                    // Give the AI a full read on a clean seal. A user-controlled
                    // rusher can still beat the block on the usual timer.
                    if(cpuPocket && end!=user)
                        g.block[j].duration=g.block[end].duration=g.block[j].duration+.98f;
                }
            }
        };
        blockSide(4,11);
        blockSide(5,12);
    }
    // The center reads both guards and checks for a blitz. The fullback
    // stays deeper to protect the passer on 8v8 downs.
    void protectMiddle(Drive& g,float dt,int busy,bool released)
    {
        pickUp(g,dt,busy,released,6);
        if(eight)pickUp(g,dt,busy,released,CenterSlot);
    }
    void pickUp(Drive& g,float dt,int busy,bool released,int c)
    {
        auto& center=g.m[c];
        auto& seal=g.block[c];
        seal.shed=hi(0,seal.shed-dt);
        center.contact=hi(0,center.contact-dt);
        if(center.down>0 || (busy&(1<<c)) || (seal.other>=0 && (busy&(1<<seal.other))))
        {
            g.detach(c,.14f);return;
        }
        if(seal.other>=0)
        {
            center.p=center.p+center.v*dt;
            auto& rush=g.m[seal.other];
            rush.p=rush.p+rush.v*dt;
            g.resolveBlocks(dt,c);
            return;
        }
        const V qb=g.m[0].p;
        V target={limit(qb.x*.52f,-3.4f,3.4f),lo(g.spot-.55f,qb.y+(c==6?2.5f:1.1f))};
        if(released)target=V{g.ball.x*.25f,g.spot+1.4f};
        int mark=-1;float best=8.5f;
        if(!released)for(int j:Defense)
        {
            const auto& d=g.m[j];
            if(!defender(j) || d.down>0 || (busy&(1<<j)) || g.block[j].other>=0)continue;
            const V lane=qb-d.p;
            // Give each guard first contact unless the rusher slips inside.
            if((j==11 || j==12) && d.p.y>g.spot-.6f && mag(d.p.x)>.62f &&
               g.m[j-7].down<=0 && !(busy&(1<<(j-7))))continue;
            const float cost=lane.length()+.3f*(d.p-center.p).length();
            if(cost>=best || Drive::dot(d.v,lane.unit())<.4f)continue;
            best=cost; mark=j;
            target=d.p+d.v*.09f+lane.unit()*lo(.88f,lane.length()*.45f);
        }
        // Help on the nearest inside shoulder without taking ownership of
        // the guard's block. A new free threat takes priority on every tick.
        if(!released && c==6 && mark<0 && seal.shed<=0)
        {
            int help=-1;
            for(int j:{11,12})if(g.block[j].other==j-7 && !(busy&(1<<j)))
            {
                const float gap=(g.m[j].p-qb).length();
                if(gap<best){best=gap;help=j;}
            }
            if(help>=0)
            {
                auto& rush=g.m[help];
                const float side=help==11?-1.f:1.f;
                target=rush.p+V{-.72f*side,-.37f};
                if((center.p-rush.p).length()<.94f && mag(rush.p.x-qb.x)<2.75f)
                {
                    const float slide=side*dt*1.32f;
                    rush.p.x+=slide;
                    g.m[help-7].p.x+=slide;
                    center.contact=hi(center.contact,.08f);
                }
            }
        }
        approach(center,target,6.4f,30,dt);
        if(mark>=0 && (center.p-g.m[mark].p).length()<1.f &&
           (center.p-qb).length()<(g.m[mark].p-qb).length())
        {
            g.punch(c,mark);
            if(seal.other==mark)++seals;
        }
    }
    // Meet the runner at the first reachable point. Keep one player on
    // the upfield shoulder until the gap closes to prevent a flat footrace.
    static V cutoff(const Man& runner,const Man& defender,float speed,int dir,bool contain)
    {
        const V delta=defender.p-runner.p;
        const float gap=delta.length();
        // Meet a breakaway downfield. A short lead point forces a deep
        // safety to sprint into the blocker's path and lose outside leverage.
        const bool last=contain && gap>3.45f && delta.y*dir>1.65f;
        const float lane=limit((mag(runner.p.x)-3.f)/9.f,0,1);
        const float outward=runner.p.x>0?1.f:-1.f;
        const float up=limit(runner.v.y*dir,0,8.4f);
        V aim=runner.p;
        for(int k=1;k<=48;++k)
        {
            const float t=.08f*k;
            aim=runner.p+runner.v*t;
            if(last)
            {
                const float turn=lo(t,.65f);
                aim.x=runner.p.x+runner.v.x*turn+outward*lane*.58f;
                aim.y=runner.p.y+dir*(up*turn+hi(up,5.5f)*(t-turn)+lo(2.1f,(gap-3.f)*.32f));
            }
            aim.x=limit(aim.x,-Sideline+.22f,Sideline-.22f);
            aim.y=limit(aim.y,-BackLine,FieldLength+BackLine);
            if((aim-defender.p-defender.v*lo(t,.12f)).length()<=.58f+speed*hi(0,t-.1f))break;
        }
        return aim;
    }
    bool enabled(int j) const
    {
        return !(inactive&(1<<j)) && ((eight && j==CenterSlot) || j==0 || j==1 || (j==Back && hasBack) || (spread && (j==2 || j==6 || j==4 || j==5)));
    }
    void routes(Drive& g,const PassPractice& p,float dt,int simulated,int meshRunner=-1)
    {
        if(!spread || p.phase==PassPractice::Ready || p.phase>PassPractice::Flight || p.loose || p.ended)return;
        for(int j:{1,2,3})
        {
            if((j==2 && meshRunner>=0 && p.script>=0 && Calls::Off[p.script].action==Calls::Double) || j==meshRunner || (j==3 && (exchange || !hasBack)) || j==g.receiver || j==simulated || g.m[j].down>0)continue;
            auto& a=g.m[j];
            const V target=p.routeFor(j,g.clock);
            const V lead=(p.routeFor(j,g.clock+.08f)-target)*12.5f;
            const V wish=lead+(target-a.p)*5.f;
            const V delta=wish.unit()*lo(8.35f,wish.length())-a.v;
            a.v=a.v+delta.unit()*lo(25.f*dt,delta.length());
            a.p=a.p+a.v*dt;
        }
    }
    int readField(const Drive& g) const
    {
        int best=1;
        float high=-100;
        for(int j:{1,2,3})
        {
            if(!enabled(j) || g.m[j].down>0)continue;
            const V point=g.m[j].p+g.m[j].v*.46f;
            float space=7;
            for(int k:Defense)
                if(defender(k) && (k==8 || spread))space=lo(space,(point-g.m[k].p-g.m[k].v*.32f).length());
            const float score=space+.14f*(point.y-g.spot)+.016f*g.ability(j).hands-(j==3?3.f:0.f);
            if(score>high){best=j;high=score;}
        }
        return best;
    }
    bool sackEligible=false;
    bool hasBack=true, run=false, exchange=false, flag=false, automatic=false;
    float highlight=0;
    bool rare=false,crowded=false;
    void catchBeat(float probability,bool won)
    {
        if(won && probability>0 && probability<.25f) { rare=true;highlight=1.8f; }
    }
    float replaySpeed() const
    {
        float u=limit(1-highlight/.7f,0,1);
        return .085f+.915f*u*u*(3-2*u);
    }
    float autoRelease=1,hold=0;
    bool readyToPass(const Drive& g,bool sensePressure) const
    {
        if(g.clock>=autoRelease)return true;
        if(!sensePressure || g.clock<1.55f)return false;
        for(int j:Defense)
        {
            if(!defender(j) || g.block[j].other>=0 || g.m[j].down>0)continue;
            const V gap=g.m[j].p-g.m[0].p;
            // The QB reacts to an immediate threat. Earlier pressure still
            // leaves time for a user to close during the throwing motion.
            const float closingSpeed=-Drive::dot(gap.unit(),g.m[j].v-g.m[0].v);
            if(closingSpeed>0 && gap.length()<lo(4.9f,1.06f+.32f*closingSpeed))return true;
        }
        return false;
    }
    float mesh=0, afterMesh=0, flagTime=0;
    int chosen=-1,gloveSlot=-1;
    float seek[16]{}, cooldown[16]{};
    V intercept[16]{};
    float reachZ[16]{};
    int recoverySteps=0;
    void attack(Drive& g,const PassPractice& p,int j,float dt,bool steer)
    {
        auto& m=g.m[j];
        if(j==Back && !hasBack)return;
        const float speed=j==0?6.7f:7.95f;
        const float left=p.looseTarget(g,m,speed,intercept[j]);
        const V delta=intercept[j]-m.p;
        const float gap=delta.length();
        if(p.loose && gap>lo(4.f,1.65f+left*speed))
        {
            seek[j]=0;
            if(steer)approach(m,m.p,0,18,dt);
            return;
        }
        if(steer)approach(m,intercept[j]-delta.unit()*.43f,speed,32,dt);
        reachZ[j]=p.heightAt(g.travel+left);
        seek[j]=limit((2.3f-gap)/1.3f,0,1)*limit((.40f-left)/.25f,0,1);
    }
    float turn=0;
    bool diveContact=false;
    // Pick a user on the return path. The closest physical contact can
    // still belong to someone else, including a trailing receiver.
    int returnControl(const Drive& g) const
    {
        const auto& runner=g.m[g.carrier];
        V path=runner.v.y<-.75f?runner.v.unit():V{0,-1};
        int best=-1;
        float fastest=1e6f;
        for(int j:Offense)
        {
            if(!enabled(j))continue;
            const auto& m=g.m[j];
            if(m.down>0)continue;
            const auto offset=m.p-runner.p;
            const float ahead=Drive::dot(offset,path);
            const float pace=j==0?6.7f:7.95f;
            // Allow a wrap already in reach, even from the trailing shoulder.
            if(offset.length()<1.18f) return j;
            float eta=8.f+offset.length()/pace;
            for(int k=1;k<=48;k++)
            {
                const float t=k*.075f;
                const auto spot=runner.p+path*lo(7.5f*t,runner.p.y);
                const auto lead=m.p+m.v*lo(t,.14f);
                if((spot-lead).length()<=.86f+pace*hi(0,t-.13f)){eta=t;break;}
            }
            if(ahead<-.45f)eta+=2.f;
            if(eta<fastest) {fastest=eta;best=j;}
        }
        return best>=0?best:pursuer(g);
    }
    // Give each free blocker a distinct pursuit lane.
    int escortStep(Drive& g,int guard,int busy,float pace,float dt,int* claimed=nullptr,int* knocked=nullptr)
    {
        const bool pick=defense(guard);
        lunge[guard]=hi(0,lunge[guard]-dt);
        escortTarget[guard]=-1;
        int threats=0;
        if(pick){for(int j:Offense)if(enabled(j))threats|=1<<j;}
        else for(int j:Defense)if(defender(j) && (spread || j==8 || j==9))threats|=1<<j;
        const int opponent=g.block[guard].other;
        if(fumbled || g.m[guard].down>0 || (busy&(1<<guard)) ||
           (opponent>=0 && (busy&(1<<opponent))))
        {
            g.detach(guard,.12f);
            return -1;
        }
        int joined=-1;
        if(opponent<0)
        {
            V goal;
            const int allowed=g.block[guard].shed>0?0:threats & ~busy & ~(claimed?*claimed:0);
            int j=g.returnAssignment(guard,allowed,pick?-1:1,goal);
            if(spread)
            {
                // A trailer gaining on the runner can beat the downfield
                // screen. Turn the nearest escort back across that path.
                const auto& runner=g.m[g.carrier];
                const V lane=(runner.v+V{0,pick?-3.f:3.f}).unit();
                float best=4.8f;
                for(int k:PlayersOnField)
                {
                    if(!(allowed&(1<<k)) || g.block[k].other>=0 || g.block[k].shed>0 || g.m[k].down>0)continue;
                    const auto& threat=g.m[k];
                    const V d=runner.p-threat.p;
                    if(Drive::dot(d,lane)<.1f || d.length()>5.7f || Drive::dot(threat.v,d.unit())<2.f)continue;
                    const V cut=threat.p+threat.v*.18f+d.unit()*.42f;
                    float cost=(cut-g.m[guard].p).length()+.3f*d.length();
                    if(cost<best){best=cost;goal=cut;j=k;}
                }
                escortTarget[guard]=j;
            }
            if(claimed && j>=0)*claimed|=1<<j;
            auto& ally=g.m[guard];
            if(spread && j>=0 && g.block[guard].shed<=0)
            {
                const V gap=g.m[j].p-ally.p;
                if(gap.length()<1.85f && gap.length()>.94f && Drive::dot(ally.v-g.m[j].v,gap.unit())>2.5f)
                    lunge[guard]=.23f;
                if(lunge[guard]>0) goal=g.m[j].p;
            }
            approach(ally,goal,pace,34.f,dt);
            if(j>=0 && (g.m[j].p-ally.p).length()<=.97f &&
               (g.m[j].p-g.m[g.carrier].p).length()>.70f)
            {
                const int fallen=g.truck(guard,j);
                if(fallen>=0)
                {
                    if(knocked)*knocked=fallen;
                    lunge[guard]=0;
                    return -1;
                }
                g.punch(guard,j);
                joined=g.block[guard].other;
            }
        }
        if(g.block[guard].other>=0)
        {
            for(int j:{guard,g.block[guard].other})
            {
                auto& p=g.m[j];
                if(j!=guard || opponent>=0)p.p=p.p+p.v*dt;
                p.p.x=limit(p.p.x,-Sideline+.1f,Sideline-.1f);
                p.p.y=limit(p.p.y,-BackLine,FieldLength+BackLine);
            }
            g.resolveBlocks(dt,guard);
        }
        return joined;
    }
    int pursuer(const Drive& g,int current=-1) const
    {
        int best=1;
        auto value=[&](int j){
            const auto& m=g.m[j];
            const auto delta=m.p-g.m[g.carrier].p;
            return (m.down>0?200.f:g.block[j].other>=0?100.f:0.f)+delta.length()+.36f*(delta+(m.v-g.m[g.carrier].v)*.19f).length()-(current==j?.32f:0.f);
        };
        for(int j : Offense)
            if(enabled(j) && value(j)<value(best))best=j;
        return best;
    }
    float draw=-1, chance=0;
    float closing=0, velocityChange=0, afterWhistle=0, gather=0;
    V entrySpeed{}, prior[16]{};
    bool havePrior=false;
    BodyStability stability[16]{};
    float bump[16]{};
    int impacts=0, friendly=0, pile=0;
    int scoop=-1;
    float pickup=0;
    V pickupPoint{};
    float pickupHeight=0;
    bool pickInGoal=false;
    int spills=0, interceptedBy=-1;
    BallMotion looseBall{};
    bool burst=false, fumbled=false;
    V spill{}, velocity{};
    float height=0,up=0,age=0;
    int hops=0,recovered=-1;
    static float contactChance(float adjusted,bool quarterback)
    {
        // Live QBs previously used 2x. Triple that final chance after
        // contact, ball protection and strip modifiers, with one draw.
        return quarterback?lo(1.f,6.f*adjusted):adjusted;
    }
    static float fumbleRisk(const Skill& carrier,const Skill& opponent,bool qb,bool big,float approachSpeed=0,float change=0)
    {
        const float protection=qb?carrier.pocket:carrier.secure;
        const float base=limit(.025f+.000475f*(75-protection)+.000275f*(opponent.impact-75),.006f,.063f);
        // Only inward speed counts. Sample velocity loss over the first
        // 100 ms, before the ground or get-up can distort the measurement.
        const float close=limit((approachSpeed-3.f)/13.f,0,1);
        const float shock=limit((change-1.f)/10.f,0,1);
        return lo(.34f,base*(1+1.15f*close*close+1.65f*shock*shock)*(big?2:1));
    }
    static V approach(Man& m,V goal,float pace,float accel,float dt)
    {
        const V offset=goal-m.p;
        const V want=offset.unit()*lo(pace,offset.length()*5);
        const V diff=want-m.v;
        m.v=m.v+diff.unit()*lo(diff.length(),dt*accel);
        m.p=m.p+m.v*dt;
        m.p.x=limit(m.p.x,-Sideline+.1f,Sideline-.1f);
        m.p.y=limit(m.p.y,-BackLine,FieldLength+BackLine);
        return offset;
    }
    void setup(Drive& g,float side,bool withBack=true)
    {
        *this={};
        hasBack=withBack;
        if(!hasBack){g.m[Back].v={};return;}
        auto& rb=g.m[Back];
        // Receiver cycling may select the starting back. Keep all roles unique.
        if(rb.id==g.m[1].id)
            for(int j=0;j<10;++j)
                if(j!=g.m[0].id && j!=g.m[1].id &&
                    (rb.id==g.m[1].id || g.skill[0][j].secure>g.skill[0][rb.id].secure))rb.id=j;
        rb.p=g.m[0].p+V{-1.38f*side,-1.55f};rb.v={};
    }
    bool meshStep(Drive& g,float side,float dt)
    {
        if(!hasBack)return false;
        auto& rb=g.m[Back];const auto& qb=g.m[0];
        if(spread && !exchange)return false;
        const float near=exchange?.52f:1.33f;
        const V goal=qb.p+V{-side*near,exchange?-.06f:-1.35f}+qb.v*.09f;
        approach(rb,goal,exchange?8.5f:7.f,28.f,dt);
        if(!exchange)return false;
        mesh+=dt;
        return mesh>.17f && (qb.p-rb.p).length()<.93f;
    }
    int nearest(const Drive& g,int runner,bool two,int current=-1) const
    {
        const int primary=Cornerback::Slot;
        if(!two && !spread)return primary;
        auto score=[&](int j)
        {
            const V delta=g.m[runner].p-g.m[j].p;
            return (g.m[j].down>0?200.f:g.block[j].other>=0?100.f:0.f)+delta.length()+.32f*(delta+(g.m[runner].v-g.m[j].v)*.13f).length()-(current==j?.34f:0.f);
        };
        int best=primary;
        for(int j:Defense)if(defender(j) && (spread || j==Help) && score(j)<score(best))best=j;
        return best;
    }
    void drop(V point,float z,V initial,float side)
    {
        fumbled=true;spill=point;height=hi(.22f,z);age=0;
        recovered=scoop=-1;pickup=gather=0;hops=0;++spills;
        velocity=initial*.68f+V{side*2.45f,1.6f};up=2.35f;
        looseBall.strip(velocity,side);
    }
    void looseStep(Drive& g,float dt)
    {
        age+=dt;
        if(recovered>=0)return;
        // Turf contact never settles possession of a fumble.
        looseBall.integrateBall(spill,height,velocity,up,hops,dt);
        g.ball=spill;g.z=height;
    }

};
}
