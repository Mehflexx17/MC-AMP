#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "LookAndFeel_McAmp.h"
#include "Audio/AudioEngine.h"
#include "MIDI/MidiController.h"
#include "Presets/PresetManager.h"
#include "LevelMeterComponent.h"
#include "Localization/LocalizationManager.h"
#include <array>

namespace mcamp
{

class MainComponent : public juce::Component,
                      public juce::ChangeListener,
                      private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void selectSection(int index);

private:
    void timerCallback() override;
    void updateTexts();

    LookAndFeel_McAmp lookAndFeel;
    AudioEngine audioEngine;
    MidiController midiController { audioEngine };
    PresetManager presetManager { audioEngine };

    std::array<juce::TextButton, 6> navButtons;
    std::array<std::unique_ptr<juce::Component>, 6> views;
    int activeSection = 0;

    juce::TextButton langQuickButton;
    juce::TextButton tunerQuickButton;
    LevelMeterComponent miniInMeter;
    LevelMeterComponent miniOutMeter;
    juce::Label statusLabel;
    juce::HyperlinkButton githubPromoButton;
    juce::Label versionLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

} // namespace mcamp
