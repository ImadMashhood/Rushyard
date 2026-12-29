#pragma once

// Body IDs are shared with tools/physiques.py. Index by the original player
// record, never by the position currently occupied in a formation.
namespace South
{
enum EBuild { Pocket, Speed, Burst, Power };
inline constexpr EBuild Body[4][10]={
    {Power, Speed, Power, Pocket,Speed, Burst, Speed, Speed, Burst, Power},
    {Burst, Speed, Speed, Power, Speed, Power, Power, Burst, Burst, Pocket},
    {Burst, Power, Pocket,Burst, Speed, Speed, Burst, Speed, Speed, Power},
    {Burst, Power, Speed, Power, Burst, Speed, Power, Pocket,Burst, Speed}
};
struct FUniform
{
    const char *Jersey,*Trim,*Yoke,*Shell,*Pants,*Cage,*Light,*RoadPants,*RoadTrim;
};
inline constexpr FUniform Colors[4]={
    {"B51B38","FFAC42","23152F","361635","35152E","FEAC47","FFF3DF","B51B38","B51B38"},
    {"3430AE","B4D7FF","121942","F3F6FF","F3F6FF","282581","F3F6FF","3430AE","3430AE"},
    {"007467","FFBD65","092B30","00897B","0A2028","F9B959","F4F5ED","0A2028","007467"},
    {"67CCFE","FF4E5C","162345","F7F3E9","172643","1A3554","FFF9EE","67CCFE","2E8DDB"}
};
// Tennessee's pale home shirt already supplies the light side. Put the visitors
// in their saturated strip against it, or against the unlockable lime kit.
inline bool Road(int Side,int Host,bool Lime) {return Side && Host!=3 && !Lime;}
}
