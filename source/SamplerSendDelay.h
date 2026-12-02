#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstddef>

namespace samplerAudio
{
// A stereo, additive send effect. Storage allocated only in prepare().
class SendDelay
{
public:
    static constexpr double maxSeconds=8.0;
    static constexpr float maxFeedback=.85f;
    void prepare(double rate)
    {
        sampleRate=std::isfinite(rate)&&rate>0?rate:44100.;
        smoothing=1./std::max(1.,sampleRate*.020);
        const auto length=static_cast<std::size_t>(std::ceil(sampleRate*maxSeconds))+2;
        left.assign(length,0.f); right.assign(length,0.f); reset();
    }
    void reset() noexcept { position=valid=0; enabled=false; ready=false; }
    void configure(bool on,double seconds,float feedback,float mix) noexcept
    {
        if(!on || left.empty()) { reset(); return; }
        enabled=true;
        target=std::clamp(seconds*sampleRate,1.,static_cast<double>(left.size()-2));
        targetFeedback=std::clamp(feedback,0.f,maxFeedback); targetMix=std::clamp(mix,0.f,1.f);
        if(!ready) { time=target; fb=targetFeedback; wet=targetMix; ready=true; }
    }
    bool active() const noexcept { return enabled; }
    void tick(float inL,float inR,float& outL,float& outR) noexcept
    {
        if(!enabled) return;
        time+=(target-time)*smoothing;
        fb+=static_cast<float>(smoothing)*(targetFeedback-fb); wet+=static_cast<float>(smoothing)*(targetMix-wet);
        const auto whole=static_cast<std::size_t>(time);
        const float frac=static_cast<float>(time-static_cast<double>(whole));
        // Both channels share the same history positions. The configured delay
        // is at most length-2, so each index needs at most one wrap.
        const auto length=left.size();
        const auto index=position>=whole?position-whole:length-(whole-position);
        const auto previous=index==0?length-1:index-1;
        const bool haveCurrent=whole<=valid, havePrevious=whole+1<=valid;
        const float a=haveCurrent?left[index]:0.f, b=haveCurrent?right[index]:0.f;
        const float olderL=havePrevious?left[previous]:0.f, olderR=havePrevious?right[previous]:0.f;
        const float dl=a+(olderL-a)*frac, dr=b+(olderR-b)*frac;
        const auto clean=[](float v) noexcept { return std::abs(v)<1e-20f?0.f:v; };
        left[position]=clean(inL+dl*fb); right[position]=clean(inR+dr*fb);
        outL+=dl*wet; outR+=dr*wet;
        if(++position==left.size()) position=0;
        valid=std::min(valid+1,left.size()-1);
    }
private:
    std::vector<float> left,right;
    std::size_t position=0,valid=0;
    double sampleRate=44100.,time=1.,target=1.,smoothing=1./(44100.*.020);
    float fb=0,wet=0,targetFeedback=0,targetMix=0;
    bool enabled=false,ready=false;
};
}
