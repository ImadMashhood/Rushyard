#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/Selection.h"

int main()
{
    int checks=0;
    for(bool narrow:{false,true})
    {
        selectField(narrow);
        Drive g;
        configure(g,0,1);
        PassPractice p;
        p.setup(g,PassPractice::Go,1);
        auto focus=[&](){return Selection::target(g,p,false,{});};
        assert(focus().x==0 && focus().y==g.spot);
        p.snap(g);
        g.carrier=0;
        g.m[0].p={-4,11};
        assert(focus().x==-4 && focus().y==11);
        p.fire(g);
        assert(focus().x==-4); // Windup. Ball still held.
        p.airborne=true;
        p.meet={6,32};g.aim={5,37};
        p.catchTime=g.travel+.6f;
        assert(focus().x==6 && focus().y==32);
        p.loose=true;p.catchTime=g.travel;
        assert(focus().x==5 && focus().y==37);
        assert(Selection::target(g,p,true,{4,9}).y==9);
        g.passing=false;g.carrier=10;g.m[10].p={-6,29};
        assert(focus().x==-6 && focus().y==29);
        const auto anchor=focus();
        for(bool defensive:{false,true})
        {
            const int first=defensive?7:0, second=first+1,third=first+2;
            for(int j=0;j<MaxPlayers;++j)
            {
                g.m[j].p=anchor+V{15,0};
                g.m[j].down=0;
                g.block[j].other=-1;
            }
            g.m[CenterSlot].p=g.m[DeepSlot].p=anchor;
            g.m[first].p=anchor+V{-1,0};
            g.m[second].p=anchor+V{1,0};
            g.m[third].p=anchor+V{.3f,0};
            const auto closest=[&](int current,unsigned mask=0){
                return Selection::closest(g,anchor,current,defensive,mask);
            };
            const int extra=defensive?DeepSlot:CenterSlot;
            assert(closest(first)==(narrow?extra:third));
            g.m[extra].down=1;
            assert(closest(third)==first); // Stable tie.
            assert(closest(second)==third);
            g.m[third].down=.1f;
            assert(closest(second)==first);
            g.block[first].other=defensive?4:11;
            assert(closest(second)==first+3);
            g.m[third].down=0;
            assert(closest(second,1u<<third)==first+3);
            assert(closest(second,0xffffu)==second);
            // Repeated switch presses re-evaluate the live positions.
            for(int j=0;j<lineupSize();++j)if(defense(j)==defensive)
            {
                g.m[j].down=0;g.block[j].other=-1;
                g.m[j].p=anchor;
                const int current=j==second?first:second;
                assert(closest(current)==j);
                g.m[j].p=anchor+V{9,0};
                ++checks;
            }
        }
    }
    printf("Nearest switches passed all %d slots, blocked/pinned ties, loose ball, pre-snap, flight, tips and interception returns.\n",checks);
}
