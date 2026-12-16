#pragma once
#include <JuceHeader.h>
#include "ThemePalette.h"
#include "SamplerSampleSlot.h"
#include "SamplerEmbeddedLoop.h"
#include "SamplerMelodicSequencer.h"
#include "SamplerSendDelay.h"

class SamplerAudioProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    SamplerAudioProcessor();
    ~SamplerAudioProcessor() override { stopTimer(); }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return delayControls[6] && delayControls[6]->load()>.5f ? 5.0 + 8.0 * 57.0 : 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    samplerTheme::InterfaceState getInterface() const;
    void setColour(std::size_t, std::uint32_t);
    void setPalette(const samplerTheme::Palette&);
    void setZoom(int);
    void setPage(bool);
    bool saveDefaultTheme() const;
    bool saveDefaultZoom() const;
    juce::File shareDirectory(bool theme) const { return settings.getParentDirectory().getChildFile(theme?"Themes":"Patterns"); }
    // Message-thread file associations survive editor reopening, not DAW project sharing.
    juce::File themeFile;
    juce::File presetFile;
    bool presetCollect=false;
    juce::File presetDirectory() const { return settings.getParentDirectory().getChildFile("Presets"); }
    juce::String savePreset(const juce::File&,bool collect);
    juce::String loadPreset(const juce::File&);
    static juce::String copyPresetFile(const juce::File&,const juce::File&);
    void initPreset();
    // Host restoration can arrive off the message thread. Clear the external
    // save association on the message thread, never from the audio callback.
    bool clearRestoredPresetAssociation()
    {
        if(!presetAssociationReset.exchange(false)) return false;
        presetFile=juce::File{}; presetCollect=false; return true;
    }
    std::array<juce::File,2> patternFiles;
    void captureSavedSequence(int layer);
    static juce::File getDataDirectory();
    static juce::String parameterID(int layer, const char* name);
    static juce::String sampleWildcard();
    static bool supportedSample(const juce::File&);
    juce::String loadSample(int layer, const juce::File&, bool resetRegion = true);
    void clearSample(int layer, const juce::String& path = {}, const juce::String& error = {});
    samplerAudio::Preview samplePreview(int layer) const { return layers[static_cast<std::size_t>(layer)].getPreview(); }
    float samplePlayhead(int layer) const { return layers[static_cast<std::size_t>(layer)].playhead.load(); }
    void collectSamples() { for (auto& layer : layers) layer.collect(); }
    float savedBoundary(int layer, int marker) const { return savedBoundaries[layer][marker].load(); }
    static constexpr int layerDialControlCount=13;
    static constexpr int layerControlCount=19;
    static constexpr const char* layerControlIDs[layerControlCount]={"attack","decay","sustain","release","filter","cutoff","resonance","pan","volume","cutoffRate","cutoffAmount","panRate","panAmount","cutoffInverted","panInverted","cutoffSync","panSync","cutoffDivision","panDivision"};
    static constexpr int delayControlCount=8;
    static constexpr const char* delayControlIDs[delayControlCount]={"send1","time","feedback","mix","send2","division","enabled","sync"};
    float savedLayerControl(int layer,int control) const { return layer==2?savedDelay[control].load():savedControls[layer][control].load(); }
    static juce::String sequenceStepID(int layer,int step,int lane);
    static juce::String sequenceControlID(int layer,int control);
    samplerSequence::Pattern sequencePattern(int layer) const noexcept;
    int sequencePlayhead(int layer) const noexcept { return seqPlayhead[layer].load(); }
    float savedSequenceControl(int layer,int control) const noexcept { return savedSeq[layer][control].load(); }
    float savedSequenceStep(int layer,int step,int lane) const noexcept { return savedSeqSteps[layer][step][lane].load(); }
    static constexpr const char* masterVolumeID="master_volume";
    float savedMasterVolume() const noexcept { return masterSaved.load(); }
    void armMidiLearn(const juce::String& id);
    void cancelMidiLearn();
    void clearMidiLearn(const juce::String& id);
    int midiCC(const juce::String& id) const;
    juce::String armedMidi() const { return midiArmed; }
    unsigned midiRevision() const noexcept { return midiChange; }
    juce::AudioProcessorValueTreeState parameters;
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    std::array<samplerAudio::SampleSlot, 2> layers;
    juce::AudioFormatManager formatManager;
    juce::CriticalSection decoderLock;
    std::array<std::atomic<float>*, 2> roots {}, tunes {}, solos {}, starts {}, ends {}, loopStarts {}, loopEnds {}, loops {}, modes {}, xfades {};
    std::atomic<float> savedBoundaries[2][5] {{0.0f,1.0f,0.0f,1.0f,0.0f},{0.0f,1.0f,0.0f,1.0f,0.0f}};
    std::atomic<float>* controls[2][layerControlCount]{};
    std::atomic<float> savedControls[2][layerControlCount]{};
    std::atomic<float>* delayControls[delayControlCount]{};
    std::atomic<float> savedDelay[delayControlCount]{};
    samplerAudio::SendDelay sendDelay;
    std::atomic<float>* masterVolume=nullptr;
    std::atomic<float> masterSaved{0.f};
    juce::SmoothedValue<float> masterGain;
    static constexpr int ccCount=120;
    std::array<juce::String,ccCount> midiMapping;
    std::array<std::atomic<std::uint64_t>,ccCount> midiIncoming{};
    std::array<std::uint64_t,ccCount> midiConsumed{};
    std::atomic<std::uint64_t> midiLatest{0};
    std::atomic<bool> midiCapture{false};
    std::uint64_t midiSerial=0,midiArmAfter=0;
    juce::String midiArmed;
    unsigned midiChange=0;
    void captureMidi(const juce::MidiBuffer&) noexcept;
    void updateMidiCapture();
    void loadMidiMappings();
    void saveMidiMappings() const;
    void timerCallback() override;
    void silenceInstrument(juce::AudioBuffer<float>&,juce::MidiBuffer&);
    void captureSavedBoundaries();
    juce::String decodeSample(const juce::File&,std::unique_ptr<samplerAudio::SampleData>&,samplerAudio::EmbeddedLoop&);
    std::array<samplerSequence::Engine,2> sequences;
    bool seqWasEnabled[2]{}, seqHostWasPlaying[2]{};
    std::atomic<float>* seqControls[2][4]{};
    std::atomic<float>* seqSteps[2][samplerSequence::stepCount][samplerSequence::laneCount]{};
    std::atomic<float> savedSeq[2][4]{}, savedSeqSteps[2][samplerSequence::stepCount][samplerSequence::laneCount]{};
    std::atomic<int> seqPlayhead[2]{{-1},{-1}};

    mutable juce::CriticalSection interfaceLock; // never accessed by audio callbacks
    samplerTheme::InterfaceState interfaceState;
    juce::File settings;
    std::atomic<bool> presetAssociationReset{false};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SamplerAudioProcessor)
};
