#pragma once

#include "UI/PedalArt.h"
#include "UI/GearCardButton.h"
#include "UI/ParallelControls.h"
#include "UI/NamControls.h"
#include "PluginPedalEditor.h"
#include "StageOrder.h"
#include "StudioDeviceSettings.h"
#include "Settings/UpdateChecker.h"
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
        juce::LookAndFeel::setDefaultLookAndFeel(&studioLook);
        const char* cabNames[] = {"Speakers", "Microphones", "Studio"};
        for (size_t i = 0; i < cabTabs.size(); ++i)
        {
            cabTabs[i].setButtonText(cabNames[i]);
            cabTabs[i].onClick = [this, i]
            {
                cabTab = static_cast<int>(i);
                for (size_t n = 0; n < cabTabs.size(); ++n)
                    cabTabs[n].setToggleState(n == i, juce::dontSendNotification);
                layoutLibrary();
            };
            addAndMakeVisible(cabTabs[i]);
        }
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
        for (size_t s = 0; s < 4; ++s)
        {
            const auto id = juce::String("speaker") + juce::String(static_cast<int>(s));
            bindChoice(speakerBoxes[s], state, id.toRawUTF8());
            speakerLabels[s].setText(juce::String("Spk ") + juce::String(static_cast<int>(s + 1)), juce::dontSendNotification);
            speakerLabels[s].setJustificationType(juce::Justification::centredRight);
            speakerLabels[s].setFont(juce::FontOptions(11.0f, juce::Font::bold));
            speakerLabels[s].setColour(juce::Label::textColourId, juce::Colour(0xffc9ced6));
            addChildComponent(speakerLabels[s]);
            speakerBoxes[s].setVisible(false);
        }
        roomChoice.addItemList({ "Studio A", "Studio B", "Live Room", "Tight Room" }, 1);
        roomChoice.onChange = [this]
        {
            if (auto* p = parameters.getParameter("room"))
                p->setValueNotifyingHost(p->convertTo0to1(float(roomChoice.getSelectedId() - 1) / 3.0f));
        };
        addAndMakeVisible(roomChoice);
        addAndMakeVisible(mixButton);
        loopMenu.addItemList({"Looper: Stop","Looper: Record","Looper: Play","Looper: Overdub"}, 1);
        addAndMakeVisible(loopMenu);
        loopAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, "loopMode", loopMenu);
        mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, "mixActive", mixButton);
        mixButton.onClick = [this] { resized(); };
        addChildComponent(mixPanel);
        for (int i = 0; i < 5; ++i)
        {
            auto& channel = channels[static_cast<size_t>(i)];
            const auto prefix = juce::String("strip") + juce::String(i);
            channel.title.setText(juce::StringArray{"Main", "Close", "Room L", "Room R", "DI"}[i], juce::dontSendNotification);
            channel.title.setJustificationType(juce::Justification::centredLeft);
            mixPanel.addAndMakeVisible(channel.title);
            channel.icon.setImage(studioImage(i == 0 ? "mic" : i == 1 ? "mic" : i == 4 ? "head" : "room",
                                             i == 1 ? 1 : 0));
            mixPanel.addAndMakeVisible(channel.icon);
            for (int j = 0; j < 2; ++j)
            {
                auto& slider = channel.sliders[j];
                slider.setSliderStyle(j == 0 ? juce::Slider::LinearHorizontal : juce::Slider::RotaryVerticalDrag);
                slider.setTextBoxStyle(j == 0 ? juce::Slider::NoTextBox : juce::Slider::TextBoxBelow, true, 48, 14);
                slider.setTooltip(j == 0 ? "Channel level" : "Pan");
                slider.setColour(juce::Slider::thumbColourId, Theme::accentOrange);
                if (j == 0)
                {
                    slider.onValueChange = [this, i]
                    {
                        const float v = static_cast<float>(channels[static_cast<size_t>(i)].sliders[0].getValue());
                        const auto dbText = v <= 0.001f ? juce::String("-inf dB")
                                                        : juce::String(juce::Decibels::gainToDecibels(v), 1) + " dB";
                        channels[static_cast<size_t>(i)].dbLabel.setText(dbText, juce::dontSendNotification);
                    };
                }
                mixPanel.addAndMakeVisible(slider);
                channel.levels[j] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    state, prefix + (j == 0 ? "gain" : "pan"), slider);
            }
            channel.dbLabel.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            channel.dbLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe5ae66));
            channel.dbLabel.setJustificationType(juce::Justification::centredRight);
            mixPanel.addAndMakeVisible(channel.dbLabel);
            if (channel.sliders[0].onValueChange)
                channel.sliders[0].onValueChange();
            for (int j = 0; j < 3; ++j)
            {
                auto& button = channel.buttons[j];
                button.setClickingTogglesState(true);
                button.setComponentID(j == 0 ? "mixMute" : j == 1 ? "mixSolo" : "mixPhase");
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
        for (int i = 0; i < 8; ++i)
        {
            const auto title = i < 4 ? juce::StringArray{"Dynamic 57", "Condenser 414", "Ribbon 121", "Tube 47"}[i]
                : juce::StringArray{"Studio A", "Studio B", "Live Room", "Tight Room"}[i-4];
            auto tile = std::make_unique<GearCardButton>(title, GearCardButton::Kind::Cab, 0, Theme::accentOrange);
            tile->studioTile = true;
            tile->setArt(studioImage(i < 4 ? "mic" : "room", i < 4 ? i : 0));
            tile->onClick = [this, i]
            {
                if (i < 4)
                    micChoice.setSelectedId(i + 1, juce::sendNotificationSync);
                else
                    roomChoice.setSelectedId(i - 3, juce::sendNotificationSync);
                layoutLibrary();
            };
            catalog.addAndMakeVisible(*tile);
            cabGear[i] = std::move(tile);
        }
        addAndMakeVisible(search);
        search.setTextToShowWhenEmpty("Search gear", juce::Colours::grey);
        search.onTextChange = [this] { layoutLibrary(); library.setViewPosition(0, 0); };
        addAndMakeVisible(save);
        addAndMakeVisible(load);
        addAndMakeVisible(settingsButton);
        addChildComponent(updateButton);
        addChildComponent(detail);
        addChildComponent(routing);
        save.onClick = [this] { presetDialog(true); };
        load.onClick = [this] { presetDialog(false); };
        updateButton.onClick = [this]
        {
            updateButton.setEnabled(false);
            UpdateChecker::checkAndUpdateNow([safe = juce::Component::SafePointer<PluginEditor>(this)](const juce::String& status, bool restarting)
            {
                if (!safe)
                    return;
                safe->updateButton.setEnabled(!restarting);
                safe->presetName = status;
                safe->repaint(safe->railBounds);
                if (restarting)
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::InfoIcon,
                        "MC AMP FX",
                        status);
                }
            });
        };
        settingsButton.onClick = [this]
        {
            juce::PopupMenu menu;
            if (openStudioDeviceSettings) menu.addItem(2, "Audio device settings");
            menu.addItem(4, "Controls", true, detail.getToggleState());
            if (stage == 0) menu.addItem(5, "B / NAM", true, routing.getToggleState());
            menu.addSeparator();
            menu.addItem(1, "Reset interface layout");
            menu.addItem(3, juce::String::fromUTF8("Güncelleme denetle (v") + juce::String(MC_AMP_VERSION_STR) + ")");
            menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&settingsButton),
                [safe = juce::Component::SafePointer<PluginEditor>(this)](int choice)
                {
                    if (!safe) return;
                    if (choice == 2 && openStudioDeviceSettings) openStudioDeviceSettings();
                    if (choice == 3) safe->updateButton.triggerClick();
                    if (choice == 4) safe->detail.triggerClick();
                    if (choice == 5) safe->routing.triggerClick();
                    if (choice == 1)
                    {
                        safe->detail.setToggleState(false, juce::dontSendNotification);
                        safe->routing.setToggleState(false, juce::dontSendNotification);
                        safe->parameters.state.setProperty("uiDetail", false, nullptr);
                        safe->parameters.state.setProperty("uiRouting", false, nullptr);
                        safe->resized();
                    }
                });
        };
        detail.setClickingTogglesState(true);
        routing.setClickingTogglesState(true);
        detail.onClick = routing.onClick = [this]
        {
            parameters.state.setProperty("uiDetail", detail.getToggleState(), nullptr);
            parameters.state.setProperty("uiRouting", routing.getToggleState(), nullptr);
            resized();
            repaint();
        };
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
        if (state.state.hasProperty("uiPresetName"))
            presetName = state.state.getProperty("uiPresetName").toString();
        detail.setToggleState(static_cast<bool>(state.state.getProperty("uiDetail", false)), juce::dontSendNotification);
        routing.setToggleState(static_cast<bool>(state.state.getProperty("uiRouting", false)), juce::dontSendNotification);
        setResizable(true, true);
        setResizeLimits(900, 620, 1920, 1200);
        setSize(1150, 740);
        updateArt();
        showStage(static_cast<size_t>(juce::jlimit(0, 2, static_cast<int>(state.state.getProperty("uiStage", 0)))));
    }

    ~PluginEditor() override { finishGestures(); juce::LookAndFeel::setDefaultLookAndFeel(nullptr); setLookAndFeel(nullptr); }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff151517));
        g.setColour(juce::Colour(0xff262628));
        g.fillRect(railBounds);
        g.fillRect(sidebar);
        g.fillRect(footer);
        g.fillRect(controlBounds);
        g.setColour(juce::Colour(0xff111416));
        g.fillRect(signalBounds);
        g.setColour(juce::Colour(0xff3d4042));
        g.fillRect(signalBounds.withHeight(1));
        g.fillRect(sidebar.withWidth(1));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff303437), 0, 0,
                                               juce::Colour(0xff191c1e), 0, float(railBounds.getHeight()), false));
        g.fillRect(railBounds);
        g.setColour(juce::Colour(0xff111315));
        g.fillRoundedRectangle(titleBounds.toFloat(), 4);
        g.setColour(juce::Colour(0xff47494b));
        g.drawRoundedRectangle(titleBounds.toFloat(), 4, 1);
        g.setColour(juce::Colour(0xffe5ae66));
        g.setFont(juce::FontOptions(22.0f, juce::Font::bold | juce::Font::italic));
        g.drawText("MC AMP", railBounds.withSizeKeepingCentre(130, 40), juce::Justification::centred);
        g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        g.setColour(juce::Colour(0xffede9e1));
        g.drawFittedText(presetName, titleBounds.reduced(8, 0), juce::Justification::centredLeft, 1);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText("EQUIPMENT", sidebar.reduced(9, 4).withHeight(18), juce::Justification::centredLeft);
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
        if (stage == 0 && !pedalEditor.isVisible())
        {
            drawDials(g);
            drawAmpSwitches(g);
            if (parameters.getRawParameterValue("ampBypass")->load() >= 0.5f)
            {
                g.setColour(juce::Colours::black.withAlpha(0.28f));
                g.fillRoundedRectangle(scene, 12);
            }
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

    static constexpr float ampWidths[] = {5.3f, 5.8f, 5, 4.75f, 5.1f, 5.6f};

    juce::Rectangle<float> ampFrame() const
    {
        // Fit the actual cabinet, including the handle and feet, inside the stage.
        const auto area = stageBounds.toFloat().reduced(12, 8);
        const int modelId = juce::jmax(0, headIndex);
        const float height = 1.74f + 0.09f * (modelId % 4) + 0.34f;
        const float scale = juce::jmin(area.getWidth()/ampWidths[modelId % 6], area.getHeight()/height);
        return area.withSizeKeepingCentre(6.6f * scale, 2.75f * scale);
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
        settingsButton.setBounds(toolbar.removeFromLeft(40).reduced(2, 0));
        titleBounds = toolbar.removeFromLeft(juce::jmin(240, getWidth()/2 - 68 - toolbar.getX())).reduced(4, 0);
        input.setBounds(toolbar.removeFromRight(116));
        footer = area.removeFromBottom(43);
        auto bottom = footer.reduced(10, 8).withTrimmedTop(4);
        for (int i = 0; i < 2; ++i)
        {
            auto cell = i == 0 ? bottom.removeFromLeft(225) : bottom.removeFromRight(225);
            controls[i].label.setBounds(cell.removeFromLeft(53));
            controls[i].slider.setBounds(cell);
        }
        loopMenu.setBounds(bottom.withSizeKeepingCentre(juce::jmin(160, bottom.getWidth()), bottom.getHeight()));
        sidebar = area.removeFromRight(juce::jlimit(198, 248, getWidth()/5));
        auto side = sidebar.reduced(6, 4).withTrimmedTop(22);
        search.setBounds(side.removeFromTop(29));
        auto nav = side.removeFromTop(38);
        int w = nav.getWidth()/3;
        for (int index : {3, 0, 2})
            navigation[static_cast<size_t>(index)].setBounds(nav.removeFromLeft(w).reduced(1, 3));
        auto cabTabRow = side.removeFromTop(stage == 2 && !pedalEditor.isVisible() ? 30 : 0);
        const int tabWidth = cabTabRow.getWidth() / 3;
        for (auto& tab : cabTabs)
        {
            tab.setVisible(stage == 2 && !pedalEditor.isVisible());
            tab.setBounds(cabTabRow.removeFromLeft(tabWidth).reduced(1));
        }
        library.setBounds(side);
        layoutLibrary();
        pedalsButton.setBounds({});
        signalBounds = area.removeFromBottom(juce::jlimit(96, 142, getHeight()/6));
        layoutRoute();
        pedalEditor.setBounds(area);
        const bool board = pedalEditor.isVisible();
        const bool more = !board && detail.getToggleState();
        const bool showB = !board && stage == 0 && routing.getToggleState();
        parallel.setVisible(showB);
        namControls.setVisible(showB);
        controlBounds = area.withTop(area.getBottom() - (more ? 142 : 34));
        auto controlsRow = area.removeFromBottom(more ? 108 : 0).reduced(12, 4);
        auto switchesRow = area.removeFromBottom(34).reduced(6, 2);
        const bool showSpeakers = !board && stage == 2;
        auto speakerRow = showSpeakers ? area.removeFromBottom(28).reduced(6, 2) : juce::Rectangle<int>{};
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
            mixPanel.setBounds(area.removeFromRight(juce::jmin(430, area.getWidth() / 2)));
            auto remaining = mixPanel.getLocalBounds().withTrimmedTop(24).reduced(4, 2);
            const int height = remaining.getHeight() / 5;
            for (auto& channel : channels)
            {
                auto strip = remaining.removeFromTop(height).reduced(4, 3);
                strip.removeFromLeft(4);
                auto names = strip.removeFromLeft(88);
                channel.icon.setBounds(names.removeFromLeft(28).withHeight(36));
                channel.title.setBounds(names.removeFromTop(names.getHeight() / 2));
                auto buttons = strip.removeFromRight(82).withSizeKeepingCentre(82, 22);
                for (auto& button : channel.buttons)
                    button.setBounds(buttons.removeFromLeft(27).reduced(1, 0));
                channel.sliders[1].setBounds(strip.removeFromRight(62));
                auto faderArea = strip.reduced(4, 0);
                channel.dbLabel.setBounds(faderArea.removeFromBottom(16));
                channel.sliders[0].setBounds(faderArea);
            }
        }
        const int activeDrivers = driverCount();
        for (size_t s = 0; s < 4; ++s)
        {
            const bool vis = showSpeakers && static_cast<int>(s) < activeDrivers;
            speakerLabels[s].setVisible(vis);
            speakerBoxes[s].setVisible(vis);
            if (vis)
            {
                const int cellW = juce::jmin(176, speakerRow.getWidth() / juce::jmax(1, activeDrivers));
                auto cell = speakerRow.removeFromLeft(cellW).reduced(2, 1);
                speakerLabels[s].setBounds(cell.removeFromLeft(42));
                speakerBoxes[s].setBounds(cell);
            }
        }
        stageBounds = area;
        treadle = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(wahArt.getBounds().toFloat(), area.toFloat().reduced(10));
        if (stage == 2)
        {
            const bool twoMics = driverCount() > 1;
            mixButton.setBounds(switchesRow.removeFromRight(juce::jmin(84, switchesRow.getWidth() / 6)));
            for (auto& button : switches)
                if (button.isVisible())
                    button.setBounds(switchesRow.removeFromRight(juce::jmin(108, switchesRow.getWidth() / 5)));
            const int combos = twoMics ? 3 : 4;
            const int comboW = juce::jmax(80, switchesRow.getWidth() / combos);
            cabChoice.setBounds(switchesRow.removeFromLeft(comboW).reduced(2, 2));
            speakerChoice.setBounds(switchesRow.removeFromLeft(comboW).reduced(2, 2));
            roomChoice.setBounds(switchesRow.removeFromLeft(comboW).reduced(2, 2));
            speakerChoice.setVisible(!pedalEditor.isVisible());
            roomChoice.setVisible(!pedalEditor.isVisible());
            micChoice.setVisible(!twoMics && !pedalEditor.isVisible());
            if (!twoMics)
                micChoice.setBounds(switchesRow.removeFromLeft(comboW).reduced(2, 2));
        }
        else
        {
            model.setBounds(switchesRow.removeFromLeft(160).reduced(0, 3));
            for (auto& button : switches)
                if (button.isVisible())
                    button.setBounds(switchesRow.removeFromRight(115));
        }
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
        int target = -1;
        for (int index : {0, 2})
            if (stageButtons[index].getBounds().contains(details.localPosition)) target = index;
        if (target < 0 || target == source) return;
        auto order = pluginStageOrders[static_cast<size_t>(displayOrder)];
        const auto from = std::find(order.begin(), order.end(), source);
        if (from == order.end()) return;
        std::iter_swap(from, std::find(order.begin(), order.end(), target));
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
        {
            if (browse == 2 && cabTab != 0) layoutLibrary();
            return;
        }
        headIndex = head;
        boxIndex = box;
        micIndex = mic;
        ampArt = studioImage("head", head);
        cabArt = studioImage("box", box);
        micArt = studioImage("mic", driverCount() > 1 ? 0 : mic);
        channels[0].title.setText(juce::StringArray{"D57", "C414", "R121", "T47"}[juce::jlimit(0, 3, mic)], juce::dontSendNotification);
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
                g.drawText(i == 0 ? juce::StringArray{"D 57", "C 414", "R 121", "T 47"}[juce::jlimit(0, 3, micIndex)]
                    : "C 414", tag, juce::Justification::centred);
            }
        }
        if (mics == 2)
        {
            g.setFont(juce::FontOptions(13.0f));
            g.setColour(Theme::textPrimary);
            g.drawText("Dynamic  +  Condenser", juce::Rectangle<int>(stageBounds.getX() + 4, stageBounds.getY() + 2, 166, 22), juce::Justification::centred);
        }
    }

    juce::Point<float> ampSocketCentre(bool rightSide) const
    {
        const auto r = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(ampArt.getBounds().toFloat(), ampFrame());
        const int modelId = juce::jmax(0, headIndex);
        const float halfW = ampWidths[modelId % 6] * 0.5f - 0.44f;
        const float x = rightSide ? halfW : -halfW;
        const float z = modelId == 1 || modelId == 4 || modelId == 6 || modelId == 10 ? 0.39f : -0.39f;
        return r.getCentre() + juce::Point<float>(x, -z)
            * (r.getWidth() / 6.6f);
    }

    void drawAmpSwitches(juce::Graphics& g)
    {
        const bool ampOn = parameters.getRawParameterValue("ampBypass")->load() < 0.5f;
        const bool dynOn = parameters.getRawParameterValue("ampDynamics")->load() >= 0.5f;

        // Left socket: POWER rocker switch (toggles ampBypass)
        {
            const auto c = ampSocketCentre(false);
            auto housing = juce::Rectangle<float>(22.0f, 28.0f).withCentre(c);
            g.setColour(juce::Colour(0xff101114));
            g.fillRoundedRectangle(housing.expanded(2.0f), 3.5f);
            g.setColour(juce::Colour(0xff464952));
            g.drawRoundedRectangle(housing.expanded(2.0f), 3.5f, 1.0f);
            if (ampOn)
            {
                g.setColour(juce::Colour(0xffff3b28).withAlpha(0.32f));
                g.fillEllipse(housing.expanded(7.0f));
            }
            juce::ColourGradient rocker(
                juce::Colour(ampOn ? 0xffe83a28 : 0xff4c2420), housing.getX(), housing.getY(),
                juce::Colour(ampOn ? 0xff9e1a10 : 0xff261412), housing.getX(), housing.getBottom(), false);
            g.setGradientFill(rocker);
            g.fillRoundedRectangle(housing.reduced(1.5f), 2.5f);
            g.setColour(juce::Colours::white.withAlpha(ampOn ? 0.35f : 0.10f));
            g.drawLine(housing.getX() + 3.0f, housing.getY() + 3.0f, housing.getRight() - 3.0f, housing.getY() + 3.0f, 1.2f);
            auto lbl = juce::Rectangle<float>(44.0f, 13.0f).withCentre({ c.x, housing.getBottom() + 9.0f });
            g.setColour(juce::Colour(0xce141517));
            g.fillRoundedRectangle(lbl, 2.5f);
            g.setColour(juce::Colour(ampOn ? 0xffffd28a : 0xff9aa0aa));
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText("POWER", lbl.toNearestInt(), juce::Justification::centred);
        }

        // Right socket: DYN toggle switch (toggles ampDynamics)
        {
            const auto c = ampSocketCentre(true);
            auto housing = juce::Rectangle<float>(20.0f, 20.0f).withCentre(c);
            g.setColour(juce::Colour(0xff14161a));
            g.fillEllipse(housing.expanded(2.0f));
            g.setColour(juce::Colour(dynOn ? 0xffe5ae66 : 0xff5a5e68));
            g.drawEllipse(housing.expanded(2.0f), 1.3f);
            auto led = juce::Rectangle<float>(7.0f, 7.0f).withCentre({ c.x, c.y - 17.0f });
            if (dynOn)
            {
                g.setColour(juce::Colour(0xffe5ae66).withAlpha(0.35f));
                g.fillEllipse(led.expanded(3.0f));
            }
            g.setColour(juce::Colour(dynOn ? 0xffffbe5c : 0xff3b3e46));
            g.fillEllipse(led);
            juce::ColourGradient bat(juce::Colour(0xffd8dde6), c.x - 3.0f, c.y,
                                     juce::Colour(0xff6b707a), c.x + 3.0f, c.y, false);
            g.setGradientFill(bat);
            g.fillRoundedRectangle(c.x - 3.0f, dynOn ? c.y - 10.0f : c.y - 2.0f, 6.0f, 12.0f, 2.5f);
            auto lbl = juce::Rectangle<float>(38.0f, 13.0f).withCentre({ c.x, housing.getBottom() + 12.0f });
            g.setColour(juce::Colour(0xce141517));
            g.fillRoundedRectangle(lbl, 2.5f);
            g.setColour(juce::Colour(dynOn ? 0xffffd28a : 0xff9aa0aa));
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText("DYN", lbl.toNearestInt(), juce::Justification::centred);
        }
    }

    // Project the Blender dial centres using the orthographic camera in studio.py.
    juce::Point<float> dialCentre(int index) const
    {
        const auto r = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(ampArt.getBounds().toFloat(), ampFrame());
        const int modelId = juce::jmax(0, headIndex);
        const float x = (index / float(5 + modelId % 4) - 0.5f) * (ampWidths[modelId % 6] - 1.7f);
        const float z = modelId == 1 || modelId == 4 || modelId == 6 || modelId == 10 ? 0.39f : -0.39f;
        return r.getCentre() + juce::Point<float>(x, -z)
            * (r.getWidth() / 6.6f);
    }

    static const char* dialParameter(int i)
    {
        constexpr const char* ids[] = {"gain","bass","middle","treble","presence","master","inputGain","outputGain","branchMix"};
        return ids[i];
    }

    void drawDials(juce::Graphics& g)
    {
        const auto frame = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(ampArt.getBounds().toFloat(), ampFrame());
        const float scale = frame.getWidth() / ampArt.getWidth();
        const float capRadius = frame.getWidth() * 0.13f / 6.6f;
        for (int i = 0; i < 6 + headIndex % 4; ++i)
        {
            const auto c = dialCentre(i);
            auto* param = parameters.getParameter(dialParameter(i));
            const float angle = (param->getValue() - 0.5f) * 4.7f;
            paintRenderedDial(g, ampArt, (c-frame.getPosition())/scale, c, scale,
                              capRadius, 1.0f, angle);
            const int width = juce::roundToInt(dialCentre(1).getDistanceFrom(dialCentre(0))) - 2;
            const int y = juce::roundToInt(c.y + frame.getWidth()*0.14f/6.6f);
            auto caption = juce::Rectangle<int>(juce::roundToInt(c.x)-width/2, y, width, 15);
            g.setColour(juce::Colour(0xce18191b));
            g.fillRoundedRectangle(caption.toFloat(), 3);
            g.setColour(juce::Colour(i == activeDial || i == hoveredDial ? 0xffffd28a : 0xffffebbd));
            g.setFont(juce::FontOptions(11.f, juce::Font::bold));
            g.drawFittedText(param->getName(16), caption, juce::Justification::centred, 1);

            if (i == activeDial || i == hoveredDial)
            {
                const auto valText = param->getCurrentValueAsText();
                auto pill = juce::Rectangle<float>(48.0f, 18.0f).withCentre({ c.x, c.y - capRadius - 12.0f });
                g.setColour(juce::Colour(0xee121315));
                g.fillRoundedRectangle(pill, 4.0f);
                g.setColour(juce::Colour(0xffe5ae66));
                g.drawRoundedRectangle(pill, 4.0f, 1.0f);
                g.setColour(juce::Colours::white);
                g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
                g.drawText(valText, pill.toNearestInt(), juce::Justification::centred);
            }
        }
    }

    void mouseMove(const juce::MouseEvent& event) override
    {
        if (stage == 0 && !pedalEditor.isVisible())
        {
            int nextHover = -1;
            float best = 18.0f;
            for (int i = 0; i < 6 + headIndex % 4; ++i)
            {
                const float d = dialCentre(i).getDistanceFrom(event.position);
                if (d < best)
                {
                    best = d;
                    nextHover = i;
                }
            }
            if (nextHover != hoveredDial)
            {
                hoveredDial = nextHover;
                repaint(stageBounds);
            }
            const bool onSwitch = ampSocketCentre(false).getDistanceFrom(event.position) < 20.0f
                               || ampSocketCentre(true).getDistanceFrom(event.position) < 20.0f;
            setMouseCursor(hoveredDial >= 0 ? juce::MouseCursor::UpDownResizeCursor
                         : onSwitch ? juce::MouseCursor::PointingHandCursor
                                    : juce::MouseCursor::NormalCursor);
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoveredDial >= 0)
        {
            hoveredDial = -1;
            repaint(stageBounds);
        }
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (stage == 0 && stageBounds.contains(event.getPosition()))
        {
            if (ampSocketCentre(false).getDistanceFrom(event.position) < 20.0f)
            {
                switches[0].triggerClick();
                repaint(stageBounds);
                return;
            }
            if (ampSocketCentre(true).getDistanceFrom(event.position) < 20.0f)
            {
                switches[1].triggerClick();
                repaint(stageBounds);
                return;
            }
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
        else if (&box == &model)
            modelAttachment = std::move(attachment);
        else
        {
            for (size_t s = 0; s < 4; ++s)
                if (&box == &speakerBoxes[s])
                    speakerAttachments[s] = std::move(attachment);
        }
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
        routeWidth = juce::jmin(114, track.getWidth() / (n+2));
        auto slots = track.withSizeKeepingCentre(routeWidth*(n+2), 66);
        auto put = [&](int i) { pedalPath[static_cast<size_t>(i)]->setBounds(slots.removeFromLeft(routeWidth).reduced(1,0)); };
        int i = 0;
        while (i < n && ranks[list[i]] < 20)
            put(list[i++]);
        orderBounds = slots.withWidth(routeWidth*2);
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
            const bool matches = (i < 12 ? 0 : i < 22 ? 2 : 3) == browse && (browse != 2 || cabTab == 0)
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
        for (size_t i = 0; i < cabGear.size(); ++i)
        {
            const bool visible = browse == 2 && cabTab == (i < 4 ? 1 : 2)
                && cabGear[i]->getButtonText().containsIgnoreCase(search.getText().trim());
            cabGear[i]->setVisible(visible);
            if (visible)
            {
                cabGear[i]->setToggleState(i < 4 ? int(i) == micIndex
                    : int(i) - 4 == roomChoice.getSelectedItemIndex(), juce::dontSendNotification);
                cabGear[i]->setBounds((n%2)*(width/2), (n/2)*90, width/2, 90);
                ++n;
            }
        }
        catalog.setSize(width, ((n+1)/2)*90);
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
            if (ok)
                safe->parameters.state.setProperty("uiPresetName", safe->presetName, nullptr);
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
        parameters.state.setProperty("uiStage", static_cast<int>(stage), nullptr);
        refreshNavigation(next);
        library.setVisible(true);
        browse = stage == 1 ? 3 : int(stage);
        search.clear();
        library.setViewPosition(0, 0);
        for (size_t i = 0; i < cabTabs.size(); ++i)
            cabTabs[i].setToggleState(i == cabTab, juce::dontSendNotification);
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
        switches[0].setVisible(false);
        switches[1].setVisible(false);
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
            setColour(juce::TextButton::buttonColourId, juce::Colour(0xff26282e));
            setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffe5ae66));
            setColour(juce::TextButton::textColourOffId, juce::Colour(0xffdfe3eb));
            setColour(juce::TextButton::textColourOnId, juce::Colour(0xff141517));
            setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff17181c));
            setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff383b44));
            setColour(juce::ComboBox::textColourId, juce::Colour(0xffe6e9f0));
            setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff1b1c20));
            setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xffe5ae66));
            setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xff141517));
            setColour(juce::AlertWindow::backgroundColourId, juce::Colour(0xff181a1f));
            setColour(juce::AlertWindow::textColourId, juce::Colour(0xffedf4ee));
            setColour(juce::AlertWindow::outlineColourId, juce::Colour(0xffe5ae66));
            setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff15171b));
            setColour(juce::ListBox::textColourId, juce::Colour(0xffdfe3eb));
            setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffebb66c));
            setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff42454e));
            setColour(juce::Slider::thumbColourId, juce::Colour(0xffe5efe8));
            setColour(juce::Label::textColourId, juce::Colour(0xffedf4ee));
        }

        void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                  const juce::Colour&, bool highlighted, bool down) override
        {
            auto b = button.getLocalBounds().toFloat().reduced(0.75f);
            if (down)
                b = b.translated(0.0f, 0.8f);
            const bool on = button.getToggleState();
            const auto id = button.getComponentID();
            juce::Colour accent(0xffe5ae66);
            if (id == "mixMute") accent = juce::Colour(0xffd94848);
            else if (id == "mixPhase") accent = juce::Colour(0xff4ea8a1);

            const auto topCol = on ? accent.brighter(0.12f)
                              : juce::Colour(highlighted ? 0xff32353d : 0xff272930);
            const auto botCol = on ? accent.darker(0.28f)
                              : juce::Colour(0xff18191d);
            juce::ColourGradient grad(topCol, b.getX(), b.getY(), botCol, b.getX(), b.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(b, 5.0f);

            g.setColour(juce::Colours::white.withAlpha(on ? 0.28f : 0.08f));
            g.drawLine(b.getX() + 4.0f, b.getY() + 1.0f, b.getRight() - 4.0f, b.getY() + 1.0f, 0.9f);

            g.setColour(on ? accent.brighter(0.2f)
                           : juce::Colour(highlighted ? 0xff525662 : 0xff383b44));
            g.drawRoundedRectangle(b, 5.0f, 1.0f);
        }

        void drawComboBox(juce::Graphics& g, int width, int height, bool,
                          int, int, int, int, juce::ComboBox& box) override
        {
            const auto b = juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f);
            juce::ColourGradient grad(juce::Colour(0xff131418), 0.0f, 0.0f,
                                      juce::Colour(0xff1d1f24), 0.0f, static_cast<float>(height), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(b, 4.5f);
            g.setColour(box.hasKeyboardFocus(true) ? juce::Colour(0xffe5ae66) : juce::Colour(0xff383b44));
            g.drawRoundedRectangle(b, 4.5f, 1.0f);

            juce::Path arrow;
            const float cx = static_cast<float>(width - 13);
            const float cy = static_cast<float>(height) * 0.5f;
            arrow.addTriangle(cx - 3.8f, cy - 2.0f, cx + 3.8f, cy - 2.0f, cx, cy + 2.8f);
            g.setColour(juce::Colour(0xffe5ae66));
            g.fillPath(arrow);
        }

        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float pos, float startAngle, float endAngle, juce::Slider& slider) override
        {
            const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.0f);
            const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
            if (radius <= 4.0f)
                return;
            const auto centre = bounds.getCentre();
            const float angle = startAngle + pos * (endAngle - startAngle);

            const float tickOuter = radius - 0.5f;
            const float tickInner = radius - 3.8f;
            for (int i = 0; i <= 10; ++i)
            {
                const float a = startAngle + (static_cast<float>(i) / 10.0f) * (endAngle - startAngle) - juce::MathConstants<float>::halfPi;
                g.setColour(i <= static_cast<int>(pos * 10.0f) ? juce::Colour(0xffebb66c).withAlpha(0.88f) : juce::Colour(0xff4a4d55).withAlpha(0.55f));
                g.drawLine(centre.x + std::cos(a) * tickInner, centre.y + std::sin(a) * tickInner,
                           centre.x + std::cos(a) * tickOuter, centre.y + std::sin(a) * tickOuter, 1.2f);
            }

            const float arcRadius = radius - 5.2f;
            juce::Path bgArc;
            bgArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
            g.setColour(juce::Colour(0xff101114));
            g.strokePath(bgArc, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            if (slider.isEnabled())
            {
                juce::Path valArc;
                valArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
                g.setColour(juce::Colour(0xffebb66c));
                g.strokePath(valArc, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            const float knobRadius = arcRadius - 3.2f;
            if (knobRadius > 3.0f)
            {
                g.setColour(juce::Colours::black.withAlpha(0.60f));
                g.fillEllipse(centre.x - knobRadius + 1.0f, centre.y - knobRadius + 2.0f, knobRadius * 2.0f, knobRadius * 2.0f);

                juce::ColourGradient skirt(juce::Colour(0xff3a3d45), centre.x, centre.y - knobRadius,
                                           juce::Colour(0xff121316), centre.x, centre.y + knobRadius, false);
                g.setGradientFill(skirt);
                g.fillEllipse(centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

                const float capRadius = knobRadius * 0.80f;
                juce::ColourGradient cap(juce::Colour(0xff25272d), centre.x - capRadius * 0.35f, centre.y - capRadius,
                                         juce::Colour(0xff0f1013), centre.x + capRadius * 0.35f, centre.y + capRadius, false);
                g.setGradientFill(cap);
                g.fillEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

                g.setColour(juce::Colours::white.withAlpha(0.14f));
                g.drawEllipse(centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f, 0.9f);
                g.setColour(juce::Colours::white.withAlpha(0.08f));
                g.drawEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f, 0.8f);

                juce::Path pointer;
                pointer.addRoundedRectangle(-1.3f, -capRadius + 1.5f, 2.6f, capRadius * 0.74f, 1.2f);
                pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
                g.setColour(slider.isEnabled() ? juce::Colour(0xfff5d79e) : juce::Colour(0xff6b6e75));
                g.fillPath(pointer);
            }
        }

        void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPos, float, float,
                              juce::Slider::SliderStyle style, juce::Slider& slider) override
        {
            const auto b = juce::Rectangle<int>(x, y, width, height).toFloat();
            if (style == juce::Slider::LinearHorizontal)
            {
                const float cy = b.getCentreY();
                g.setColour(juce::Colour(0xff0f1012));
                g.fillRoundedRectangle(b.getX(), cy - 2.5f, b.getWidth(), 5.0f, 2.5f);
                g.setColour(slider.isEnabled() ? juce::Colour(0xffe5ae66) : juce::Colour(0xff555860));
                g.fillRoundedRectangle(b.getX(), cy - 2.0f, juce::jmax(0.0f, sliderPos - b.getX()), 4.0f, 2.0f);
                g.setColour(juce::Colours::black.withAlpha(0.55f));
                g.fillRoundedRectangle(sliderPos - 4.0f, cy - 6.0f, 8.0f, 14.0f, 2.0f);
                g.setColour(juce::Colour(0xffd7dce4));
                g.fillRoundedRectangle(sliderPos - 4.5f, cy - 7.0f, 9.0f, 14.0f, 2.0f);
            }
            else
            {
                const float cx = b.getCentreX();
                g.setColour(juce::Colour(0xff0f1012));
                g.fillRoundedRectangle(cx - 2.5f, b.getY(), 5.0f, b.getHeight(), 2.5f);
                g.setColour(slider.isEnabled() ? juce::Colour(0xffe5ae66) : juce::Colour(0xff555860));
                g.fillRoundedRectangle(cx - 2.0f, sliderPos, 4.0f, juce::jmax(0.0f, b.getBottom() - sliderPos), 2.0f);
                g.setColour(juce::Colour(0xffd7dce4));
                g.fillRoundedRectangle(cx - 7.0f, sliderPos - 4.0f, 14.0f, 8.0f, 2.0f);
            }
        }

        void drawBubble(juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&, const juce::Rectangle<float>& body) override
        {
            g.setColour(juce::Colour(0xee141517));
            g.fillRoundedRectangle(body, 4.0f);
            g.setColour(juce::Colour(0xffe5ae66));
            g.drawRoundedRectangle(body.reduced(0.5f), 4.0f, 1.0f);
        }
    };

    void refreshNavigation(size_t index)
    {
        for (size_t i = 0; i < navigation.size(); ++i)
            navigation[i].setToggleState(i == index, juce::dontSendNotification);
    }

    StudioLook studioLook;
    std::array<juce::TextButton, 3> cabTabs;
    int cabTab = 0;
    std::array<juce::TextButton, 4> navigation {juce::TextButton{"Amp"}, juce::TextButton{"Wah"},
                                               juce::TextButton{"Cab"}, juce::TextButton{"FX"}};
    juce::Rectangle<int> railBounds, controlBounds, signalBounds, titleBounds;

    struct Channel
    {
        juce::Label title;
        juce::ImageComponent icon;
        juce::Label dbLabel;
        juce::Slider sliders[2];
        juce::TextButton buttons[3];
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levels[2];
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> flags[3];
    };
    struct MixerPanel final : juce::Component
    {
        void paint(juce::Graphics& g) override
        {
            auto area = getLocalBounds();
            g.fillAll(juce::Colour(0xff121417));
            g.setColour(juce::Colour(0xff2d3038));
            g.drawRect(area, 1);
            auto header = area.removeFromTop(24).reduced(6, 0);
            g.setColour(juce::Colour(0xff1a1c20));
            g.fillRect(getLocalBounds().removeFromTop(24));
            g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
            g.setColour(juce::Colour(0xffe5ae66));
            g.drawText("MIC MIX", header.removeFromLeft(88), juce::Justification::centred);
            g.setColour(juce::Colour(0xff9aa3b2));
            g.drawText("PAN", header.removeFromRight(62), juce::Justification::centred);
            g.drawText("FADER (dB)", header, juce::Justification::centred);
            area.reduce(4, 2);
            const int height = area.getHeight() / 5;
            constexpr juce::uint32 colours[] = {0xffe5ae66, 0xff5eb5d6, 0xff7ebc89, 0xff7ebc89, 0xffa68dc4};
            for (auto colour : colours)
            {
                auto row = area.removeFromTop(height).reduced(2, 2).toFloat();
                juce::ColourGradient stripBg(juce::Colour(0xff1f2228), row.getX(), row.getY(),
                                             juce::Colour(0xff17191e), row.getX(), row.getBottom(), false);
                g.setGradientFill(stripBg);
                g.fillRoundedRectangle(row, 4.0f);
                g.setColour(juce::Colour(0xff2c3038));
                g.drawRoundedRectangle(row, 4.0f, 1.0f);
                g.setColour(juce::Colour(colour));
                g.fillRoundedRectangle(row.removeFromLeft(4.0f), 2.0f);
            }
        }
    } mixPanel;
    std::array<Channel, 5> channels;
    juce::ToggleButton mixButton { "Mixer" };
    juce::ComboBox loopMenu;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> loopAttachment;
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
    std::array<std::unique_ptr<GearCardButton>, 8> cabGear;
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
    juce::TextButton save {"Save"}, load {"Open"}, settingsButton {juce::String::fromUTF8("≡")}, updateButton {"Update"}, detail {"Controls"}, routing {"B / NAM"};
    juce::String presetName {"Default"};
    std::unique_ptr<juce::FileChooser> preset;
    juce::TooltipWindow tips {this, 450};
    std::array<std::unique_ptr<GearCardButton>, PluginPedalRack::size> pedalPath;
    int browse = 0;
    juce::ComboBox input, model, cabChoice, micChoice, speakerChoice, roomChoice;
    std::array<juce::ComboBox, 4> speakerBoxes;
    std::array<juce::Label, 4> speakerLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 4> speakerAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cabAttachment, micAttachment;
    juce::Image roomArt = studioImage("room", 0), micArt;
    int headIndex = -1, boxIndex = -1, micIndex = -1;
    juce::Image condenserArt = studioImage("mic", 1);
    int draggingMic = -1;
    std::array<juce::Point<float>, 2> micPoints;
    int activeDial = -1;
    int hoveredDial = -1;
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
