#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MIDI/MidiController.h"
#include "Localization/LocalizationManager.h"
#include <vector>

namespace mcamp
{

class MidiView : public juce::Component,
                 public juce::ChangeListener,
                 private juce::Timer
{
public:
    explicit MidiView(MidiController& midiControllerIn);
    ~MidiView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void updateTexts();
    void refreshDevices();
    void refreshMappings();

private:
    void timerCallback() override;

    MidiController& midiController;

    juce::Label titleLabel;
    juce::Label deviceLabel;
    juce::ComboBox deviceCombo;
    juce::TextButton refreshDevicesButton;

    juce::Label activityLabel;
    juce::Label lastMsgLabel;

    juce::Label targetLabel;
    juce::ComboBox targetCombo;
    juce::TextButton learnButton;
    juce::TextButton clearAllButton;

    juce::Label mappingsHeaderLabel;
    struct MappingRow
    {
        std::unique_ptr<juce::Label> infoLabel;
        std::unique_ptr<juce::TextButton> removeBtn;
    };
    std::vector<MappingRow> mappingRows;

    bool updatingUi = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiView)
};

} // namespace mcamp
