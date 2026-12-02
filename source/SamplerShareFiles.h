#pragma once
#include <JuceHeader.h>
#include "ThemePalette.h"
#include "SamplerPatternFile.h"

namespace samplerFiles
{
inline bool writeText(const juce::File& target,const juce::XmlElement& xml)
{
    const juce::TemporaryFile temp(target);
    return temp.getFile().replaceWithText(xml.toString()) && temp.overwriteTargetFileWithTemporary();
}
inline bool writeTheme(const juce::File& target,const samplerTheme::Palette& palette)
{
    juce::XmlElement xml("SamplerTheme");
    for(std::size_t i=0;i<samplerTheme::count;++i) xml.setAttribute(samplerTheme::roles[i].key,juce::Colour(palette[i]).toString());
    return writeText(target,xml);
}
inline bool readTheme(const juce::File& source,samplerTheme::Palette& result)
{
    if(!source.existsAsFile() || source.getSize()>65536) return false;
    const auto xml=juce::XmlDocument::parse(source);
    if(!xml || !xml->hasTagName("SamplerTheme")) return false;
    auto palette=samplerTheme::factoryPalette();
    for(std::size_t i=0;i<samplerTheme::count;++i)
    {
        const auto s=xml->getStringAttribute(samplerTheme::roles[i].key);
        if(s.length()!=8 || !s.containsOnly("0123456789abcdefABCDEF")) return false;
        palette[i]=samplerTheme::opaque(juce::Colour::fromString(s).getARGB());
    }
    result=palette; return true;
}
inline int laneValue(const samplerSequence::Step& s,int lane) noexcept
{
    switch(lane){case 0:return s.velocity; case 1:return s.duration; case 2:return s.semitone; case 3:return s.octave; default:return s.glide?1:0;}
}
inline bool writePattern(const juce::File& target,const samplerSequence::Pattern& p)
{
    if(!samplerSequence::validPattern(p)) return false;
    juce::XmlElement xml("SamplerPattern");
    xml.setAttribute("sync",p.sync?1:0); xml.setAttribute("rate",p.rate); xml.setAttribute("length",p.length);
    for(const auto& step:p.steps)
    {
        auto* child=xml.createNewChildElement("Step");
        for(int lane=0;lane<samplerSequence::laneCount;++lane) child->setAttribute(samplerSequence::laneIDs[lane],laneValue(step,lane));
    }
    return writeText(target,xml);
}
inline bool integer(const juce::XmlElement& xml,const char* key,int lo,int hi,int& out)
{
    const auto s=xml.getStringAttribute(key);
    const auto digits=s.startsWithChar('-')?s.substring(1):s;
    if(digits.isEmpty() || digits.length()>4 || !digits.containsOnly("0123456789")) return false;
    const int n=s.getIntValue(); if(n<lo || n>hi) return false; out=n; return true;
}
inline bool readPattern(const juce::File& source,samplerSequence::Pattern& result)
{
    if(!source.existsAsFile() || source.getSize()>65536) return false;
    const auto xml=juce::XmlDocument::parse(source);
    if(!xml || !xml->hasTagName("SamplerPattern") || xml->getNumChildElements()!=samplerSequence::stepCount) return false;
    samplerSequence::Pattern p; int syncValue=0;
    if(!integer(*xml,"sync",0,1,syncValue) || !integer(*xml,"rate",0,samplerSequence::rateCount-1,p.rate) || !integer(*xml,"length",1,32,p.length)) return false;
    p.sync=syncValue!=0;
    for(int i=0;i<samplerSequence::stepCount;++i)
    {
        const auto* child=xml->getChildElement(i); int v[samplerSequence::laneCount]{};
        if(!child || !child->hasTagName("Step")) return false;
        for(int lane=0;lane<samplerSequence::laneCount;++lane)
            if(!integer(*child,samplerSequence::laneIDs[lane],samplerSequence::laneMin[lane],samplerSequence::laneMax[lane],v[lane])) return false;
        p.steps[static_cast<std::size_t>(i)]={v[0],v[1],v[2],v[3],v[4]!=0};
    }
    result=p; return true;
}
inline bool writeMidi(const juce::File& target,const samplerSequence::Pattern& p,int root)
{
    const auto data=samplerSequence::midiFile(p,root); if(data.empty()) return false;
    const juce::TemporaryFile temp(target);
    return temp.getFile().replaceWithData(data.data(),data.size()) && temp.overwriteTargetFileWithTemporary();
}
}
