#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Presets/PresetManager.h"
#include "Localization/LocalizationManager.h"
#include <vector>

namespace mcamp
{

class PresetsView : public juce::Component,
                    public juce::ChangeListener
{
public:
    PresetsView(PresetManager& presetManagerIn, std::function<void()> onPresetLoadedIn);
    ~PresetsView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void updateTexts();
    void refreshList();

private:
    PresetManager& presetManager;
    std::function<void()> onPresetLoaded;

    juce::Label titleLabel;
    juce::TextEditor searchEditor;
    juce::ComboBox categoryCombo;
    juce::ToggleButton favoritesToggle;

    juce::TextEditor newNameEditor;
    juce::ComboBox newCatCombo;
    juce::TextButton saveButton;
    juce::TextButton importButton;
    juce::Label statusLabel;

    struct PresetRow
    {
        std::unique_ptr<juce::TextButton> loadBtn;
        std::unique_ptr<juce::TextButton> favBtn;
        std::unique_ptr<juce::TextButton> dupBtn;
        std::unique_ptr<juce::TextButton> renBtn;
        std::unique_ptr<juce::TextButton> expBtn;
        std::unique_ptr<juce::TextButton> delBtn;
    };
    std::vector<PresetRow> rows;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetsView)
};

} // namespace mcamp
