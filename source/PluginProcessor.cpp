#include "PluginProcessor.h"
#include "SamplerEmbeddedLoop.h"
#include "SamplerShareFiles.h"
#include "PluginEditor.h"
#include <cstdlib>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace
{
// New additive controls default to normal phase and free Hz when absent in a saved sound.
// Never copy values from the currently loaded preset into a restored state.
void addMissingModulationDefaults(juce::ValueTree& state)
{
    if(!state.hasType("SamplerParameters")) return;
    for(int layer=0;layer<2;++layer)
        for(const auto* suffix : {"cutoffInverted","panInverted","cutoffSync","panSync","cutoffDivision","panDivision"})
        {
            const auto id=SamplerAudioProcessor::parameterID(layer,suffix);
            if(state.getChildWithProperty("id",id).isValid()) continue;
            juce::ValueTree parameter("PARAM");
            parameter.setProperty("id",id,nullptr);
            parameter.setProperty("value",juce::String(suffix).endsWith("Division")?11.f:0.f,nullptr);
            state.appendChild(parameter,nullptr);
        }
}
void readPalette(const juce::XmlElement& xml, samplerTheme::Palette& palette)
{
    for (std::size_t i = 0; i < samplerTheme::count; ++i)
    {
        const auto s = xml.getStringAttribute(samplerTheme::roles[i].key);
        if (s.length() == 8 && s.containsOnly("0123456789abcdefABCDEF"))
            palette[i] = samplerTheme::opaque(juce::Colour::fromString(s).getARGB());
    }
}
}
SamplerAudioProcessor::SamplerAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "SamplerParameters", createParameters()),
      settings(getDataDirectory().getChildFile("Settings"))
{
    masterVolume=parameters.getRawParameterValue(masterVolumeID);
    formatManager.registerBasicFormats();
    for (int i=0;i<2;++i)
    {
        roots[i] = parameters.getRawParameterValue(parameterID(i,"root"));
        tunes[i] = parameters.getRawParameterValue(parameterID(i,"tune"));
        solos[i] = parameters.getRawParameterValue(parameterID(i,"solo"));
        starts[i] = parameters.getRawParameterValue(parameterID(i,"start"));
        ends[i] = parameters.getRawParameterValue(parameterID(i,"end"));
        loopStarts[i]=parameters.getRawParameterValue(parameterID(i,"loopStart"));
        loopEnds[i]=parameters.getRawParameterValue(parameterID(i,"loopEnd"));
        loops[i]=parameters.getRawParameterValue(parameterID(i,"loop"));
        modes[i]=parameters.getRawParameterValue(parameterID(i,"mode"));
        xfades[i]=parameters.getRawParameterValue(parameterID(i,"xfade"));
        for(int c=0;c<layerControlCount;++c) { controls[i][c]=parameters.getRawParameterValue(parameterID(i,layerControlIDs[c])); savedControls[i][c].store(controls[i][c]->load()); }
    }
    for(int i=0;i<2;++i)
    {
        for(int c=0;c<4;++c) { seqControls[i][c]=parameters.getRawParameterValue(sequenceControlID(i,c)); savedSeq[i][c].store(seqControls[i][c]->load()); }
        for(int step=0;step<samplerSequence::stepCount;++step)
            for(int lane=0;lane<samplerSequence::laneCount;++lane) { seqSteps[i][step][lane]=parameters.getRawParameterValue(sequenceStepID(i,step,lane)); savedSeqSteps[i][step][lane].store(seqSteps[i][step][lane]->load()); }
    }
    for(int c=0;c<delayControlCount;++c) { delayControls[c]=parameters.getRawParameterValue(parameterID(2,delayControlIDs[c])); savedDelay[c].store(delayControls[c]->load()); }
    // If the portable install is read-only, keep settings in the user data folder.
    if (settings.createDirectory().failed() || ! settings.hasWriteAccess())
        settings = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("Dead Channel Audio").getChildFile(juce::String(JucePlugin_Name) + "_Data")
            .getChildFile("Settings");
    settings.createDirectory();
    for(auto& event:midiIncoming) event.store(0,std::memory_order_relaxed);
    loadMidiMappings();
    if (auto xml = juce::XmlDocument::parse(settings.getChildFile("Theme.xml")))
        if (xml->hasTagName("SamplerTheme")) readPalette(*xml, interfaceState.colours);
    const auto zoomFile = settings.getChildFile("ZoomDefault.txt");
    if (zoomFile.existsAsFile())
    {
        const int zoom = zoomFile.loadFileAsString().trim().getIntValue();
        if (zoom >= 75 && zoom <= 300) interfaceState.zoom = zoom;
    }
}
bool SamplerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.inputBuses.isEmpty()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}
juce::String SamplerAudioProcessor::parameterID(int layer, const char* name)
{ return (layer==2?juce::String("delay_"):"sample" + juce::String(layer+1) + "_") + name; }
juce::String SamplerAudioProcessor::sequenceStepID(int layer,int step,int lane)
{ return "seq"+juce::String(layer+1)+"_step"+juce::String(step+1)+"_"+samplerSequence::laneIDs[lane]; }
juce::String SamplerAudioProcessor::sequenceControlID(int layer,int control)
{ return layer==0?juce::String(samplerSequence::controlIDs[control]):juce::String("seq2")+juce::String(samplerSequence::controlIDs[control]).substring(3); }
samplerSequence::Pattern SamplerAudioProcessor::sequencePattern(int layer) const noexcept
{
    samplerSequence::Pattern result;
    result.enabled=seqControls[layer][0]->load()>.5f; result.sync=seqControls[layer][1]->load()>.5f;
    result.rate=static_cast<int>(seqControls[layer][2]->load()); result.length=static_cast<int>(seqControls[layer][3]->load());
    for(int step=0;step<samplerSequence::stepCount;++step)
    {
        auto& v=result.steps[static_cast<std::size_t>(step)];
        v={static_cast<int>(seqSteps[layer][step][0]->load()),static_cast<int>(seqSteps[layer][step][1]->load()),static_cast<int>(seqSteps[layer][step][2]->load()),static_cast<int>(seqSteps[layer][step][3]->load()),seqSteps[layer][step][4]->load()>.5f};
    }
    return result;
}
juce::AudioProcessorValueTreeState::ParameterLayout SamplerAudioProcessor::createParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{masterVolumeID,1},"Master Volume (dB)",juce::NormalisableRange<float>(-60.f,12.f,.1f),0.f));
    for (int i=0;i<2;++i)
    {
        const auto prefix = "Sample " + juce::String(i+1) + " ";
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{parameterID(i,"root"),1},prefix+"Root",0,127,60));
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{parameterID(i,"tune"),1},prefix+"Tune",-12,12,0));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{parameterID(i,"solo"),1},prefix+"Solo",false));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{parameterID(i,"start"),1},prefix+"Start",juce::NormalisableRange<float>(0.0f,1.0f),0.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{parameterID(i,"end"),1},prefix+"End",juce::NormalisableRange<float>(0.0f,1.0f),1.0f));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{parameterID(i,"loop"),1},prefix+"Loop",false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{parameterID(i,"mode"),1},prefix+"Playback",juce::StringArray{"Forward","Bounce","Reverse"},0));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{parameterID(i,"loopStart"),1},prefix+"Loop Start",juce::NormalisableRange<float>(0.0f,1.0f),0.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{parameterID(i,"loopEnd"),1},prefix+"Loop End",juce::NormalisableRange<float>(0.0f,1.0f),1.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{parameterID(i,"xfade"),1},prefix+"Loop Crossfade",juce::NormalisableRange<float>(0.0f,100.0f,.1f),0.0f));
        const auto add=[&](const char* id,const char* name,float lo,float hi,float step,float skew,float init)
        { layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{parameterID(i,id),1},prefix+name,juce::NormalisableRange<float>(lo,hi,step,skew),init)); };
        add("attack","Attack (ms)",0,5000,.1f,.35f,0);
        add("decay","Decay (ms)",0,5000,.1f,.35f,100);
        add("sustain","Sustain (%)",0,100,.1f,1,100);
        add("release","Release (ms)",0,5000,.1f,.35f,5);
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{parameterID(i,"filter"),1},prefix+"Filter",juce::StringArray{"Off","LP","HP","BP"},0));
        add("cutoff","Cutoff (Hz)",20,20000,1,.25f,20000);
        add("resonance","Resonance (%)",0,100,.1f,1,0);
        add("pan","Pan (%)",-100,100,.1f,1,0);
        add("volume","Volume (dB)",-60,12,.1f,1,0);
        add("cutoffRate","Cutoff LFO Rate (Hz)",.01f,20,.01f,.35f,1);
        add("cutoffAmount","Cutoff LFO Amount (%)",0,100,.1f,1,0);
        add("panRate","Pan LFO Rate (Hz)",.01f,20,.01f,.35f,1);
        add("panAmount","Pan LFO Amount (%)",0,100,.1f,1,0);
    }
    juce::StringArray rateNames; for(auto* name:samplerSequence::rateNames) rateNames.add(name);
    const auto delayAdd=[&](int id,const char* name,float lo,float hi,float step,float skew,float init)
    { layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{parameterID(2,delayControlIDs[id]),1},juce::String("Delay ")+name,juce::NormalisableRange<float>(lo,hi,step,skew),init)); };
    delayAdd(0,"Send 1 (%)",0,100,.1f,1,0); delayAdd(1,"Time (ms)",1,8000,1,.35f,500);
    delayAdd(2,"Feedback (%)",0,85,.1f,1,25); delayAdd(3,"Mix (%)",0,100,.1f,1,0); delayAdd(4,"Send 2 (%)",0,100,.1f,1,0);
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{parameterID(2,"division"),1},"Delay Division",rateNames,9));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{parameterID(2,"enabled"),1},"Delay Enabled",false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{parameterID(2,"sync"),1},"Delay Sync",true));
    for(int i=0;i<2;++i)
    {
        const auto prefix="Sequence "+juce::String(i+1)+" ";
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{sequenceControlID(i,0),1},prefix+"Enabled",false));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{sequenceControlID(i,1),1},prefix+"Host Tempo Sync",true));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{sequenceControlID(i,2),1},prefix+"Rate",rateNames,samplerSequence::defaultRate));
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{sequenceControlID(i,3),1},prefix+"Length",1,32,16));
        for(int step=0;step<samplerSequence::stepCount;++step)
            for(int lane=0;lane<samplerSequence::laneCount;++lane)
                layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{sequenceStepID(i,step,lane),1},
                    prefix+"Step "+juce::String(step+1)+" "+samplerSequence::laneIDs[lane],
                    samplerSequence::laneMin[lane],samplerSequence::laneMax[lane],samplerSequence::laneInit[lane]));
    }
    // Append new controls so existing host parameter indices remain unchanged.
    for(int i=0;i<2;++i)
    {
        const auto prefix="Sample "+juce::String(i+1)+" ";
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{parameterID(i,"cutoffInverted"),1},prefix+"Cutoff LFO Inverted",false));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{parameterID(i,"panInverted"),1},prefix+"Pan LFO Inverted",false));
    }
    for(int i=0;i<2;++i)
    {
        const auto prefix="Sample "+juce::String(i+1)+" ";
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{parameterID(i,"cutoffSync"),1},prefix+"Cutoff LFO Sync",false));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{parameterID(i,"panSync"),1},prefix+"Pan LFO Sync",false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{parameterID(i,"cutoffDivision"),1},prefix+"Cutoff LFO Division",rateNames,11));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{parameterID(i,"panDivision"),1},prefix+"Pan LFO Division",rateNames,11));
    }
    return layout;
}
juce::String SamplerAudioProcessor::sampleWildcard() { return "*.wav;*.mp3;*.ogg;*.flac;*.aif;*.aiff"; }
bool SamplerAudioProcessor::supportedSample(const juce::File& file)
{ return file.hasFileExtension("wav;mp3;ogg;flac;aif;aiff"); }
juce::String SamplerAudioProcessor::decodeSample(const juce::File& file,std::unique_ptr<samplerAudio::SampleData>& result,samplerAudio::EmbeddedLoop& embedded)
{
    if (!file.existsAsFile() || !supportedSample(file)) return "Sample missing or unsupported format.";
    // Adapted from SV-Drummer's AudioFormatManager reader and min/max preview.
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0 || reader->numChannels == 0 || !std::isfinite(reader->sampleRate) || reader->sampleRate <= 0)
        return "Unable to decode sample.";
    const int channels = juce::jlimit(1,2,static_cast<int>(reader->numChannels));
    constexpr juce::int64 maxBytes = 128LL * 1024 * 1024;
    if (reader->lengthInSamples > maxBytes / (channels * static_cast<int>(sizeof(float))))
        return "Sample exceeds the 128 MiB decoded audio limit.";
    const auto frames = static_cast<int>(reader->lengthInSamples);
    auto data = std::make_unique<samplerAudio::SampleData>();
    auto audio = std::make_shared<juce::AudioBuffer<float>>(channels,frames);
    audio->clear();
    if (!reader->read(audio.get(),0,frames,0,true,true)) return "Sample data could not be decoded.";
    data->rate = reader->sampleRate;
    data->preview.path = file.getFullPathName();
    data->preview.name = file.getFileName();
    data->preview.loaded = true;
    for (int c=0;c<channels;++c)
    {
        auto* samples = audio->getWritePointer(c);
        for (int i=0;i<frames;++i) samples[i] = std::isfinite(samples[i]) ? juce::jlimit(-8.0f,8.0f,samples[i]) : 0.0f;
    }
    auto peaks = std::make_shared<std::array<juce::Range<float>,8192>>();
    const auto points = static_cast<int>(peaks->size());
    for (int i=0;i<points;++i)
    {
        const int start = static_cast<int>(static_cast<juce::int64>(i)*frames/points);
        const int end = juce::jmin(frames,juce::jmax(start+1,static_cast<int>(static_cast<juce::int64>(i+1)*frames/points)));
        float low=1.0f,high=-1.0f;
        for (int c=0;c<channels;++c)
        {
            auto range=audio->findMinMax(c,start,end-start);
            low=juce::jmin(low,range.getStart()); high=juce::jmax(high,range.getEnd());
        }
        (*peaks)[static_cast<std::size_t>(i)] = {juce::jlimit(-1.0f,1.0f,low),juce::jlimit(-1.0f,1.0f,high)};
    }
    data->preview.audio=std::move(audio);
    data->preview.peaks=std::move(peaks);
    data->preview.rate=data->rate;
    if (auto stream=file.createInputStream())
        embedded=samplerAudio::embeddedLoop([&](std::int64_t offset,unsigned char* bytes,int n)
        { return stream->setPosition(offset) && stream->read(bytes,n)==n; },stream->getTotalLength(),frames);
    data->preview.embeddedLoop=embedded.valid();
    result=std::move(data);
    return {};
}
juce::String SamplerAudioProcessor::loadSample(int index, const juce::File& file, bool resetRegion)
{
    if (index < 0 || index >= 2) return "Invalid sample layer.";
    const juce::ScopedLock lock(decoderLock); // never acquired by processBlock
    std::unique_ptr<samplerAudio::SampleData> data;
    samplerAudio::EmbeddedLoop embedded;
    const auto error=decodeSample(file,data,embedded);
    if(error.isNotEmpty()) return error;
    const int frames=data->preview.audio->getNumSamples();
    if (resetRegion)
    {
        const char* ids[]={"start","end","loopStart","loopEnd","xfade","loop","mode"};
        const float values[]={0.f,1.f,embedded.valid()?static_cast<float>(static_cast<double>(embedded.start)/frames):0.f,
            embedded.valid()?static_cast<float>(static_cast<double>(embedded.end)/frames):1.f,0.f,embedded.valid()?1.f:0.f,static_cast<float>(embedded.mode)};
        for(int i=0;i<7;++i)
        {
            auto* parameter=parameters.getParameter(parameterID(index,ids[i]));
            parameter->beginChangeGesture(); parameter->setValueNotifyingHost(parameter->convertTo0to1(values[i])); parameter->endChangeGesture();
            if(i<5) savedBoundaries[index][i].store(values[i]);
        }
    }
    layers[static_cast<std::size_t>(index)].publish(std::move(data));
    return {};
}
void SamplerAudioProcessor::clearSample(int index, const juce::String& path, const juce::String& error)
{
    if (index < 0 || index >= 2) return;
    const juce::ScopedLock lock(decoderLock);
    auto data = std::make_unique<samplerAudio::SampleData>();
    data->preview.path = path; data->preview.error = error;
    layers[static_cast<std::size_t>(index)].publish(std::move(data));
}
void SamplerAudioProcessor::prepareToPlay(double rate, int)
{ masterGain.reset(rate,.01); masterGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(masterVolume->load())); sendDelay.prepare(rate); for(int i=0;i<2;++i) { sequences[i].prepare(rate); seqWasEnabled[i]=false; seqHostWasPlaying[i]=false; seqPlayhead[i].store(-1); } for (auto& layer : layers) { layer.engine.prepare(rate); layer.playhead.store(-1.0f); } }
void SamplerAudioProcessor::releaseResources()
{ sendDelay.reset(); for(int i=0;i<2;++i) { sequences[i].reset(); seqWasEnabled[i]=false; seqHostWasPlaying[i]=false; seqPlayhead[i].store(-1); } for (auto& layer : layers) { layer.engine.reset(); layer.playhead.store(-1.0f); } }
void SamplerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    captureMidi(midi);
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    for (auto& layer : layers) layer.acceptPending();
    if (buffer.getNumChannels() < 2) { midi.clear(); return; }
    // Use the audio-thread-owned sample views, not the UI metadata or its lock.
    const bool loaded[2]={layers[0].engine.hasSample(),layers[1].engine.hasSample()};
    const bool soloed[2]={loaded[0] && solos[0]->load()>.5f,loaded[1] && solos[1]->load()>.5f};
    const bool anySolo=soloed[0] || soloed[1];
    const float gains[]={ !anySolo || soloed[0] ? .5f : 0.f, !anySolo || soloed[1] ? .5f : 0.f };
    const bool seqEnabled[2]={loaded[0] && seqControls[0][0]->load()>.5f,loaded[1] && seqControls[1][0]->load()>.5f};
    double bpm=120.; bool hostPlaying=false, havePosition=false;
    if((loaded[0] && (controls[0][15]->load()>.5f || controls[0][16]->load()>.5f)) || (loaded[1] && (controls[1][15]->load()>.5f || controls[1][16]->load()>.5f)) || seqEnabled[0] || seqEnabled[1] || (delayControls[6]->load()>.5f && delayControls[7]->load()>.5f))
        if(auto* head=getPlayHead()) if(const auto position=head->getPosition())
        {
            havePosition=true; hostPlaying=position->getIsPlaying();
            if(const auto tempo=position->getBpm()) bpm=*tempo;
        }
    for(int i=0;i<2;++i)
    {
        if(!loaded[i]) continue;
        const auto c=[&](int j){return controls[i][j]->load();};
        layers[i].engine.setControls({{c(0),c(1),c(2)*.01f,c(3)},static_cast<int>(c(4)),c(5),c(6)*.01f,c(7)*.01f,c(8),samplerSequence::lfoRateHz(c(9),c(15)>.5f,bpm,static_cast<int>(c(17))),c(10)*.01f,samplerSequence::lfoRateHz(c(11),c(16)>.5f,bpm,static_cast<int>(c(18))),c(12)*.01f,c(13)>.5f,c(14)>.5f});
    }
    const auto d=[&](int c){return delayControls[c]->load();};
    const double delaySeconds=d(7)>.5f ? 60./(std::isfinite(bpm)?std::clamp(bpm,10.,1000.):120.)*samplerSequence::beats[std::clamp(static_cast<int>(d(5)),0,samplerSequence::rateCount-1)] : d(1)*.001;
    sendDelay.configure(d(6)>.5f,delaySeconds,d(2)*.01f,d(3)*.01f);
    const float sends[]={d(0)*.01f,d(4)*.01f};
    for(int i=0;i<2;++i)
    {
        if(seqEnabled[i]!=seqWasEnabled[i])
        {
            sequences[i].reset(); layers[i].engine.reset(); seqWasEnabled[i]=seqEnabled[i]; seqHostWasPlaying[i]=false;
            if(!loaded[i]) continue;
            const auto c=[&](int j){return controls[i][j]->load();};
            layers[i].engine.setControls({{c(0),c(1),c(2)*.01f,c(3)},static_cast<int>(c(4)),c(5),c(6)*.01f,c(7)*.01f,c(8),samplerSequence::lfoRateHz(c(9),c(15)>.5f,bpm,static_cast<int>(c(17))),c(10)*.01f,samplerSequence::lfoRateHz(c(11),c(16)>.5f,bpm,static_cast<int>(c(18))),c(12)*.01f,c(13)>.5f,c(14)>.5f});
        }
        if(seqEnabled[i])
        {
            const bool syncEnabled=seqControls[i][1]->load()>.5f;
            if(syncEnabled && havePosition)
            {
                if(seqHostWasPlaying[i] && !hostPlaying) sequences[i].stop([&](std::uint64_t token){layers[i].engine.noteOffToken(token);});
                seqHostWasPlaying[i]=hostPlaying;
            }
            else if(!syncEnabled) seqHostWasPlaying[i]=false;
            // A stopped sequence cannot generate notes until MIDI arrives.
            // Refresh before any MIDI event or running block, including the first key press.
            if(sequences[i].isRunning() || !midi.isEmpty())
                sequences[i].configure(sequencePattern(i),bpm);
        }
    }
    const auto startVoice=[&](int i,int channel,int note,float velocity)
    {
        return layers[i].engine.noteOn(channel,note,velocity,static_cast<int>(roots[i]->load()),static_cast<int>(tunes[i]->load()),starts[i]->load(),ends[i]->load(),static_cast<samplerAudio::PlaybackMode>(static_cast<int>(modes[i]->load())),loops[i]->load()>.5f,loopStarts[i]->load(),loopEnds[i]->load(),xfades[i]->load());
    };
    int offset = 0;
    const int count = buffer.getNumSamples();
    const auto render = [&](int end)
    {
        if (end <= offset) return;
        for(int base=offset;base<end;)
        {
            const int size=sendDelay.active()?std::min(256,end-base):end-base;
            float sendL[256]{},sendR[256]{};
            for(int i=0;i<2;++i)
            {
                if(!loaded[i]) continue;
                const auto renderLayer=[&](int at,int n)
                {
                    auto* outL=buffer.getWritePointer(0,base+at); auto* outR=buffer.getWritePointer(1,base+at);
                    if(!sendDelay.active() || sends[i]==0.f) { layers[i].engine.render(outL,outR,n,gains[i]); return; }
                    float l[256]{},r[256]{};
                    layers[i].engine.render(l,r,n,gains[i]);
                    for(int j=0;j<n;++j) { outL[j]+=l[j]; outR[j]+=r[j]; sendL[at+j]+=l[j]*sends[i]; sendR[at+j]+=r[j]*sends[i]; }
                };
                if(seqEnabled[i]) sequences[i].process(size,renderLayer,[&](int note,float velocity){return startVoice(i,1,note,velocity);},[&](std::uint64_t token){layers[i].engine.noteOffToken(token);},
                    [&](std::uint64_t token,int note,float velocity,double frames){return layers[i].engine.glideToken(token,note,velocity,static_cast<int>(roots[i]->load()),static_cast<int>(tunes[i]->load()),frames);});
                else renderLayer(0,size);
            }
            if(sendDelay.active()) for(int j=0;j<size;++j) sendDelay.tick(sendL[j],sendR[j],buffer.getWritePointer(0)[base+j],buffer.getWritePointer(1)[base+j]);
            base+=size;
        }
        offset=end;
    };
    for (const auto event : midi)
    {
        render(juce::jlimit(offset,count,event.samplePosition));
        if (event.numBytes > 3) continue; // no SysEx allocation in the audio callback
        const auto message = event.getMessage();
        for (int i=0;i<2;++i)
        {
            if(!loaded[i]) continue;
            auto& engine = layers[i].engine;
            if(seqEnabled[i])
            {
                const auto seqOff=[&](std::uint64_t token){engine.noteOffToken(token);};
                if(message.isNoteOn()) sequences[i].keyOn(message.getChannel(),message.getNoteNumber(),message.getFloatVelocity());
                else if(message.isNoteOff()) sequences[i].keyOff(message.getChannel(),message.getNoteNumber(),seqOff);
                else if(message.isAllSoundOff()) { sequences[i].stop(seqOff); engine.reset(); }
                else if(message.isAllNotesOff()) sequences[i].channelOff(message.getChannel(),seqOff);
                continue;
            }
            if (message.isNoteOn()) startVoice(i,message.getChannel(),message.getNoteNumber(),message.getFloatVelocity());
            else if (message.isNoteOff()) engine.noteOff(message.getChannel(),message.getNoteNumber());
            else if (message.isSustainPedalOn()) engine.sustain(message.getChannel(),true);
            else if (message.isSustainPedalOff()) engine.sustain(message.getChannel(),false);
            else if (message.isAllSoundOff()) engine.allNotesOff(message.getChannel(),true);
            else if (message.isAllNotesOff()) engine.allNotesOff(message.getChannel(),false);
        }
    }
    render(count);
    masterGain.setTargetValue(juce::Decibels::decibelsToGain(masterVolume->load()));
    if(masterGain.isSmoothing() || masterGain.getCurrentValue()!=1.f)
    {
        auto* l=buffer.getWritePointer(0); auto* r=buffer.getWritePointer(1);
        for(int j=0;j<count;++j) { const auto gain=masterGain.getNextValue(); l[j]*=gain; r[j]*=gain; }
    }
    for(int i=0;i<2;++i) seqPlayhead[i].store(seqEnabled[i]?sequences[i].playhead():-1);
    for (auto& layer : layers) layer.playhead.store(layer.engine.playhead());
    midi.clear();
}
void SamplerAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    captureMidi(midi);
    silenceInstrument(buffer,midi);
}
void SamplerAudioProcessor::silenceInstrument(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi)
{
    masterGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(masterVolume->load()));
    sendDelay.reset();
    for (auto& layer : layers) { layer.acceptPending(); layer.engine.reset(); layer.playhead.store(-1.0f); }
    for(int i=0;i<2;++i) { sequences[i].reset(); seqWasEnabled[i]=false; seqHostWasPlaying[i]=false; seqPlayhead[i].store(-1); }
    buffer.clear(); midi.clear();
}
juce::AudioProcessorEditor* SamplerAudioProcessor::createEditor() { return new SamplerAudioProcessorEditor(*this); }

samplerTheme::InterfaceState SamplerAudioProcessor::getInterface() const
{ const juce::ScopedLock lock(interfaceLock); return interfaceState; }
void SamplerAudioProcessor::setColour(std::size_t i, std::uint32_t c)
{ const juce::ScopedLock lock(interfaceLock); if (i < samplerTheme::count) interfaceState.colours[i] = samplerTheme::opaque(c); }
void SamplerAudioProcessor::setPalette(const samplerTheme::Palette& palette)
{ const juce::ScopedLock lock(interfaceLock); interfaceState.colours = palette; for (auto& c : interfaceState.colours) c = samplerTheme::opaque(c); }
void SamplerAudioProcessor::setZoom(int z)
{ const juce::ScopedLock lock(interfaceLock); interfaceState.zoom = samplerTheme::validZoom(z); }
void SamplerAudioProcessor::setPage(bool b)
{ const juce::ScopedLock lock(interfaceLock); interfaceState.sequencers = b; }
bool SamplerAudioProcessor::saveDefaultTheme() const
{
    return samplerFiles::writeTheme(settings.getChildFile("Theme.xml"),getInterface().colours);
}
bool SamplerAudioProcessor::saveDefaultZoom() const
{ return settings.getChildFile("ZoomDefault.txt").replaceWithText(juce::String(getInterface().zoom)); }
void SamplerAudioProcessor::captureSavedSequence(int layer)
{
    for(int c=0;c<4;++c) savedSeq[layer][c].store(seqControls[layer][c]->load());
    for(int step=0;step<samplerSequence::stepCount;++step)
        for(int lane=0;lane<samplerSequence::laneCount;++lane) savedSeqSteps[layer][step][lane].store(seqSteps[layer][step][lane]->load());
}
void SamplerAudioProcessor::captureSavedBoundaries()
{
    masterSaved.store(masterVolume->load());
    for(int c=0;c<delayControlCount;++c) savedDelay[c].store(delayControls[c]->load());
    for(int i=0;i<2;++i) captureSavedSequence(i);
    for(int i=0;i<2;++i) for(int c=0;c<layerControlCount;++c) savedControls[i][c].store(controls[i][c]->load());
    for (int i=0;i<2;++i) { savedBoundaries[i][0].store(starts[i]->load()); savedBoundaries[i][1].store(ends[i]->load()); savedBoundaries[i][2].store(loopStarts[i]->load()); savedBoundaries[i][3].store(loopEnds[i]->load()); savedBoundaries[i][4].store(xfades[i]->load()); }
}
namespace
{
// Preserve original encoded files (including embedded loop metadata). Stage copies
// alongside the preset; publish the XML only after all copies succeed.
// Never remove an older collection: another preset or DAW may still reference it.
juce::String writeSoundPreset(const juce::File& target,juce::XmlElement& xml,
                              const std::array<juce::String,2>& paths,bool collect)
{
    if(target.getParentDirectory().createDirectory().failed()) return "Unable to create preset folder.";
    xml.setAttribute("collected",collect?1:0);
    juce::File assets;
    auto fail=[&](const juce::String& message) { if(assets!=juce::File{}) assets.deleteRecursively(); return message; };
    for(int i=0;i<2;++i)
    {
        auto path=paths[static_cast<std::size_t>(i)];
        if(path.isNotEmpty())
        {
            if(!juce::File::isAbsolutePath(path)) return fail("Invalid sample reference.");
            const juce::File source(path);
            if(!source.existsAsFile() || !SamplerAudioProcessor::supportedSample(source))
                return fail("Sample "+juce::String(i+1)+" is unavailable; preset not saved.");
            if(collect)
            {
                if(assets==juce::File{})
                {
                    auto candidate=target.getParentDirectory().getChildFile("Sampler-Samples-"+target.getFileNameWithoutExtension().substring(0,40)+"-"+juce::Uuid().toString());
                    if(candidate.exists() || candidate.createDirectory().failed()) return "Unable to create sample collection folder.";
                    assets=candidate;
                }
                const auto layerFolder=assets.getChildFile("Sample"+juce::String(i+1));
                if(layerFolder.createDirectory().failed()) return fail("Unable to create sample collection folder.");
                const auto dest=layerFolder.getChildFile(source.getFileName());
                if(!source.copyFileTo(dest) || dest.getSize()!=source.getSize()) return fail("Unable to copy sample "+juce::String(i+1)+"; preset not saved.");
                path=dest.getRelativePathFrom(target.getParentDirectory());
            }
        }
        xml.setAttribute("samplePath"+juce::String(i+1),path);
    }
    if(!samplerFiles::writeText(target,xml)) return fail("Unable to save preset.");
    return {};
}
std::unique_ptr<juce::XmlElement> readSoundPreset(const juce::File& source)
{
    if(!source.existsAsFile() || source.getSize()>1024*1024) return {};
    auto xml=juce::XmlDocument::parse(source);
    if(!xml || !xml->hasTagName("SamplerPreset") || !xml->hasAttribute("collected") || xml->getNumChildElements()!=1 || !xml->getChildByName("SamplerParameters")) return {};
    const auto flag=xml->getStringAttribute("collected");
    if(flag!="0" && flag!="1") return {};
    return xml;
}
bool resolvePresetSamples(const juce::XmlElement& xml,const juce::File& source,std::array<juce::String,2>& paths)
{
    const bool collect=xml.getStringAttribute("collected")=="1";
    for(int i=0;i<2;++i)
    {
        const auto key="samplePath"+juce::String(i+1);
        if(!xml.hasAttribute(key)) return false;
        const auto path=xml.getStringAttribute(key);
        if(path.isEmpty()) continue;
        if(juce::File::isAbsolutePath(path)==collect) return false;
        const auto file=collect?source.getParentDirectory().getChildFile(path):juce::File(path);
        if(collect && !file.isAChildOf(source.getParentDirectory())) return false;
        paths[static_cast<std::size_t>(i)]=file.getFullPathName();
    }
    return true;
}
}
// Sound presets deliberately exclude interface state and external theme/pattern associations.
juce::String SamplerAudioProcessor::savePreset(const juce::File& target,bool collect)
{
    const juce::ScopedLock lock(decoderLock);
    juce::XmlElement xml("SamplerPreset");
    auto parameterXml=parameters.copyState().createXml();
    if(!parameterXml) return "Unable to capture parameters.";
    xml.addChildElement(parameterXml.release());
    std::array<juce::String,2> paths;
    for(int i=0;i<2;++i)
    {
        const auto preview=samplePreview(i);
        if(preview.path.isNotEmpty() && !preview.loaded) return "Sample "+juce::String(i+1)+" is unavailable; preset not saved.";
        paths[static_cast<std::size_t>(i)]=preview.path;
    }
    const auto error=writeSoundPreset(target,xml,paths,collect);
    if(error.isEmpty()) {presetAssociationReset.store(false); presetFile=target; presetCollect=collect; captureSavedBoundaries();}
    return error;
}
juce::String SamplerAudioProcessor::copyPresetFile(const juce::File& source,const juce::File& target)
{
    if(target.exists()) return "Preset copy destination already exists.";
    auto xml=readSoundPreset(source);
    std::array<juce::String,2> paths;
    if(!xml || !resolvePresetSamples(*xml,source,paths)) return "Invalid preset file.";
    const bool collect=xml->getStringAttribute("collected")=="1";
    return writeSoundPreset(target,*xml,paths,collect);
}
juce::String SamplerAudioProcessor::loadPreset(const juce::File& source)
{
    const juce::ScopedLock lock(decoderLock);
    const auto xml=readSoundPreset(source);
    std::array<juce::String,2> paths;
    if(!xml || !resolvePresetSamples(*xml,source,paths)) return "Invalid preset file or sample reference.";
    const auto* param=xml->getChildByName("SamplerParameters");
    auto state=juce::ValueTree::fromXml(*param);
    addMissingModulationDefaults(state);
    const auto expected=parameters.copyState();
    if(!state.isValid() || state.getNumChildren()!=expected.getNumChildren()) return "Invalid parameter set.";
    juce::StringArray seen;
    for(int i=0;i<state.getNumChildren();++i)
    {
        const auto child=state.getChild(i);
        const auto id=child.getProperty("id").toString();
        auto* parameter=parameters.getParameter(id);
        if(!child.hasType("PARAM") || !parameter || seen.contains(id) || !child.hasProperty("value")) return "Invalid parameter set.";
        seen.add(id);
        const auto valueText=child.getProperty("value").toString();
        const auto* begin=valueText.toRawUTF8(); char* end=nullptr;
        const double n=std::strtod(begin,&end);
        const auto range=parameter->getNormalisableRange();
        if(begin==end || *end!='\0' || !std::isfinite(n) || n<range.start-1.e-5 || n>range.end+1.e-5) return "Invalid parameter value.";
    }
    const bool collect=xml->getStringAttribute("collected")=="1";
    std::array<std::unique_ptr<samplerAudio::SampleData>,2> decoded;
    for(int i=0;i<2;++i)
    {
        const auto path=paths[static_cast<std::size_t>(i)];
        if(path.isEmpty()) {decoded[i]=std::make_unique<samplerAudio::SampleData>(); continue;}
        const juce::File file(path);
        samplerAudio::EmbeddedLoop embedded;
        const auto error=decodeSample(file,decoded[i],embedded);
        if(error.isNotEmpty()) return "Sample "+juce::String(i+1)+": "+error+" Preset not loaded.";
    }
    // Apply only after both samples and all parameters have been validated.
    parameters.replaceState(state);
    for(int i=0;i<2;++i) layers[static_cast<std::size_t>(i)].publish(std::move(decoded[i]));
    presetAssociationReset.store(false); presetFile=source; presetCollect=collect; captureSavedBoundaries();
    return {};
}
void SamplerAudioProcessor::initPreset()
{
    const juce::ScopedLock lock(decoderLock);
    for(auto* parameter:getParameters())
    {
        parameter->beginChangeGesture(); parameter->setValueNotifyingHost(parameter->getDefaultValue()); parameter->endChangeGesture();
    }
    for(int i=0;i<2;++i) clearSample(i);
    presetAssociationReset.store(false); presetFile=juce::File{}; presetCollect=false; captureSavedBoundaries();
}
void SamplerAudioProcessor::getStateInformation(juce::MemoryBlock& data)
{
    captureSavedBoundaries();
    const auto s = getInterface();
    juce::XmlElement xml("SamplerInterface");
    xml.setAttribute("version", 1);
    xml.setAttribute("zoom", s.zoom);
    xml.setAttribute("sequencers", s.sequencers);
    if (auto parameterXml = parameters.copyState().createXml()) xml.addChildElement(parameterXml.release());
    for (int i=0;i<2;++i) xml.setAttribute("samplePath"+juce::String(i+1),samplePreview(i).path);
    copyXmlToBinary(xml, data);
}
void SamplerAudioProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
    {
        if (! xml->hasTagName("SamplerInterface") || xml->getIntAttribute("version") != 1) return;
        presetAssociationReset.store(true);
        // The host owns instance geometry/page, never the plugin's theme.
        {
            const juce::ScopedLock lock(interfaceLock);
            interfaceState.zoom = samplerTheme::validZoom(xml->getIntAttribute("zoom", interfaceState.zoom));
            interfaceState.sequencers = xml->getBoolAttribute("sequencers", interfaceState.sequencers);
        }
        if (const auto* param = xml->getChildByName("SamplerParameters"))
        {
            auto restored=juce::ValueTree::fromXml(*param);
            addMissingModulationDefaults(restored);
            parameters.replaceState(restored);
        }
        captureSavedBoundaries();
        for (int i=0;i<2;++i)
        {
            const auto path = xml->getStringAttribute("samplePath"+juce::String(i+1));
            if (path.isEmpty()) clearSample(i);
            else if (!juce::File::isAbsolutePath(path)) clearSample(i,path,"Invalid sample path.");
            else
            {
                const auto error = loadSample(i,juce::File(path),false);
                if (error.isNotEmpty()) clearSample(i,path,error);
            }
        }
    }
}
juce::File SamplerAudioProcessor::getDataDirectory()
{
#if JUCE_WINDOWS
    std::array<wchar_t, 32768> modulePath {};
    const auto moduleHandle = static_cast<HMODULE>(juce::Process::getCurrentModuleInstanceHandle());
    if (moduleHandle != nullptr)
    {
        const auto n = ::GetModuleFileNameW(moduleHandle, modulePath.data(), static_cast<DWORD>(modulePath.size()));
        if (n > 0 && n < modulePath.size() - 1)
        {
            const juce::File moduleFile(juce::String(modulePath.data()));
            auto folder = moduleFile.getParentDirectory();
            for (int depth = 0; depth < 6; ++depth)
            {
                if (folder.hasFileExtension(".vst3"))
                    return folder.getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
                const auto parent = folder.getParentDirectory();
                if (parent == folder) break;
                folder = parent;
            }
            return moduleFile.getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
        }
    }
#endif
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Dead Channel Audio").getChildFile(juce::String(JucePlugin_Name) + "_Data");
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SamplerAudioProcessor(); }

void SamplerAudioProcessor::updateMidiCapture()
{
    const bool needed=midiArmed.isNotEmpty() || std::any_of(midiMapping.begin(),midiMapping.end(),[](const juce::String& id){return id.isNotEmpty();});
    midiCapture.store(needed,std::memory_order_release);
    if(needed) { if(!isTimerRunning()) startTimerHz(60); } else stopTimer();
}
void SamplerAudioProcessor::loadMidiMappings()
{
    juce::StringArray lines; lines.addLines(settings.getChildFile("MidiLearn.ini").loadFileAsString());
    for(const auto& line:lines)
    {
        const auto id=line.upToFirstOccurrenceOf("=",false,false).trim();
        const auto value=line.fromFirstOccurrenceOf("=",false,false).trim();
        if(id.isEmpty() || value.isEmpty() || !value.containsOnly("0123456789") || !parameters.getParameter(id)) continue;
        const int cc=value.getIntValue(); if(cc<0 || cc>=ccCount) continue;
        for(auto& mapped:midiMapping) if(mapped==id) mapped.clear();
        midiMapping[static_cast<std::size_t>(cc)]=id;
    }
    updateMidiCapture();
}
void SamplerAudioProcessor::saveMidiMappings() const
{
    juce::String data="[MidiLearn]\n";
    for(int cc=0;cc<ccCount;++cc) if(midiMapping[cc].isNotEmpty()) data+=midiMapping[cc]+"="+juce::String(cc)+"\n";
    settings.getChildFile("MidiLearn.ini").replaceWithText(data);
}
int SamplerAudioProcessor::midiCC(const juce::String& id) const
{
    if(id.isNotEmpty()) for(int cc=0;cc<ccCount;++cc) if(midiMapping[cc]==id) return cc;
    return -1;
}
void SamplerAudioProcessor::armMidiLearn(const juce::String& id)
{
    if(!parameters.getParameter(id)) return;
    midiArmAfter=midiLatest.load(std::memory_order_acquire)>>14;
    midiArmed=id; ++midiChange; updateMidiCapture();
}
void SamplerAudioProcessor::cancelMidiLearn() { midiArmed.clear(); ++midiChange; updateMidiCapture(); }
void SamplerAudioProcessor::clearMidiLearn(const juce::String& id)
{
    const int cc=midiCC(id);
    if(cc>=0) { midiMapping[cc].clear(); saveMidiMappings(); }
    if(midiArmed==id) midiArmed.clear();
    ++midiChange; updateMidiCapture();
}
void SamplerAudioProcessor::captureMidi(const juce::MidiBuffer& midi) noexcept
{
    if(!midiCapture.load(std::memory_order_acquire)) return;
    for(const auto event:midi)
    {
        if(event.numBytes!=3 || (event.data[0]&0xf0)!=0xb0) continue;
        const int cc=event.data[1]&127; if(cc>=ccCount) continue;
        const auto packed=(++midiSerial<<14)|(static_cast<std::uint64_t>(cc)<<7)|static_cast<std::uint64_t>(event.data[2]&127);
        midiIncoming[cc].store(packed,std::memory_order_release);
        midiLatest.store(packed,std::memory_order_release);
    }
}
void SamplerAudioProcessor::timerCallback()
{
    const auto latest=midiLatest.load(std::memory_order_acquire);
    if(midiArmed.isNotEmpty() && (latest>>14)>midiArmAfter)
    {
        const auto cc=static_cast<std::size_t>((latest>>7)&127);
        if(cc<midiMapping.size())
        {
            for(auto& mapped:midiMapping) if(mapped==midiArmed) mapped.clear();
            midiMapping[cc]=midiArmed; midiArmed.clear(); ++midiChange;
            saveMidiMappings();
        }
    }
    for(std::size_t cc=0;cc<midiMapping.size();++cc)
    {
        const auto event=midiIncoming[cc].load(std::memory_order_acquire);
        if(event==midiConsumed[cc]) continue;
        midiConsumed[cc]=event;
        if(midiMapping[cc].isEmpty()) continue;
        if(auto* param=parameters.getParameter(midiMapping[cc]))
        {
            const auto norm=param->convertTo0to1(param->convertFrom0to1(static_cast<float>(event&127)/127.f));
            if(norm!=param->getValue()) param->setValueNotifyingHost(norm);
        }
    }
    updateMidiCapture();
}
