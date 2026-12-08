#pragma once
#include "SamplerWaveformRegion.h"
#include "SamplerLayerControls.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

// JUCE-independent realtime core. Sample memory is owned by the processor's
// non-realtime mailbox; a replacement resets all voices before retiring it.
namespace samplerAudio
{
struct SampleView
{
    const float* left = nullptr;
    const float* right = nullptr;
    int frames = 0;
    double rate = 44100.0;
};
enum class PlaybackMode { forward, bounce, reverse };
class VoiceEngine
{
public:
    static constexpr int voiceCount = 16;
    void prepare(double rate) noexcept
    {
        outputRate = std::isfinite(rate) && rate > 0 ? rate : 44100.0;
        endFade = std::max(1.0, outputRate * .002);
        filterReady=false; reset();
    }
    void reset() noexcept { voices = {}; pedals = {}; filter.reset(); gainReady=false; cutoffPhase=panPhase=0.; modulationCountdown=0; }
    void setControls(const LayerSettings& next) noexcept
    {
        if (next.filter!=settings.filter || next.cutoff!=settings.cutoff || next.resonance!=settings.resonance || next.cutoffAmount!=settings.cutoffAmount || !filterReady)
        { filter.configure(outputRate,next.filter,next.cutoff,next.resonance); filterReady=true; modulationCountdown=0; }
        if(next.cutoffInverted!=settings.cutoffInverted) modulationCountdown=0;
        if (next.pan!=settings.pan || next.volume!=settings.volume || !gainReady)
        {
            const float vol=std::pow(10.0f,next.volume/20.0f);
            targetLeft=vol*(next.pan>0?1.0f-next.pan:1.0f);
            targetRight=vol*(next.pan<0?1.0f+next.pan:1.0f);
        }
        if(next.volume!=settings.volume || !gainReady) modulationVolume=std::pow(10.f,next.volume/20.f);
        settings=next;
    }
    void setSample(SampleView view) noexcept { reset(); sample = view; }
    bool hasSample() const noexcept { return sample.left != nullptr && sample.frames > 0; }
    std::uint64_t noteOn(int channel, int note, float velocity, int root, int tune, float start=0.0f, float end=1.0f,
                PlaybackMode mode=PlaybackMode::forward, bool looping=false,
                float loopStart=0.0f, float loopEnd=1.0f, float crossfadeMs=0.0f) noexcept
    {
        if (!hasSample() || channel < 1 || channel > 16) return 0;
        if (velocity <= 0) { noteOff(channel,note); return 0; }
        Voice* chosen = nullptr;
        for (auto& v : voices) if (!v.active) { chosen = &v; break; }
        if (!chosen) // Prefer the oldest released voice, otherwise the oldest held voice.
        {
            chosen = &voices[0];
            for (auto& v : voices)
                if ((v.releasing && !chosen->releasing) || (v.releasing == chosen->releasing && v.age < chosen->age)) chosen = &v;
        }
        *chosen = {};
        chosen->active = chosen->held = true;
        chosen->channel = channel; chosen->note = note; chosen->age = ++serial;
        const auto region = playbackRegion(sample.frames,start,end);
        chosen->position = region.start; chosen->start = region.start; chosen->end = region.end;
        chosen->mode=mode; chosen->looping=looping;
        const auto loop=loopRegion(region,sample.frames,loopStart,loopEnd);
        chosen->loopStart=loop.start; chosen->loopEnd=loop.end;
        chosen->direction=mode==PlaybackMode::reverse?-1:1;
        if (chosen->direction<0) chosen->position=region.end-1;
        chosen->crossfade=std::min(std::max(0.0,static_cast<double>(crossfadeMs)*sample.rate*.001),
                                   std::max(0.0,(loop.end-loop.start-1)*.5));
        chosen->velocity = std::clamp(velocity,0.0f,1.0f);
        const auto& env=settings.envelope;
        chosen->sustainLevel=std::clamp(env.sustain,0.0f,1.0f);
        chosen->attackStep=1.0/std::max(1.0,outputRate*env.attack*.001);
        chosen->decayStep=(1.0-chosen->sustainLevel)/std::max(1.0,outputRate*env.decay*.001);
        chosen->releaseFrames=std::max(1.0,outputRate*env.release*.001);
        chosen->release=env.attack>0?0.0f:1.0f;
        chosen->phase=env.attack>0?0:1;
        chosen->increment = sample.rate / outputRate * std::exp2((note - root + tune) / 12.0);
        chosen->fadeFrames = chosen->increment * endFade;
        if (region.start != 0 || region.end != sample.frames)
            chosen->fadeFrames = std::min(chosen->fadeFrames,std::max(1.0,(region.end-region.start)*.25));
        return chosen->age;
    }
    bool glideToken(std::uint64_t token,int note,float velocity,int root,int tune,double frames) noexcept
    {
        for(auto& v:voices) if(v.active && v.held && !v.releasing && v.age==token)
        {
            v.note=note;
            v.glideTarget=sample.rate/outputRate*std::exp2((note-root+tune)/12.0);
            v.glideRemaining=std::max(1,static_cast<int>(std::ceil(frames)));
            v.glideRatio=std::pow(v.glideTarget/v.increment,1.0/v.glideRemaining);
            v.velocityTarget=std::clamp(velocity,0.f,1.f);
            v.velocityStep=(v.velocityTarget-v.velocity)/static_cast<float>(v.glideRemaining);
            return true;
        }
        return false;
    }
    void noteOffToken(std::uint64_t token) noexcept
    {
        for(auto& v:voices) if(v.active && v.held && v.age==token) { v.held=false; v.releasing=true; return; }
    }
    void noteOff(int channel, int note) noexcept
    {
        if (channel < 1 || channel > 16) return;
        Voice* oldest = nullptr;
        for (auto& v : voices)
            if (v.active && v.held && v.channel == channel && v.note == note && (!oldest || v.age < oldest->age)) oldest = &v;
        if (oldest) { oldest->held = false; if (!pedals[static_cast<std::size_t>(channel-1)]) oldest->releasing = true; }
    }
    void sustain(int channel, bool down) noexcept
    {
        if (channel < 1 || channel > 16) return;
        pedals[static_cast<std::size_t>(channel-1)] = down;
        if (!down) for (auto& v : voices) if (v.active && v.channel == channel && !v.held) v.releasing = true;
    }
    void allNotesOff(int channel, bool immediate) noexcept
    {
        for (auto& v : voices) if (v.active && v.channel == channel)
        { if (immediate) v.active = false; else { v.held = false; v.releasing = true; } }
        if (channel >= 1 && channel <= 16) pedals[static_cast<std::size_t>(channel-1)] = false;
    }
    void render(float* left, float* right, int count, float gain) noexcept
    {
        if (!gainReady) { currentLeft=targetLeft*gain; currentRight=targetRight*gain; gainReady=true; }
        const float leftGoal=targetLeft*gain,rightGoal=targetRight*gain;
        if (std::none_of(voices.begin(),voices.end(),[](const Voice& v){return v.active;}) && !filter.hasTail())
        { currentLeft=leftGoal; currentRight=rightGoal; filter.reset(); return; }
        // Smooth output automation / solo transitions; neutral path retains existing summation.
        const float smoothing=static_cast<float>(1.0/std::max(1.0,outputRate*.005));
        const bool cutoffMod=settings.filter!=0 && settings.cutoffAmount>0.f;
        const bool panMod=settings.panAmount>0.f;
        if (!cutoffMod && !panMod && settings.filter==0 && currentLeft==gain && currentRight==gain && leftGoal==gain && rightGoal==gain)
        { renderVoices(left,right,count,gain); return; }
        for (int offset=0;offset<count;)
        {
            const int n=std::min(256,count-offset);
            float l[256]{},r[256]{};
            renderVoices(l,r,n,1.0f);
            for (int i=0;i<n;++i)
            {
                float goalL=leftGoal,goalR=rightGoal;
                constexpr double twoPi=6.2831853071795864769;
                if(cutoffMod)
                {
                    if(modulationCountdown==0)
                    {
                        const auto hz=settings.cutoff*std::exp2(4.f*settings.cutoffAmount*static_cast<float>(std::sin(cutoffPhase))*(settings.cutoffInverted?-1.f:1.f));
                        filter.configure(outputRate,settings.filter,hz,settings.resonance); modulationCountdown=16;
                    }
                    --modulationCountdown;
                    cutoffPhase+=twoPi*settings.cutoffRate/outputRate; if(cutoffPhase>=twoPi) cutoffPhase-=twoPi;
                }
                if(panMod)
                {
                    const float pan=std::clamp(settings.pan+settings.panAmount*static_cast<float>(std::sin(panPhase))*(settings.panInverted?-1.f:1.f),-1.f,1.f);
                    goalL=modulationVolume*gain*(pan>0?1.f-pan:1.f); goalR=modulationVolume*gain*(pan<0?1.f+pan:1.f);
                    panPhase+=twoPi*settings.panRate/outputRate; if(panPhase>=twoPi) panPhase-=twoPi;
                }
                currentLeft+=(goalL-currentLeft)*smoothing;
                currentRight+=(goalR-currentRight)*smoothing;
                if (std::abs(goalL-currentLeft)<1e-6f) currentLeft=goalL;
                if (std::abs(goalR-currentRight)<1e-6f) currentRight=goalR;
                left[offset+i]+=filter.tick(l[i],0)*currentLeft;
                right[offset+i]+=filter.tick(r[i],1)*currentRight;
            }
            offset+=n;
        }
    }
private:
    void renderVoices(float* left, float* right, int count, float gain) noexcept
    {
        if (!sample.left || sample.frames <= 0) return;
        for (auto& v : voices)
        {
            if (!v.active) continue;
            if (v.looping || v.mode!=PlaybackMode::forward)
            {
                renderDirectional(v,left,right,count,gain);
                continue;
            }
            for (int i = 0; i < count; ++i)
            {
                if (v.position >= v.end || (v.releasing && v.release <= 0.0f)) { v.active = false; break; }
                const auto index = static_cast<int>(v.position);
                const auto next = std::min(index+1,v.end-1);
                const auto fraction = static_cast<float>(v.position-index);
                const auto* r = sample.right ? sample.right : sample.left;
                // Short end taper avoids abrupt cuts at the file boundary.
                const float end = v.end-v.start == 1 ? 1.0f : static_cast<float>(std::min(1.0,(v.end-v.position)/v.fadeFrames));
                // Fade in only at edited starts; the original untrimmed attack is unchanged.
                const float attack = v.start == 0 || v.end-v.start == 1 ? 1.0f : static_cast<float>(std::min(1.0,(v.position-v.start)/v.fadeFrames));
                const float level = gain * v.velocity * static_cast<float>(v.release) * end * attack;
                if (gain != 0.0f)
                {
                    left[i] += (sample.left[index] + (sample.left[next]-sample.left[index])*fraction)*level;
                    right[i] += (r[index] + (r[next]-r[index])*fraction)*level;
                }
                v.position += v.increment;
                advanceGlide(v);
                advanceEnvelope(v);
            }
            if (v.position >= v.end || (v.releasing && v.release <= 0.0f)) v.active = false;
        }
    }
public:
    float playhead() const noexcept
    {
        const Voice* latest = nullptr;
        for (const auto& v : voices) if (v.active && (!latest || v.age > latest->age)) latest = &v;
        return latest && sample.frames > 0 ? static_cast<float>(std::max(0.0,latest->position) / sample.frames) : -1.0f;
    }
private:
    struct Voice
    {
        bool active = false, held = false, releasing = false;
        int channel = 0, note = 0, start = 0, end = 0;
        std::uint64_t age = 0;
        double position = 0.0, increment = 1.0, fadeFrames = 1.0;
        float velocity = 0.0f;
        // Double precision prevents accumulated ADSR timing drift at long settings.
        double release = 1.0, sustainLevel=1, attackStep=1, decayStep=0, releaseFrames=1, releaseStep=0;
        int phase=1; bool releaseStarted=false;
        int glideRemaining=0;
        double glideTarget=1.,glideRatio=1.;
        float velocityTarget=0.f,velocityStep=0.f;
        PlaybackMode mode=PlaybackMode::forward;
        bool looping=false;
        int direction=1, loopStart=0, loopEnd=0;
        double crossfade=0.0, travelled=0.0;
    };
    static void advanceGlide(Voice& v) noexcept
    {
        if(v.glideRemaining<=0) return;
        if(--v.glideRemaining==0) { v.increment=v.glideTarget; v.velocity=v.velocityTarget; }
        else { v.increment*=v.glideRatio; v.velocity+=v.velocityStep; }
    }
    static void advanceEnvelope(Voice& v) noexcept
    {
        if (v.releasing)
        {
            if (!v.releaseStarted) { v.releaseStep=v.release/v.releaseFrames; v.releaseStarted=true; }
            v.release=std::max(0.0,v.release-v.releaseStep);
        }
        else if (v.phase==0)
        {
            v.release=std::min(1.0,v.release+v.attackStep);
            if (v.release>=1.0f) v.phase=1;
        }
        else if (v.phase==1)
        {
            v.release=std::max(v.sustainLevel,v.release-v.decayStep);
            if (v.release<=v.sustainLevel) v.phase=2;
        }
    }
    static double positiveModulo(double x,double period) noexcept
    { const double m=std::fmod(x,period); return m<0?m+period:m; }
    static float read(const float* data,double position,int first,int last) noexcept
    {
        position=std::clamp(position,static_cast<double>(first),static_cast<double>(last));
        const int i=static_cast<int>(position), j=std::min(i+1,last);
        return data[i]+(data[j]-data[i])*static_cast<float>(position-i);
    }
    void advance(Voice& v) noexcept
    {
        v.travelled+=v.increment;
        v.position+=v.increment*v.direction;
        if (v.mode==PlaybackMode::bounce)
        {
            const double lo=v.looping?v.loopStart:v.start, hi=(v.looping?v.loopEnd:v.end)-1.0;
            if (v.direction>0 && v.position>hi)
            {
                if (!v.looping) { v.position=hi-(v.position-hi); v.direction=-1; }
                else if (hi<=lo) { v.position=lo; v.direction=1; }
                else
                {
                    const double span=hi-lo, phase=positiveModulo(v.position-lo,2*span);
                    v.position=lo+(phase<=span?phase:2*span-phase);
                    v.direction=phase<span?1:-1;
                }
            }
            else if (v.looping && v.direction<0 && v.position<lo)
            {
                if (hi<=lo) { v.position=lo; v.direction=1; }
                else
                {
                    const double span=hi-lo, phase=positiveModulo(lo-v.position,2*span);
                    v.position=lo+(phase<=span?phase:2*span-phase);
                    v.direction=phase<span?1:-1;
                }
            }
            if (!v.looping && v.position<v.start) v.active=false;
        }
        else if (v.looping)
        {
            const double length=v.loopEnd-v.loopStart, period=length-v.crossfade;
            if (v.direction>0 && v.position>=v.loopEnd)
                v.position=v.loopStart+v.crossfade+positiveModulo(v.position-v.loopEnd,period);
            else if (v.direction<0 && v.position<v.loopStart)
            {
                // Reverse uses the same exclusive travel boundary as forward.
                // Fractional positions at the final frame are clamped on read.
                if (v.position<=v.loopStart-1.0)
                    v.position=v.loopEnd-1.0-v.crossfade-positiveModulo(v.loopStart-1.0-v.position,period);
            }
        }
        else if (v.position<v.start) v.active=false;
    }
    void renderDirectional(Voice& v,float* left,float* right,int count,float gain) noexcept
    {
        const auto* r=sample.right?sample.right:sample.left;
        for (int i=0;i<count && v.active;++i)
        {
            if ((v.releasing && v.release<=0.0f)) { v.active=false; break; }
            const int first=v.start, last=v.end-1;
            const int readFirst=v.looping && v.direction<0?v.loopStart:first;
            const int readLast=v.looping && v.direction>0?v.loopEnd-1:last;
            double secondary=v.position, blend=0.0;
            if (v.looping && v.mode!=PlaybackMode::bounce && v.crossfade>0.0)
            {
                if (v.direction>0 && v.position>=v.loopEnd-v.crossfade)
                { blend=(v.position-(v.loopEnd-v.crossfade))/v.crossfade; secondary=v.loopStart+blend*v.crossfade; }
                else if (v.direction<0 && v.position<=v.loopStart-1.0+v.crossfade)
                { blend=(v.loopStart-1.0+v.crossfade-v.position)/v.crossfade; secondary=v.loopEnd-1.0-blend*v.crossfade; }
            }
            const auto readMixed=[&](const float* data)
            {
                const float a=read(data,v.position,readFirst,readLast);
                return blend>0.0 ? a+(read(data,secondary,v.loopStart,v.loopEnd-1)-a)*static_cast<float>(std::clamp(blend,0.0,1.0)):a;
            };
            float attack=1.0f, taper=1.0f;
            if (v.end-v.start>1)
            {
                if (v.mode==PlaybackMode::reverse || v.start!=0)
                    attack=static_cast<float>(std::min(1.0,v.travelled/v.fadeFrames));
                if (!v.looping && v.direction<0)
                    taper=static_cast<float>(std::clamp((v.position-v.start+1.0)/v.fadeFrames,0.0,1.0));
            }
            const float level=gain*v.velocity*static_cast<float>(v.release)*attack*taper;
            if (gain!=0.0f) { left[i]+=readMixed(sample.left)*level; right[i]+=readMixed(r)*level; }
            advance(v);
            advanceGlide(v);
            advanceEnvelope(v);
        }
        if ((v.releasing && v.release<=0.0f)) v.active=false;
    }
    SampleView sample;
    std::array<Voice,voiceCount> voices {};
    std::array<bool,16> pedals {};
    std::uint64_t serial = 0;
    double outputRate = 44100.0, endFade = 88.2;
    LayerSettings settings;
    LayerFilter filter;
    double cutoffPhase=0.,panPhase=0.;
    int modulationCountdown=0;
    float modulationVolume=1.f;
    bool filterReady=false, gainReady=false;
    float targetLeft=1,targetRight=1,currentLeft=0,currentRight=0;
};
}
