#include "../Unreal/Rushyard/Source/Rushyard/ExpressionPlan.h"
#include "../Unreal/Rushyard/Source/Rushyard/ScoreMoves.h"
#include "../Unreal/Rushyard/Source/Rushyard/FlourishMoves.h"
#include "../Unreal/Rushyard/Source/Rushyard/ReactionMoves.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
using namespace Yard::Emotion;
int main(int argc,char**)
{
    std::set<std::string> titles;
    auto list=[&](const char* category,int n,auto name)
    {
        if(argc>1)std::printf("\n### %s\n\n",category);
        for(int i=0;i<n;++i)
        {
            assert(*name(i) && titles.emplace(name(i)).second);
            if(argc>1)std::printf("%d. %s\n",i+1,name(i));
        }
    };
    list("Running flourishes",9,flourishName);
    list("After the whistle",22,[](int i){return reactionName(i<11?i:i+14);});
    list("Touchdowns",10,scoreName);
    Director d;
    int camera=-1,td=-1,trick=-1,previous[16]={};
    std::set<int> scores,runs,gestures,shots;
    for(int play=0;play<1600;++play)
    {
        d.reset();
        int company=play%8;
        d.chooseScore(company);
        auto& s=d.now;
        assert(s.count>=1 && s.count<=company+1);
        s.axis={0,1};
        for(int a=1;a<s.count;++a)for(int b=1;b<a;++b)
            assert((s.mark(a)-s.mark(b)).length()>1.1f);
        const int joined=play%5?s.count-1:0;
        d.settle(joined);
        assert(s.locked && s.count==joined+1);
        assert((s.move<5)==(!joined) && (s.move>=8)==(joined>=3));
        assert(camera!=s.shot && td!=s.move);
        scores.insert(td=s.move);shots.insert(camera=s.shot);
        for(int j=0;j<16;++j)
        {
            const bool win=bool((play+j)%2);
            d.assign(j,win,play%3==0,play%4==0,play%5==0,Yard::defense(j),3);
            const auto& a=s.cast[j];
            assert(a.reaction>=0 && a.reaction%25<11 && a.reaction<36 && (a.reaction<25)==win);
            assert(a.reaction+1!=previous[j]);previous[j]=a.reaction+1;
            assert(a.duration+a.delay<3.2f);
            gestures.insert(a.reaction);
        }
        d.chooseRun(3,6.5f,6,0,1,2);
        assert(s.trick!=trick);
        runs.insert(trick=s.trick);
    }
    assert(shots.size()==5 && scores.size()==10 && gestures.size()==22 && runs.size()==9);
    if(argc==1)std::puts("41 moves and five views reachable, 1600 sequence, no-repeat and arrival checks passed");
}
