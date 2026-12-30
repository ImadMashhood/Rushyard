#pragma once

// Decode only the gamepad part of Sony reports. No output or feature writes.
namespace YardSony
{
#if PLATFORM_WINDOWS
bool Active();
void TestFrame(int Frame);
#else
inline bool Active(){return false;}
inline void TestFrame(int){}
#endif
struct State
{
    unsigned Buttons=0;
    float Axis[6]{};
};
inline bool Known(unsigned Vendor,unsigned Product)
{
    return Vendor==0x054c && (Product==0x0ce6 || Product==0x0df2 ||
        Product==0x05c4 || Product==0x09cc || Product==0x0ba0);
}
inline bool Decode(unsigned Product,const unsigned char* Data,unsigned Size,State& Out,unsigned Prior=0)
{
    if(!Known(0x054c,Product) || !Data || Size<10)return false;
    const bool PS5=Product==0x0ce6 || Product==0x0df2;
    const bool Full=PS5 && (Data[0]==0x31 || (Data[0]==1 && Size>=64));
    const unsigned Skip=Data[0]==1?1:PS5 && Data[0]==0x31?2:!PS5 && Data[0]==0x11?3:0;
    if(!Skip || Size<Skip+(Full?10u:9u))return false;
    const auto* P=Data+Skip;
    const auto* Keys=P+(Full?7:4);
    const unsigned Hat=Keys[0]&15;
    if(Hat>8)return false;
    auto Stick=[](int V){return V>144?(V-128)/127.f:V<111?(V-127)/127.f:0.f;};
    State S;
    S.Axis[0]=Stick(P[0]); S.Axis[1]=-Stick(P[1]);
    S.Axis[2]=Stick(P[2]); S.Axis[3]=-Stick(P[3]);
    S.Axis[4]=P[Full?4:7]/255.f; S.Axis[5]=P[Full?5:8]/255.f;
    // Square, cross, circle, triangle. Then shoulders, triggers, create,
    // options, stick clicks and the four cardinal directions.
    S.Buttons=(Keys[0]>>4)|(unsigned(Keys[1])<<4);
    if(S.Axis[4]>.12f)S.Buttons|=1u<<6;
    if(S.Axis[5]>.12f)S.Buttons|=1u<<7;
    if(Hat==7 || Hat<=1)S.Buttons|=1u<<12;
    if(Hat>=1 && Hat<=3)S.Buttons|=1u<<13;
    if(Hat>=3 && Hat<=5)S.Buttons|=1u<<14;
    if(Hat>=5 && Hat<=7)S.Buttons|=1u<<15;
    for(int I=0;I<4;++I)for(int Dir=0;Dir<2;++Dir)
    {
        const unsigned Mask=1u<<(16+2*I+Dir);
        if((Dir?1.f:-1.f)*S.Axis[I]>((Prior&Mask)?.38f:.58f))S.Buttons|=Mask;
    }
    Out=S;
    return true;
}
}
