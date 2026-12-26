#pragma once

#include "UI/PedalArt.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace mcamp
{
class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    PluginEditor(juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state)
        : AudioProcessorEditor(processor),
          ampArt(juce::ImageCache::getFromMemory(GearArt::amp_png, GearArt::amp_pngSize)),
          cabArt(juce::ImageCache::getFromMemory(GearArt::cabinet_png, GearArt::cabinet_pngSize)),
          wahArt(getPedalArt(EffectType::Wah))
    {
        for (size_t i = 0; i < stageButtons.size(); ++i)
        {
            auto& button = stageButtons[i];
            button.setRadioGroupId(1);
            button.setClickingTogglesState(true);
            button.onClick = [this, i] { showStage(i); };
            addAndMakeVisible(button);
        }
        bindChoice(input, state, "input");
        bindChoice(model, state, "ampModel");

        const char* ids[] = { "inputGain", "outputGain", "gain", "bass", "middle",
                              "treble", "presence", "master", "wahPosition" };
        const char* names[] = { "In dB", "Out dB", "Gain", "Bass", "Mid",
                                "Treble", "Presence", "Master", "Wah" };
        for (size_t i = 0; i < controls.size(); ++i)
        {
            auto& control = controls[i];
            control.slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            control.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 19);
            control.slider.setDoubleClickReturnValue(true, state.getParameterRange(ids[i])
                .convertFrom0to1(state.getParameter(ids[i])->getDefaultValue()));
            control.label.setText(names[i], juce::dontSendNotification);
            control.label.setJustificationType(juce::Justification::centred);
            addAndMakeVisible(control.label);
            addAndMakeVisible(control.slider);
            control.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, ids[i], control.slider);
        }
        const char* switchIds[] = { "ampBypass", "ampDynamics", "cabBypass", "wahEnabled" };
        for (size_t i = 0; i < switches.size(); ++i)
        {
            addAndMakeVisible(switches[i]);
            switchAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                state, switchIds[i], switches[i]);
        }
        setResizable(true, true);
        setResizeLimits(630, 380, 1400, 920);
        setSize(760, 510);
        showStage(0);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff14181d));
        g.setColour(juce::Colour(0xfff5e7cf));
        g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
        g.drawText("MC AMP", 14, 8, 110, 30, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff0b1014));
        g.fillRoundedRectangle(stageBounds.toFloat(), 10.0f);
        const auto& render = stage == 0 ? ampArt : stage == 1 ? wahArt : cabArt;
        g.drawImage(render, stageBounds.reduced(4).toFloat(), juce::RectanglePlacement::centred);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12);
        auto toolbar = area.removeFromTop(34);
        toolbar.removeFromLeft(116);
        input.setBounds(toolbar.removeFromRight(105));
        for (auto& button : stageButtons)
            button.setBounds(toolbar.removeFromLeft(82).reduced(2, 0));
        area.removeFromTop(8);
        auto controlsRow = area.removeFromBottom(92);
        auto switchesRow = area.removeFromBottom(30);
        stageBounds = area;
        model.setBounds(switchesRow.removeFromLeft(160).reduced(0, 3));
        for (auto& button : switches)
            if (button.isVisible())
                button.setBounds(switchesRow.removeFromRight(115));
        const int count = stage == 0 ? 8 : stage == 1 ? 3 : 2;
        const int width = controlsRow.getWidth() / count;
        for (auto& control : controls)
        {
            if (!control.slider.isVisible())
                continue;
            auto cell = controlsRow.removeFromLeft(width).reduced(2, 0);
            control.label.setBounds(cell.removeFromTop(16));
            control.slider.setBounds(cell);
        }
    }

private:
    void bindChoice(juce::ComboBox& box, juce::AudioProcessorValueTreeState& state, const char* id)
    {
        auto* parameter = static_cast<juce::AudioParameterChoice*>(state.getParameter(id));
        box.addItemList(parameter->choices, 1);
        addAndMakeVisible(box);
        auto attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, id, box);
        if (&box == &input)
            inputAttachment = std::move(attachment);
        else
            modelAttachment = std::move(attachment);
    }

    void showStage(size_t next)
    {
        stage = next;
        stageButtons[next].setToggleState(true, juce::dontSendNotification);
        model.setVisible(stage == 0);
        for (size_t i = 0; i < controls.size(); ++i)
        {
            const bool visible = i < 2 || (stage == 0 && i < 8) || (stage == 1 && i == 8);
            controls[i].label.setVisible(visible);
            controls[i].slider.setVisible(visible);
        }
        switches[0].setVisible(stage == 0);
        switches[1].setVisible(stage == 0);
        switches[2].setVisible(stage == 2);
        switches[3].setVisible(stage == 1);
        resized();
        repaint();
    }

    struct Control
    {
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::array<juce::TextButton, 3> stageButtons { juce::TextButton{"Amp"}, juce::TextButton{"Wah"}, juce::TextButton{"Cab"} };
    std::array<juce::ToggleButton, 4> switches { juce::ToggleButton{"Amp bypass"}, juce::ToggleButton{"Dynamic amp"},
                                               juce::ToggleButton{"Cab bypass"}, juce::ToggleButton{"Wah active"} };
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 4> switchAttachments;
    std::array<Control, 9> controls;
    juce::ComboBox input, model;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputAttachment, modelAttachment;
    juce::Image ampArt, cabArt, wahArt;
    juce::Rectangle<int> stageBounds;
    size_t stage = 0;
};
}
