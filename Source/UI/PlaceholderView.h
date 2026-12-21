#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Localization/LocalizationManager.h"

namespace mcamp
{

class PlaceholderView : public juce::Component,
                        public juce::ChangeListener
{
public:
    PlaceholderView(juce::String titleKeyIn, juce::String descKeyIn, bool showLangSelector = false);
    ~PlaceholderView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

private:
    void updateTexts();

    juce::String titleKey;
    juce::String descKey;
    bool hasLanguageSelector = false;

    juce::Label titleLabel;
    juce::Label descLabel;
    juce::Label langLabel;
    juce::ComboBox langCombo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaceholderView)
};

} // namespace mcamp
