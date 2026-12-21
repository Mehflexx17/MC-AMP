#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Audio/AudioEngine.h"
#include "Presets/PresetManager.h"
#include "Localization/LocalizationManager.h"
#include <array>
#include <vector>

namespace mcamp
{

class AmplifierView : public juce::Component,
                      public juce::ChangeListener
{
public:
    AmplifierView(AudioEngine& audioEngineIn, PresetManager& presetManagerIn);
    ~AmplifierView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void refreshFromEngine();
    void updateTexts();

private:
    void rebuildSidePedals();
    void rebuildSidePresets();
    void rebuildActiveChainStrip();
    void rebuildSelectedPedalParams();

    AudioEngine& audioEngine;
    PresetManager& presetManager;

    // Left Sidebar: Pedals & Quick Presets
    juce::Label sidePedalsHeader;
    std::vector<std::unique_ptr<juce::TextButton>> pedalAddButtons;
    juce::Label sidePresetsHeader;
    juce::ComboBox sidePresetCombo;
    std::vector<std::unique_ptr<juce::TextButton>> quickPresetButtons;

    // Center Top: Visual Signal Chain Strip
    juce::Label chainHeaderLabel;
    std::vector<std::unique_ptr<juce::TextButton>> chainNodeButtons;

    // Center Middle: Realistic Amp Head
    juce::Label modelLabel;
    std::array<std::unique_ptr<juce::TextButton>, 5> modelButtons;
    juce::TextButton ampBypassButton;

    struct KnobUnit
    {
        juce::Label label;
        juce::Slider slider;
    };
    std::array<KnobUnit, 6> ampKnobs; // Gain, Bass, Middle, Treble, Presence, Master

    // Center Bottom: Selected Pedal Stompbox Inspector
    juce::Label activePedalTitle;
    juce::TextButton activePedalBypassBtn;
    juce::TextButton activePedalRemoveBtn;
    juce::TextButton activePedalLeftBtn;
    juce::TextButton activePedalRightBtn;
    struct PedalParamKnob
    {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
    };
    std::vector<PedalParamKnob> pedalParamKnobs;

    // Right Sidebar: Cabinets & IR
    juce::Label cabTitleLabel;
    std::array<std::unique_ptr<juce::TextButton>, 4> cabModelButtons;
    juce::TextButton loadIrButton;
    juce::TextButton cabBypassButton;
    juce::Label cabIrStatusLabel;
    KnobUnit cabLevelKnob;

    std::unique_ptr<juce::FileChooser> irChooser;
    int selectedChainIndex = -1;
    bool updatingUi = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AmplifierView)
};

} // namespace mcamp
