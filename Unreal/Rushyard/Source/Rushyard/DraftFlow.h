#pragma once

namespace Yard
{
struct DraftFlow
{
    enum Step {Off,Coin,Round,Picking,Reveal,Lineups};
    int Phase=Off, First=0, Count=0, Last=-1;
    float Age=0;
    unsigned Seed=0;
    int turn() const {return First^(Count&1);}
    int picker() const {return First^((Count-1)&1);}
    int round() const {return (Phase==Reveal?Count-1:Count)/2+1;}
    void begin(int Seat,unsigned NewSeed=0){*this={Coin,Seat,0,-1,0,NewSeed};}
    void advance(float Seconds)
    {
        Age+=Seconds;
        if(Phase==Coin && Age>=2.f)enter(Round);
        else if(Phase==Round && Age>=.85f)enter(Picking);
        else if(Phase==Reveal && Age>=1.2f)enter(Count==20?Lineups:Count%2?Picking:Round);
    }
    void picked(int Id){Last=Id;++Count;enter(Reveal);}
    void enter(int Next){Phase=Next;Age=0;}
};
}
