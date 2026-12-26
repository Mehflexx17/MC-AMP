#pragma once

#include "UI/PedalArt.h"
#include "UI/GearCardButton.h"
#include "UI/ParallelControls.h"
#include "UI/NamControls.h"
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
        : AudioProcessorEditor(processor), pedalEditor(state), parameters(state),
          ampArt(juce::ImageCache::getFromMemory(GearArt::amp_png, GearArt::amp_pngSize)),
          cabArt(juce::ImageCache::getFromMemory(GearArt::cabinet_png, GearArt::cabinet_pngSize)),
          wahArt(getPedalArt(EffectType::Wah)),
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
        bindChoice(cabChoice, state, "cabModel");
        bindChoice(micChoice, state, "microphone");
        addAndMakeVisible(mixButton);
        mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, "mixActive", mixButton);
        addChildComponent(mixPanel);
        for (int i = 0; i < 5; ++i)
        {
            auto& channel = channels[static_cast<size_t>(i)];
            const auto prefix = juce::String("strip") + juce::String(i);
            channel.title.setText(juce::StringArray{"Main", "Close", "Room L", "Room R", "DI"}[i], juce::dontSendNotification);
            channel.title.setJustificationType(juce::Justification::centred);
            mixPanel.addAndMakeVisible(channel.title);
            for (int j = 0; j < 2; ++j)
            {
                auto& slider = channel.sliders[j];
                slider.setSliderStyle(j == 0 ? juce::Slider::LinearVertical : juce::Slider::LinearHorizontal);
                slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
                slider.setColour(juce::Slider::thumbColourId, Theme::accentOrange);
                mixPanel.addAndMakeVisible(slider);
                channel.levels[j] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    state, prefix + (j == 0 ? "gain" : "pan"), slider);
            }
            for (int j = 0; j < 3; ++j)
            {
                auto& button = channel.buttons[j];
                button.setClickingTogglesState(true);
                button.setButtonText(juce::StringArray{"M", "S", juce::String::fromUTF8("\xC3\x98")}[j]);
                mixPanel.addAndMakeVisible(button);
                channel.flags[j] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                    state, prefix + juce::StringArray{"mute", "solo", "invert"}[j], button);
            }
        }
        bindChoice(input, state, "input");
        bindChoice(model, state, "ampModel");
        addAndMakeVisible(pedalsButton);
        addAndMakeVisible(library);
        library.setViewedComponent(&catalog, false);
        library.setScrollBarsShown(true, false);
        for (int i = 0; i < 22; ++i)
        {
            const bool isHead = i < 12;
            const int index = isHead ? i : i - 12;
            auto card = std::make_unique<GearCardButton>(
                isHead ? model.getItemText(index) : cabChoice.getItemText(index),
                isHead ? GearCardButton::Kind::Amp : GearCardButton::Kind::Cab, index, Theme::accentOrange);
            card->dragId = "library:" + juce::String(i);
            card->onClick = [this, i] { chooseGear(i); };
            catalog.addAndMakeVisible(*card);
            cards.push_back(std::move(card));
        }
        addChildComponent(pedalEditor);
        pedalsButton.setRadioGroupId(1);
        pedalsButton.setClickingTogglesState(true);
        pedalsButton.onClick = [this]
        {
            library.setVisible(false);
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
                              "treble", "presence", "master", "wahPosition", "axis", "distance", "room", "cabLevel", "cabPan" };
        const char* names[] = { "In dB", "Out dB", "Gain", "Bass", "Mid",
                                "Treble", "Presence", "Master", "Wah", "Axis", "Distance", "Room", "Level", "Pan" };
        for (size_t i = 0; i < controls.size(); ++i)
        {
            auto& control = controls[i];
            control.slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            control.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 21);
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
        addAndMakeVisible(namControls);
        namControls.bind(std::move(selectNamIn), std::move(namStatusIn));
        startTimerHz(5);
        displayOrder = juce::roundToInt(orderParameter.convertFrom0to1(orderParameter.getValue()));
        setResizable(true, true);
        setResizeLimits(800, 600, 1400, 920);
        setSize(1060, 710);
        updateArt();
        showStage(0);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff101113));
        g.setColour(juce::Colour(0xff232426));
        g.fillRect(0, 0, getWidth(), 65);
        g.setColour(juce::Colour(0xffe7b979));
        g.setFont(juce::FontOptions(23.0f, juce::Font::bold));
        g.drawText("MC AMP", 20, 12, 116, 38, juce::Justification::centredLeft);
        g.setFont(juce::FontOptions(14.0f));
        g.setColour(juce::Colour(0xffefe9df));
        g.drawText(stage == 2 ? cabChoice.getText() : stage == 1 ? juce::String("Wah") : model.getText(),
                   155, 12, 200, 38, juce::Justification::centredLeft);
        drawGearCable(g, orderBounds.toFloat());
        auto scene = stageBounds.toFloat();
        g.drawImage(roomArt, scene, juce::RectanglePlacement::stretchToFit);
        if (stage == 2)
            drawCabinet(g, scene);
        else
            g.drawImage(stage == 0 ? ampArt : wahArt, scene.reduced(10), juce::RectanglePlacement::centred);
        if (stage == 0 && parallel.enable.getToggleState())
            ParallelControls::drawBranch(g, stageBounds.toFloat().withTrimmedTop(static_cast<float>(stageBounds.getHeight()) - 20.0f).reduced(18.0f, 0.0f));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12);
        auto toolbar = area.removeFromTop(46);
        toolbar.removeFromLeft(116);
        input.setBounds(toolbar.removeFromRight(105).reduced(0, 7));
        pedalsButton.setBounds(toolbar.removeFromRight(110).reduced(4, 6));
        area.removeFromTop(22);
        auto chain = area.removeFromBottom(72);
        orderBounds = chain.withSizeKeepingCentre(420, 66);
        auto slots = orderBounds;
        for (const int index : pluginStageOrders[static_cast<size_t>(displayOrder)])
            stageButtons[static_cast<size_t>(index)].setBounds(slots.removeFromLeft(140).reduced(6, 0));
        pedalEditor.setBounds(area);
        auto controlsRow = area.removeFromBottom(116).reduced(12, 4);
        if (library.isVisible())
        {
            library.setBounds(area.removeFromRight(176));
            area.removeFromRight(10);
            const int count = stage == 0 ? 12 : 10;
            catalog.setSize(158, count * 76);
            for (int i = 0; i < 22; ++i)
            {
                auto& card = *cards[static_cast<size_t>(i)];
                card.setVisible(stage == 0 ? i < 12 : i >= 12);
                card.setBounds(0, (i % 12) * 76, 158, 73);
            }
        }
        auto switchesRow = area.removeFromBottom(30);
        if (stage == 0)
        {
            parallel.setBounds(area.removeFromBottom(30).removeFromLeft(440));
            namControls.setBounds(area.removeFromBottom(29));
        }
        mixPanel.setVisible(stage == 2 && mixButton.getToggleState() && !pedalEditor.isVisible());
        if (mixPanel.isVisible())
        {
            mixPanel.setBounds(area.removeFromRight(juce::jmin(390, area.getWidth() / 2)));
            auto remaining = mixPanel.getLocalBounds();
            const int width = remaining.getWidth() / 5;
            for (auto& channel : channels)
            {
                auto strip = remaining.removeFromLeft(width).reduced(1);
                channel.title.setBounds(strip.removeFromTop(24));
                auto buttons = strip.removeFromBottom(26);
                for (auto& button : channel.buttons)
                    button.setBounds(buttons.removeFromLeft((width - 2) / 3));
                channel.sliders[1].setBounds(strip.removeFromBottom(28));
                channel.sliders[0].setBounds(strip);
            }
        }
        stageBounds = area;
        if (stage == 2)
        {
            cabChoice.setBounds(switchesRow.removeFromLeft(170).reduced(2, 2));
            mixButton.setBounds(switchesRow.removeFromRight(88));
            micChoice.setBounds(switchesRow.removeFromLeft(170).reduced(2, 2));
        }
        else
            model.setBounds(switchesRow.removeFromLeft(160).reduced(0, 3));
        for (auto& button : switches)
            if (button.isVisible())
                button.setBounds(switchesRow.removeFromRight(115));
        const int count = stage == 0 ? 8 : stage == 1 ? 3 : 7;
        const int width = juce::jmin(120, controlsRow.getWidth() / count);
        controlsRow = controlsRow.withSizeKeepingCentre(width * count, controlsRow.getHeight());
        for (auto& control : controls)
        {
            if (!control.slider.isVisible())
                continue;
            auto cell = controlsRow.removeFromLeft(width).reduced(2, 0);
            control.label.setBounds(cell.removeFromTop(22));
            control.slider.setBounds(cell);
        }
    }

    bool isInterestedInDragSource(const SourceDetails& details) override
    {
        if (details.sourceComponent != nullptr && details.sourceComponent->getParentComponent() == &catalog)
            return true;
        return std::any_of(stageButtons.begin(), stageButtons.end(), [&](const auto& button)
        {
            return &button == details.sourceComponent.get();
        });
    }

    void itemDropped(const SourceDetails& details) override
    {
        if (!isInterestedInDragSource(details))
            return;
        if (details.sourceComponent->getParentComponent() == &catalog)
        {
            if (orderBounds.contains(details.localPosition) || stageBounds.contains(details.localPosition))
                chooseGear(details.description.toString().fromFirstOccurrenceOf(":", false, false).getIntValue());
            return;
        }
        if (!orderBounds.contains(details.localPosition))
            return;
        const int source = details.description.toString().fromFirstOccurrenceOf(":", false, false).getIntValue();
        const auto destination = static_cast<size_t>((details.localPosition.x - orderBounds.getX()) / 140);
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
    void updateArt()
    {
        const int head = juce::jmax(0, model.getSelectedItemIndex());
        const int box = juce::jmax(0, cabChoice.getSelectedItemIndex());
        const int mic = juce::jmax(0, micChoice.getSelectedItemIndex());
        if (head == headIndex && box == boxIndex && mic == micIndex)
            return;
        headIndex = head;
        boxIndex = box;
        micIndex = mic;
        ampArt = studioImage("head", head);
        cabArt = studioImage("box", box);
        micArt = studioImage("mic", mic);
        stageButtons[0].setArt(ampArt);
        stageButtons[2].setArt(cabArt);
        repaint();
    }

    int driverCount() const { return boxIndex < 3 ? 1 : boxIndex < 6 ? 2 : 4; }

    juce::Point<float> driver(int index) const
    {
        const float offset = juce::jmin(stageBounds.getWidth(), stageBounds.getHeight()) * 0.208f;
        return stageBounds.toFloat().getCentre() + juce::Point<float>(
            driverCount() == 1 ? 0.0f : (index % 2 ? offset : -offset),
            driverCount() < 4 ? 0.0f : (index < 2 ? -offset : offset));
    }

    void drawCabinet(juce::Graphics& g, juce::Rectangle<float> scene)
    {
        g.drawImage(cabArt, scene, juce::RectanglePlacement::centred);
        radius = juce::jmin(scene.getWidth(), scene.getHeight()) * (driverCount() == 1 ? 0.265f : 0.18f);
        selectedSpeaker = juce::jlimit(0, driverCount() - 1, static_cast<int>(parameters.getRawParameterValue("speaker")->load()));
        anchor = driver(selectedSpeaker);
        g.setColour(juce::Colour(0xccefc077));
        g.drawEllipse(anchor.x - radius, anchor.y - radius, radius * 2, radius * 2, 1.5f);
        auto point = anchor + juce::Point<float>(static_cast<float>(controls[9].slider.getValue()),
                                                static_cast<float>(controls[10].slider.getValue())) * radius;
        const float height = scene.getHeight() * 0.34f;
        g.setColour(juce::Colours::black);
        g.drawLine(point.x, point.y, point.x, scene.getBottom(), 4);
        g.drawImage(micArt, {point.x - height / 4, point.y - height * 0.12f, height / 2, height},
                    juce::RectanglePlacement::centred);
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (stage != 2 || !stageBounds.contains(event.getPosition()) || radius <= 0)
            return;
        for (int i = 0; i < driverCount(); ++i)
        {
            if (driver(i).getDistanceFrom(event.position) > radius)
                continue;
            auto* target = parameters.getParameter("speaker");
            target->beginChangeGesture();
            target->setValueNotifyingHost(target->convertTo0to1(static_cast<float>(i)));
            target->endChangeGesture();
            anchor = driver(i);
            movingMic = true;
            mouseDrag(event);
            break;
        }
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (!movingMic || radius <= 0)
            return;
        auto delta = (event.position - anchor) / radius;
        controls[9].slider.setValue(juce::jlimit(0.0f, 1.0f, delta.x), juce::sendNotificationSync);
        controls[10].slider.setValue(juce::jlimit(0.0f, 1.0f, delta.y), juce::sendNotificationSync);
        repaint(stageBounds);
    }

    void mouseUp(const juce::MouseEvent&) override { movingMic = false; }

    void timerCallback() override
    {
        updateArt();
        if (stage == 2 && !pedalEditor.isVisible())
        {
            if (mixPanel.isVisible() != mixButton.getToggleState())
                resized();
            repaint(stageBounds);
        }
        if (namControls.isShowing())
            namControls.refresh();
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
        else if (&box == &cabChoice)
            cabAttachment = std::move(attachment);
        else if (&box == &micChoice)
            micAttachment = std::move(attachment);
        else
            modelAttachment = std::move(attachment);
    }

    void chooseGear(int index)
    {
        auto& choice = index < 12 ? model : cabChoice;
        choice.setSelectedItemIndex(index % 12, juce::sendNotificationSync);
        updateArt();
        showStage(index < 12 ? 0 : 2);
    }

    void showStage(size_t next)
    {
        pedalEditor.setVisible(false);
        stage = next;
        library.setVisible(stage != 1);
        library.setViewPosition(0, 0);
        stageButtons[next].setToggleState(true, juce::dontSendNotification);
        model.setVisible(stage == 0);
        cabChoice.setVisible(stage == 2);
        micChoice.setVisible(stage == 2);
        mixButton.setVisible(stage == 2);
        parallel.setVisible(stage == 0);
        namControls.setVisible(stage == 0);
        for (size_t i = 0; i < controls.size(); ++i)
        {
            const bool visible = i < 2 || (stage == 0 && i < 8) || (stage == 1 && i == 8) || (stage == 2 && i >= 9);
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

    struct Channel
    {
        juce::Label title;
        juce::Slider sliders[2];
        juce::TextButton buttons[3];
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levels[2];
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> flags[3];
    };
    juce::Component mixPanel;
    std::array<Channel, 5> channels;
    juce::ToggleButton mixButton { "Mixer" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mixAttachment;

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
    juce::Component catalog;
    juce::Viewport library;
    std::vector<std::unique_ptr<GearCardButton>> cards;
    juce::TextButton pedalsButton { "Pedals" };
    PluginPedalEditor pedalEditor;
    std::array<juce::ToggleButton, 4> switches { juce::ToggleButton{"Amp bypass"}, juce::ToggleButton{"Dynamic amp"},
                                               juce::ToggleButton{"Cab bypass"}, juce::ToggleButton{"Wah on/off"} };
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 4> switchAttachments;
    std::array<Control, 14> controls;
    juce::AudioProcessorValueTreeState& parameters;
    juce::ComboBox input, model, cabChoice, micChoice;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cabAttachment, micAttachment;
    juce::Image roomArt = studioImage("room", 0), micArt;
    int headIndex = -1, boxIndex = -1, micIndex = -1;
    int selectedSpeaker = 0;
    juce::Point<float> anchor;
    float radius = 0.0f;
    bool movingMic = false;
    ParallelControls parallel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> branchAmp, branchCab;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> branchEnabled;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> branchMix;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputAttachment, modelAttachment;
    juce::Image ampArt, cabArt, wahArt;
    NamControls namControls;
    juce::Rectangle<int> stageBounds;
    juce::Rectangle<int> orderBounds;
    juce::RangedAudioParameter& orderParameter;
    int displayOrder = 0;
    bool showingParallel = false;
    size_t stage = 0;
};
}
