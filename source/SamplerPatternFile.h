#pragma once
#include "SamplerMelodicSequencer.h"
#include <vector>

namespace samplerSequence
{
// A portable pattern contains musical data, not the layer's enable switch.
inline bool validPattern(const Pattern& p) noexcept
{
    if(p.rate<0 || p.rate>=rateCount || p.length<1 || p.length>stepCount) return false;
    for(const auto& s:p.steps)
        if(s.velocity<0 || s.velocity>100 || s.duration<1 || s.duration>200 || s.semitone<-11 || s.semitone>11 || s.octave<-3 || s.octave>3) return false;
    return true;
}
// Standard MIDI file, one phrase at 960 PPQ, 120 BPM. Export discrete note
// events (Glide is a sampler-specific voice transition, not a MIDI note).
// Separate channels only where equal pitches would otherwise overlap.
inline std::vector<std::uint8_t> midiFile(const Pattern& p,int root)
{
    if(!validPattern(p)) return {};
    struct Event { int tick,note,velocity,channel; };
    std::vector<Event> events;
    std::array<std::array<int,128>,16> busy{};
    const auto interval=beats[p.rate]*960.;
    for(int i=0;i<p.length;++i)
    {
        const auto& s=p.steps[static_cast<std::size_t>(i)];
        if(!s.velocity) continue;
        const int start=static_cast<int>(std::lround(i*interval));
        const int end=std::max(start+1,static_cast<int>(std::lround((i+s.duration*.01)*interval)));
        const int note=std::clamp(root+s.semitone+12*s.octave,0,127);
        int channel=0;
        while(channel<15 && busy[static_cast<std::size_t>(channel)][static_cast<std::size_t>(note)]>start) ++channel;
        busy[static_cast<std::size_t>(channel)][static_cast<std::size_t>(note)]=end;
        events.push_back({start,note,std::clamp(static_cast<int>(std::lround(s.velocity*1.27)),1,127),channel});
        events.push_back({end,note,0,channel});
    }
    std::stable_sort(events.begin(),events.end(),[](const Event& a,const Event& b){return a.tick!=b.tick?a.tick<b.tick:a.velocity<b.velocity;});
    std::vector<std::uint8_t> track{0,0xff,0x51,3,0x07,0xa1,0x20};
    const auto delta=[&](int n){std::uint8_t bytes[4]{}; int len=0; bytes[len++]=static_cast<std::uint8_t>(n&127); while((n>>=7)>0) bytes[len++]=static_cast<std::uint8_t>((n&127)|128); while(len) track.push_back(bytes[--len]);};
    int previous=0;
    for(const auto& e:events)
    {
        delta(e.tick-previous); previous=e.tick;
        track.push_back(static_cast<std::uint8_t>((e.velocity?0x90:0x80)|e.channel)); track.push_back(static_cast<std::uint8_t>(e.note)); track.push_back(static_cast<std::uint8_t>(e.velocity));
    }
    delta(std::max(0,static_cast<int>(std::lround(p.length*interval))-previous));
    track.insert(track.end(),{0xff,0x2f,0});
    std::vector<std::uint8_t> file{'M','T','h','d',0,0,0,6,0,0,0,1,3,192,'M','T','r','k'};
    const auto size=static_cast<std::uint32_t>(track.size());
    for(int shift:{24,16,8,0}) file.push_back(static_cast<std::uint8_t>((size>>shift)&255));
    file.insert(file.end(),track.begin(),track.end()); return file;
}
}
