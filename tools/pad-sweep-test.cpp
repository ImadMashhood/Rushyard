#include "../Unreal/Rushyard/Source/Rushyard/PadSweep.h"
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace Yard;
using namespace Yard::Pads;
int main(){
    Body a{},b{},pa{},pb{};
    a.add({{0,0},1.46f,.16f}); b.add({{.37f,0},1.46f,.16f});
    pa=a;pb=b;pb.part[0].p.x=-.38f;
    assert(!test(a,b,{},{}).depth);
    auto crossing=test(a,b,{},{},&pa,&pb);
    assert(crossing.depth>.30f && crossing.normal.x<0);
    b.part[0].z=1.85f;pb.part[0].z=1.85f;
    assert(!test(a,b,{},{},&pa,&pb).depth);
    b.part[0]={{.19f,0},1.48f,.084f};
    assert(test(a,b,{},{}).brush);
    int missed=0,extra=0,hits=0;
    for(int z=0;z<60;++z)for(int y=0;y<60;++y){
        const float height=z*.008f,offset=y*.008f;
        b.part[0]={{.4f,offset},1.46f+height,.16f};
        pb=b;pb.part[0].p.x=-.4f;
        bool hit=test(a,b,{},{},&pa,&pb).depth>0;
        bool expected=sq({height,offset})<.32f*.32f;
        if(mag(sq({height,offset})-.32f*.32f)<1e-6f)continue;
        missed+=expected&&!hit; extra+=!expected&&hit;hits+=hit;
    }
    assert(!missed&&!extra);
    Body field[16]{};
    for(int i=0;i<16;++i){
        auto& c=field[i];c.root={.41f*(i%4),.40f*(i/4)};
        for(int k=0;k<25;++k)c.add({c.root+V{float(k%2)*.34f,.02f*k},.24f+.08f*k,.135f});
    }
    auto start=std::chrono::steady_clock::now();float total=0;
    for(int f=0;f<250;f++)for(int i=0;i<16;++i)for(int j=i+1;j<16;++j){
        total+=test(field[i],field[j],{.0003f*f,0},{},field+i,field+j).depth;
    }
    assert(total>0);
    printf("Pad sweep, %d crossings, %d missed, %d false hits. 120 pairs per pass, %.3f ms, sum %.2f\n",hits,missed,extra,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/250,total);
}
