#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Bind-space centimetres, +X forward. One texel per cm on each face of
// the garment. Separate channels avoid bleeding through to the other side.
namespace GarmentRub
{
constexpr int Width=128, Height=192;
struct Area
{
    int Left=Width, Top=Height, Right=0, Bottom=0;
    bool Empty() const { return Right<=Left || Bottom<=Top; }
    void Include(int U,int V)
    {
        Left=std::min(Left,U); Top=std::min(Top,V);
        Right=std::max(Right,U+1); Bottom=std::max(Bottom,V+1);
    }
};

inline float Saturate(float Value) { return std::clamp(Value,0.f,1.f); }

inline float Grain(uint32_t V)
{
    V^=V>>16; V*=0x7feb352du; V^=V>>15;
    return float(V>>16)/65535.f;
}

inline void Absorb(uint8_t& Pigment,float Coverage)
{
    Pigment+=uint8_t((255-Pigment)*Saturate(Coverage)+.5f);
}

// Pixel provides R,G,B,A bytes. R/G are front/back grass, B/A are wet soil.
// Slide is surface displacement in this bone's reference space, in cm.
template<class Pixel>
void Stamp(Pixel* Tile,int Pitch,Area& Bounds,uint32_t Player,
           float X,float Y,float Z,float SlideX,float SlideY,float SlideZ,
           float Strength,float Wetness)
{
    if (Strength<=0 || std::abs(Y)>=Width/2 || Z<0 || Z>=Height) return;
    Strength=Saturate(Strength);
    Wetness=Saturate(Wetness);
    const float U=Width*.5f+Y,V=Z;
    // Near a side seam the tangent turns from Y into X. Unwrap a portion
    // of the fore/aft slip onto the corresponding half of the garment.
    const float Flank=Saturate(1.f-std::abs(X-1.5f)/10.f);
    SlideY-=SlideX*Flank*(Y<0?-1.f:1.f)*(X<1.5f?-1.f:1.f);
    const float Slip=std::sqrt(SlideY*SlideY+SlideZ*SlideZ);
    const float Seed=Grain(Player*31u+uint32_t(U)*127u+uint32_t(V)*433u);
    // A first impact presses a small uneven patch. Motion draws a longer
    // taper against the slide, with narrow streaks parallel to its path.
    const float A=Slip>.1f?SlideY/Slip:Seed*1.6f-.8f;
    const float B=Slip>.1f?SlideZ/Slip:std::sqrt(1-A*A);
    // The chest presses a broader area than a kneecap. Extend the rub
    // onto adjacent exposed cloth when a number covers the impact centre.
    const bool Shirt=Z>=104.f;
    const float Size=Z<77.f?.79f:!Shirt?1.f:std::abs(Y)<12.f?1.65f:1.32f;
    const float Radius=(4.8f+3.f*Strength+Wetness)*Size;
    const float Tail=std::min(14.f,Slip*1.8f);
    const float Front=Saturate(.5f+(X-1.5f)/12.f);
    // Keep the loop tight around the asymmetric track on long slides.
    const float Pad=Radius+2.f;
    const int MinU=std::max(0,int(U-Pad-std::max(0.f,A*Tail)));
    const int MaxU=std::min(Width,int(U+Pad-std::min(0.f,A*Tail)+1));
    const int MinV=std::max(0,int(V-Pad-std::max(0.f,B*Tail)));
    const int MaxV=std::min(Height,int(V+Pad-std::min(0.f,B*Tail)+1));
    for (int J=MinV;J<MaxV;++J) for (int I=MinU;I<MaxU;++I)
    {
        const float DX=I+.5f-U,DY=J+.5f-V;
        const float Along=DX*A+DY*B;
        const float T=Along/(Along<0.f?Radius+Tail:Radius);
        if(std::abs(T)>=1.f) continue;
        const float Across=DY*A-DX*B+(Seed-.5f)*T*T*3.f;
        const float Side=Across/(Radius*(1.f-.33f*std::abs(T)));
        const float Falloff=1.f-T*T-Side*Side;
        if(Falloff<=0.f) continue;
        // Stable speckle tied to fabric and striations tied to the slide.
        const float Fragment=Grain(Player*277u+uint32_t(I)*353u+uint32_t(J)*1237u);
        const float Rib=Grain(Player*53u+uint32_t(32.f+Across*1.4f));
        const float Contact=Strength*Saturate(1.45f*Falloff+.48f*Fragment-.29f)
            *(.32f+.58f*Rib+.34f*Fragment);
        // Keep marks readable under the fabric weave, especially on dark
        // home jerseys. Thin grass streaks remain green between soil flecks.
        const float Coverage=Saturate(Contact*(Shirt?1.95f:1.29f));
        if (Coverage<.003f) continue;
        auto& P=Tile[J*Pitch+I];
        const float Earth=Wetness+(1.f-Wetness)*Wetness*(1.3f*Fragment+.9f*Rib-.7f);
        Absorb(P.R,Coverage*Front);
        Absorb(P.G,Coverage*(1-Front));
        Absorb(P.B,Coverage*Front*Saturate(Earth));
        Absorb(P.A,Coverage*(1-Front)*Saturate(Earth));
        Bounds.Include(I,J);
    }
}

// A hurdle kick-up only fires on the first planted cleat. Group splashes
// around that leg and the lower hem, with fewer drops higher up the back.
// The seed varies by landing, independent of simulation RNG or frame rate.
template<class Pixel>
void Splash(Pixel* Tile,int Pitch,Area& Bounds,uint32_t Player,int Foot,float Slip,
            float Impact,float Wetness,uint32_t Landing)
{
    const float Load=Saturate(.61f*Impact+.39f*Slip);
    Wetness=Saturate(Wetness);
    const uint32_t Seed=Player*569u+Landing*449u+uint32_t(Foot)*917u;
    const int Count=10+int(Load*10+Wetness*6);
    for(int D=0;D<Count;++D)
    {
        const uint32_t K=Seed+uint32_t(D)*887u;
        const bool Hem=D%3==0;
        const float Spread=Grain(K+11u);
        const int U=Width/2+(Foot?1:-1)*int(7+Spread*(Hem?11:13));
        const int V=Hem?int(108+Grain(K+31u)*(9+17*Load)):int(49+Grain(K+97u)*54);
        const float Radius=1.3f+Grain(K+43u)*(1.1f+Load+Wetness*.6f);
        const float Force=(.52f+.46f*Load)*(.66f+.34f*Grain(K+13u));
        const bool Back=D%4!=2;
        for(int Y=-5;Y<=5;++Y) for(int X=-4;X<=4;++X)
        {
            const float Dist=X*X+.56f*Y*Y;
            const float C=Force*Saturate(1.38f-Dist/(Radius*Radius));
            if(C<.01f) continue;
            auto& P=Tile[(V+Y)*Pitch+U+X];
            Absorb(Back?P.G:P.R,C);
            Absorb(Back?P.A:P.B,C*Saturate(Wetness*1.55f));
            Bounds.Include(U+X,V+Y);
        }
    }
}
}
