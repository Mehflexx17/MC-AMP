#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP/DspUtils.h"
#include <atomic>
#include <array>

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

enum class MicModel
{
    Dynamic57 = 0,
    Condenser414,
    Ribbon121,
    Tube47
};

class CabinetSimulator
{
public:
    CabinetSimulator();

    void prepare(double sampleRate, int maxBlockSize);
    void reset();
    void process(float* left, float* right, int numSamples);

    void processSpeaker(float* left, float* right, int numSamples);
    void processMicrophone(float* left, float* right, int numSamples);
    void selectBuiltinCabinet(BuiltinCabinet cab);
    BuiltinCabinet getSelectedCabinet() const noexcept { return static_cast<BuiltinCabinet>(selectedCab.load(std::memory_order_relaxed)); }

    bool loadImpulseResponse(const juce::File& wavFile, juce::String& errorOut);
    juce::File getCustomIrFile() const { return customIrFile; }

    void setBypassed(bool shouldBypass) noexcept { bypassed.store(shouldBypass, std::memory_order_relaxed); }
    bool isBypassed() const noexcept { return bypassed.load(std::memory_order_relaxed); }

    void setLevel(float norm) noexcept { level.store(juce::jlimit(0.0f, 1.5f, norm), std::memory_order_relaxed); }
    float getLevel() const noexcept { return level.load(std::memory_order_relaxed); }

    // Microphone & Studio Room controls
    void setMicModel(MicModel m) noexcept { micModel.store(static_cast<int>(m), std::memory_order_relaxed); }
    MicModel getMicModel() const noexcept { return static_cast<MicModel>(micModel.load(std::memory_order_relaxed)); }

    void setMicAxis(float axis01) noexcept { micAxis.store(juce::jlimit(0.0f, 1.0f, axis01), std::memory_order_relaxed); }
    float getMicAxis() const noexcept { return micAxis.load(std::memory_order_relaxed); }
    static int speakerCount(BuiltinCabinet cabinet) noexcept;
    int getMicSpeaker() const noexcept;
    void setMicSpeaker(int speaker) noexcept;
    void setSpeakerDriver(int driver) noexcept { speakerDriver.store(juce::jlimit(0, 5, driver), std::memory_order_relaxed); }
    int getSpeakerDriver() const noexcept { return speakerDriver.load(std::memory_order_relaxed); }

    void setMicDistance(float dist01) noexcept { micDistance.store(juce::jlimit(0.0f, 1.0f, dist01), std::memory_order_relaxed); }
    float getMicDistance() const noexcept { return micDistance.load(std::memory_order_relaxed); }

    void setRoomMix(float mix01) noexcept { roomMix.store(juce::jlimit(0.0f, 1.0f, mix01), std::memory_order_relaxed); }
    float getRoomMix() const noexcept { return roomMix.load(std::memory_order_relaxed); }

    juce::var toJson() const;
    void fromJson(const juce::var& v);

private:
    void loadBuiltinIrBuffer(BuiltinCabinet cab);
    void updateMicFiltersIfNeeded() noexcept;
    static juce::AudioBuffer<float> synthesiseCabinetIr(BuiltinCabinet cab, double sampleRate);

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;

    juce::dsp::Convolution convolution;
    juce::Reverb studioRoom;
    juce::File customIrFile;

    std::array<dsp::Biquad, 2> micCharFilter;
    std::array<dsp::Biquad, 2> micAxisLpf;
    std::array<dsp::Biquad, 2> micProxShelf;

    std::atomic<int> selectedCab { static_cast<int>(BuiltinCabinet::Cab2x12Studio) };
    std::atomic<bool> bypassed { false };
    std::atomic<float> level { 1.0f };
    std::atomic<int> micModel { static_cast<int>(MicModel::Dynamic57) };
    std::atomic<float> micAxis { 0.25f };     // 0=center cap, 1=cone edge
    std::atomic<int> micSpeaker { 0 };
    std::atomic<int> speakerDriver { 0 };
    std::atomic<float> micDistance { 0.15f }; // 0=close, 1=far
    std::atomic<float> roomMix { 0.15f };

    int lastMicModel = -1;
    int lastMicSpeaker = -1;
    float lastAxis = -1.0f;
    float lastDist = -1.0f;
};

} // namespace mcamp
