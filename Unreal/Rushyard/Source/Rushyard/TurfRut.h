#pragma once
#include <cmath>

// The pitch material displaces by -.50*R - 1.84*G centimetres and adds
// up to 9 mm at loose edges. Keep the bed clear of the apron at -3 cm.
// R is temporary compression. G is exposed soil that survives the play.
namespace Yard::Rut
{
// Proxy for normal load: the same patch compresses further when it
// arrests a fast descent. Tangential speed only scuffs the surface.
inline float compression(float load,float impact,float slip,bool stud)
{
    const float support=stud?.39f:.16f;
    return load*(support*(1.f-.55f*slip)+(1.f-support)*impact*(.5f+.5f*impact));
}
constexpr int MaxSoil=212;
// A loaded foot can tear the top layer on landing even when there is
// no horizontal travel. Resting weight is deliberately not integrated.
inline int stamp(int soil, float pressure, float grain, float wetness, bool stud)
{
    float excess=pressure-(stud?.30f:.23f);
    if(excess<=0)return soil;
    float amount=excess*(stud?.20f:.63f)*(.72f+.56f*grain)*(.81f+.63f*wetness);
    return soil+int(.5f+(MaxSoil-soil)*amount);
}
inline int pressureLimit(int soil) { return 255-(soil*125)/MaxSoil; }

// Integrate the moving contact ellipse over one texel. Coordinates are
// measured in patch half-lengths and half-widths. Splitting a slide across
// frames preserves the integral, including at its tapered entry and exit.
inline float exposure(float along,float across,float travel)
{
    const float h=1-across*across;
    if(h<=0 || travel<=0) return 0;
    const float extent=std::sqrt(h);
    const float a=along-travel>-extent ? along-travel : -extent;
    const float b=along<extent ? along : extent;
    if(b<=a) return 0;
    return .75f*(b-a)*(h-(a*a+a*b+b*b)/3);
}

// Two lengthwise channels under studs. The wider body contact scours a
// shallow central bed with broken striations along either side. Lateral
// texture is constant along the sweep. Grain is fixed to the field.
inline int scour(int soil,float along,float across,float travel,float ridge,
                 float shear,float wetness,float grain,bool studs)
{
    if(soil>=MaxSoil || shear<=0 || travel<=0) return soil;
    const float pattern=studs ? .18f+1.9f*ridge : .68f+1.42f*ridge+.13f*across;
    const float load=exposure(along,across,travel)*pattern*shear*(1+wetness*.95f);
    const float dose=load*(.44f+1.25f*grain);
    // Saturating response. A resting limb contributes zero on every tick.
    return soil+int(.5f+(MaxSoil-soil)*(1-std::exp(-dose)));
}
}
