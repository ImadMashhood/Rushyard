#pragma once
#include "Rosters.h"

// Body IDs are shared with tools/physiques.py. Index by the original player
// record, never by the position currently occupied in a formation.
namespace South
{
enum EBuild { Pocket, Speed, Burst, Power };
inline constexpr EBuild Body[Yard::ClubCount][10]={
    {Power, Speed, Power, Pocket,Speed, Burst, Speed, Speed, Burst, Power},
    {Burst, Speed, Speed, Power, Speed, Power, Power, Burst, Burst, Pocket},
    {Burst, Power, Pocket,Burst, Speed, Speed, Burst, Speed, Speed, Power},
    {Burst, Power, Speed, Power, Burst, Speed, Power, Pocket,Burst, Speed},
    {Pocket, Burst, Power, Power, Speed, Burst, Speed, Power, Power, Burst},
    {Power, Burst, Burst, Power, Power, Burst, Power, Burst, Power, Pocket},
    {Speed, Pocket, Power, Power, Speed, Speed, Burst, Burst, Power, Burst},
    {Burst, Burst, Speed, Burst, Power, Power, Power, Burst, Power, Pocket},
    {Pocket, Burst, Burst, Burst, Power, Speed, Power, Power, Power, Speed},
    {Speed, Pocket, Power, Speed, Power, Power, Power, Speed, Burst, Burst},
    {Speed, Burst, Burst, Burst, Power, Burst, Power, Power, Burst, Pocket},
    {Power, Power, Burst, Power, Speed, Burst, Power, Speed, Power, Pocket},
    {Power, Power, Speed, Power, Power, Burst, Burst, Burst, Power, Pocket},
    {Power, Burst, Pocket, Power, Burst, Power, Burst, Speed, Power, Speed},
    {Burst, Power, Power, Power, Burst, Burst, Speed, Burst, Burst, Pocket},
    {Burst, Power, Power, Power, Burst, Burst, Speed, Burst, Speed, Pocket}
};
struct FUniform
{
    const char *Jersey,*Trim,*Yoke,*Shell,*Pants,*Cage,*Light,*RoadPants,*RoadTrim;
};
inline constexpr FUniform Colors[Yard::ClubCount]={
    {"B51B38","FFAC42","23152F","361635","35152E","FEAC47","FFF3DF","B51B38","B51B38"},
    {"3430AE","B4D7FF","121942","F3F6FF","F3F6FF","282581","F3F6FF","3430AE","3430AE"},
    {"007467","FFBD65","092B30","00897B","0A2028","F9B959","F4F5ED","0A2028","007467"},
    {"67CCFE","FF4E5C","162345","F7F3E9","172643","1A3554","FFF9EE","67CCFE","2E8DDB"},
    {"1742B7","F54943","0A1944","F4F6FF","0A1944","F54943","F6F8FF","1742B7","1742B7"},
    {"008088","FF8B3F","07394B","F8FFFF","07394B","FF8B3F","F6F8FF","008088","008088"},
    {"122453","FA4045","08102C","BDC9D5","08102C","FA4045","F6F8FF","122453","122453"},
    {"006449","C6FFB0","062D29","027A50","062D29","C6FFB0","F6F8FF","006449","006449"},
    {"522090","E8BB60","19112F","201231","19112F","E8BB60","F6F8FF","522090","522090"},
    {"CE430D","FFFFF0","1F1921","F4550F","1F1921","FFFFF0","F6F8FF","CE430D","CE430D"},
    {"522B20","FF762B","2D1913","FB6810","2D1913","FF762B","F6F8FF","522B20","522B20"},
    {"1A202B","FFC230","070E19","181923","070E19","FFC230","F6F8FF","1A202B","1A202B"},
    {"D4471A","9DD4F8","112142","15203A","112142","9DD4F8","F6F8FF","D4471A","D4471A"},
    {"C51633","FFBB1F","791929","D21727","791929","FFBB1F","F6F8FF","C51633","C51633"},
    {"171A21","C4CEDB","373D49","C3CAD6","373D49","C4CEDB","F6F8FF","171A21","171A21"},
    {"0066B7","FFD83F","00385C","FFFFFA","00385C","FFD83F","F6F8FF","0066B7","0066B7"}
};
// The visitor wears white, including in same-club games.
inline bool Road(int Side,int /*Host*/,bool Lime) {return Side && !Lime;}
}
