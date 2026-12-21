#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Audio/AudioEngine.h"
#include "MIDI/MidiController.h"
#include "Presets/PresetManager.h"
#include "LevelMeterComponent.h"
#include "Localization/LocalizationManager.h"

namespace mcamp
{

class HomeView : public juce::Component,
                 public juce::ChangeListener,
                 private juce::Timer
{
public:
    HomeView(AudioEngine& audioEngineIn,
             MidiController& midiControllerIn,
             PresetManager& presetManagerIn,
             std::function<void(int)> navigateCallback);
    ~HomeView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void updateTexts();
    void refreshPresets();
    void syncFromEngine();

private:
    void timerCallback() override;

    AudioEngine& audioEngine;
    MidiController& midiController;
    PresetManager& presetManager;
    std::function<void(int)> onNavigate;

    juce::Label titleLabel;
    juce::Label presetHeaderLabel;
    juce::Label presetValueLabel;
    juce::Label audioStatusHeaderLabel;
    juce::Label audioStatusValueLabel;
    juce::Label midiStatusHeaderLabel;
    juce::Label midiStatusValueLabel;
    juce::Label cpuHeaderLabel;
    juce::Label cpuValueLabel;

    LevelMeterComponent inputMeter;
    LevelMeterComponent outputMeter;

    juce::Label inputGainLabel;
    juce::Slider inputGainSlider;
    juce::Label outputGainLabel;
    juce::Slider outputGainSlider;
    juce::Label masterLabel;
    juce::Slider masterSlider;

    juce::Label signalChainHeaderLabel;
    juce::Label signalChainFlowLabel;

    juce::TextButton audioSetupButton;
    juce::TextButton ampShortcutButton;
    juce::TextButton fxShortcutButton;
    juce::Label quickPresetLabel;
    juce::ComboBox quickPresetCombo;
    bool updatingPresets = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HomeView)
};

} // namespace mcamp
