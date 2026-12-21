#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include "Amplifier/AmplifierEngine.h"
#include "Cabinet/CabinetSimulator.h"
#include "Effects/EffectsChain.h"
#include "DSP/TunerEngine.h"
#include <atomic>
#include <vector>

namespace mcamp
{

class AudioEngine : public juce::AudioIODeviceCallback,
                    public juce::ChangeListener
{
public:
    AudioEngine();
    ~AudioEngine() override;

    void initialise();
    void shutdown();

    juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager; }
    const juce::AudioDeviceManager& getDeviceManager() const noexcept { return deviceManager; }

    AmplifierEngine& getAmplifier() noexcept { return amplifier; }
    const AmplifierEngine& getAmplifier() const noexcept { return amplifier; }

    CabinetSimulator& getCabinet() noexcept { return cabinet; }
    const CabinetSimulator& getCabinet() const noexcept { return cabinet; }

    EffectsChain& getEffectsChain() noexcept { return effectsChain; }
    const EffectsChain& getEffectsChain() const noexcept { return effectsChain; }

    TunerEngine& getTuner() noexcept { return tuner; }
    const TunerEngine& getTuner() const noexcept { return tuner; }

    juce::String reconnectDevices();
    juce::String setAudioDeviceType(const juce::String& typeName);
    juce::String applyAudioSetup(const juce::AudioDeviceManager::AudioDeviceSetup& setup);
    void saveAudioSetup();

    // Real-time safe gain & master controls
    void setInputGainDb(float db) noexcept;
    float getInputGainDb() const noexcept { return inputGainDb.load(std::memory_order_relaxed); }

    void setOutputGainDb(float db) noexcept;
    float getOutputGainDb() const noexcept { return outputGainDb.load(std::memory_order_relaxed); }

    void setMasterVolume(float norm) noexcept;
    float getMasterVolume() const noexcept { return masterVolume.load(std::memory_order_relaxed); }

    // Real-time safe meters & diagnostics
    float getInputLevelL() const noexcept { return inputLevelL.load(std::memory_order_relaxed); }
    float getInputLevelR() const noexcept { return inputLevelR.load(std::memory_order_relaxed); }
    float getOutputLevelL() const noexcept { return outputLevelL.load(std::memory_order_relaxed); }
    float getOutputLevelR() const noexcept { return outputLevelR.load(std::memory_order_relaxed); }
    bool isInputClipping() const noexcept { return inputClip.load(std::memory_order_relaxed); }
    bool isOutputClipping() const noexcept { return outputClip.load(std::memory_order_relaxed); }
    void resetClipIndicators() noexcept;

    // Auto-calibrate Noise Gate threshold from current input noise floor
    float autoCalibrateNoiseGate();

    double getCpuUsagePercent() const noexcept;
    double getCurrentSampleRate() const noexcept;
    int getCurrentBufferSize() const noexcept;
    juce::String getCurrentDeviceName() const;
    juce::String getCurrentDriverTypeName() const;
    bool isDeviceRunning() const noexcept;
    juce::String getLastError() const { return lastErrorMessage; }

    // AudioIODeviceCallback (Real-time audio thread - NO locks, NO allocations)
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void audioDeviceError(const juce::String& errorMessage) override;

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

private:
    juce::AudioDeviceManager deviceManager;

    AmplifierEngine amplifier;
    CabinetSimulator cabinet;
    EffectsChain effectsChain;
    TunerEngine tuner;
    std::vector<float> workBufL;
    std::vector<float> workBufR;

    std::atomic<float> inputGainDb { 0.0f };
    std::atomic<float> outputGainDb { 0.0f };
    std::atomic<float> masterVolume { 0.75f };

    std::atomic<float> inputGainLinear { 1.0f };
    std::atomic<float> outputGainLinear { 1.0f };

    std::atomic<float> inputLevelL { 0.0f };
    std::atomic<float> inputLevelR { 0.0f };
    std::atomic<float> outputLevelL { 0.0f };
    std::atomic<float> outputLevelR { 0.0f };
    std::atomic<bool> inputClip { false };
    std::atomic<bool> outputClip { false };

    std::atomic<double> activeSampleRate { 48000.0 };
    std::atomic<int> activeBufferSize { 256 };
    std::atomic<bool> running { false };

    juce::String lastErrorMessage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};

} // namespace mcamp
