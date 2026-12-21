#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Audio/AudioEngine.h"
#include "Localization/LocalizationManager.h"

namespace mcamp
{

class SettingsView : public juce::Component,
                     public juce::ChangeListener
{
public:
    explicit SettingsView(AudioEngine& audioEngineIn);
    ~SettingsView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void refreshAudioControls();
    void updateTexts();

private:
    AudioEngine& audioEngine;

    juce::Label titleLabel;

    // Audio section
    juce::Label audioSectionLabel;
    juce::Label driverLabel;
    juce::ComboBox driverCombo;
    juce::Label deviceLabel;
    juce::ComboBox deviceCombo;
    juce::Label sampleRateLabel;
    juce::ComboBox sampleRateCombo;
    juce::Label bufferSizeLabel;
    juce::ComboBox bufferSizeCombo;
    juce::Label inputChannelLabel;
    juce::ComboBox inputChannelCombo;
    juce::TextButton reconnectButton;
    juce::TextButton asioPanelButton;
    juce::Label audioErrorLabel;

    // App section
    juce::Label appSectionLabel;
    juce::Label langLabel;
    juce::ComboBox langCombo;
    juce::ToggleButton autoAudioToggle;
    juce::Label presetDirLabel;
    juce::Label presetDirValue;
    juce::TextButton presetDirBrowseButton;
    juce::Label aboutHeaderLabel;
    juce::Label aboutDescLabel;
    juce::TextButton checkUpdatesButton;
    juce::TextButton openReleaseButton;
    juce::Label updateStatusLabel;
    juce::String latestReleaseUrl;

    std::unique_ptr<juce::FileChooser> folderChooser;
    bool updatingAudioUi = false;

    void applySelectedAudioSettings();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsView)
};

} // namespace mcamp
