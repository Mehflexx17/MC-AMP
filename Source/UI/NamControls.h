#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace mcamp
{
class NamControls final : public juce::Component
{
public:
    NamControls()
    {
        addAndMakeVisible(load);
        addAndMakeVisible(clear);
        addAndMakeVisible(label);
        load.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser>("NAM", juce::File{}, "*.nam");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safe = SafePointer<NamControls>(this)](const juce::FileChooser& result)
                {
                    if (safe != nullptr && result.getResult() != juce::File{})
                        safe->select(result.getResult());
                });
        };
        clear.onClick = [this] { select({}); };
    }

    void bind(std::function<void(const juce::File&)> selectModel, std::function<juce::String()> getStatus)
    {
        select = std::move(selectModel);
        status = std::move(getStatus);
        refresh();
    }

    void refresh()
    {
        label.setText(status(), juce::dontSendNotification);
    }

    void resized() override
    {
        auto row = getLocalBounds();
        load.setBounds(row.removeFromLeft(110).reduced(2, 2));
        clear.setBounds(row.removeFromLeft(74).reduced(2, 2));
        label.setBounds(row.reduced(3, 0));
    }

private:
    juce::TextButton load { "Load NAM" }, clear { "NAM off" };
    juce::Label label;
    std::function<void(const juce::File&)> select;
    std::function<juce::String()> status;
    std::unique_ptr<juce::FileChooser> chooser;
};
}
