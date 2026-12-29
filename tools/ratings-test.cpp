#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/PassPractice.h"
#include <cmath>

// Paired plays change only one grade. Keep the ball path deterministic.
static Drive rollout(float speed,int moving)
{
    Drive d; configure(d,0,1);
    PassPractice p;
    p.setup(d,PassPractice::Go,1);
    d.skill[0][d.m[0].id].moving=moving;
    p.snap(d);
    for(int i=0;i<56;++i) p.step(d,Step);
    p.fire(d);
    for(int i=0;i<20;++i) p.step(d,Step);
    d.m[0].v={speed,0};
    p.launch(d,d.m[0].p,1.85f);
    return d;
}
static Drive sack(int security,int impact)
{
    Drive d; configure(d,0,1);
    d.arcade=true; d.phase=Live;
    d.skill[0][d.m[0].id].pocket=security;
    d.skill[1][d.m[8].id].impact=impact;
    d.m[0].v={0,5};
    d.m[8].p=d.m[0].p+V{0,.85f};
    d.m[8].v={0,-6};
    d.contact(8);
    assert(d.wrap.lead==8);
    return d;
}
int main()
{
    for(auto &club:Scouting) for(auto &r:club)
    {
        for(int n:{r.pass,r.hands,r.cover,r.tackle,r.secure,r.moving,r.pocket,r.jump,r.impact})
            assert(n>=1 && n<=99);
        assert(r.throwGrade(0)==r.pass && r.throwGrade(7)==r.moving);
    }
    auto fixed=rollout(0,50), good=rollout(6.6f,95), poor=rollout(6.6f,50);
    assert(fixed.aim.x==rollout(0,95).aim.x);
    assert(good.duration<poor.duration && good.aim.x<poor.aim.x);
    assert(Scouting[0][4].vertical()>Scouting[0][9].vertical());
    auto hard=sack(50,99), light=sack(50,55), secure=sack(99,99);
    assert(hard.wrap.hitSpeed>light.wrap.hitSpeed && hard.wrap.velocity.y<light.wrap.velocity.y);
    for(auto* game:{&hard,&secure})
    {
        game->wrap.hitSpeed=12;
        game->wrap.age=.10f;
        game->step(Step,{},0,0);
    }
    assert(hard.duel.kind==Drive::Loose && secure.duel.kind==Drive::Free);
    assert(hard.duel.actor[0]==0);
    printf("40 ratings checked. On-run flight %.3f vs %.3f s. Pocket strip and clean hold verified.\n",good.duration-PassPractice::Release,poor.duration-PassPractice::Release);
}
