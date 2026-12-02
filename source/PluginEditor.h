#pragma once
#include "PluginProcessor.h"
#include <memory>

class SamplerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit SamplerAudioProcessorEditor(SamplerAudioProcessor&);
    ~SamplerAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    class Canvas;
    SamplerAudioProcessor& processor;
    std::unique_ptr<Canvas> canvas;
    int currentZoom = 100;
    bool zoomReady=false, applyingZoom=false;
    void timerCallback() override;
    void applyZoom(int);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SamplerAudioProcessorEditor)
};
