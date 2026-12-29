#include "../Unreal/Rushyard/Source/Rushyard/ReactionMoves.h"
#include <cassert>
#include <cmath>
#include <cstring>

using namespace Yard::Emotion;

int main()
{
    Context c{};
    c.t=.5f;
    assert(!reactionName(-1)[0] && !reactionName(50)[0]);
    assert(!reaction(-1,c).arm[1].weight && !reaction(50,c).height);
    for(int i=0;i<36;++i)
    {
        if(i%25>=11) { assert(!reactionName(i)[0]); continue; }
        assert(reactionName(i)[0]);
        for(int j=0;j<i;++j) assert(std::strcmp(reactionName(i),reactionName(j))!=0);
        float last=0;
        for(const auto& b:Reactions::moves[reactionIndex(i)].beats)
        {
            assert(b.time>last && b.time<100);
            last=b.time;
        }
        c={};
        float armMotion=0,headMotion=0,kneeMotion=0;
        Pose prev{};
        for(int frame=0;frame<=240;++frame)
        {
            c.t=frame/240.f;
            c.sign=1;
            c.ball=false;
            c.speed=0;
            const Pose p=reaction(i,c);
            c.sign=-1;
            const Pose q=reaction(i,c);
            assert(std::abs(p.twist+q.twist)<.001f && std::abs(p.side+q.side)<.001f);
            assert(p.arm[0].lift==q.arm[1].lift && p.leg[1].shin==q.leg[0].shin);
            assert(std::abs(p.lean)<=32 && std::abs(p.headYaw)<=40 && p.height<=0 && p.height>=-8);
            if(frame==0 || frame==240) assert(!p.arm[1].weight && !p.height && !p.headPitch);
            for(int k=0;k<2;++k)
            {
                const Arm a=p.arm[k],b=prev.arm[k];
                assert(a.lift>=-35 && a.lift<=165 && a.elbow>=0 && a.elbow<=125);
                assert(a.weight>=0 && a.weight<=1 && p.leg[k].shin<=0);
                const float delta=std::abs(a.weight*a.lift-b.weight*b.lift);
                assert(delta<12);
                if(frame>40 && frame<180)
                {
                    armMotion+=delta+std::abs(a.spread-b.spread);
                    kneeMotion+=std::abs(p.leg[k].shin-prev.leg[k].shin);
                }
            }
            headMotion+=std::abs(p.headPitch-prev.headPitch)+std::abs(p.headYaw-prev.headYaw);
            prev=p;
            c.sign=1;
            c.ball=true;
            c.speed=6.5f;
            c.turn=.7f;
            c.stride=frame*.025f;
            c.look=-35;
            const Pose r=reaction(i,c);
            assert(!r.arm[1].weight && !r.leg[0].thigh && !r.leg[1].thigh && !r.height);
            c.look=c.turn=0;
        }
        assert(armMotion>5 && headMotion>10 && kneeMotion>2);
    }
}
