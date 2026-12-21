#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace mcamp
{

enum class BuiltinCabinet
{
    Cab1x12Vintage = 0,
    Cab1x12Tweed,
    Cab1x12Alnico,
    Cab2x12Studio,
    Cab2x12Boutique,
    Cab2x12Jazz,
    Cab4x12Classic,
    Cab4x12Green,
    Cab4x12Metal,
    Cab4x12Modern,
    CustomIR
};

class CabinetSimulator
{
public:
    CabinetSimulator();

    void prepare(double sampleRate, int maxBlockSize);
    void reset();
    void process(float* left, float* right, int numSamples);

    void selectBuiltinCabinet(BuiltinCabinet cab);
    BuiltinCabinet getSelectedCabinet() const noexcept { return static_cast<BuiltinCabinet>(selectedCab.load(std::memory_order_relaxed)); }

    bool loadImpulseResponse(const juce::File& wavFile, juce::String& errorOut);
    juce::File getCustomIrFile() const { return customIrFile; }

    void setBypassed(bool shouldBypass) noexcept { bypassed.store(shouldBypass, std::memory_order_relaxed); }
    bool isBypassed() const noexcept { return bypassed.load(std::memory_order_relaxed); }

    void setLevel(float norm) noexcept { level.store(juce::jlimit(0.0f, 1.5f, norm), std::memory_order_relaxed); }
    float getLevel() const noexcept { return level.load(std::memory_order_relaxed); }

    juce::var toJson() const;
    void fromJson(const juce::var& v);

private:
    void loadBuiltinIrBuffer(BuiltinCabinet cab);
    static juce::AudioBuffer<float> synthesiseCabinetIr(BuiltinCabinet cab, double sampleRate);

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;

    juce::dsp::Convolution convolution;
    juce::File customIrFile;

    std::atomic<int> selectedCab { static_cast<int>(BuiltinCabinet::Cab2x12Studio) };
    std::atomic<bool> bypassed { false };
    std::atomic<float> level { 1.0f };
};

} // namespace mcamp
