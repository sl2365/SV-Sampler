#pragma once
#include <algorithm>
#include <cmath>

namespace samplerAudio
{
struct Region { int start = 0, end = 0; }; // end is exclusive
inline int boundaryFrame(float position, int frames) noexcept
{
    return static_cast<int>(std::round(static_cast<double>(std::clamp(std::isfinite(position) ? position : 0.0f, 0.0f, 1.0f)) * frames));
}
inline Region playbackRegion(int frames, float start, float end) noexcept
{
    if (frames <= 0) return {};
    const int first = std::clamp(boundaryFrame(start,frames),0,frames-1);
    return {first,std::clamp(boundaryFrame(end,frames),first+1,frames)};
}
inline Region loopRegion(Region sample, int frames, float start, float end) noexcept
{
    if (sample.end <= sample.start) return {};
    const int first=std::clamp(boundaryFrame(start,frames),sample.start,sample.end-1);
    return {first,std::clamp(boundaryFrame(end,frames),first+1,sample.end)};
}
// Search only a small neighbourhood, not the complete sample. Use the left
// channel as the phase reference for stereo; never alter the source audio.
inline int snapBoundary(const float* samples, int frames, int requested, int low, int high, int radius) noexcept
{
    if (frames <= 0) return 0;
    low = std::clamp(low,0,frames); high = std::clamp(high,low,frames);
    requested = std::clamp(requested,low,high);
    if (!samples || requested == 0 || requested == frames || radius <= 0) return requested;
    const int from = std::max(1,requested-radius), to = std::min(frames-1,requested+radius);
    int best = requested, distance = radius+1;
    float level = 0.0f;
    for (int k=from; k<=to; ++k)
    {
        const float a=samples[k-1], b=samples[k];
        if (!(a==0.0f || b==0.0f || (a<0.0f)!=(b<0.0f))) continue;
        const int candidate = std::abs(a)<std::abs(b) ? k-1 : k;
        if (candidate<low || candidate>high) continue;
        const int d=std::abs(candidate-requested);
        const float l=std::abs(samples[candidate]);
        if (d<distance || (d==distance && l<level)) { best=candidate; distance=d; level=l; }
    }
    return best;
}
struct WaveViewport
{
    double left=0.0, span=1.0;
    void reset() noexcept { left=0.0; span=1.0; }
    void zoom(double factor,double anchor,int frames) noexcept
    {
        anchor=std::clamp(anchor,0.0,1.0);
        const double minimum=std::min(1.0,16.0/std::max(1,frames));
        const double next=std::clamp(span*factor,minimum,1.0);
        left=std::clamp(left+(span-next)*anchor,0.0,1.0-next); span=next;
    }
    void pan(double delta) noexcept { left=std::clamp(left+delta,0.0,1.0-span); }
    double at(double x) const noexcept { return std::clamp(left+x*span,0.0,1.0); }
    double x(double position) const noexcept { return (position-left)/span; }
};
}
