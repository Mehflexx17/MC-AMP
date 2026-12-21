#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>
#include <vector>
#include <functional>

namespace mcamp
{

class AudioEngine;

enum class MidiTargetType
{
    MasterVolume = 0,
    InputGain,
    OutputGain,
    AmpGain,
    AmpBass,
    AmpMiddle,
    AmpTreble,
    AmpPresence,
    AmpMaster,
    AmpBypass,
    CabLevel,
    CabBypass
};

struct MidiCcMapping
{
    int ccNumber = 0;
    int channel = 0; // 0 = omni, 1..16
    MidiTargetType target = MidiTargetType::MasterVolume;
};

class MidiController : public juce::MidiInputCallback,
                       public juce::ChangeBroadcaster
{
public:
    explicit MidiController(AudioEngine& audioEngineIn);
    ~MidiController() override;

    void initialise();
    void shutdown();

    juce::Array<juce::MidiDeviceInfo> getAvailableDevices() const;
    bool openDevice(const juce::String& deviceIdentifier);
    void closeDevice();
    bool isDeviceOpen() const noexcept { return midiInput != nullptr; }
    juce::String getCurrentDeviceName() const;
    juce::String getCurrentDeviceId() const;

    // MIDI Learn
    void startLearn(MidiTargetType target);
    void cancelLearn();
    bool isLearning() const noexcept { return learning.load(std::memory_order_relaxed); }
    MidiTargetType getLearnTarget() const noexcept { return learnTarget; }

    // Mappings
    void addOrUpdateMapping(const MidiCcMapping& mapping);
    void removeMapping(int index);
    void clearMappings();
    std::vector<MidiCcMapping> getMappings() const;

    void saveMappings() const;
    void loadMappings();
    void setMappingsFileForTesting(const juce::File& file);

    // Program Change callback (passes 0..127 program index)
    std::function<void(int)> onProgramChange;

    // Activity indicator
    bool wasRecentlyActive() const noexcept;
    juce::String getLastMessageSummary() const;

    // Public for testing
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;

    static juce::String getTargetDisplayName(MidiTargetType target);

private:
    void applyTargetValue(MidiTargetType target, float norm01);
    juce::File getMappingsFile() const;

    AudioEngine& audioEngine;
    std::unique_ptr<juce::MidiInput> midiInput;
    juce::String currentDeviceId;
    juce::String currentDeviceName;

    mutable juce::CriticalSection mappingLock;
    std::vector<MidiCcMapping> mappings;

    std::atomic<bool> learning { false };
    MidiTargetType learnTarget { MidiTargetType::MasterVolume };

    std::atomic<juce::int64> lastActivityMs { 0 };
    mutable juce::CriticalSection summaryLock;
    juce::String lastSummary;

    juce::File customMappingsFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiController)
};

} // namespace mcamp
