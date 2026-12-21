#include "HomeView.h"
#include "LookAndFeel_McAmp.h"

namespace mcamp
{

HomeView::HomeView(AudioEngine& audioEngineIn,
                   MidiController& midiControllerIn,
                   PresetManager& presetManagerIn,
                   std::function<void(int)> navigateCallback)
    : audioEngine(audioEngineIn),
      midiController(midiControllerIn),
      presetManager(presetManagerIn),
      onNavigate(std::move(navigateCallback))
{
    LocalizationManager::getInstance().addChangeListener(this);
    presetManager.addChangeListener(this);
    midiController.addChangeListener(this);

    titleLabel.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addAndMakeVisible(titleLabel);

    auto setupHeader = [this](juce::Label& lbl)
    {
        lbl.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        lbl.setColour(juce::Label::textColourId, Theme::textSecondary);
        addAndMakeVisible(lbl);
    };

    auto setupValue = [this](juce::Label& lbl, juce::Colour col)
    {
        lbl.setFont(juce::FontOptions(15.0f, juce::Font::bold));
        lbl.setColour(juce::Label::textColourId, col);
        addAndMakeVisible(lbl);
    };

    setupHeader(presetHeaderLabel);
    setupValue(presetValueLabel, Theme::accentOrange);
    presetValueLabel.setText("Clean Studio", juce::dontSendNotification);

    setupHeader(audioStatusHeaderLabel);
    setupValue(audioStatusValueLabel, Theme::textPrimary);

    setupHeader(midiStatusHeaderLabel);
    setupValue(midiStatusValueLabel, Theme::textSecondary);

    setupHeader(cpuHeaderLabel);
    setupValue(cpuValueLabel, Theme::meterGreen);
    cpuValueLabel.setText("0.0 %", juce::dontSendNotification);

    addAndMakeVisible(inputMeter);
    addAndMakeVisible(outputMeter);

    auto setupKnob = [this](juce::Label& lbl, juce::Slider& sld, double min, double max, double val, const juce::String& suffix)
    {
        lbl.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        lbl.setColour(juce::Label::textColourId, Theme::textSecondary);
        lbl.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(lbl);

        sld.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        sld.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 20);
        sld.setRange(min, max, 0.1);
        sld.setValue(val, juce::dontSendNotification);
        sld.setTextValueSuffix(suffix);
        addAndMakeVisible(sld);
    };

    setupKnob(inputGainLabel, inputGainSlider, -24.0, 24.0, 0.0, " dB");
    inputGainSlider.onValueChange = [this] { audioEngine.setInputGainDb(static_cast<float>(inputGainSlider.getValue())); };

    setupKnob(outputGainLabel, outputGainSlider, -24.0, 24.0, 0.0, " dB");
    outputGainSlider.onValueChange = [this] { audioEngine.setOutputGainDb(static_cast<float>(outputGainSlider.getValue())); };

    setupKnob(masterLabel, masterSlider, 0.0, 100.0, 75.0, " %");
    masterSlider.onValueChange = [this] { audioEngine.setMasterVolume(static_cast<float>(masterSlider.getValue() / 100.0)); };

    setupHeader(signalChainHeaderLabel);
    setupValue(signalChainFlowLabel, Theme::textPrimary);
    signalChainFlowLabel.setText("INPUT  ->  EFFECTS  ->  AMPLIFIER  ->  CABINET  ->  OUTPUT", juce::dontSendNotification);

    audioSetupButton.onClick = [this] { if (onNavigate) onNavigate(5); };
    ampShortcutButton.onClick = [this] { if (onNavigate) onNavigate(1); };
    fxShortcutButton.onClick = [this] { if (onNavigate) onNavigate(2); };

    addAndMakeVisible(audioSetupButton);
    addAndMakeVisible(ampShortcutButton);
    addAndMakeVisible(fxShortcutButton);

    setupHeader(quickPresetLabel);
    quickPresetCombo.onChange = [this]
    {
        if (updatingPresets) return;
        const int idx = quickPresetCombo.getSelectedId() - 1;
        if (idx >= 0)
        {
            juce::String err;
            presetManager.loadPresetByIndex(idx, err);
            syncFromEngine();
        }
    };
    addAndMakeVisible(quickPresetCombo);

    updateTexts();
    refreshPresets();
    startTimerHz(30);
}

HomeView::~HomeView()
{
    stopTimer();
    midiController.removeChangeListener(this);
    presetManager.removeChangeListener(this);
    LocalizationManager::getInstance().removeChangeListener(this);
}

void HomeView::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &LocalizationManager::getInstance())
        updateTexts();
    else if (source == &presetManager)
        refreshPresets();
}

void HomeView::refreshPresets()
{
    updatingPresets = true;
    quickPresetCombo.clear(juce::dontSendNotification);
    auto all = presetManager.getAllPresets();
    int sel = 0;
    for (int i = 0; i < static_cast<int>(all.size()); ++i)
    {
        quickPresetCombo.addItem(all[static_cast<size_t>(i)].name, i + 1);
        if (all[static_cast<size_t>(i)].name == presetManager.getCurrentPresetName())
            sel = i + 1;
    }
    if (sel > 0)
        quickPresetCombo.setSelectedId(sel, juce::dontSendNotification);
    presetValueLabel.setText(presetManager.getCurrentPresetName(), juce::dontSendNotification);
    updatingPresets = false;
}

void HomeView::syncFromEngine()
{
    inputGainSlider.setValue(audioEngine.getInputGainDb(), juce::dontSendNotification);
    outputGainSlider.setValue(audioEngine.getOutputGainDb(), juce::dontSendNotification);
    masterSlider.setValue(audioEngine.getMasterVolume() * 100.0, juce::dontSendNotification);
    refreshPresets();
}

void HomeView::updateTexts()
{
    titleLabel.setText(tr("home.title"), juce::dontSendNotification);
    presetHeaderLabel.setText(tr("home.current_preset"), juce::dontSendNotification);
    audioStatusHeaderLabel.setText(tr("home.audio_status"), juce::dontSendNotification);
    midiStatusHeaderLabel.setText(tr("home.midi_status"), juce::dontSendNotification);
    midiStatusValueLabel.setText(tr("common.disconnected"), juce::dontSendNotification);
    cpuHeaderLabel.setText(tr("home.cpu_usage"), juce::dontSendNotification);

    inputMeter.setTitle(tr("home.input_meter"));
    outputMeter.setTitle(tr("home.output_meter"));

    inputGainLabel.setText(tr("home.input_gain"), juce::dontSendNotification);
    outputGainLabel.setText(tr("home.output_gain"), juce::dontSendNotification);
    masterLabel.setText(tr("home.master_volume"), juce::dontSendNotification);
    signalChainHeaderLabel.setText(tr("home.signal_chain"), juce::dontSendNotification);

    audioSetupButton.setButtonText(tr("home.audio_shortcut"));
    ampShortcutButton.setButtonText(tr("nav.amplifier"));
    fxShortcutButton.setButtonText(tr("nav.effects"));
    quickPresetLabel.setText(tr("home.quick_presets"), juce::dontSendNotification);
    repaint();
}

void HomeView::timerCallback()
{
    inputMeter.setLevels(audioEngine.getInputLevelL(), audioEngine.getInputLevelR(), audioEngine.isInputClipping());
    outputMeter.setLevels(audioEngine.getOutputLevelL(), audioEngine.getOutputLevelR(), audioEngine.isOutputClipping());

    if (midiController.isDeviceOpen())
    {
        midiStatusValueLabel.setText(midiController.getCurrentDeviceName(), juce::dontSendNotification);
        midiStatusValueLabel.setColour(juce::Label::textColourId,
                                       midiController.wasRecentlyActive() ? Theme::accentOrange : Theme::meterGreen);
    }
    else
    {
        midiStatusValueLabel.setText(tr("common.disconnected"), juce::dontSendNotification);
        midiStatusValueLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    }

    const double cpu = audioEngine.getCpuUsagePercent();
    cpuValueLabel.setText(juce::String(cpu, 1) + " %", juce::dontSendNotification);
    cpuValueLabel.setColour(juce::Label::textColourId,
                            cpu > 75.0 ? Theme::meterRed : (cpu > 45.0 ? Theme::meterYellow : Theme::meterGreen));

    if (audioEngine.isDeviceRunning())
    {
        auto statusText = audioEngine.getCurrentDriverTypeName() + ": " + audioEngine.getCurrentDeviceName()
                        + " (" + juce::String(static_cast<int>(audioEngine.getCurrentSampleRate())) + " Hz / "
                        + juce::String(audioEngine.getCurrentBufferSize()) + ")";
        audioStatusValueLabel.setText(statusText, juce::dontSendNotification);
        audioStatusValueLabel.setColour(juce::Label::textColourId, Theme::meterGreen);
    }
    else
    {
        audioStatusValueLabel.setText(tr("common.disconnected"), juce::dontSendNotification);
        audioStatusValueLabel.setColour(juce::Label::textColourId, Theme::meterRed);
    }
}

void HomeView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(42);

    auto topRow = area.removeFromTop(104);
    auto cardW = (topRow.getWidth() - 36) / 4;

    for (int i = 0; i < 4; ++i)
    {
        auto card = topRow.removeFromLeft(cardW).toFloat();
        g.setColour(Theme::bgPanel);
        g.fillRoundedRectangle(card, 10.0f);
        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(card, 10.0f, 1.0f);
        topRow.removeFromLeft(12);
    }

    area.removeFromTop(14);
    auto midRow = area.removeFromTop(90);
    auto meterW = (midRow.getWidth() - 12) / 2;
    for (int i = 0; i < 2; ++i)
    {
        auto mCard = midRow.removeFromLeft(meterW).toFloat();
        g.setColour(Theme::bgPanel);
        g.fillRoundedRectangle(mCard, 10.0f);
        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(mCard, 10.0f, 1.0f);
        midRow.removeFromLeft(12);
    }

    area.removeFromTop(14);
    auto lower = area.toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(lower, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(lower, 10.0f, 1.0f);
}

void HomeView::resized()
{
    auto area = getLocalBounds().reduced(20);
    titleLabel.setBounds(area.removeFromTop(34));
    area.removeFromTop(8);

    auto topRow = area.removeFromTop(104);
    auto cardW = (topRow.getWidth() - 36) / 4;

    auto placeCard = [](juce::Rectangle<int> card, juce::Label& header, juce::Label& val)
    {
        auto inner = card.reduced(14);
        header.setBounds(inner.removeFromTop(20));
        inner.removeFromTop(6);
        val.setBounds(inner.removeFromTop(44));
    };

    auto c1 = topRow.removeFromLeft(cardW); topRow.removeFromLeft(12);
    auto c2 = topRow.removeFromLeft(cardW); topRow.removeFromLeft(12);
    auto c3 = topRow.removeFromLeft(cardW); topRow.removeFromLeft(12);
    auto c4 = topRow.removeFromLeft(cardW);

    placeCard(c1, presetHeaderLabel, presetValueLabel);
    placeCard(c2, audioStatusHeaderLabel, audioStatusValueLabel);
    placeCard(c3, midiStatusHeaderLabel, midiStatusValueLabel);
    placeCard(c4, cpuHeaderLabel, cpuValueLabel);

    area.removeFromTop(14);
    auto midRow = area.removeFromTop(90);
    auto meterW = (midRow.getWidth() - 12) / 2;
    inputMeter.setBounds(midRow.removeFromLeft(meterW).reduced(14, 12));
    midRow.removeFromLeft(12);
    outputMeter.setBounds(midRow.reduced(14, 12));

    area.removeFromTop(14);
    auto lower = area.reduced(18);

    auto knobsArea = lower.removeFromRight(420);
    const int knobW = 132;
    auto k1 = knobsArea.removeFromLeft(knobW); knobsArea.removeFromLeft(12);
    auto k2 = knobsArea.removeFromLeft(knobW); knobsArea.removeFromLeft(12);
    auto k3 = knobsArea.removeFromLeft(knobW);

    inputGainLabel.setBounds(k1.removeFromTop(22));
    inputGainSlider.setBounds(k1.removeFromTop(135));
    outputGainLabel.setBounds(k2.removeFromTop(22));
    outputGainSlider.setBounds(k2.removeFromTop(135));
    masterLabel.setBounds(k3.removeFromTop(22));
    masterSlider.setBounds(k3.removeFromTop(135));

    signalChainHeaderLabel.setBounds(lower.removeFromTop(22));
    signalChainFlowLabel.setBounds(lower.removeFromTop(34));
    lower.removeFromTop(16);

    auto btnRow = lower.removeFromTop(38);
    audioSetupButton.setBounds(btnRow.removeFromLeft(155));
    btnRow.removeFromLeft(10);
    ampShortcutButton.setBounds(btnRow.removeFromLeft(135));
    btnRow.removeFromLeft(10);
    fxShortcutButton.setBounds(btnRow.removeFromLeft(135));

    lower.removeFromTop(18);
    quickPresetLabel.setBounds(lower.removeFromTop(20));
    lower.removeFromTop(4);
    quickPresetCombo.setBounds(lower.removeFromTop(32).removeFromLeft(280));
}

} // namespace mcamp
