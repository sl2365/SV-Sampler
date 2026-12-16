#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace samplerSequence
{
constexpr int stepCount=32;
constexpr int rateCount=16, defaultRate=7, laneCount=5;
inline constexpr double beats[rateCount]={1./24.,1./16.,1./12.,1./8.,1./6.,1./4.,1./3.,1./2.,2./3.,1.,4./3.,2.,8./3.,4.,16./3.,8.};
inline constexpr const char* rateNames[rateCount]={"1/64T","1/64","1/32T","1/32","1/16T","1/16","1/8T","1/8","1/4T","1/4","1/2T","1/2","1 bar T","1 bar","2 bars T","2 bars"};
inline constexpr const char* controlIDs[]={"seqEnabled","seqSync","seqRate","seqLength"};
inline constexpr const char* laneIDs[]={"velocity","duration","semitone","octave","glide"};
inline constexpr int laneMin[]={0,1,-11,-3,0}, laneMax[]={100,200,11,3,1}, laneInit[]={100,100,0,0,0};
struct Step { int velocity=100,duration=100,semitone=0,octave=0; bool glide=false; };
struct Pattern { bool enabled=false,sync=true; int rate=defaultRate,length=16; std::array<Step,stepCount> steps{}; };
inline float lfoRateHz(float freeHz,bool sync,double bpm,int division) noexcept
{
    if(!sync) return freeHz;
    const auto validBpm=std::isfinite(bpm)?std::clamp(bpm,10.,1000.):120.;
    return static_cast<float>(validBpm/(60.*beats[std::clamp(division,0,rateCount-1)]));
}
inline double framesPerStep(double rate,double bpm,int division,bool sync) noexcept
{
    const auto validBpm=std::isfinite(bpm)?std::clamp(bpm,10.,1000.):120.;
    return std::max(1.,rate*60./(sync?validBpm:120.)*beats[std::clamp(division,0,rateCount-1)]);
}
// One independent key-triggered phrase. No allocation, MIDI buffering, or locks.
// Gate events use voice tokens, so identical pitches can overlap safely.
class Engine
{
public:
    void prepare(double rate) noexcept { sampleRate=std::isfinite(rate)&&rate>0?rate:44100.; reset(); }
    void reset() noexcept { keys={}; gates={}; serial=0; previousToken=0; current=-1; next=0; clock=0; running=false; latestIndex=-1; }
    bool isRunning() const noexcept { return running; }
    int playhead() const noexcept { return running?current:-1; }
    void configure(const Pattern& p,double bpm) noexcept { pattern=p; interval=framesPerStep(sampleRate,bpm,p.rate,p.sync); }
    void keyOn(int channel,int note,float velocity) noexcept
    {
        if(channel<1||channel>16||note<0||note>127) return;
        if(velocity<=0) return;
        latestIndex=(channel-1)*128+note;
        keys[static_cast<std::size_t>(latestIndex)]={++serial,velocity,note};
        if(!running) { running=true; current=-1; next=static_cast<double>(clock); }
    }
    template<class Off> void keyOff(int channel,int note,Off&& off) noexcept
    {
        if(channel<1||channel>16||note<0||note>127) return;
        const int index=(channel-1)*128+note;
        keys[static_cast<std::size_t>(index)]={};
        if(index==latestIndex) refreshLatest();
        if(latestIndex<0) stop(off);
    }
    template<class Off> void channelOff(int channel,Off&& off) noexcept
    {
        if(channel<1||channel>16) return;
        for(int n=0;n<128;++n) keys[static_cast<std::size_t>((channel-1)*128+n)]={};
        if(latestIndex>=0 && latestIndex/128==channel-1) refreshLatest();
        if(latestIndex<0) stop(off);
    }
    template<class Off> void stop(Off&& off) noexcept
    {
        for(auto& gate:gates) if(gate.token) { off(gate.token); gate={}; }
        running=false; current=-1; previousToken=0; keys={}; latestIndex=-1;
    }
    // Render up to but not including end. MIDI events at end are dispatched by the caller first.
    template<class Render,class On,class Off,class Glide>
    void process(int count,Render&& render,On&& on,Off&& off,Glide&& glide) noexcept
    {
        int offset=0;
        if(!running) { render(0,count); clock+=count; return; }
        while(offset<count)
        {
            const double now=static_cast<double>(clock);
            // At a shared gate/step boundary, transfer a linked voice before expiring it.
            const bool newStep=next<=now+1.e-7;
            Gate* linked=nullptr;
            if(newStep)
            {
                current=(current+1)%std::clamp(pattern.length,1,stepCount);
                const auto& step=pattern.steps[static_cast<std::size_t>(current)];
                const auto* key=latest();
                if(key && step.velocity>0)
                {
                    const int note=std::clamp(key->note+step.semitone+12*step.octave,0,127);
                    const float velocity=key->velocity*std::clamp(step.velocity,0,100)*.01f;
                    const double duration=std::max(1.,interval*std::clamp(step.duration,1,200)*.01);
                    // Schedule on the same fractional grid as the steps, not the
                    // rounded render clock. A 100% gate ends at the next step.
                    const double gateEnd=std::max(now+1.,next+duration);
                    for(auto& gate:gates)
                        if(gate.token && gate.token==previousToken && gate.link && gate.end>=next-1.e-7)
                        {
                            // Slide throughout the sounding portion of the destination step.
                            if(glide(gate.token,note,velocity,std::min(interval,duration)))
                            { linked=&gate; gate.end=gateEnd; gate.link=step.glide; }
                            break;
                        }
                    for(auto& gate:gates) if(&gate!=linked && gate.token && gate.end<=now+1.e-7) { off(gate.token); gate={}; }
                    if(!linked)
                    {
                        const auto token=on(note,velocity);
                        if(token)
                        {
                            auto* slot=&gates[0];
                            for(auto& gate:gates) { if(!gate.token) { slot=&gate; break; } if(gate.end<slot->end) slot=&gate; }
                            if(slot->token) off(slot->token);
                            *slot={token,gateEnd,step.glide}; linked=slot;
                        }
                    }
                }
                previousToken=linked?linked->token:0;
                next+=interval;
                if(next<=now) next=now+interval;
            }
            for(auto& gate:gates) if(gate.token && gate.end<=now+1.e-7) { off(gate.token); gate={}; }
            double boundary=next;
            for(const auto& gate:gates) if(gate.token) boundary=std::min(boundary,gate.end);
            const int n=static_cast<int>(std::clamp(std::ceil(boundary-now-1.e-7),1.,static_cast<double>(count-offset)));
            render(offset,n); offset+=n; clock+=n;
        }
    }
private:
    struct Key { std::uint64_t age=0; float velocity=0; int note=0; };
    struct Gate { std::uint64_t token=0; double end=0; bool link=false; };
    const Key* latest() const noexcept { return latestIndex>=0?&keys[static_cast<std::size_t>(latestIndex)]:nullptr; }
    // Only search held keys when the most recent one is removed.
    void refreshLatest() noexcept
    {
        latestIndex=-1; std::uint64_t newest=0;
        for(std::size_t i=0;i<keys.size();++i)
            if(keys[i].age>newest) { newest=keys[i].age; latestIndex=static_cast<int>(i); }
    }
    std::array<Key,16*128> keys{};
    // Up to two gates overlap normally; larger pool handles live rate changes.
    std::array<Gate,16> gates{};
    Pattern pattern{};
    std::uint64_t serial=0,previousToken=0;
    std::int64_t clock=0;
    double sampleRate=44100.,interval=11025.,next=0.;
    int current=-1,latestIndex=-1;
    bool running=false;
};
}
