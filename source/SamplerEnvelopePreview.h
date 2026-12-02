#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace samplerAudio
{
struct EnvelopePoint { double phase,level; };
inline std::array<EnvelopePoint,5> envelopePreview(double duration,double attack,double decay,double sustain,double release) noexcept
{
    duration=std::max(1.e-9,duration);
    attack=std::max(0.,attack); decay=std::max(0.,decay); sustain=std::clamp(sustain,0.,1.); release=std::max(0.,release);
    const double off=std::max(std::min(attack+decay,duration),std::clamp(duration-release,0.,duration));
    const auto level=[&](double t){if(attack>0. && t<attack) return t/attack; if(decay>0. && t<attack+decay) return 1.+(sustain-1.)*(t-attack)/decay; return sustain;};
    const double a=std::min(attack,off), d=std::min(attack+decay,off);
    return {{{0.,attack>0.?0.:1.},{a/duration,attack>0.?std::min(1.,a/attack):1.},{d/duration,level(d)},{off/duration,level(off)},{1.,release>0.?level(off)*std::max(0.,1.-(duration-off)/release):0.}}};
}
}
