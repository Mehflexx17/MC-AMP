#pragma once

#include "DSP/ParallelRig.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mcamp
{
class ParallelControls : public juce::Component
{
public:
    ParallelControls()
    {
        amp.addItemList(ParallelRig::ampNames(), 1);
        cab.addItemList(ParallelRig::cabNames(), 1);
        amp.setTooltip("Amp B");
        cab.setTooltip("Cab B");
        blend.setTooltip(juce::String::fromUTF8("A \xE2\x86\x94 B"));
        blend.setSliderStyle(juce::Slider::LinearHorizontal);
        blend.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        blend.setRange(0.0, 1.0, 0.01);
        addAndMakeVisible(enable);
        addAndMakeVisible(amp);
        addAndMakeVisible(cab);
        addAndMakeVisible(blend);
        addAndMakeVisible(ir);
    }

    void bindIr(std::function<void(juce::String)> select, std::function<juce::String()> status)
    {
        ir.onClick = [this, select = std::move(select), status = std::move(status)]
        {
            juce::PopupMenu menu;
            menu.addSectionHeader(status());
            menu.addItem(1, "Load B IR (.wav)");
            menu.addItem(2, "Clear B IR");
            menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&ir),
                [safe = SafePointer<ParallelControls>(this), select](int action)
                {
                    if (safe == nullptr)
                        return;
                    if (action == 2)
                        select({});
                    else if (action == 1)
                    {
                        safe->chooser = std::make_unique<juce::FileChooser>("Cabinet B IR", juce::File{}, "*.wav");
                        safe->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                            [safe, select](const juce::FileChooser& completed)
                            {
                                if (safe != nullptr && completed.getResult() != juce::File{})
                                    select(completed.getResult().getFullPathName());
                            });
                    }
                });
        };
    }

    void resized() override
    {
        auto row = getLocalBounds();
        enable.setBounds(row.removeFromLeft(42));
        ir.setBounds(row.removeFromRight(47).reduced(2, 2));
        const int width = row.getWidth() / 3;
        amp.setBounds(row.removeFromLeft(width).reduced(2, 2));
        cab.setBounds(row.removeFromLeft(width).reduced(2, 2));
        blend.setBounds(row.reduced(3, 0));
    }

    static void drawBranch(juce::Graphics& g, juce::Rectangle<float> area)
    {
        if (area.getWidth() < 148.0f || area.getHeight() < 16.0f)
            return;
        const auto y = area.getCentreY();
        const float radius = 3.0f;
        g.setColour(juce::Colour(0xff5db8b1));
        g.drawLine(area.getX() + radius, y, area.getRight() - radius, y, 1.3f);
        g.fillEllipse(area.getX(), y - radius, radius * 2.0f, radius * 2.0f);
        g.fillEllipse(area.getRight() - radius * 2.0f, y - radius, radius * 2.0f, radius * 2.0f);
        const auto drawBlock = [&](float fraction, const juce::String& text)
        {
            const auto x = area.getX() + area.getWidth() * fraction;
            auto block = juce::Rectangle<float>(x - 31.0f, y - 8.0f, 62.0f, 16.0f);
            g.setColour(juce::Colour(0xff1a2627));
            g.fillRoundedRectangle(block, 3.0f);
            g.setColour(juce::Colour(0xff89c9c3));
            g.drawRoundedRectangle(block, 3.0f, 0.8f);
            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.drawText(text, block.toNearestInt(), juce::Justification::centred);
        };
        drawBlock(0.30f, "AMP B");
        drawBlock(0.70f, "CAB B");
    }

    juce::ToggleButton enable { "B" };
    juce::ComboBox amp, cab;
    juce::Slider blend;
    juce::TextButton ir { "IR B" };

private:
    std::unique_ptr<juce::FileChooser> chooser;
};
}
