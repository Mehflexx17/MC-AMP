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
    PluginEditor(juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state, const std::atomic<float>& livePosition,
                 std::function<void(const juce::File&)> selectNamIn, std::function<juce::String()> namStatusIn,
                 std::function<void(juce::String)> selectBranchIr, std::function<juce::String()> branchIrStatus)
        : AudioProcessorEditor(processor), pedalEditor(state), parameters(state), liveWah(livePosition),
          ampArt(juce::ImageCache::getFromMemory(GearArt::amp_png, GearArt::amp_pngSize)),
          cabArt(juce::ImageCache::getFromMemory(GearArt::cabinet_png, GearArt::cabinet_pngSize)),
          wahArt(getPedalArt(EffectType::Wah)),
          orderParameter(*state.getParameter("stageOrder"))
    {
        setLookAndFeel(&studioLook);
        for (size_t i = 0; i < navigation.size(); ++i)
        {
            navigation[i].onClick = [this, i]
            {
                if (i < stageButtons.size())
                    showStage(i);
                else
                    pedalsButton.triggerClick();
            };
            addAndMakeVisible(navigation[i]);
        }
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
            refreshNavigation(3);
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
        startTimerHz(15);
        displayOrder = juce::roundToInt(orderParameter.convertFrom0to1(orderParameter.getValue()));
        setResizable(true, true);
        setResizeLimits(900, 620, 1400, 920);
        setSize(1150, 740);
        updateArt();
        showStage(0);
    }

    ~PluginEditor() override { finishGestures(); setLookAndFeel(nullptr); }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff151517));
        g.setColour(juce::Colour(0xff262628));
        g.fillRect(railBounds);
        g.fillRoundedRectangle(controlBounds.toFloat(), 10);
        g.fillRoundedRectangle(signalBounds.toFloat(), 10);
        g.setColour(juce::Colour(0xffe5ae66));
        g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
        g.drawText("MC AMP", railBounds.withWidth(118), juce::Justification::centred);
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawText("SIGNAL PATH", signalBounds.withTrimmedLeft(14).withWidth(110), juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xffedf4ee));
        g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
        const auto name = pedalEditor.isVisible() ? juce::String("Pedalboard")
                        : stage == 2 ? cabChoice.getText() : stage == 1 ? juce::String("Wah") : model.getText();
        g.drawFittedText(name, titleBounds, juce::Justification::centredLeft, 1);
        drawGearCable(g, orderBounds.toFloat());
        if (pedalEditor.isVisible())
            return;
        auto scene = stageBounds.toFloat();
        g.setColour(juce::Colour(0xff101416));
        g.fillRoundedRectangle(scene, 12);
        {
            juce::Graphics::ScopedSaveState clip(g);
            juce::Path mask;
            mask.addRoundedRectangle(scene, 12);
            g.reduceClipRegion(mask);
            g.drawImage(roomArt, scene, juce::RectanglePlacement::fillDestination);
            g.fillAll(juce::Colour(0x3d0b1a1c));
        }
        if (stage == 2)
            drawCabinet(g, scene);
        else
            g.drawImage(stage == 0 ? ampArt : wahArt, scene.reduced(10), juce::RectanglePlacement::centred);
        if (stage == 0)
            drawDials(g);
        if (stage == 1)
        {
            g.setFont(juce::FontOptions(14.0f));
            auto bar = treadle.withX(treadle.getRight() + 8).withWidth(5).reduced(0, 20);
            g.setColour(juce::Colours::black.withAlpha(0.65f));
            g.fillRoundedRectangle(bar, 2);
            g.setColour(switches[3].getToggleState() ? Theme::accentOrange : Theme::textPrimary);
            g.fillRoundedRectangle(bar.withTrimmedTop(bar.getHeight() * (1 - shownWah)), 2);
            g.drawText(juce::String(juce::roundToInt(shownWah * 100)) + " %",
                       bar.translated(12, 0).withWidth(66), juce::Justification::centredLeft);
            g.drawText("CC 11", bar.translated(12, 23).withWidth(66), juce::Justification::centredLeft);
        }
        if (stage == 0 && parallel.enable.getToggleState())
            ParallelControls::drawBranch(g, stageBounds.toFloat().withTrimmedTop(static_cast<float>(stageBounds.getHeight()) - 20.0f).reduced(18.0f, 0.0f));
    }

    void resized() override
    {
        auto area = getLocalBounds();
        railBounds = area.removeFromTop(48);
        auto toolbar = railBounds.reduced(12, 6);
        toolbar.removeFromLeft(114);
        auto nav = toolbar.removeFromRight(392);
        for (int index : {3, 0, 2, 1})
            navigation[static_cast<size_t>(index)].setBounds(nav.removeFromLeft(98).reduced(2, 1));
        area = area.reduced(10, 8);
        input.setBounds(toolbar.removeFromRight(112).reduced(0, 5));
        titleBounds = toolbar.reduced(1, 0);
        pedalsButton.setBounds({});
        area.removeFromTop(8);
        signalBounds = area.removeFromBottom(84);
        orderBounds = signalBounds.withTrimmedLeft(122).withSizeKeepingCentre(420, 72);
        auto slots = orderBounds;
        for (const int index : pluginStageOrders[static_cast<size_t>(displayOrder)])
            stageButtons[static_cast<size_t>(index)].setBounds(slots.removeFromLeft(140).reduced(6, 0));
        area.removeFromBottom(8);
        pedalEditor.setBounds(area);
        controlBounds = area.withTop(area.getBottom() - 146);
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
        treadle = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(wahArt.getBounds().toFloat(), area.toFloat().reduced(10));
        if (stage == 2)
        {
            cabChoice.setBounds(switchesRow.removeFromLeft(170).reduced(2, 2));
            mixButton.setBounds(switchesRow.removeFromRight(88));
            micChoice.setVisible(driverCount() == 1 && !pedalEditor.isVisible());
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
        micArt = studioImage("mic", driverCount() > 1 ? 0 : mic);
        channels[0].title.setText(driverCount() > 1 ? "D57" : "Main", juce::dontSendNotification);
        channels[1].title.setText("C414", juce::dontSendNotification);
        if (stage == 2 && !pedalEditor.isVisible())
            resized();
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
        const int mics = driverCount() > 1 ? 2 : 1;
        for (int i = 0; i < mics; ++i)
        {
            const float x = parameters.getRawParameterValue(i == 0 ? "axis" : "secondAxis")->load();
            const float y = parameters.getRawParameterValue(i == 0 ? "distance" : "secondDistance")->load();
            const auto point = driver(i) + juce::Point<float>(x, y) * radius;
            micPoints[i] = point;
            const float h = scene.getHeight() * 0.38f;
            g.setColour(juce::Colours::black);
            g.drawLine(point.x, point.y, point.x, scene.getBottom(), 4);
            g.drawImage(i == 0 ? micArt : condenserArt,
                        {point.x - h / 4, point.y - h * 0.12f, h / 2, h}, juce::RectanglePlacement::centred);
            if (mics == 2)
            {
                auto tag = juce::Rectangle<float>(54, 18).withCentre({point.x, point.y - 16});
                g.setColour(juce::Colour(0xed161618));
                g.fillRoundedRectangle(tag, 3);
                g.setColour(juce::Colour(i == 0 ? 0xfff5bd78 : 0xff8ec5ec));
                g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
                g.drawText(i == 0 ? "D 57" : "C 414", tag, juce::Justification::centred);
            }
        }
        if (mics == 2)
        {
            g.setFont(juce::FontOptions(13.0f));
            g.setColour(Theme::textPrimary);
            g.drawText("Dynamic  +  Condenser", juce::Rectangle<int>(stageBounds.getX() + 175, stageBounds.getBottom() + 1, 166, 26), juce::Justification::centred);
        }
    }

    // Project the Blender dial centres using the orthographic camera in studio.py.
    juce::Point<float> dialCentre(int index) const
    {
        constexpr float widths[] = {5.3f, 5.8f, 5, 4.75f, 5.1f, 5.6f};
        const auto r = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(ampArt.getBounds().toFloat(), stageBounds.toFloat().reduced(10));
        const int modelId = juce::jmax(0, headIndex);
        const float x = (index / float(5 + modelId % 4) - 0.5f) * (widths[modelId % 6] - 1.7f);
        const float z = modelId == 1 || modelId == 4 || modelId == 6 || modelId == 10 ? 0.39f : -0.39f;
        return r.getCentre() + juce::Point<float>(0.99655f*x - 0.0893f, 0.0136f*x + 0.1755f - 0.9865f*z)
            * (r.getWidth() / 6.6f);
    }

    static const char* dialParameter(int i)
    {
        constexpr const char* ids[] = {"gain","bass","middle","treble","presence","master","inputGain","outputGain","branchMix"};
        return ids[i];
    }

    void drawDials(juce::Graphics& g)
    {
        const float size = juce::jlimit(5.0f, 22.0f, dialCentre(1).getDistanceFrom(dialCentre(0)) * 0.21f);
        for (int i = 0; i < 6 + headIndex % 4; ++i)
        {
            const auto c = dialCentre(i);
            auto* param = parameters.getParameter(dialParameter(i));
            const float angle = (param->getValue() - 0.5f) * 4.7f;
            const juce::Point<float> dir(std::sin(angle), -std::cos(angle));
            g.setColour(juce::Colour(headIndex % 2 ? 0xffe1cfac : 0xff191919));
            g.fillEllipse(c.x-size, c.y-size, 2*size, 2*size);
            g.setColour(juce::Colour(headIndex % 2 ? 0xff171719 : 0xffffdfab));
            g.drawLine({c + dir * (size * 0.25f), c + dir * size}, 2);
            if (i == activeDial || c.getDistanceFrom(getMouseXYRelative().toFloat()) < 16)
            {
                auto tag = juce::Rectangle<float>(126, 22).withCentre({c.x, c.y - size - 16});
                g.setColour(juce::Colour(0xff171719));
                g.fillRoundedRectangle(tag, 4);
                g.setColour(Theme::textPrimary);
                g.setFont(juce::FontOptions(13.0f));
                g.drawText(param->getName(14) + "  " + param->getCurrentValueAsText(), tag, juce::Justification::centred);
            }
        }
    }

    void mouseMove(const juce::MouseEvent& event) override
    {
        if (stage == 0 && !pedalEditor.isVisible())
        {
            bool over = false;
            for (int i = 0; i < 6 + headIndex % 4; ++i)
                over |= dialCentre(i).getDistanceFrom(event.position) < 16;
            setMouseCursor(over ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
            repaint(stageBounds);
        }
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (stage == 0 && stageBounds.contains(event.getPosition()))
        {
            float nearest = 18;
            for (int i = 0; i < 6 + headIndex % 4; ++i)
            {
                const float d = dialCentre(i).getDistanceFrom(event.position);
                if (d < nearest)
                {
                    nearest = d;
                    activeDial = i;
                }
            }
            if (activeDial >= 0)
            {
                dialId = dialParameter(activeDial);
                auto* param = parameters.getParameter(dialId);
                dialStart = param->getValue();
                param->beginChangeGesture();
            }
            return;
        }
        if (stage == 1 && treadle.contains(event.position))
        {
            switches[3].setToggleState(true, juce::sendNotificationSync);
            parameters.getParameter("wahPosition")->beginChangeGesture();
            movingWah = true;
            mouseDrag(event);
            return;
        }
        if (stage != 2 || !stageBounds.contains(event.getPosition()) || radius <= 0)
            return;
        float nearest = juce::jmax(26.0f, radius);
        for (int i = 0; i < (driverCount() > 1 ? 2 : 1); ++i)
        {
            const auto d = micPoints[i].getDistanceFrom(event.position);
            if (d < nearest)
            {
                nearest = d;
                draggingMic = i;
            }
        }
        if (draggingMic >= 0)
        {
            anchor = driver(draggingMic);
            parameters.getParameter(draggingMic ? "secondAxis" : "axis")->beginChangeGesture();
            parameters.getParameter(draggingMic ? "secondDistance" : "distance")->beginChangeGesture();
            mouseDrag(event);
        }
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (activeDial >= 0)
        {
            const float change = event.getDistanceFromDragStartY() / (event.mods.isShiftDown() ? 800.0f : 160.0f);
            parameters.getParameter(dialId)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, dialStart - change));
            repaint(stageBounds);
            return;
        }
        if (movingWah)
        {
            const float y = (event.position.y - treadle.getY()) / juce::jmax(1.0f, treadle.getHeight());
            shownWah = juce::jlimit(0.0f, 1.0f, (0.85f - y) / 0.7f);
            parameters.getParameter("wahPosition")->setValueNotifyingHost(shownWah);
            repaint(stageBounds);
            return;
        }
        if (draggingMic < 0 || radius <= 0)
            return;
        auto delta = (event.position - anchor) / radius;
        parameters.getParameter(draggingMic ? "secondAxis" : "axis")->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, delta.x));
        parameters.getParameter(draggingMic ? "secondDistance" : "distance")->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, delta.y));
        repaint(stageBounds);
    }

    void mouseUp(const juce::MouseEvent&) override { finishGestures(); }

    void finishGestures()
    {
        if (activeDial >= 0)
            parameters.getParameter(dialId)->endChangeGesture();
        activeDial = -1;
        if (draggingMic >= 0)
        {
            parameters.getParameter(draggingMic ? "secondAxis" : "axis")->endChangeGesture();
            parameters.getParameter(draggingMic ? "secondDistance" : "distance")->endChangeGesture();
        }
        draggingMic = -1;
        if (movingWah)
            parameters.getParameter("wahPosition")->endChangeGesture();
        movingWah = false;
    }

    void timerCallback() override
    {
        if (stage == 1 && !movingWah && !pedalEditor.isVisible())
        {
            shownWah = liveWah.load(std::memory_order_relaxed);
            repaint(stageBounds);
        }
        if (++slowTick < 3)
            return;
        slowTick = 0;
        updateArt();
        if (stage == 0 && !pedalEditor.isVisible())
            repaint(stageBounds);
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
        refreshNavigation(next);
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

    class StudioLook final : public juce::LookAndFeel_V4
    {
    public:
        StudioLook() : LookAndFeel_V4(getDarkColourScheme())
        {
            setColour(juce::TextButton::buttonColourId, juce::Colour(0xff333337));
            setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffe5ae66));
            setColour(juce::TextButton::textColourOnId, juce::Colour(0xff191919));
            setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff202022));
            setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe5ae66));
            setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff48484c));
            setColour(juce::Slider::thumbColourId, juce::Colour(0xffe5efe8));
            setColour(juce::Label::textColourId, juce::Colour(0xffedf4ee));
        }
    };

    void refreshNavigation(size_t index)
    {
        for (size_t i = 0; i < navigation.size(); ++i)
            navigation[i].setToggleState(i == index, juce::dontSendNotification);
    }

    StudioLook studioLook;
    std::array<juce::TextButton, 4> navigation {juce::TextButton{"Amplifier"}, juce::TextButton{"Wah"},
                                               juce::TextButton{"Cabinet"}, juce::TextButton{"Pedalboard"}};
    juce::Rectangle<int> railBounds, controlBounds, signalBounds, titleBounds;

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
    const std::atomic<float>& liveWah;
    juce::ComboBox input, model, cabChoice, micChoice;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cabAttachment, micAttachment;
    juce::Image roomArt = studioImage("room", 0), micArt;
    int headIndex = -1, boxIndex = -1, micIndex = -1;
    juce::Image condenserArt = studioImage("mic", 1);
    int draggingMic = -1;
    std::array<juce::Point<float>, 2> micPoints;
    int activeDial = -1;
    float dialStart = 0;
    juce::String dialId;
    juce::Point<float> anchor;
    float radius = 0.0f;
    bool movingWah = false;
    juce::Rectangle<float> treadle;
    int slowTick = 0;
    float shownWah = 0.5f;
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
