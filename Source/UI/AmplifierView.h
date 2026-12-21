#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Audio/AudioEngine.h"
#include "Localization/LocalizationManager.h"
#include <array>

namespace mcamp
{

class AmplifierView : public juce::Component,
                      public juce::ChangeListener
{
public:
    explicit AmplifierView(AudioEngine& audioEngineIn);
    ~AmplifierView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void refreshFromEngine();
    void updateTexts();

private:
    AudioEngine& audioEngine;

    juce::Label titleLabel;
    juce::Label modelLabel;
    juce::ComboBox modelCombo;
    juce::TextButton ampBypassButton;

    struct KnobUnit
    {
        juce::Label label;
        juce::Slider slider;
    };
    std::array<KnobUnit, 6> ampKnobs; // Gain, Bass, Middle, Treble, Presence, Master

    // Cabinet section
    juce::Label cabTitleLabel;
    juce::Label cabModelLabel;
    juce::ComboBox cabCombo;
    juce::TextButton loadIrButton;
    juce::TextButton cabBypassButton;
    juce::Label cabIrStatusLabel;
    KnobUnit cabLevelKnob;

    std::unique_ptr<juce::FileChooser> irChooser;
    bool updatingUi = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AmplifierView)
};

} // namespace mcamp
