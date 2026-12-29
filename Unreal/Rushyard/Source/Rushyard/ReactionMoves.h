#pragma once
#include "Emotion.h"

namespace Yard::Emotion
{
namespace Reactions
{
// Poses in the same local rig space as the football arm cues.
// Keep the elbows bent slightly even at the end of a reach.
inline constexpr Arm
    Hang{4,8,19,8}, Loose{-8,13,42,9}, Trail{-29,17,64,6},
    Cock{-14,23,103,12}, Belt{-19,36,79,20}, Low{30,13,14,8},
    Pads{44,10,120,43}, Wind{26,29,100,25}, Chin{51,11,111,17},
    Temple{75,18,110,19}, Crown{98,21,100,22}, Ear{63,31,119,12},
    Punch{90,12,9,6}, Mark{65,8,13,4}, Flag{147,15,18,12},
    Sky{162,13,10,4}, Salute{86,44,97,31}, Pump{62,25,85,14},
    Sweep{45,57,21,5}, Wing{55,81,11,3}, Wide{13,62,28,7},
    Curl{27,63,107,9}, Show{58,38,55,8}, Open{23,39,51,7},
    Close{54,6,62,35}, Gather{53,36,70,18}, Pat{83,30,24,8},
    Brace{33,9,13,12}, Pull{13,21,111,17}, Push{101,25,26,9},
    Slash{32,8,71,54}, Fold{24,13,110,51};

struct Beat
{
    float time; // Percent through the reaction.
    Arm lead,off;
    float lean,twist,shift,pitch,yaw;
    float load=0; // Knee flexion in degrees per leg.
    float step=0; // Positive lifts the lead foot. Negative lifts the other.
};
struct Move {const char* name; Beat beats[5];};

// Authored in lead-side space. Each row includes preparation, the action
// and a follow-through. Lead/off arms can be reassigned around a carried ball.
inline constexpr Move moves[]={
    // 0..4 Small wins.
    {"Double nod",{
        {13,Loose,Hang, 2,5,1,6,9}, {23,Wind,Loose,-3,7,2,-12,9,5},
        {34,Pull,Loose, 2,8,2,8,10}, {45,Loose,Hang,-3,4,1,-8,8,3},
        {75,Hang,Loose, 3,1,0,5,0}}},
    {"Tap the badge",{
        {16,Wind,Trail,-3,-7,-2,-4,4,5}, {28,Pads,Loose,4,8,2,8,8},
        {39,Wind,Loose,0,-2,0,3,7}, {48,Pads,Trail,4,9,3,7,15},
        {76,Mark,Hang,0,14,2,1,21}}},
    {"Chin up",{
        {15,Loose,Loose,-6,2,-1,-11,0,5}, {26,Chin,Loose,-2,7,0,-4,6},
        {39,Chin,Belt,6,11,3,14,11}, {56,Pull,Belt,5,12,3,9,15},
        {78,Hang,Loose,1,6,1,4,10}}},
    {"Quiet fist pull",{
        {14,Low,Trail,-4,5,1,-2,2,6}, {28,Show,Trail,-2,11,2,3,4},
        {39,Cock,Wind,3,-10,-2,-6,0,11,8}, {50,Pull,Loose,6,-7,-3,7,-6},
        {74,Loose,Hang,1,2,0,2,1}}},
    {"Look back salute",{
        {15,Loose,Wind,-1,10,1,1,24}, {31,Salute,Trail,4,19,3,6,33,2,-9},
        {43,Salute,Loose,2,20,4,-3,30}, {56,Pat,Loose,1,17,3,5,24},
        {80,Loose,Hang,0,3,0,0,4}}},
    // 5..9 Decisive plays.
    {"Punch the sky",{
        {15,Cock,Wind,-9,-14,-3,-5,-5,15,12}, {31,Sky,Trail,7,13,3,16,16},
        {44,Flag,Loose,4,16,4,12,11,4,-10}, {55,Pull,Pads,-6,-8,-1,-5,1,12},
        {74,Pump,Loose,4,8,1,8,6}}},
    {"Two sky presses",{
        {14,Show,Show,-6,0,0,-3,0,13}, {28,Sky,Flag,6,4,2,14,8},
        {42,Pump,Pump,-2,0,0,3,0,10}, {56,Flag,Sky,7,-5,-2,17,-9},
        {77,Wing,Wing,3,0,0,9,0,4}}},
    {"Power stomp",{
        {14,Wind,Trail,-4,10,2,3,5,6}, {32,Pump,Curl,2,14,-5,5,10,2,39},
        {43,Cock,Cock,-14,-5,3,-12,0,21}, {54,Curl,Curl,3,0,0,9,0,8},
        {76,Wide,Wide,6,4,1,12,13,4}}},
    {"Take a bow",{
        {12,Open,Trail,3,8,2,5,13}, {29,Pads,Trail,4,-4,0,7,5},
        {46,Fold,Trail,-30,-8,0,-6,1,13}, {57,Fold,Trail,-26,-9,0,3,5,11},
        {79,Sweep,Loose,5,12,2,9,17}}},
    {"Hear the stands",{
        {15,Wind,Loose,-2,6,2,3,13}, {29,Ear,Low,-7,19,5,3,29,8,-11},
        {45,Ear,Wide,-4,22,5,6,31,5}, {58,Flag,Show,4,9,2,12,14},
        {78,Pat,Wing,3,-14,-3,8,-23,3,9}}},
    // 10 Defensive stop.
    {"No gain",{
        {14,Wind,Wind,-6,3,1,-7,4,11}, {27,Slash,Fold,-3,-6,0,2,-6,7},
        {37,Wing,Wing,4,4,1,6,14}, {53,Open,Open,2,9,2,2,-11,4},
        {74,Belt,Belt,1,6,2,3,8}}},
    // 25..29 Disappointment.
    {"Slow head shake",{
        {16,Hang,Hang,-2,4,1,-9,8,3}, {31,Loose,Hang,-5,-6,-1,-12,-18,5},
        {48,Hang,Loose,-6,6,2,-11,16,6}, {64,Hang,Hang,-4,-4,1,-10,-11,4},
        {81,Hang,Hang,-3,0,0,-7,0,2}}},
    {"Hands to hips",{
        {15,Low,Hang,-6,-5,-1,-8,-6,6}, {30,Belt,Loose,-4,5,2,-5,7,4},
        {42,Belt,Belt,1,9,4,0,19,2,-6}, {62,Belt,Belt,-4,7,3,-12,10,6},
        {81,Belt,Loose,-4,3,1,-10,2,4}}},
    {"Check the turf",{
        {14,Loose,Hang,-3,5,-2,-12,13,4}, {31,Low,Loose,-12,10,-4,-19,14,8,13},
        {46,Hang,Trail,-10,13,-4,-17,7,7,5}, {58,Hang,Loose,-6,5,1,-14,2,10},
        {76,Loose,Hang,-4,-3,2,-6,-11,4}}},
    {"Rub the helmet",{
        {15,Pull,Hang,-4,4,1,-5,6,4}, {30,Temple,Loose,-7,7,2,-14,9,6},
        {46,Crown,Hang,-8,2,1,-16,-7,8}, {61,Ear,Hang,-6,-5,-1,-11,-14,5},
        {78,Wind,Loose,-3,-2,-1,-7,-4,3}}},
    {"Lost breath",{
        {14,Low,Low,-7,0,0,-8,0,9}, {30,Brace,Brace,-23,2,0,-10,4,18},
        {46,Brace,Brace,-26,-2,-1,-14,-9,21}, {61,Brace,Brace,-21,-4,-2,6,-11,17},
        {82,Loose,Hang,-7,-3,-1,-3,-4,6}}},
    // 30..34 Decisive losses.
    {"Can't believe it",{
        {13,Open,Open,1,4,1,4,6}, {30,Crown,Crown,7,7,3,16,11},
        {47,Crown,Crown,5,-10,-3,11,-18,3}, {63,Temple,Temple,-10,-4,-1,-14,-6,12},
        {82,Wind,Low,-6,1,0,-10,1,6}}},
    {"Throw hands down",{
        {14,Wind,Open,-2,-6,-1,3,-9,4}, {30,Push,Push,5,8,2,10,12},
        {43,Wide,Wide,-15,4,1,-13,5,18}, {54,Trail,Trail,-9,-3,-1,-10,-6,9},
        {76,Hang,Loose,-4,-8,-2,-7,-12,4}}},
    {"Frustrated stamp",{
        {14,Loose,Wind,-3,4,1,-7,6,4}, {30,Cock,Pump,1,-12,-5,-9,3,4,32},
        {40,Low,Trail,-17,14,4,-16,11,19}, {54,Hang,Loose,-9,9,3,-14,8,10},
        {76,Loose,Belt,-4,3,2,-6,-7,5}}},
    {"Ask the sky",{
        {14,Loose,Loose,-3,1,0,-5,0,4}, {33,Open,Open,4,0,0,9,0},
        {49,Wing,Wide,8,7,2,21,6}, {64,Wide,Wing,7,-8,-3,17,-9},
        {81,Hang,Hang,-6,1,0,-9,0,8}}},
    {"Fold in half",{
        {13,Pads,Wind,-3,6,1,-6,8,6}, {29,Chin,Pads,-9,4,1,-13,2,11},
        {45,Temple,Brace,-29,-6,-2,-14,-5,22}, {63,Temple,Brace,-25,-9,-3,-9,-11,19},
        {82,Low,Low,-10,-3,-1,-7,-3,8}}},
    // 35 Defensive miss.
    {"Missed wrap",{
        {14,Sweep,Show,-8,8,2,2,12,8}, {28,Close,Close,-13,2,0,-6,4,14},
        {39,Fold,Fold,-6,-7,-2,-10,-13,9}, {56,Open,Open,1,-11,-4,1,-20,3},
        {77,Hang,Loose,-5,2,0,-11,3,5}}},
};
static_assert(sizeof(moves)/sizeof(moves[0])==22);

inline float unit(float x) {return x<0?0.f:x>1?1.f:x;}
inline float ease(float x) {x=unit(x);return x*x*(3-2*x);}
// Carry velocity through consecutive keys that continue in the same
// direction. Stop at reversals and at either boundary. Harmonic tangents
// avoid overshooting the authored joint limits on unevenly spaced beats.
struct Sample
{
    const Beat &previous,&a,&b,&next;
    float u;
    static float tangent(float left,float right)
    {
        return left*right>0?2*left*right/(left+right):0;
    }
    template<class Access> float curve(Access get) const
    {
        const float x=get(a),y=get(b),dt=b.time-a.time;
        const float delta=y-x;
        const float m=a.time>previous.time?tangent((x-get(previous))*dt/(a.time-previous.time),delta):0;
        const float n=next.time>b.time?tangent(delta,(get(next)-y)*dt/(next.time-b.time)):0;
        return x+delta*ease(u)+u*(1-u)*((1-u)*m-u*n);
    }
    float read(float Beat::*member) const
    {
        return curve([&](const Beat& key){return key.*member;});
    }
    float joint(Arm Beat::*side,float Arm::*member) const
    {
        return curve([&](const Beat& key){return (key.*side).*member;});
    }
};

inline Sample sample(const Move& move,float t)
{
    const Beat* k=move.beats;
    int i=1;
    while(i<4 && t>k[i].time) ++i;
    return {k[i>1?i-2:0],k[i-1],k[i],k[i<4?i+1:4],unit((t-k[i-1].time)/(k[i].time-k[i-1].time))};
}

inline Arm reach(const Move& move,Arm Beat::*side,float time,float weight)
{
    const auto shoulder=sample(move,time);
    const auto wrist=sample(move,time-2.1f);
    return {shoulder.joint(side,&Arm::lift),shoulder.joint(side,&Arm::spread),
            wrist.joint(side,&Arm::elbow),wrist.joint(side,&Arm::inward),weight};
}

inline Pose evaluate(const Move& move,const Context& c,bool loss=false)
{
    Pose p{};
    if(c.t<=0 || c.t>=1) return p;

    // Pace the sequence without skipping keys. At full speed the stride
    // owns the lower body. As the player slows their boots can plant.
    const float power=unit((c.energy-.65f)/.55f);
    const float pace=ease((c.speed-.4f)/4.8f);
    const float plant=1-ease((c.speed-.12f)/1.85f);
    const float gait=std::sin(6.2831853f*c.stride);
    const float t=100*c.t+(power-.5f)*14*c.t*(1-c.t);
    const float fade=ease(t/13)*ease((100-t)/19);
    const float amplitude=fade*(.76f+.26f*power);
    const int primary=c.ball || c.sign<0?0:1;
    const float mirror=primary?1.f:-1.f;
    const auto eyes=sample(move,t+3.5f);
    const auto stance=sample(move,t+1.8f);
    const auto torso=sample(move,t);
    p.arm[primary]=reach(move,&Beat::lead,t-1.3f,fade*(1-.48f*pace));
    if(!c.ball)
        p.arm[1-primary]=reach(move,&Beat::off,t-2.6f,fade*(1-.72f*pace));

    // Shift to one leg before lifting a hand, then let the shoulders
    // settle on an exhale. A losing player's eyes drop ahead of his chest.
    const float gather=ease(t/12)*ease((32-t)/20);
    const float settle=ease((t-48)/28);
    const float exhale=std::sin(t*.104f+c.energy*4);
    const float slump=loss?settle:0;
    const float weight=stance.read(&Beat::shift)+1.25f*gather-.8f*settle;
    const float body=amplitude*(1-.7f*pace);
    p.lean=body*(torso.read(&Beat::lean)+1.25f*exhale-1.8f*gather-3.5f*slump);
    p.twist=body*(mirror*(torso.read(&Beat::twist)-3*gather+2*settle)+pace*(gait*3+c.turn*6));
    p.roll=body*(mirror*weight*.9f-pace*c.turn*4);
    p.headPitch=amplitude*(eyes.read(&Beat::pitch)-6*slump-.9f*exhale);
    const float target=unit((c.look+44)/88)*88-44;
    p.headYaw=amplitude*(mirror*eyes.read(&Beat::yaw)*.81f+target*.32f+pace*c.turn*4);

    const float planted=amplitude*plant;
    const float load=planted*(.5f*stance.read(&Beat::load)+1.6f*gather+.65f*slump);
    const float step=planted*stance.read(&Beat::step);
    p.side=mirror*planted*weight;
    // Idle already has ~36 degrees of knee flexion at a 97 cm hip
    // height. Shorten only by the additional loss of vertical reach
    // in the 44.9 + 49.2 cm leg, and keep the supporting boot flat.
    constexpr float radians=.017453293f;
    p.height=94.1f*(std::cos((18+load)*radians)-std::cos(18*radians));
    p.forward=plant*(-.10f*p.lean-.19f*load);
    for(int k=0;k<2;++k)
    {
        const float lift=(k==primary?step:-step);
        const float raised=lift>0?lift:0;
        // Counter the pelvis travel at planted cleats, fading out
        // that compensation as the free knee rises.
        const float counter=(1-ease(raised/15))*.65f; // Degrees per cm.
        p.leg[k]={1.046f*load+raised-counter*p.forward,-2*load-1.52f*raised,
                  -.55f*raised,.15f*raised-(k?1.f:-1.f)*counter*p.side};
    }
    return p;
}
} // namespace Reactions

// Keep negative reaction IDs 25..35 for the scoreboard and player logic.
constexpr int reactionIndex(int id)
{
    return id>=0 && id<11 ? id : id>=25 && id<36 ? id-14 : -1;
}

inline Pose reaction(int id,const Context& c)
{
    return reactionIndex(id)>=0 ? Reactions::evaluate(Reactions::moves[reactionIndex(id)],c,id>=25) : Pose{};
}
inline const char* reactionName(int id)
{
    return reactionIndex(id)>=0 ? Reactions::moves[reactionIndex(id)].name : "";
}
} // namespace Yard::Emotion
