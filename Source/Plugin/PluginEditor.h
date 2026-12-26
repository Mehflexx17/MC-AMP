#pragma once

#include "UI/PedalArt.h"
#include "UI/GearCardButton.h"
#include "UI/ParallelControls.h"
#include "PluginPedalEditor.h"
#include "StageOrder.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace mcamp
{
class PluginEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer,
                           public juce::DragAndDropTarget, private juce::Timer
{
public:
    PluginEditor(juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state,
                 std::function<void(const juce::File&)> selectNamIn, std::function<juce::String()> namStatusIn,
                 std::function<void(juce::String)> selectBranchIr, std::function<juce::String()> branchIrStatus)
        : AudioProcessorEditor(processor), pedalEditor(state),
          ampArt(juce::ImageCache::getFromMemory(GearArt::amp_png, GearArt::amp_pngSize)),
          cabArt(juce::ImageCache::getFromMemory(GearArt::cabinet_png, GearArt::cabinet_pngSize)),
          wahArt(getPedalArt(EffectType::Wah)),
          selectNam(std::move(selectNamIn)), namStatus(std::move(namStatusIn)),
          orderParameter(*state.getParameter("stageOrder"))
    {
        for (size_t i = 0; i < stageButtons.size(); ++i)
        {
            auto& button = stageButtons[i];
            button.isChainNode = true;
            button.dragId = "stage:" + juce::String(static_cast<int>(i));
            button.setRadioGroupId(1);
            button.setClickingTogglesState(true);
            button.onClick = [this, i] { showStage(i); };
            addAndMakeVisible(button);
        }
        bindChoice(input, state, "input");
        bindChoice(model, state, "ampModel");
        addAndMakeVisible(pedalsButton);
        addChildComponent(pedalEditor);
        pedalsButton.setRadioGroupId(1);
        pedalsButton.setClickingTogglesState(true);
        pedalsButton.onClick = [this]
        {
            pedalEditor.setVisible(true);
            pedalEditor.toFront(false);
            resized();
            repaint();
        };
        addAndMakeVisible(parallel);
        parallel.bindIr(std::move(selectBranchIr), std::move(branchIrStatus));
        branchAmp = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, "branchAmp", parallel.amp);
        branchCab = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, "branchCab", parallel.cab);
        branchEnabled = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, "branchEnabled", parallel.enable);
        branchMix = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, "branchMix", parallel.blend);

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
        addAndMakeVisible(loadNam);
        addAndMakeVisible(clearNam);
        addAndMakeVisible(namStatusLabel);
        loadNam.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser>("NAM", juce::File{}, "*.nam");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safe = juce::Component::SafePointer<PluginEditor>(this)](const juce::FileChooser& result)
                {
                    if (safe != nullptr && result.getResult() != juce::File{})
                        safe->selectNam(result.getResult());
                });
        };
        clearNam.onClick = [this] { selectNam({}); };
        startTimerHz(5);
        displayOrder = juce::roundToInt(orderParameter.convertFrom0to1(orderParameter.getValue()));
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
        drawGearCable(g, orderBounds.toFloat());
        g.setColour(juce::Colour(0xff0b1014));
        g.fillRoundedRectangle(stageBounds.toFloat(), 10.0f);
        const auto& render = stage == 0 ? ampArt : stage == 1 ? wahArt : cabArt;
        g.drawImage(render, stageBounds.reduced(4).toFloat(), juce::RectanglePlacement::centred);
        if (stage == 0 && parallel.enable.getToggleState())
            ParallelControls::drawBranch(g, stageBounds.toFloat().withTrimmedTop(static_cast<float>(stageBounds.getHeight()) - 20.0f).reduced(18.0f, 0.0f));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12);
        auto toolbar = area.removeFromTop(46);
        toolbar.removeFromLeft(116);
        input.setBounds(toolbar.removeFromRight(105).reduced(0, 7));
        orderBounds = toolbar.removeFromLeft(246);
        auto slots = orderBounds;
        for (const int index : pluginStageOrders[static_cast<size_t>(displayOrder)])
            stageButtons[static_cast<size_t>(index)].setBounds(slots.removeFromLeft(82).reduced(2, 0));
        pedalsButton.setBounds(toolbar.removeFromLeft(79).reduced(2, 5));
        area.removeFromTop(8);
        pedalEditor.setBounds(area);
        auto controlsRow = area.removeFromBottom(92);
        auto switchesRow = area.removeFromBottom(30);
        if (stage == 0)
        {
            parallel.setBounds(area.removeFromBottom(30).removeFromLeft(440));
            auto namRow = area.removeFromBottom(29);
            loadNam.setBounds(namRow.removeFromLeft(110).reduced(2, 2));
            clearNam.setBounds(namRow.removeFromLeft(74).reduced(2, 2));
            namStatusLabel.setBounds(namRow.reduced(3, 0));
        }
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

    bool isInterestedInDragSource(const SourceDetails& details) override
    {
        return std::any_of(stageButtons.begin(), stageButtons.end(), [&](const auto& button)
        {
            return &button == details.sourceComponent.get();
        });
    }

    void itemDropped(const SourceDetails& details) override
    {
        if (!orderBounds.contains(details.localPosition) || !isInterestedInDragSource(details))
            return;
        const int source = details.description.toString().fromFirstOccurrenceOf(":", false, false).getIntValue();
        const auto destination = static_cast<size_t>((details.localPosition.x - orderBounds.getX()) / 82);
        auto order = pluginStageOrders[static_cast<size_t>(displayOrder)];
        const auto from = std::find(order.begin(), order.end(), source);
        const auto to = order.begin() + static_cast<ptrdiff_t>(destination);
        if (from < to)
            std::rotate(from, from + 1, to + 1);
        else if (from > to)
            std::rotate(to, from, from + 1);
        const auto found = std::find(pluginStageOrders.begin(), pluginStageOrders.end(), order);
        if (found == pluginStageOrders.end())
            return;
        displayOrder = static_cast<int>(std::distance(pluginStageOrders.begin(), found));
        orderParameter.beginChangeGesture();
        orderParameter.setValueNotifyingHost(orderParameter.convertTo0to1(static_cast<float>(displayOrder)));
        orderParameter.endChangeGesture();
        resized();
    }

private:
    void timerCallback() override
    {
        namStatusLabel.setText(namStatus(), juce::dontSendNotification);
        if (showingParallel != parallel.enable.getToggleState())
        {
            showingParallel = parallel.enable.getToggleState();
            repaint(stageBounds);
        }
        const auto order = juce::roundToInt(orderParameter.convertFrom0to1(orderParameter.getValue()));
        if (order != displayOrder)
        {
            displayOrder = order;
            resized();
        }
    }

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
        pedalEditor.setVisible(false);
        stage = next;
        stageButtons[next].setToggleState(true, juce::dontSendNotification);
        model.setVisible(stage == 0);
        parallel.setVisible(stage == 0);
        loadNam.setVisible(stage == 0);
        clearNam.setVisible(stage == 0);
        namStatusLabel.setVisible(stage == 0);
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
    using StageButton = GearCardButton;
    std::array<StageButton, 3> stageButtons {
        StageButton{"Amp", StageButton::Kind::Amp, 0, Theme::accentOrange},
        StageButton{"Wah", StageButton::Kind::Pedal, static_cast<int>(EffectType::Wah), Theme::accentOrange},
        StageButton{"Cab", StageButton::Kind::Cab, 0, Theme::accentOrange},
    };
    juce::TextButton pedalsButton { "Pedals" };
    PluginPedalEditor pedalEditor;
    std::array<juce::ToggleButton, 4> switches { juce::ToggleButton{"Amp bypass"}, juce::ToggleButton{"Dynamic amp"},
                                               juce::ToggleButton{"Cab bypass"}, juce::ToggleButton{"Wah active"} };
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 4> switchAttachments;
    std::array<Control, 9> controls;
    juce::ComboBox input, model;
    ParallelControls parallel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> branchAmp, branchCab;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> branchEnabled;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> branchMix;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputAttachment, modelAttachment;
    juce::Image ampArt, cabArt, wahArt;
    juce::TextButton loadNam { "Load NAM" }, clearNam { "NAM off" };
    juce::Label namStatusLabel;
    std::function<void(const juce::File&)> selectNam;
    std::function<juce::String()> namStatus;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> stageBounds;
    juce::Rectangle<int> orderBounds;
    juce::RangedAudioParameter& orderParameter;
    int displayOrder = 0;
    bool showingParallel = false;
    size_t stage = 0;
};
}
