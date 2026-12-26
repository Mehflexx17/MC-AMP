#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "DSP/DspUtils.h"
#include <atomic>
#include <array>

namespace mcamp
{

enum class AmpModel
{
    Clean = 0,
    TwinJazz,
    BlackfaceClean,
    Crunch,
    BluesTweed,
    Ac30Chime,
    ClassicRock,
    British80s,
    PlexiLead,
    HighGain,
    RectoHeavy,
    ModernMetal
};

class AmplifierEngine
{
public:
    AmplifierEngine();

    void prepare(double sampleRate, int maxBlockSize);
    void reset();
    void process(float* left, float* right, int numSamples) noexcept;

    void setModel(AmpModel model) noexcept;
    AmpModel getModel() const noexcept { return static_cast<AmpModel>(modelIndex.load(std::memory_order_relaxed)); }

    void setBypassed(bool shouldBypass) noexcept { bypassed.store(shouldBypass, std::memory_order_relaxed); }
    bool isBypassed() const noexcept { return bypassed.load(std::memory_order_relaxed); }

    // Parameters normalized 0.0 .. 10.0 (amp knob scale)
    void setGain(float val) noexcept     { gain.store(juce::jlimit(0.0f, 10.0f, val), std::memory_order_relaxed); }
    void setBass(float val) noexcept     { bass.store(juce::jlimit(0.0f, 10.0f, val), std::memory_order_relaxed); }
    void setMiddle(float val) noexcept   { middle.store(juce::jlimit(0.0f, 10.0f, val), std::memory_order_relaxed); }
    void setTreble(float val) noexcept   { treble.store(juce::jlimit(0.0f, 10.0f, val), std::memory_order_relaxed); }
    void setPresence(float val) noexcept { presence.store(juce::jlimit(0.0f, 10.0f, val), std::memory_order_relaxed); }
    void setMaster(float val) noexcept   { master.store(juce::jlimit(0.0f, 10.0f, val), std::memory_order_relaxed); }

    float getGain() const noexcept     { return gain.load(std::memory_order_relaxed); }
    float getBass() const noexcept     { return bass.load(std::memory_order_relaxed); }
    float getMiddle() const noexcept   { return middle.load(std::memory_order_relaxed); }
    float getTreble() const noexcept   { return treble.load(std::memory_order_relaxed); }
    float getPresence() const noexcept { return presence.load(std::memory_order_relaxed); }
    float getMaster() const noexcept   { return master.load(std::memory_order_relaxed); }

    juce::var toJson() const;
    void fromJson(const juce::var& v);
    void setDynamicMode(bool enabled) noexcept { dynamicMode.store(enabled, std::memory_order_relaxed); }
    bool getDynamicMode() const noexcept { return dynamicMode.load(std::memory_order_relaxed); }

private:
    struct ChannelState
    {
        dsp::Biquad inputHpf;
        dsp::Biquad preEmphasis;
        dsp::Biquad bassFilter;
        dsp::Biquad midFilter;
        dsp::Biquad trebleFilter;
        dsp::Biquad presenceFilter;
        dsp::Biquad postLpf;
        dsp::Biquad couplingHpf;
        dsp::Biquad transformerShelf;
        float biasEnvelope = 0.0f;
        float supplyEnvelope = 0.0f;
        dsp::DcBlocker dc1;
        dsp::DcBlocker dc2;

        void reset() noexcept
        {
            inputHpf.reset();
            preEmphasis.reset();
            bassFilter.reset();
            midFilter.reset();
            trebleFilter.reset();
            presenceFilter.reset();
            postLpf.reset();
            couplingHpf.reset();
            transformerShelf.reset();
            biasEnvelope = 0.0f;
            supplyEnvelope = 0.0f;
            dc1.reset();
            dc2.reset();
        }
    };

    void updateFiltersIfNeeded() noexcept;

    double currentSampleRate = 48000.0;
    std::array<ChannelState, 2> channels;

    std::atomic<int> modelIndex { static_cast<int>(AmpModel::Clean) };
    std::atomic<bool> bypassed { false };
    std::atomic<bool> dynamicMode { false };
    std::atomic<float> gain { 4.5f };
    std::atomic<float> bass { 5.0f };
    std::atomic<float> middle { 5.0f };
    std::atomic<float> treble { 5.5f };
    std::atomic<float> presence { 5.0f };
    std::atomic<float> master { 6.5f };

    int lastModel = -1;
    float lastBass = -1.0f, lastMid = -1.0f, lastTreble = -1.0f, lastPresence = -1.0f;
};

} // namespace mcamp
