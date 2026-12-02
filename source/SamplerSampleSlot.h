#pragma once
#include <JuceHeader.h>
#include "SamplerVoiceEngine.h"
#include <atomic>
#include <memory>

namespace samplerAudio
{
struct Preview
{
    juce::String path, name, error;
    // Shared immutable UI snapshot. Only non-realtime code copies or destroys
    // shared pointers; the voice engine receives raw read-only sample pointers.
    std::shared_ptr<const juce::AudioBuffer<float>> audio;
    std::shared_ptr<const std::array<juce::Range<float>,8192>> peaks;
    double rate = 44100.0;
    bool loaded = false, embeddedLoop = false;
    std::uint64_t revision = 0;
};
struct SampleData
{
    double rate = 44100.0;
    Preview preview;
    SampleData* retiredNext = nullptr;
    SampleView view() const noexcept
    {
        const auto& audio=preview.audio;
        return audio && audio->getNumSamples() > 0 ? SampleView{audio->getReadPointer(0), audio->getNumChannels() > 1 ? audio->getReadPointer(1) : nullptr, audio->getNumSamples(), rate} : SampleView{};
    }
};
// Single realtime consumer, serialized non-realtime producers. The audio thread
// only exchanges raw pointers; destruction and decoding always happen off it.
// Retired samples are linked into a single-producer atomic list for off-thread reclamation.
class SampleSlot
{
public:
    ~SampleSlot() { delete pending.exchange(nullptr); collect(); delete active; }
    void publish(std::unique_ptr<SampleData> next)
    {
        const juce::ScopedLock lock(metadataLock);
        next->preview.revision = metadata.revision + 1;
        metadata = next->preview;
        collect();
        delete pending.exchange(next.release());
        // Reclaim once more to cover an audio exchange between the two operations.
        collect();
    }
    Preview getPreview() const { const juce::ScopedLock lock(metadataLock); return metadata; }
    void collect()
    {
        auto* item = retired.exchange(nullptr);
        while (item != nullptr)
        {
            auto* next = item->retiredNext;
            delete item;
            item = next;
        }
    }
    void acceptPending() noexcept
    {
        if (auto* next = pending.exchange(nullptr))
        {
            auto* old = active;
            active = next;
            engine.setSample(active->view());
            playhead.store(-1.0f);
            if (old != nullptr)
            {
                auto* head = retired.load();
                do { old->retiredNext = head; }
                while (!retired.compare_exchange_weak(head,old));
            }
        }
    }
    VoiceEngine engine;
    std::atomic<float> playhead {-1.0f};
private:
    static_assert(std::atomic<float>::is_always_lock_free, "Realtime playhead requires lock-free float atomics");
    static_assert(std::atomic<SampleData*>::is_always_lock_free, "Realtime sample handoff requires lock-free pointers");
    mutable juce::CriticalSection metadataLock;
    Preview metadata;
    std::atomic<SampleData*> pending {nullptr}, retired {nullptr};
    SampleData* active = nullptr;
};
}
