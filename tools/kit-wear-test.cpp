// clang++ -std=c++20 -O2 tools/kit-wear-test.cpp -o /tmp/kit-wear-test && /tmp/kit-wear-test
#include "../Unreal/Rushyard/Source/Rushyard/GarmentRub.h"
#include <array>
#include <cassert>
#include <cstdio>

using namespace GarmentRub;
struct Color { uint8_t R,G,B,A; };

int main()
{
    // Deliberately give the player a larger row stride than its tile.
    constexpr int Pitch=Width*4;
    std::array<Color,Pitch*Height> Atlas{};
    Color* Tile=Atlas.data()+Width*2;
    Area Rect;
    Stamp(Tile,Pitch,Rect,3,-14,24,146,0,6,0,.55f,0.f);
    assert(!Rect.Empty() && Rect.Top>135 && Rect.Left>Width/2);
    assert(Rect.Right-Rect.Left>Rect.Bottom-Rect.Top);
    int Stained=0;
    int Strong=0;
    for(int Y=0;Y<Height;++Y) for(int X=0;X<Pitch;++X)
    {
        const auto C=Atlas[Y*Pitch+X];
        assert(!C.R && !C.B && !C.A); // rear grass only
        if(!C.G) continue;
        ++Stained;
        if(C.G>=160) ++Strong;
        assert(X>=Width*2+Rect.Left && X<Width*2+Rect.Right && Y>=Rect.Top && Y<Rect.Bottom);
    }
    assert(Stained>250 && Strong>30);
    // A slide in the reverse direction must reverse the taper.
    Area Reverse;
    Stamp(Tile,Pitch,Reverse,3,-14,24,146,0,-6,0,.55f,0.f);
    assert(Reverse.Left>Rect.Left && Reverse.Right>Rect.Right);
    Area Knee;
    Stamp(Tile,Pitch,Knee,3,13,-16,54,0,0,5,.75f,1.f);
    assert(Knee.Right<Width/2 && Knee.Bottom<77 && Knee.Bottom-Knee.Top>Knee.Right-Knee.Left);
    const auto& Patella=Tile[54*Pitch+Width/2-16];
    assert(Patella.R && Patella.R==Patella.B && !Patella.G && !Patella.A);
    for(int I=0;I<200;++I)
    {
        auto Old=Patella.R;
        Stamp(Tile,Pitch,Knee,3,13,-16,54,0,0,5,.75f,1.f);
        assert(Patella.R>=Old);
    }
    // Clips on a tile edge cannot transfer marks to an adjacent uniform.
    Area Edge;
    Stamp(Tile,Pitch,Edge,3,9,63,191,0,-15,-15,1,1);
    assert(Edge.Right==Width && Edge.Bottom==Height);
    for(int J=0;J<Height;++J) for(int I=0;I<Width;++I)
    {
        const auto C=Tile[J*Pitch+Width+I];
        assert(!C.R && !C.G && !C.B && !C.A);
    }
    // Hurdle spray stays on the landing side, reaches the lower jersey,
    // increases with load and moisture, and varies between landings.
    for(int Foot:{0,1})
    {
        std::array<Color,Width*Height> Light{},Wet{},Next{};
        Area DryBox,WetBox,RepeatBox;
        Splash(Light.data(),Width,DryBox,3,Foot,.1f,.2f,0.f,0);
        Splash(Wet.data(),Width,WetBox,3,Foot,.8f,.9f,1.f,0);
        Splash(Next.data(),Width,RepeatBox,3,Foot,.8f,.9f,1.f,1);
        int DrySum=0,WetSum=0,Hem=0,Difference=0;
        for(int I=0;I<Width*Height;++I)
        {
            const auto A=Light[I],B=Wet[I],C=Next[I];
            assert(!A.B && !A.A);
            assert(B.B==B.R && B.A==B.G);
            DrySum+=A.R+A.G;
            WetSum+=B.R+B.G;
            if(I/Width>=105) Hem+=B.B+B.A;
            if((I%Width>=Width/2)!=Foot) assert(!B.R && !B.G);
            Difference+=B.A!=C.A;
        }
        assert(DrySum>0 && WetSum>DrySum && Hem>0 && Difference>50);
    }
    std::printf("Garment wear passed. Dry shoulder streak occupied %d texels in a %d x %d cm box.\n",
        Stained,Rect.Right-Rect.Left,Rect.Bottom-Rect.Top);
}
