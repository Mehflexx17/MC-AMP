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
    PluginEditor(juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state, const std::atomic<float>& livePosition, const std::array<std::atomic<float>, 2>& meters,
                 std::function<void(const juce::File&)> selectNamIn, std::function<juce::String()> namStatusIn,
                 std::function<void(juce::String)> selectBranchIr, std::function<juce::String()> branchIrStatus)
        : AudioProcessorEditor(processor), pedalEditor(state), parameters(state), liveWah(livePosition), peaks(meters),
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
        navigation[1].setVisible(false);
        for (size_t i = 0; i < stageButtons.size(); ++i)
        {
            auto& button = stageButtons[i];
            button.studioTile = true;
            button.dragId = "stage:" + juce::String(static_cast<int>(i));
            button.setRadioGroupId(1);
            button.setClickingTogglesState(true);
            button.onClick = [this, i] { showStage(i); };
            addAndMakeVisible(button);
        }
        stageButtons[1].setVisible(false);
        bindChoice(cabChoice, state, "cabModel");
        bindChoice(micChoice, state, "microphone");
        speakerChoice.addItemList({ "Speaker 1", "Speaker 2", "Speaker 3", "Speaker 4" }, 1);
        speakerChoice.setSelectedId(1, juce::dontSendNotification);
        speakerChoice.onChange = [this]
        {
            if (auto* p = parameters.getParameter("speaker"))
                p->setValueNotifyingHost(p->convertTo0to1(float(speakerChoice.getSelectedId() - 1)));
            repaint(stageBounds);
        };
        addAndMakeVisible(speakerChoice);
        roomChoice.addItemList({ "Studio A", "Studio B", "Live Room", "Tight Room" }, 1);
        roomChoice.onChange = [this]
        {
            if (auto* p = parameters.getParameter("room"))
                p->setValueNotifyingHost(p->convertTo0to1(float(roomChoice.getSelectedId() - 1) / 3.0f));
        };
        addAndMakeVisible(roomChoice);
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
            card->studioTile = true;
            card->dragId = "library:" + juce::String(i);
            card->onClick = [this, i] { chooseGear(i); };
            catalog.addAndMakeVisible(*card);
            cards.push_back(std::move(card));
        }
        for (int i = 0; i < PluginPedalRack::size; ++i)
        {
            auto make = [i] { return std::make_unique<GearCardButton>(PluginPedalRack::name(i),
                GearCardButton::Kind::Pedal, i, Theme::accentOrange); };
            auto card = make();
            card->studioTile = true;
            card->dragId = "pedal:" + juce::String(i);
            card->onClick = [this, i] { openPedals(); pedalEditor.addGear(i); };
            catalog.addAndMakeVisible(*card);
            cards.push_back(std::move(card));
            auto& node = pedalPath[static_cast<size_t>(i)];
            node = make();
            node->studioTile = true;
            node->onClick = [this, i] { openPedals(); pedalEditor.focusGear(i); };
            addChildComponent(*node);
        }
        addAndMakeVisible(search);
        search.setTextToShowWhenEmpty("Search gear", juce::Colours::grey);
        search.onTextChange = [this] { layoutLibrary(); library.setViewPosition(0, 0); };
        addAndMakeVisible(save);
        addAndMakeVisible(load);
        addAndMakeVisible(settingsButton);
        addAndMakeVisible(detail);
        addAndMakeVisible(routing);
        save.onClick = [this] { presetDialog(true); };
        load.onClick = [this] { presetDialog(false); };
        settingsButton.onClick = [this]
        {
            juce::PopupMenu menu;
            menu.addItem(1, "Reset interface layout");
            menu.addItem(2, "Open audio settings in Standalone");
            menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&settingsButton),
                [this](int choice)
                {
                    if (choice == 1)
                    {
                        detail.setToggleState(false, juce::dontSendNotification);
                        routing.setToggleState(false, juce::dontSendNotification);
                        resized();
                    }
                });
        };
        detail.setClickingTogglesState(true);
        routing.setClickingTogglesState(true);
        detail.onClick = routing.onClick = [this] { resized(); repaint(); };
        addChildComponent(pedalEditor);
        pedalsButton.setRadioGroupId(1);
        pedalsButton.setClickingTogglesState(true);
        pedalsButton.onClick = [this] { openPedals(); };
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
        for (int i = 0; i < 2; ++i)
        {
            controls[i].slider.setSliderStyle(juce::Slider::LinearHorizontal);
            controls[i].slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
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
        g.fillRect(sidebar);
        g.fillRect(footer);
        g.fillRect(controlBounds);
        g.fillRoundedRectangle(signalBounds.toFloat(), 10);
        g.setColour(juce::Colour(0xffe5ae66));
        g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
        g.setFont(juce::FontOptions(22.0f, juce::Font::bold | juce::Font::italic));
        g.drawText("MC AMP", railBounds.withSizeKeepingCentre(130, 40), juce::Justification::centred);
        g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        g.setColour(juce::Colour(0xffede9e1));
        g.drawFittedText(presetName, titleBounds, juce::Justification::centredLeft, 1);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText("GEAR", sidebar.reduced(9, 4).withHeight(18), juce::Justification::centredLeft);
        g.drawText("IN", signalBounds.withWidth(42), juce::Justification::centred);
        g.drawText("OUT", signalBounds.withRightX(signalBounds.getRight()).withWidth(44)
            .withX(signalBounds.getRight()-44), juce::Justification::centred);
        drawGearCable(g, signalBounds.toFloat().reduced(40, 0));
        if (parallel.enable.getToggleState())
            ParallelControls::drawBranch(g, signalBounds.toFloat().reduced(60, 0).withTrimmedTop(74));
        for (int i = 0; i < 2; ++i)
        {
            const auto track = controls[i].slider.getBounds().withHeight(4).translated(0, -3);
            g.setColour(juce::Colours::black);
            g.fillRect(track);
            g.setColour(juce::Colour(levels[i] >= 0.999f ? 0xffff6141 : 0xff99d171));
            const auto db = juce::Decibels::gainToDecibels(levels[i], -60.0f);
            g.fillRect(track.withWidth(juce::roundToInt(track.getWidth() * juce::jlimit(0.f, 1.f, 1 + db / 60))));
        }
        if (catalog.getHeight() == 0)
            g.drawText("No matching gear", library.getBounds(), juce::Justification::centred);
        if (pedalEditor.isVisible())
            return;
        auto scene = stageBounds.toFloat();
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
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
        {
            juce::Graphics::ScopedSaveState clip(g);
            g.reduceClipRegion(stageBounds);
            g.drawImage(stage == 0 ? ampArt : wahArt, stage == 0 ? ampFrame() : scene.reduced(10), juce::RectanglePlacement::centred);
        }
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

    juce::Rectangle<float> ampFrame() const
    {
        auto r = stageBounds.toFloat();
        return r.expanded(r.getWidth() * 0.08f, r.getHeight() * 0.06f);
    }

    void resized() override
    {
        if (getWidth() < 700)
            return;
        auto area = getLocalBounds();
        railBounds = area.removeFromTop(43);
        auto toolbar = railBounds.reduced(10, 7);
        load.setBounds(toolbar.removeFromLeft(54));
        save.setBounds(toolbar.removeFromLeft(54));
        settingsButton.setBounds(toolbar.removeFromLeft(86).reduced(2, 0));
        titleBounds = toolbar.removeFromLeft(juce::jmin(230, getWidth()/4)).reduced(10, 0);
        input.setBounds(toolbar.removeFromRight(116));
        routing.setBounds(toolbar.removeFromRight(85).reduced(3, 0));
        detail.setBounds(toolbar.removeFromRight(85).reduced(3, 0));
        footer = area.removeFromBottom(43);
        auto bottom = footer.reduced(10, 8).withTrimmedTop(4);
        for (int i = 0; i < 2; ++i)
        {
            auto cell = i == 0 ? bottom.removeFromLeft(225) : bottom.removeFromRight(225);
            controls[i].label.setBounds(cell.removeFromLeft(53));
            controls[i].slider.setBounds(cell);
        }
        sidebar = area.removeFromRight(juce::jlimit(198, 248, getWidth()/5));
        auto side = sidebar.reduced(6, 4).withTrimmedTop(22);
        search.setBounds(side.removeFromTop(29));
        auto nav = side.removeFromTop(38);
        int w = nav.getWidth()/4;
        for (int index : {3, 0, 2, 1})
            navigation[static_cast<size_t>(index)].setBounds(nav.removeFromLeft(w).reduced(1, 3));
        library.setBounds(side);
        layoutLibrary();
        pedalsButton.setBounds({});
        signalBounds = area.removeFromBottom(juce::jlimit(104, 163, getHeight()/5));
        layoutRoute();
        pedalEditor.setBounds(area);
        const bool board = pedalEditor.isVisible();
        const bool more = !board && detail.getToggleState();
        const bool showB = !board && stage == 0 && routing.getToggleState();
        detail.setVisible(!board);
        routing.setVisible(!board && stage == 0);
        parallel.setVisible(showB);
        namControls.setVisible(showB);
        controlBounds = area.withTop(area.getBottom() - (more ? 142 : 34));
        auto controlsRow = area.removeFromBottom(more ? 108 : 0).reduced(12, 4);
        auto switchesRow = area.removeFromBottom(34).reduced(6, 2);
        if (showB)
        {
            parallel.setBounds(area.removeFromBottom(30).removeFromLeft(440));
            namControls.setBounds(area.removeFromBottom(29));
        }
        for (size_t i = 2; i < controls.size(); ++i)
        {
            const bool visible = more && (stage == 0 ? i < 8 : stage == 1 ? i == 8 : i >= 9);
            controls[i].label.setVisible(visible);
            controls[i].slider.setVisible(visible);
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
            speakerChoice.setBounds(switchesRow.removeFromLeft(126).reduced(2, 2));
            roomChoice.setBounds(switchesRow.removeFromLeft(126).reduced(2, 2));
            mixButton.setBounds(switchesRow.removeFromRight(88));
            speakerChoice.setVisible(!pedalEditor.isVisible());
            roomChoice.setVisible(!pedalEditor.isVisible());
            micChoice.setVisible(driverCount() == 1 && !pedalEditor.isVisible());
            micChoice.setBounds(switchesRow.removeFromLeft(170).reduced(2, 2));
        }
        else
            model.setBounds(switchesRow.removeFromLeft(160).reduced(0, 3));
        for (auto& button : switches)
            if (button.isVisible())
                button.setBounds(switchesRow.removeFromRight(115));
        const int count = stage == 0 ? 6 : stage == 1 ? 1 : 5;
        const int width = juce::jmin(120, controlsRow.getWidth() / count);
        controlsRow = controlsRow.withSizeKeepingCentre(width * count, controlsRow.getHeight());
        for (auto& control : controls)
        {
            if (&control == &controls[0] || &control == &controls[1] || !control.slider.isVisible())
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
            if (details.description.toString().startsWith("pedal:"))
            {
                const int type = details.description.toString().fromLastOccurrenceOf(":", false, false).getIntValue();
                openPedals();
                pedalEditor.addGear(type);
                return;
            }
            if (signalBounds.contains(details.localPosition) || stageBounds.contains(details.localPosition))
                chooseGear(details.description.toString().fromFirstOccurrenceOf(":", false, false).getIntValue());
            return;
        }
        if (!orderBounds.contains(details.localPosition))
            return;
        const int source = details.description.toString().fromFirstOccurrenceOf(":", false, false).getIntValue();
        const auto destination = static_cast<size_t>((details.localPosition.x - orderBounds.getX()) / routeWidth);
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
        speakerChoice.setSelectedId(juce::jlimit(1, 4,
            juce::roundToInt(parameters.getRawParameterValue("speaker")->load()) + 1), juce::dontSendNotification);
        roomChoice.setSelectedId(juce::jlimit(1, 4,
            juce::roundToInt(parameters.getRawParameterValue("room")->load() * 3.0f) + 1), juce::dontSendNotification);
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
        layoutLibrary();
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
        juce::Graphics::ScopedSaveState micClip(g);
        g.reduceClipRegion(stageBounds);
        const int mics = driverCount() > 1 ? 2 : 1;
        for (int i = 0; i < mics; ++i)
        {
            const float x = parameters.getRawParameterValue(i == 0 ? "axis" : "secondAxis")->load();
            const float y = parameters.getRawParameterValue(i == 0 ? "distance" : "secondDistance")->load();
            const auto point = juce::Point<float>(driver(i).x + (x - 0.5f) * 2.0f * radius,
                scene.getY() + scene.getHeight() * (0.12f + 0.76f*y));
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
            g.drawText("Dynamic  +  Condenser", juce::Rectangle<int>(stageBounds.getX() + 4, stageBounds.getY() + 2, 166, 22), juce::Justification::centred);
        }
    }

    // Project the Blender dial centres using the orthographic camera in studio.py.
    juce::Point<float> dialCentre(int index) const
    {
        constexpr float widths[] = {5.3f, 5.8f, 5, 4.75f, 5.1f, 5.6f};
        const auto r = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(ampArt.getBounds().toFloat(), ampFrame());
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
            auto label = juce::Rectangle<float>(juce::jmin(70.f, dialCentre(1).getDistanceFrom(dialCentre(0))-1), 15)
                .withCentre({c.x, c.y + size + 10});
            g.setColour(juce::Colour(0xde151515));
            g.fillRoundedRectangle(label, 2);
            g.setColour(juce::Colour(0xfff1e3c8));
            g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
            const char* names[] = {"Gain","Bass","Mid","Treble","Presence","Master","Input","Output","Mix B"};
            g.drawFittedText(names[i], label.toNearestInt(), juce::Justification::centred, 1);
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
        float nearest = float(stageBounds.getHeight()+stageBounds.getWidth());
        for (int i = 0; i < (driverCount() > 1 ? 2 : 1); ++i)
        {
            const auto d = std::abs(micPoints[i].x - event.position.x);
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
        const auto axisValue = juce::jlimit(0.0f, 1.0f,
            0.5f + (event.position.x - anchor.x) / juce::jmax(1.0f, radius * 2.0f));
        const auto distanceValue = juce::jlimit(0.0f, 1.0f,
            ((event.position.y-stageBounds.getY())/stageBounds.getHeight()-0.12f)/0.76f);
        parameters.getParameter(draggingMic ? "secondAxis" : "axis")->setValueNotifyingHost(axisValue);
        parameters.getParameter(draggingMic ? "secondDistance" : "distance")->setValueNotifyingHost(distanceValue);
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
        for (size_t i = 0; i < levels.size(); ++i)
            levels[i] = juce::jmax(levels[i] * 0.80f, peaks[i].load(std::memory_order_relaxed));
        repaint(footer);
        if (++slowTick < 3)
            return;
        slowTick = 0;
        layoutRoute();
        if (browse == 3) layoutLibrary();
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

    int routeWidth = 100;

    void layoutRoute()
    {
        if (signalBounds.isEmpty())
            return;
        std::array<int, PluginPedalRack::size> list {};
        int n = 0;
        auto read = [this](int i, const char* key)
        {
            return int(parameters.getRawParameterValue(PluginPedalRack::id(i, key))->load());
        };
        for (int i = 0; i < PluginPedalRack::size; ++i)
        {
            bool present = read(i, "present") != 0;
            auto& node = *pedalPath[static_cast<size_t>(i)];
            node.setVisible(present);
            node.setAlpha(read(i, "bypass") ? 0.4f : 1.0f);
            if (present)
                list[n++] = i;
        }
        std::array<int, PluginPedalRack::size> ranks {};
        for (int i = 0; i < n; ++i)
            ranks[list[i]] = read(list[i], "zone") * 20 + read(list[i], "rank");
        std::stable_sort(list.begin(), list.begin()+n, [&](int a, int b) { return ranks[a] < ranks[b]; });
        auto track = signalBounds.reduced(46, 0);
        routeWidth = juce::jmin(114, track.getWidth() / (n+3));
        auto slots = track.withSizeKeepingCentre(routeWidth*(n+3), 66);
        auto put = [&](int i) { pedalPath[static_cast<size_t>(i)]->setBounds(slots.removeFromLeft(routeWidth).reduced(1,0)); };
        int i = 0;
        while (i < n && ranks[list[i]] < 20)
            put(list[i++]);
        orderBounds = slots.withWidth(routeWidth*3);
        for (int index : pluginStageOrders[static_cast<size_t>(displayOrder)])
        {
            if (index == 1)
            {
                stageButtons[1].setBounds({});
                continue;
            }
            stageButtons[static_cast<size_t>(index)].setBounds(slots.removeFromLeft(routeWidth).reduced(1,0));
        }
        while (i < n)
            put(list[i++]);
    }

    void openPedals()
    {
        browse = 3;
        search.clear();
        refreshNavigation(3);
        pedalEditor.setVisible(true);
        pedalEditor.toFront(false);
        library.setViewPosition(0,0);
        resized();
        repaint();
    }

    void layoutLibrary()
    {
        const int width = juce::jmax(100, library.getWidth() - 14);
        int n = 0;
        for (int i = 0; i < int(cards.size()); ++i)
        {
            auto& card = *cards[static_cast<size_t>(i)];
            const bool matches = (i < 12 ? 0 : i < 22 ? 2 : 3) == browse
                && card.getButtonText().containsIgnoreCase(search.getText().trim());
            card.setVisible(matches);
            if (!matches)
                continue;
            card.setToggleState(i < 12 ? i == headIndex : i < 22 ? i-12 == boxIndex
                : parameters.getRawParameterValue(PluginPedalRack::id(i-22, "present"))->load() > 0.5f,
                juce::dontSendNotification);
            card.setBounds((n%2)*(width/2), (n/2)*83, width/2, 83);
            ++n;
        }
        catalog.setSize(width, ((n+1)/2)*83);
        repaint(sidebar);
    }

    void presetDialog(bool writing)
    {
        using Flags = juce::FileBrowserComponent;
        preset = std::make_unique<juce::FileChooser>(writing ? "Save Studio preset" : "Open Studio preset",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.mcstudio");
        preset->launchAsync((writing ? Flags::saveMode | Flags::warnAboutOverwriting : Flags::openMode)
            | Flags::canSelectFiles, [safe = SafePointer<PluginEditor>(this), writing](const juce::FileChooser& chooser)
        {
            auto file = chooser.getResult();
            if (!safe || file == juce::File{})
                return;
            juce::MemoryBlock bytes;
            bool ok = false;
            if (writing)
            {
                if (file.getFileExtension().isEmpty())
                    file = file.withFileExtension("mcstudio");
                safe->getAudioProcessor()->getStateInformation(bytes);
                ok = file.replaceWithData(bytes.getData(), bytes.getSize());
            }
            else if (file.getSize() < 16777216 && file.loadFileAsData(bytes))
            {
                const auto xml = juce::AudioProcessor::getXmlFromBinary(bytes.getData(), int(bytes.getSize()));
                ok = xml && xml->hasTagName("MCAMP");
                if (ok)
                    safe->getAudioProcessor()->setStateInformation(bytes.getData(), int(bytes.getSize()));
            }
            safe->presetName = ok ? file.getFileNameWithoutExtension() : juce::String("Preset error");
            safe->repaint();
        });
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
        if (next == 1)
            next = 0;
        pedalEditor.setVisible(false);
        stage = next;
        refreshNavigation(next);
        library.setVisible(true);
        browse = stage == 1 ? 3 : int(stage);
        search.clear();
        library.setViewPosition(0, 0);
        stageButtons[next].setToggleState(true, juce::dontSendNotification);
        model.setVisible(stage == 0);
        cabChoice.setVisible(stage == 2);
        speakerChoice.setVisible(stage == 2);
        roomChoice.setVisible(stage == 2);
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
    std::array<juce::TextButton, 4> navigation {juce::TextButton{"Amp"}, juce::TextButton{"Wah"},
                                               juce::TextButton{"Cab"}, juce::TextButton{"FX"}};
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
    const std::array<std::atomic<float>, 2>& peaks;
    std::array<float, 2> levels {};
    juce::Rectangle<int> footer, sidebar;
    juce::TextEditor search;
    juce::TextButton save {"Save"}, load {"Open"}, settingsButton {"Settings"}, detail {"Controls"}, routing {"B / NAM"};
    juce::String presetName {"Default"};
    std::unique_ptr<juce::FileChooser> preset;
    juce::TooltipWindow tips {this, 450};
    std::array<std::unique_ptr<GearCardButton>, PluginPedalRack::size> pedalPath;
    int browse = 0;
    juce::ComboBox input, model, cabChoice, micChoice, speakerChoice, roomChoice;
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
