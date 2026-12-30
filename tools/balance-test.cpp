#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/Scrimmage.h"
#include "../Unreal/Rushyard/Source/Rushyard/Selection.h"
#include "../Unreal/Rushyard/Source/Rushyard/SpecialTeams.h"
#include <random>

int main()
{
    std::mt19937 rng(412);
    for(bool eight:{false,true})
    {
        selectField(eight);
        Drive g;configure(g,0,1);
        Scrimmage b;b.eight=eight;b.spread=true;
        g.m[0].p={0,28};g.spot=32;b.alignLine(g);
        g.punch(4,11);
        int mask=0,j=9;
        for(int i=0;i<(eight?8:7);++i)
        {
            j=Selection::cycle(g,j,true,0);
            assert(defense(j) && !(mask&(1<<j)));
            mask|=1<<j;
        }
        assert(j==9 && (mask&(1<<11)) && (mask&(1<<12)));
        int trips=0;
        for(int n=0;n<10000;++n)
        {
            for(int k=4;k<=6;++k)g.m[k].down=0;
            for(int t=0;t<30;++t)
            {
                const int fallen=b.tripProtection(g,1<<6,[&](int size){return int(rng()%size);});
                if(fallen<0)continue;
                assert(t==29 && (fallen==4 || fallen==5));
                assert(g.m[fallen].down>0 && g.block[fallen].other<0);
                ++trips;
            }
        }
        assert(trips>2350 && trips<2650);
        for(int k=4;k<=6;++k)g.m[k].down=0;
        g.resetContacts();b.alignLine(g);
        g.m[4].p={-1.3f,32};g.m[11].p={-1.25f,32.75f};
        g.punch(4,11);
        for(int t=0;t<24;++t)b.sealLane(g,4,-1.95f,Step);
        assert(g.m[4].p.x>-.65f && g.m[11].p.x>-.65f);
        g.resetContacts();g.carrier=9;g.m[9].p={0,75};
        for(int k=0;k<lineupSize();++k)if(offense(k))g.m[k].p={0,30};
        g.m[1].p={-1,70};g.m[1].v={0,4};
        assert(b.readReturn(g).x>0);
        g.m[1].p.x=1;b.laneTicks=0;b.returnPath={};
        assert(b.readReturn(g).x<0);
        int blocks=0;
        for(int s=0;s<64;++s)
        {
            Drive f;configure(f,s%16,(s+1)%16);
            SpecialTeams k;k.setup(f,SpecialTeams::FieldGoal,65*YardMetres,s);
            k.kick(f,0,.90f,0);
            for(int i=0;i<120 && !k.blocked && k.stage!=SpecialTeams::Done;++i)
                k.step(f,Step,10,(k.place-f.m[10].p).unit(),false);
            blocks+=k.blocked;
        }
        printf("%d per side: rotations, gap and mirrored returns passed, trips %d/10000, straight FG blocks %d/64\n",eight?8:7,trips,blocks);
        assert(blocks>0 && blocks<20);
    }
    for(int n:{2,5,9})
    {
        int calls[16]{};
        for(int roll=0;roll<100;++roll)++calls[Scrimmage::defenseFor(3,float(n),roll)];
        for(int count:calls)assert(count>0);
        if(n==2)assert(calls[6]+calls[7]>20);
        if(n==9)assert(calls[4]+calls[5]>30);
    }
    for(float chance:{.005f,.025f,.05f,.18f,.34f})
    {
        const float previous=lo(1.f,chance*2);
        assert(mag(Scrimmage::contactChance(chance,true)-lo(1.f,3*previous))<.00001f);
        assert(Scrimmage::contactChance(chance,false)==chance);
    }
    puts("QB contact odds tripled up to 100%, other positions unchanged");
    PassPractice p;
    for(float grade:{50.f,75.f,100.f})for(float speed:{0.f,6.6f})
    {
        p.releaseGrade=grade;p.releaseSpeed=speed;
        for(auto type:{PassPractice::Bullet,PassPractice::Touch,PassPractice::Lob})
        {
            p.type=type;
            for(int distance:{10,40,55,75,100})for(float roll:{-1.f,1.f})
            {
                V point{0,distance*YardMetres};
                float seconds=p.seconds(point.length());
                p.deepPlacement({},point,seconds,roll,roll);
                assert(point.length()<=p.carryLimit()+.001f);
                if(distance==10)assert(point.x==0 && point.y==distance*YardMetres);
                else assert(point.x*roll>0 && point.length()/seconds<=24.01f);
            }
        }
        printf("grade %.0f, movement %.1f m/s, max %.1f air yards\n",grade,speed,yards(p.carryLimit()));
    }
}
