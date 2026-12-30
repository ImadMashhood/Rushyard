#pragma once
#include <cmath>
#include "Drive.h"

namespace Yard::Calls
{
// Entries 0-7 retain the original catch and release families.
enum Route { Fly,Slant,Out,Dig,Post,Corner,Curl,Drag,Stick,Hitch,Flat,Wheel,
             Fade,Seam,FlagPost,Sluggo,Cross,Angle,Bubble,Tunnel,Screen,Leak,
             Swing,Shallow,DeepOut,Spot,Hook,Over,Whip,Delay,Trail };
struct Cut { float stem,x,y,end; int family; float delay=0; };
inline constexpr Cut Cuts[]={
 {46,0,1,46,0},{4,-.76f,.65f,29,1},{6,1,.04f,14,2},{10,-1,.06f,32,3},
 {12,-.62f,.785f,36,4},{12,.48f,.877f,30,5},{11,-.23f,-.60f,14,6},{2,-.98f,.19f,25,7},
 {5,.83f,.08f,7,2},{5,0,-1,6,6},{1,1,.04f,11,2},{1,.94f,.32f,35,5},
 {3,.26f,.96f,32,0},{6,-.14f,.99f,42,0},{9,.71f,.71f,38,4},{4,-.75f,.66f,37,1},
 {7,-.88f,.47f,36,3},{3,-.74f,.67f,17,1},{0,.93f,-.36f,6,2},{1,-.94f,-.33f,6,7},
 {0,.94f,.32f,9,2,.38f},{2,.85f,.53f,18,5,.48f},{0,.88f,.46f,14,2,.23f},
 {3,-1,.01f,21,7},{13,1,.08f,20,2},{5,-.5f,.4f,9,1},{9,-.1f,-.95f,10,6},
 {12,-.82f,.56f,40,3},{2,-.86f,.51f,14,2},{6,0,1,19,0,.39f},{2,.82f,.55f,13,1}
};
enum Set {Spread, Tight, Bunch, Trips, Wide, Stack, Split};
enum Action {Drop,Fake,Boot,Roll,Reverse,Double,Flicker,HalfPass,SlotPass,Lateral,Jet,Inside,Outside,Draw,Keep,Sweep,Counter,Read,Power};
struct Call {const char* name; Set set; Route tree[4]; int first; Action action=Drop;};
inline constexpr Call Off[]={
 {"Slant",Spread,{Slant,Fly,Corner,Swing},1},{"Speed out",Wide,{Out,Post,Fly,Angle},1},
 {"Drag",Spread,{Drag,Corner,Curl,Flat},1},{"Curl",Tight,{Curl,Slant,Hook,Swing},1},
 {"Stick",Trips,{Fly,Slant,Stick,Flat},6},{"Spacing",Wide,{Hitch,Spot,Stick,Swing},2},
 {"Hitch",Stack,{Hitch,Hitch,Seam,Angle},1},{"Quick cross",Split,{Drag,Shallow,Fly,Swing},2},
 {"Go",Spread,{Fly,Dig,Out,Swing},1},{"Post",Wide,{Post,Drag,Dig,Wheel},1},
 {"Corner",Bunch,{Corner,Curl,Drag,Flat},1},{"Dig",Wide,{Dig,Corner,Post,Swing},1},
 {"Four verticals",Wide,{Fly,Fly,Seam,Delay},6},{"Post wheel",Trips,{Post,Dig,Wheel,Flat},6},
 {"Deep cross",Split,{Over,Cross,Fade,Leak},1},{"Hail Mary",Wide,{Seam,Seam,Fly,Wheel},1},
 {"Mesh",Spread,{Shallow,Drag,Corner,Swing},2},{"Levels",Trips,{Dig,Post,Drag,Flat},6},
 {"Dagger",Split,{Dig,Out,Seam,Angle},1},{"Flood",Stack,{Fade,Curl,Out,Leak},6},
 {"Curl flat",Spread,{Curl,Slant,Flat,Swing},1},{"Drive",Trips,{Cross,Drag,Shallow,Wheel},1},
 {"Double move",Wide,{Sluggo,Dig,Corner,Angle},1},{"Corner post",Tight,{FlagPost,DeepOut,Drag,Swing},1},
 {"Back screen",Spread,{Fade,Fly,Slant,Screen},3},{"Tunnel",Wide,{Tunnel,Post,Out,Leak},1},
 {"Bubble",Trips,{Slant,Fly,Bubble,Angle},6},{"Bootleg",Tight,{Corner,Over,Flat,Swing},1,Boot},
 {"Rollout",Stack,{DeepOut,Drag,Flat,Swing},6,Roll},{"Play action shot",Tight,{Post,Fly,Cross,Leak},1,Fake},
 {"Slip screen",Split,{Seam,Fade,Whip,Leak},3,Fake},{"Boot flood",Trips,{Fly,Cross,Out,Swing},6,Boot},
 {"Reverse",Tight,{Fly,Slant,Drag,Flat},6,Reverse},{"Double reverse",Split,{Fly,Whip,Drag,Flat},2,Double},
 {"Flea flicker",Spread,{Fly,Over,Seam,Delay},1,Flicker},{"Halfback pass",Tight,{Post,Out,Seam,Flat},1,HalfPass},
 {"Slot pass",Bunch,{Corner,Cross,Flat,Leak},2,SlotPass},{"Hook and lateral",Trips,{Hook,Fly,Trail,Swing},1,Lateral},
 {"Jet sweep",Stack,{Post,Fly,Drag,Flat},6,Jet},{"Fake reverse",Tight,{Sluggo,Over,Whip,Screen},1,Boot},
 {"Short yardage",Tight,{Stick,Slant,Hitch,Flat},6},{"Goal line",Bunch,{Fade,Slant,Whip,Leak},6},
 {"Backed up",Spread,{Slant,Hitch,Out,Swing},2},{"Sideline stop",Wide,{DeepOut,Out,Corner,Flat},1},
 {"Two point look",Stack,{Slant,Whip,Flat,Angle},3},{"Red zone fade",Wide,{Fade,Stick,Drag,Flat},1},
 {"Chain mover",Trips,{Hook,Dig,Spot,Swing},2},{"Need twenty",Wide,{Over,FlagPost,Seam,Leak},2},
 {"Inside zone",Spread,{Slant,Fly,Drag,Flat},3,Inside},{"Outside zone",Tight,{Fly,Post,Out,Flat},3,Outside},
 {"Delayed draw",Wide,{Fly,Fly,Seam,Delay},3,Draw},{"QB keeper",Spread,{Out,Slant,Drag,Swing},0,Keep},
 {"Sweep",Bunch,{Out,Fly,Flat,Screen},3,Sweep},{"Counter",Split,{Slant,Out,Drag,Flat},3,Counter},
 {"Read option",Tight,{Fly,Post,Seam,Flat},3,Read},{"Power",Stack,{Dig,Drag,Out,Flat},3,Power}
};
struct Defense {const char* name; int shade,rush;float delay;};
inline constexpr Defense Def[]={
 {"Inside shade",1,-1,0},{"Outside shade",2,-1,0},{"Off man",3,-1,0},{"Underneath",1,-1,0},
 {"Two deep",2,-1,0},{"Three deep",3,-1,0},{"QB spy",1,-1,0},{"Edge contain",2,-1,0},
 {"Mike blitz",1,10,0},{"Slot blitz",2,13,0},{"Safety blitz",3,9,0},{"Zone blitz",3,10,.18f},
 {"Delay blitz",2,10,.82f},{"Corner blitz",1,8,0},{"Edge overload",1,13,.10f},{"Cross fire",3,9,.44f}
};
inline constexpr int size(bool defense){return defense?int(sizeof(Def)/sizeof(*Def)):int(sizeof(Off)/sizeof(*Off));}
inline constexpr int index(int j){return j==2?1:j==6?2:j==3?3:0;}
inline constexpr int token(int i,int j){return Cuts[Off[i].tree[index(j)]].family;}
inline constexpr bool ground(int i){return i>=0 && (Off[i].action>=Jet || Off[i].action==Reverse || Off[i].action==Double);}
inline constexpr bool relay(int i){return i>=0 && ((Off[i].action>=Reverse && Off[i].action<=SlotPass) || Off[i].action==Jet);}
inline constexpr float lane(int i)
{
    switch(Off[i].action)
    {
        case Inside:return -1.95f;case Outside:return 5.9f;case Sweep:return 9.f;
        case Counter:return -5.6f;case Read:return -3.5f;case Power:return 2.35f;
        case Jet:case Reverse:return -8.f;case Double:return 8.f;
        default:return 0.f;
    }
}
// Keep the mesh point intact on exchanges, play action and designed screens.
inline bool canFlex(int i){return i>=0 && !ground(i) && !relay(i) && Off[i].action!=Fake && Off[i].tree[3]!=Screen;}
inline Route routeType(int i,int j,bool split)
{
    return j==3 && split && canFlex(i)?(i%4==0?Slant:i%4==1?Fly:i%4==2?Curl:Dig):Off[i].tree[index(j)];
}
inline V start(int i,int j,bool split=false)
{
    constexpr float align[][3]={{7,-9,3.15f},{5,-5,2.6f},{6,-8,4.45f},{9,-8,5.35f},{11,-11,4.45f},{6,-9,5.75f},{8,-8,-3.8f}};
    const Set s=Off[i].set;
    if(Off[i].action==Double && j==6)return {3.05f,-2.35f};
    if(Off[i].action==Double && j==2)return {-4.5f,-1.55f};
    if(Off[i].action==SlotPass && j==6)return {3.35f,-2.15f};
    if(j==3 && split && canFlex(i))return {-13.55f,-1.25f};
    if(j==3)return {-1.38f,-4.95f};
    if(j==0)return {0,-3.4f};
    return {align[s][index(j)],j==6?(s==Stack?-2.1f:-.95f):0.f};
}
inline V route(int i,int j,float t,float side,float spot,bool split=false)
{
    // Outside the numbers the back needs room to turn upfield.
    const auto r=routeType(i,j,split);
    const auto cut=Cuts[r];
    V p=start(i,j,split);
    const float sign=p.x<0?-1.f:1.f;
    t=hi(0,t-cut.delay);
    const float d=lo(cut.end,7.95f*(t-.32f*(1-std::exp(-t/.32f))));
    auto bend=[&](float at){const float u=d-at;return u<-1?0.f:u>1?u:.25f*(u+1)*(u+1);};
    const float turn=cut.stem==0?d:bend(cut.stem);
    p=p+V{sign*cut.x*turn,d+(cut.y-1)*turn};
    if(r==Wheel || r==FlagPost || r==Sluggo || r==Whip)
    {
        const float next=bend(cut.stem+(r==Whip?2.5f:r==Wheel?6.f:4.f));
        const V finish=r==FlagPost?V{-.65f,.76f}:r==Whip?V{1,.02f}:V{0,1};
        p=p+V{sign*(finish.x-cut.x)*next,(finish.y-cut.y)*next};
    }
    // Smooth, continuous projection onto the playable field, preserving room for a plant.
    return {limit(p.x*side,-Sideline+.75f,Sideline-.75f),limit(spot+p.y,-EndZone+.68f,FieldLength+EndZone-.85f)};
}
}
