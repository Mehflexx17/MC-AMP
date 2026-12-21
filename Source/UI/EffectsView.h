#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Audio/AudioEngine.h"
#include "Localization/LocalizationManager.h"
#include <vector>

namespace mcamp
{

class EffectsView : public juce::Component,
                    public juce::ChangeListener
{
public:
    explicit EffectsView(AudioEngine& audioEngineIn);
    ~EffectsView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void refreshChain();
    void updateTexts();

private:
    void rebuildParamEditors();

    AudioEngine& audioEngine;

    juce::Label titleLabel;
    juce::ComboBox addEffectCombo;
    juce::TextButton addEffectButton;

    // Chain list
    struct ChainRow
    {
        std::unique_ptr<juce::TextButton> selectBtn;
        std::unique_ptr<juce::TextButton> bypassBtn;
        std::unique_ptr<juce::TextButton> upBtn;
        std::unique_ptr<juce::TextButton> downBtn;
        std::unique_ptr<juce::TextButton> removeBtn;
    };
    std::vector<ChainRow> chainRows;
    juce::Label emptyChainLabel;

    // Selected effect inspector
    juce::Label selectedTitleLabel;
    juce::Label selectedDescLabel;
    juce::TextButton resetParamsButton;

    struct ParamControl
    {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
    };
    std::vector<ParamControl> paramControls;

    int selectedIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectsView)
};

} // namespace mcamp
