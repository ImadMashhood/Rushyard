#include "../Unreal/Rushyard/Source/Rushyard/SonyPad.h"
#include <cassert>
#include <cstdio>
using namespace YardSony;
int main()
{
    State s;
    unsigned char d[78]={1,128,128,128,128,0,0,0,8};
    constexpr unsigned pad=0x0ce6;
    assert(Known(0x054c,pad) && !Known(0x045e,pad));
    assert(Decode(pad,d,64,s) && !s.Buttons);
    for(float x:s.Axis)assert(x==0);
    for(unsigned i=0;i<12;++i)
    {
        d[8]=8;d[9]=0;
        d[8+(i>=4)]|=static_cast<unsigned char>(1u<<((i+4)%8));
        assert(Decode(pad,d,64,s) && s.Buttons==(1u<<i));
    }
    d[8]=1;d[9]=0;
    assert(Decode(pad,d,64,s) && s.Buttons==0x3000);
    d[8]=8;
    for(int a=0;a<4;++a)
    {
        for(int i=0;i<2;++i)
        {
            d[a+1]=(i^(a%2))?255:0;
            assert(Decode(pad,d,64,s));
            assert(s.Axis[a]==(i?1.f:-1.f));
            assert(s.Buttons==(1u<<(16+a*2+i)));
        }
        d[a+1]=128;
    }
    d[5]=255;d[6]=127;
    assert(Decode(pad,d,64,s) && s.Buttons==0xc0 && s.Axis[4]==1 && s.Axis[5]>.49f);
    d[8]=0x28;d[5]=d[6]=0;
    assert(Decode(0x0df2,d,64,s) && s.Buttons==2);
    for(int j=63;j>=1;--j)d[j+1]=d[j];
    d[0]=0x31;
    assert(Decode(pad,d,78,s) && s.Buttons==2);
    unsigned char legacy[12]={1,128,128,128,128,0x28};
    assert(Decode(0x09cc,legacy,10,s) && s.Buttons==2);
    assert(Decode(pad,legacy,10,s) && s.Buttons==2);
    assert(!Decode(pad,legacy,9,s) && !Decode(0x9999,legacy,10,s));
    puts("Sony gamepad reports passed");
}