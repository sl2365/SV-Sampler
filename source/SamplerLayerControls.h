#pragma once
#include <algorithm>
#include <cmath>
namespace samplerAudio
{
struct EnvelopeSettings { float attack=0, decay=100, sustain=1, release=5; };
struct LayerSettings { EnvelopeSettings envelope; int filter=0; float cutoff=20000, resonance=0, pan=0, volume=0; float cutoffRate=1,cutoffAmount=0,panRate=1,panAmount=0; bool cutoffInverted=false,panInverted=false; };
// Stereo topology-preserving state variable filter. Coefficients calculated
// once per control update, not per sample. Both channels have independent state.
class LayerFilter
{
public:
    void reset() noexcept { states[0]={}; states[1]={}; }
    void configure(double rate, int type, float hz, float res) noexcept
    {
        if (type!=mode) reset();
        mode=type;
        if (!mode) return;
        hz=std::clamp(hz,static_cast<float>(std::min(20.0,rate*.45)),static_cast<float>(rate*.45));
        const double g=std::tan(3.14159265358979323846*hz/rate);
        k=1.0/(.70710678+7.29289322*std::clamp(static_cast<double>(res),0.0,1.0));
        a1=1.0/(1.0+g*(g+k)); a2=g*a1; a3=g*a2;
    }
    bool hasTail() const noexcept {return mode && (std::abs(states[0].z1)+std::abs(states[0].z2)+std::abs(states[1].z1)+std::abs(states[1].z2)>1e-10);}
    float tick(float x,int channel) noexcept
    {
        if (!mode) return x;
        auto& s=states[channel];
        const double v3=x-s.z2, v1=a1*s.z1+a2*v3, v2=s.z2+a2*s.z1+a3*v3;
        s.z1=2*v1-s.z1; s.z2=2*v2-s.z2;
        if (std::abs(s.z1)<1e-20) s.z1=0;
        if (std::abs(s.z2)<1e-20) s.z2=0;
        return static_cast<float>(mode==1?v2:mode==2?x-k*v1-v2:v1);
    }
private:
    struct State { double z1=0,z2=0; } states[2];
    int mode=0;
    double a1=1,a2=0,a3=0,k=1;
};
}
