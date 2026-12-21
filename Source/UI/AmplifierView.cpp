#include "AmplifierView.h"
#include "LookAndFeel_McAmp.h"

namespace mcamp
{

AmplifierView::AmplifierView(AudioEngine& audioEngineIn, PresetManager& presetManagerIn)
    : audioEngine(audioEngineIn),
      presetManager(presetManagerIn)
{
    LocalizationManager::getInstance().addChangeListener(this);
    presetManager.addChangeListener(this);

    presetCombo.onChange = [this]
    {
        if (updatingUi) return;
        const int idx = presetCombo.getSelectedId() - 1;
        if (idx >= 0)
        {
            juce::String err;
            presetManager.loadPresetByIndex(idx, err);
            refreshFromEngine();
        }
    };
    addAndMakeVisible(presetCombo);

    stageAmpBtn.onClick = [this] { setStageMode(StageMode::AmpHead); };
    stagePedalBtn.onClick = [this] { setStageMode(StageMode::Pedalboard); };
    stageCabBtn.onClick = [this] { setStageMode(StageMode::CabinetMixer); };
    addAndMakeVisible(stageAmpBtn);
    addAndMakeVisible(stagePedalBtn);
    addAndMakeVisible(stageCabBtn);

    liveReadoutLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    liveReadoutLabel.setColour(juce::Label::textColourId, Theme::accentOrange);
    liveReadoutLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(liveReadoutLabel);

    // Stage 1: Amp Head
    ampBypassBtn.setClickingTogglesState(true);
    ampBypassBtn.onClick = [this]
    {
        audioEngine.getAmplifier().setBypassed(ampBypassBtn.getToggleState());
        repaint();
    };
    addAndMakeVisible(ampBypassBtn);

    for (int i = 0; i < 6; ++i)
    {
        auto& k = ampKnobs[static_cast<size_t>(i)];
        k.label.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        k.label.setColour(juce::Label::textColourId, juce::Colour(0xFF1A140B));
        k.label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(k.label);

        k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 18);
        k.slider.setRange(0.0, 10.0, 0.1);
        k.slider.onValueChange = [this, i]
        {
            if (updatingUi) return;
            const float val = static_cast<float>(ampKnobs[static_cast<size_t>(i)].slider.getValue());
            auto& amp = audioEngine.getAmplifier();
            switch (i)
            {
                case 0: amp.setGain(val); break;
                case 1: amp.setBass(val); break;
                case 2: amp.setMiddle(val); break;
                case 3: amp.setTreble(val); break;
                case 4: amp.setPresence(val); break;
                case 5: amp.setMaster(val); break;
                default: break;
            }
            liveReadoutLabel.setText(ampKnobs[static_cast<size_t>(i)].label.getText() + ": " + juce::String(val, 1),
                                     juce::dontSendNotification);
        };
        addAndMakeVisible(k.slider);
    }

    // Stage 2: Pedalboard
    pedalboardViewport.setViewedComponent(&pedalboardContainer, false);
    pedalboardViewport.setScrollBarsShown(false, true);
    addChildComponent(pedalboardViewport);

    emptyPedalboardLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    emptyPedalboardLabel.setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(0.7f));
    emptyPedalboardLabel.setJustificationType(juce::Justification::centred);
    addChildComponent(emptyPedalboardLabel);

    // Stage 3: Cabinet & Mixer
    cabBypassBtn.setClickingTogglesState(true);
    cabBypassBtn.onClick = [this]
    {
        audioEngine.getCabinet().setBypassed(cabBypassBtn.getToggleState());
        repaint();
    };
    addChildComponent(cabBypassBtn);

    loadIrBtn.onClick = [this]
    {
        irChooser = std::make_unique<juce::FileChooser>(tr("cab.load_ir"), juce::File(), "*.wav");
        irChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [this](const juce::FileChooser& fc)
                               {
                                   auto f = fc.getResult();
                                   if (f.existsAsFile())
                                   {
                                       juce::String err;
                                       if (!audioEngine.getCabinet().loadImpulseResponse(f, err))
                                           cabStatusLabel.setText(err, juce::dontSendNotification);
                                       else
                                           refreshFromEngine();
                                   }
                               });
    };
    addChildComponent(loadIrBtn);

    cabStatusLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    cabStatusLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addChildComponent(cabStatusLabel);

    auto setupMixKnob = [this](KnobUnit& k, double min, double max, double val, const juce::String& suffix)
    {
        k.label.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        k.label.setColour(juce::Label::textColourId, Theme::textSecondary);
        k.label.setJustificationType(juce::Justification::centred);
        addChildComponent(k.label);

        k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 20);
        k.slider.setRange(min, max, 0.5);
        k.slider.setValue(val, juce::dontSendNotification);
        k.slider.setTextValueSuffix(suffix);
        addChildComponent(k.slider);
    };

    setupMixKnob(cabLevelKnob, 0.0, 150.0, 100.0, " %");
    cabLevelKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.getCabinet().setLevel(static_cast<float>(cabLevelKnob.slider.getValue() / 100.0));
    };

    setupMixKnob(inputGainKnob, -24.0, 24.0, 0.0, " dB");
    inputGainKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.setInputGainDb(static_cast<float>(inputGainKnob.slider.getValue()));
    };

    setupMixKnob(outputGainKnob, -24.0, 24.0, 0.0, " dB");
    outputGainKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.setOutputGainDb(static_cast<float>(outputGainKnob.slider.getValue()));
    };

    setupMixKnob(masterVolKnob, 0.0, 100.0, 75.0, " %");
    masterVolKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.setMasterVolume(static_cast<float>(masterVolKnob.slider.getValue() / 100.0));
    };

    // Signal Flow Amp & Cab nodes
    flowAmpBtn.onClick = [this] { setStageMode(StageMode::AmpHead); setGearTab(GearTab::Amps); };
    flowCabBtn.onClick = [this] { setStageMode(StageMode::CabinetMixer); setGearTab(GearTab::Cabs); };
    addAndMakeVisible(flowAmpBtn);
    addAndMakeVisible(flowCabBtn);

    // Right Gear Browser
    gearSearchEditor.onTextChange = [this] { rebuildGearBrowser(); };
    addAndMakeVisible(gearSearchEditor);

    tabAmpsBtn.onClick = [this] { setGearTab(GearTab::Amps); };
    tabPedalsBtn.onClick = [this] { setGearTab(GearTab::Pedals); };
    tabCabsBtn.onClick = [this] { setGearTab(GearTab::Cabs); };
    addAndMakeVisible(tabAmpsBtn);
    addAndMakeVisible(tabPedalsBtn);
    addAndMakeVisible(tabCabsBtn);

    gearViewport.setViewedComponent(&gearGridContainer, false);
    gearViewport.setScrollBarsShown(true, false);
    addAndMakeVisible(gearViewport);

    updateTexts();
    setStageMode(StageMode::AmpHead);
    setGearTab(GearTab::Amps);
    refreshFromEngine();
}

AmplifierView::~AmplifierView()
{
    presetManager.removeChangeListener(this);
    LocalizationManager::getInstance().removeChangeListener(this);
}

void AmplifierView::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &LocalizationManager::getInstance())
        updateTexts();
    else if (source == &presetManager)
        refreshFromEngine();
}

void AmplifierView::setStageMode(StageMode mode)
{
    stageMode = mode;
    stageAmpBtn.setToggleState(mode == StageMode::AmpHead, juce::dontSendNotification);
    stagePedalBtn.setToggleState(mode == StageMode::Pedalboard, juce::dontSendNotification);
    stageCabBtn.setToggleState(mode == StageMode::CabinetMixer, juce::dontSendNotification);

    const bool isAmp = (mode == StageMode::AmpHead);
    const bool isPed = (mode == StageMode::Pedalboard);
    const bool isCab = (mode == StageMode::CabinetMixer);

    ampBypassBtn.setVisible(isAmp);
    for (auto& k : ampKnobs)
    {
        k.label.setVisible(isAmp);
        k.slider.setVisible(isAmp);
    }

    pedalboardViewport.setVisible(isPed);
    emptyPedalboardLabel.setVisible(isPed && audioEngine.getEffectsChain().getNumEffects() == 0);

    cabBypassBtn.setVisible(isCab);
    loadIrBtn.setVisible(isCab);
    cabStatusLabel.setVisible(isCab);
    cabLevelKnob.label.setVisible(isCab);
    cabLevelKnob.slider.setVisible(isCab);
    inputGainKnob.label.setVisible(isCab);
    inputGainKnob.slider.setVisible(isCab);
    outputGainKnob.label.setVisible(isCab);
    outputGainKnob.slider.setVisible(isCab);
    masterVolKnob.label.setVisible(isCab);
    masterVolKnob.slider.setVisible(isCab);

    resized();
    repaint();
}

void AmplifierView::setGearTab(GearTab tab)
{
    gearTab = tab;
    tabAmpsBtn.setToggleState(tab == GearTab::Amps, juce::dontSendNotification);
    tabPedalsBtn.setToggleState(tab == GearTab::Pedals, juce::dontSendNotification);
    tabCabsBtn.setToggleState(tab == GearTab::Cabs, juce::dontSendNotification);
    rebuildGearBrowser();
}

void AmplifierView::updateTexts()
{
    stageAmpBtn.setButtonText(tr("studio.stage_amp"));
    stagePedalBtn.setButtonText(tr("studio.stage_pedals"));
    stageCabBtn.setButtonText(tr("studio.stage_cab"));

    ampBypassBtn.setButtonText(tr("common.bypass"));
    ampKnobs[0].label.setText(tr("amp.gain"), juce::dontSendNotification);
    ampKnobs[1].label.setText(tr("amp.bass"), juce::dontSendNotification);
    ampKnobs[2].label.setText(tr("amp.middle"), juce::dontSendNotification);
    ampKnobs[3].label.setText(tr("amp.treble"), juce::dontSendNotification);
    ampKnobs[4].label.setText(tr("amp.presence"), juce::dontSendNotification);
    ampKnobs[5].label.setText(tr("amp.master"), juce::dontSendNotification);

    emptyPedalboardLabel.setText(tr("fx.empty_chain"), juce::dontSendNotification);

    cabBypassBtn.setButtonText(tr("common.bypass"));
    loadIrBtn.setButtonText(tr("cab.load_ir"));
    cabLevelKnob.label.setText(tr("cab.level"), juce::dontSendNotification);
    inputGainKnob.label.setText(tr("home.input_gain"), juce::dontSendNotification);
    outputGainKnob.label.setText(tr("home.output_gain"), juce::dontSendNotification);
    masterVolKnob.label.setText(tr("home.master_volume"), juce::dontSendNotification);

    gearSearchEditor.setTextToShowWhenEmpty(tr("common.search"), Theme::textMuted);
    tabAmpsBtn.setButtonText(tr("studio.tab_amps"));
    tabPedalsBtn.setButtonText(tr("studio.tab_pedals"));
    tabCabsBtn.setButtonText(tr("studio.tab_cabs"));

    rebuildGearBrowser();
    refreshFromEngine();
}

void AmplifierView::rebuildGearBrowser()
{
    gearCards.clear();
    const auto q = gearSearchEditor.getText().trim().toLowerCase();

    auto addCard = [this](const juce::String& label, bool active, std::function<void()> onClick)
    {
        auto btn = std::make_unique<juce::TextButton>(label);
        btn->setToggleState(active, juce::dontSendNotification);
        btn->onClick = std::move(onClick);
        gearGridContainer.addAndMakeVisible(*btn);
        gearCards.push_back(std::move(btn));
    };

    if (gearTab == GearTab::Amps)
    {
        const char* keys[8] = {
            "amp.model.clean", "amp.model.twin_jazz", "amp.model.crunch", "amp.model.blues_tweed",
            "amp.model.classic_rock", "amp.model.british_80s", "amp.model.high_gain", "amp.model.modern_metal"
        };
        const int cur = static_cast<int>(audioEngine.getAmplifier().getModel());
        for (int i = 0; i < 8; ++i)
        {
            const auto title = tr(keys[i]);
            if (q.isEmpty() || title.toLowerCase().contains(q))
            {
                addCard(title, i == cur, [this, i]
                {
                    audioEngine.getAmplifier().setModel(static_cast<AmpModel>(i));
                    setStageMode(StageMode::AmpHead);
                    refreshFromEngine();
                });
            }
        }
    }
    else if (gearTab == GearTab::Pedals)
    {
        for (int i = 0; i <= static_cast<int>(EffectType::Wah); ++i)
        {
            const auto title = tr(getEffectNameKey(static_cast<EffectType>(i)));
            if (q.isEmpty() || title.toLowerCase().contains(q))
            {
                addCard("+ " + title, false, [this, i]
                {
                    selectedChainIndex = audioEngine.getEffectsChain().addEffect(static_cast<EffectType>(i));
                    setStageMode(StageMode::Pedalboard);
                    rebuildPedalboard();
                    rebuildSignalFlow();
                });
            }
        }
    }
    else
    {
        const char* cabKeys[6] = {
            "cab.builtin_1x12", "cab.builtin_1x12_tweed", "cab.builtin_2x12",
            "cab.builtin_2x12_boutique", "cab.builtin_4x12_classic", "cab.builtin_4x12_modern"
        };
        const int cur = static_cast<int>(audioEngine.getCabinet().getSelectedCabinet());
        for (int i = 0; i < 6; ++i)
        {
            const auto title = tr(cabKeys[i]);
            if (q.isEmpty() || title.toLowerCase().contains(q))
            {
                addCard(title, i == cur, [this, i]
                {
                    audioEngine.getCabinet().selectBuiltinCabinet(static_cast<BuiltinCabinet>(i));
                    setStageMode(StageMode::CabinetMixer);
                    refreshFromEngine();
                });
            }
        }
    }

    const int w = juce::jmax(220, gearViewport.getWidth() - 14);
    const int cardW = (w - 14) / 2;
    const int cardH = 44;
    const int rows = (static_cast<int>(gearCards.size()) + 1) / 2;
    gearGridContainer.setSize(w, juce::jmax(200, rows * (cardH + 8) + 8));

    for (size_t i = 0; i < gearCards.size(); ++i)
    {
        const int r = static_cast<int>(i / 2);
        const int c = static_cast<int>(i % 2);
        gearCards[i]->setBounds(4 + c * (cardW + 6), 4 + r * (cardH + 8), cardW, cardH);
    }
}

void AmplifierView::rebuildPedalboard()
{
    pedalComponents.clear();
    auto& chain = audioEngine.getEffectsChain();
    const int n = chain.getNumEffects();
    emptyPedalboardLabel.setVisible(stageMode == StageMode::Pedalboard && n == 0);

    for (int i = 0; i < n; ++i)
    {
        auto* fx = chain.getEffect(i);
        auto pedal = std::make_unique<StompboxPedalComponent>(
            *fx, i, n, (i == selectedChainIndex),
            [this]
            {
                rebuildPedalboard();
                rebuildSignalFlow();
            },
            [this](int idx)
            {
                selectedChainIndex = idx;
                rebuildPedalboard();
                rebuildSignalFlow();
            },
            [this](int from, int to)
            {
                if (audioEngine.getEffectsChain().moveEffect(from, to))
                {
                    selectedChainIndex = to;
                    rebuildPedalboard();
                    rebuildSignalFlow();
                }
            },
            [this](int idx)
            {
                audioEngine.getEffectsChain().removeEffect(idx);
                selectedChainIndex = juce::jmin(selectedChainIndex, audioEngine.getEffectsChain().getNumEffects() - 1);
                rebuildPedalboard();
                rebuildSignalFlow();
            });
        pedalboardContainer.addAndMakeVisible(*pedal);
        pedalComponents.push_back(std::move(pedal));
    }

    const int pedalW = 148;
    const int gap = 12;
    const int viewH = juce::jmax(220, pedalboardViewport.getHeight() - 12);
    const int totalW = juce::jmax(pedalboardViewport.getWidth(), n * (pedalW + gap) + gap);
    pedalboardContainer.setSize(totalW, viewH);

    int x = gap;
    for (auto& p : pedalComponents)
    {
        p->setBounds(x, 6, pedalW, viewH - 12);
        x += pedalW + gap;
    }
}

void AmplifierView::rebuildSignalFlow()
{
    flowPedalButtons.clear();
    auto& chain = audioEngine.getEffectsChain();
    const int n = chain.getNumEffects();

    for (int i = 0; i < n; ++i)
    {
        auto* fx = chain.getEffect(i);
        auto btn = std::make_unique<juce::TextButton>(tr(fx->getNameKey()));
        btn->setToggleState(!fx->isBypassed(), juce::dontSendNotification);
        btn->onClick = [this, i]
        {
            selectedChainIndex = i;
            setStageMode(StageMode::Pedalboard);
            setGearTab(GearTab::Pedals);
            rebuildPedalboard();
        };
        addAndMakeVisible(*btn);
        flowPedalButtons.push_back(std::move(btn));
    }

    const char* ampKeys[8] = {
        "amp.model.clean", "amp.model.twin_jazz", "amp.model.crunch", "amp.model.blues_tweed",
        "amp.model.classic_rock", "amp.model.british_80s", "amp.model.high_gain", "amp.model.modern_metal"
    };
    const int ampIdx = juce::jlimit(0, 7, static_cast<int>(audioEngine.getAmplifier().getModel()));
    flowAmpBtn.setButtonText(tr(ampKeys[ampIdx]));
    flowAmpBtn.setToggleState(!audioEngine.getAmplifier().isBypassed(), juce::dontSendNotification);

    const char* cabKeys[6] = {
        "cab.builtin_1x12", "cab.builtin_1x12_tweed", "cab.builtin_2x12",
        "cab.builtin_2x12_boutique", "cab.builtin_4x12_classic", "cab.builtin_4x12_modern"
    };
    const auto cabType = audioEngine.getCabinet().getSelectedCabinet();
    flowCabBtn.setButtonText(cabType == BuiltinCabinet::CustomIR
                                 ? audioEngine.getCabinet().getCustomIrFile().getFileNameWithoutExtension()
                                 : tr(cabKeys[juce::jlimit(0, 5, static_cast<int>(cabType))]));
    flowCabBtn.setToggleState(!audioEngine.getCabinet().isBypassed(), juce::dontSendNotification);

    resized();
    repaint();
}

void AmplifierView::refreshFromEngine()
{
    updatingUi = true;

    presetCombo.clear(juce::dontSendNotification);
    auto all = presetManager.getAllPresets();
    int sel = 0;
    for (int i = 0; i < static_cast<int>(all.size()); ++i)
    {
        presetCombo.addItem(all[static_cast<size_t>(i)].name, i + 1);
        if (all[static_cast<size_t>(i)].name == presetManager.getCurrentPresetName())
            sel = i + 1;
    }
    if (sel > 0) presetCombo.setSelectedId(sel, juce::dontSendNotification);

    const auto& amp = audioEngine.getAmplifier();
    ampBypassBtn.setToggleState(amp.isBypassed(), juce::dontSendNotification);
    ampKnobs[0].slider.setValue(amp.getGain(), juce::dontSendNotification);
    ampKnobs[1].slider.setValue(amp.getBass(), juce::dontSendNotification);
    ampKnobs[2].slider.setValue(amp.getMiddle(), juce::dontSendNotification);
    ampKnobs[3].slider.setValue(amp.getTreble(), juce::dontSendNotification);
    ampKnobs[4].slider.setValue(amp.getPresence(), juce::dontSendNotification);
    ampKnobs[5].slider.setValue(amp.getMaster(), juce::dontSendNotification);

    const auto& cab = audioEngine.getCabinet();
    cabBypassBtn.setToggleState(cab.isBypassed(), juce::dontSendNotification);
    cabLevelKnob.slider.setValue(cab.getLevel() * 100.0, juce::dontSendNotification);
    inputGainKnob.slider.setValue(audioEngine.getInputGainDb(), juce::dontSendNotification);
    outputGainKnob.slider.setValue(audioEngine.getOutputGainDb(), juce::dontSendNotification);
    masterVolKnob.slider.setValue(audioEngine.getMasterVolume() * 100.0, juce::dontSendNotification);

    const char* cabKeys[6] = {
        "cab.builtin_1x12", "cab.builtin_1x12_tweed", "cab.builtin_2x12",
        "cab.builtin_2x12_boutique", "cab.builtin_4x12_classic", "cab.builtin_4x12_modern"
    };
    cabStatusLabel.setText(cab.getSelectedCabinet() == BuiltinCabinet::CustomIR
                               ? tr("cab.custom_ir", cab.getCustomIrFile().getFileName())
                               : tr(cabKeys[juce::jlimit(0, 5, static_cast<int>(cab.getSelectedCabinet()))]),
                           juce::dontSendNotification);

    updatingUi = false;
    rebuildGearBrowser();
    rebuildPedalboard();
    rebuildSignalFlow();
}

void AmplifierView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(10);

    // Right Gear Browser Panel
    auto rightBrowser = area.removeFromRight(268).toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(rightBrowser, 8.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(rightBrowser, 8.0f, 1.0f);

    area.removeFromRight(10);
    area.removeFromTop(38); // top studio strip

    // Bottom Signal Flow Box
    auto flowBox = area.removeFromBottom(128).toFloat();
    area.removeFromBottom(8);

    // Upper Stage Box
    auto stageBox = area.toFloat();
    g.setColour(juce::Colour(0xFF0C0E12));
    g.fillRoundedRectangle(stageBox, 10.0f);

    if (stageMode == StageMode::AmpHead)
    {
        auto head = stageBox.reduced(16.0f, 14.0f);
        // Leather/Tolex outer cabinet
        g.setColour(juce::Colour(0xFF16181D));
        g.fillRoundedRectangle(head, 12.0f);
        g.setColour(Theme::borderStrong);
        g.drawRoundedRectangle(head, 12.0f, 2.0f);

        // Grille Cloth
        auto grille = head.reduced(14.0f, 12.0f).withTrimmedBottom(head.getHeight() * 0.42f);
        g.setColour(juce::Colour(0xFF101216));
        g.fillRoundedRectangle(grille, 6.0f);
        g.setColour(juce::Colours::white.withAlpha(0.04f));
        for (float y = grille.getY() + 4.0f; y < grille.getBottom(); y += 4.0f)
            g.drawHorizontalLine(static_cast<int>(y), grille.getX() + 4.0f, grille.getRight() - 4.0f);

        // Big Center MC AMP Script Emblem
        const char* ampKeys[8] = {
            "amp.model.clean", "amp.model.twin_jazz", "amp.model.crunch", "amp.model.blues_tweed",
            "amp.model.classic_rock", "amp.model.british_80s", "amp.model.high_gain", "amp.model.modern_metal"
        };
        const int ampIdx = juce::jlimit(0, 7, static_cast<int>(audioEngine.getAmplifier().getModel()));
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.setFont(juce::FontOptions(28.0f, juce::Font::bold));
        g.drawText("MC AMP  -  " + tr(ampKeys[ampIdx]).toUpperCase(), grille, juce::Justification::centred, false);

        // Brushed Gold/Brass Control Faceplate
        auto plate = head.reduced(14.0f, 12.0f).withTrimmedTop(grille.getHeight() + 8.0f);
        juce::ColourGradient goldGrad(juce::Colour(0xFFD4AF63), plate.getX(), plate.getY(),
                                      juce::Colour(0xFF9E7B36), plate.getX(), plate.getBottom(), false);
        g.setGradientFill(goldGrad);
        g.fillRoundedRectangle(plate, 6.0f);
        g.setColour(juce::Colour(0xFF4A3814));
        g.drawRoundedRectangle(plate, 6.0f, 1.5f);

        // Red Power Jewel Light on left of faceplate
        const bool ampOn = !audioEngine.getAmplifier().isBypassed();
        auto pwr = juce::Rectangle<float>(plate.getX() + 18.0f, plate.getCentreY() - 14.0f, 22.0f, 28.0f);
        g.setColour(ampOn ? juce::Colour(0xFFFF2A1F) : juce::Colour(0xFF4A1210));
        g.fillRoundedRectangle(pwr, 4.0f);
        g.setColour(juce::Colours::black);
        g.drawRoundedRectangle(pwr, 4.0f, 1.5f);

        // Input Jack + Plug on right of faceplate
        auto jack = juce::Rectangle<float>(plate.getRight() - 42.0f, plate.getCentreY() - 10.0f, 20.0f, 20.0f);
        g.setColour(juce::Colour(0xFF22252A));
        g.fillEllipse(jack);
        g.setColour(juce::Colours::silver);
        g.drawEllipse(jack, 2.5f);
    }
    else if (stageMode == StageMode::Pedalboard)
    {
        // Wood-floor Pedalboard backdrop
        auto wood = stageBox.reduced(6.0f);
        juce::ColourGradient woodGrad(juce::Colour(0xFF5C3E28), wood.getX(), wood.getY(),
                                      juce::Colour(0xFF382315), wood.getX(), wood.getBottom(), false);
        g.setGradientFill(woodGrad);
        g.fillRoundedRectangle(wood, 8.0f);

        g.setColour(juce::Colours::black.withAlpha(0.18f));
        for (float y = wood.getY() + 18.0f; y < wood.getBottom(); y += 26.0f)
            g.drawHorizontalLine(static_cast<int>(y), wood.getX() + 4.0f, wood.getRight() - 4.0f);
    }
    else
    {
        // Cabinet & 3D Speaker Cone Visual
        auto cabVisual = stageBox.reduced(14.0f).removeFromLeft(stageBox.getWidth() * 0.44f);
        g.setColour(juce::Colour(0xFF14161B));
        g.fillRoundedRectangle(cabVisual, 8.0f);
        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(cabVisual, 8.0f, 1.0f);

        const float sz = juce::jmin(cabVisual.getWidth(), cabVisual.getHeight()) * 0.72f;
        auto cone = juce::Rectangle<float>(cabVisual.getCentreX() - sz * 0.5f, cabVisual.getCentreY() - sz * 0.5f, sz, sz);
        g.setColour(juce::Colour(0xFF242830));
        g.fillEllipse(cone);
        g.setColour(Theme::accentOrange.withAlpha(0.55f));
        g.drawEllipse(cone, 2.0f);
        g.setColour(juce::Colour(0xFF101216));
        g.fillEllipse(cone.reduced(sz * 0.34f));
    }

    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(stageBox, 10.0f, 1.0f);

    // Bottom Signal Flow Routing Diagram with orange & blue cables
    g.setColour(juce::Colour(0xFF0B0D10));
    g.fillRoundedRectangle(flowBox, 8.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(flowBox, 8.0f, 1.0f);

    const float cy = flowBox.getCentreY();
    g.setColour(Theme::accentOrange.withAlpha(0.85f));
    g.drawLine(flowBox.getX() + 18.0f, cy, flowBox.getRight() - 18.0f, cy, 2.5f);

    g.setColour(juce::Colour(0xFF2B7DE9).withAlpha(0.45f));
    g.drawLine(flowBox.getX() + 36.0f, cy + 28.0f, flowBox.getRight() - 36.0f, cy + 28.0f, 2.0f);
}

void AmplifierView::resized()
{
    auto area = getLocalBounds().reduced(10);

    // Right Gear Browser
    auto rightBrowser = area.removeFromRight(268).reduced(10);
    gearSearchEditor.setBounds(rightBrowser.removeFromTop(28));
    rightBrowser.removeFromTop(6);
    auto tabRow = rightBrowser.removeFromTop(28);
    const int tw = (tabRow.getWidth() - 8) / 3;
    tabAmpsBtn.setBounds(tabRow.removeFromLeft(tw));
    tabRow.removeFromLeft(4);
    tabPedalsBtn.setBounds(tabRow.removeFromLeft(tw));
    tabRow.removeFromLeft(4);
    tabCabsBtn.setBounds(tabRow);
    rightBrowser.removeFromTop(8);
    gearViewport.setBounds(rightBrowser);
    rebuildGearBrowser();

    area.removeFromRight(10);

    // Top Studio Strip: Preset + Stage Switcher + Live Value
    auto topStrip = area.removeFromTop(30);
    presetCombo.setBounds(topStrip.removeFromLeft(210));
    topStrip.removeFromLeft(10);
    stageAmpBtn.setBounds(topStrip.removeFromLeft(125));
    topStrip.removeFromLeft(6);
    stagePedalBtn.setBounds(topStrip.removeFromLeft(125));
    topStrip.removeFromLeft(6);
    stageCabBtn.setBounds(topStrip.removeFromLeft(140));
    liveReadoutLabel.setBounds(topStrip);

    area.removeFromTop(8);

    // Bottom Signal Flow Nodes
    auto flowBox = area.removeFromBottom(128).reduced(16, 14);
    area.removeFromBottom(8);

    const int nodeW = 92;
    const int nodeH = 44;
    const int ny = flowBox.getCentreY() - nodeH / 2;
    int nx = flowBox.getX() + 10;
    for (auto& pb : flowPedalButtons)
    {
        if (nx + nodeW > flowBox.getRight() - 210) break;
        pb->setBounds(nx, ny, nodeW, nodeH);
        nx += nodeW + 10;
    }
    flowAmpBtn.setBounds(flowBox.getRight() - 210, ny, 100, nodeH);
    flowCabBtn.setBounds(flowBox.getRight() - 102, ny, 96, nodeH);

    // Upper Stage Area
    if (stageMode == StageMode::AmpHead)
    {
        auto head = area.reduced(30, 26);
        head.removeFromTop(head.getHeight() * 0.54f);
        auto plate = head.reduced(56, 4);
        ampBypassBtn.setBounds(plate.removeFromRight(84).reduced(0, 14));
        plate.removeFromRight(10);
        const int kw = (plate.getWidth() - 30) / 6;
        for (int i = 0; i < 6; ++i)
        {
            auto col = plate.removeFromLeft(kw);
            ampKnobs[static_cast<size_t>(i)].label.setBounds(col.removeFromTop(16));
            ampKnobs[static_cast<size_t>(i)].slider.setBounds(col);
            plate.removeFromLeft(6);
        }
    }
    else if (stageMode == StageMode::Pedalboard)
    {
        auto floor = area.reduced(12, 12);
        pedalboardViewport.setBounds(floor);
        emptyPedalboardLabel.setBounds(floor);
        const int n = static_cast<int>(pedalComponents.size());
        const int pedalW = 148;
        const int gap = 12;
        const int viewH = juce::jmax(220, floor.getHeight() - 12);
        const int totalW = juce::jmax(floor.getWidth(), n * (pedalW + gap) + gap);
        pedalboardContainer.setSize(totalW, viewH);
        int x = gap;
        for (auto& p : pedalComponents)
        {
            p->setBounds(x, 6, pedalW, viewH - 12);
            x += pedalW + gap;
        }
    }
    else
    {
        auto mixArea = area.reduced(18);
        mixArea.removeFromLeft(static_cast<int>(area.getWidth() * 0.46f));
        auto topR = mixArea.removeFromTop(32);
        cabStatusLabel.setBounds(topR.removeFromLeft(220));
        cabBypassBtn.setBounds(topR.removeFromRight(90));
        mixArea.removeFromTop(10);
        loadIrBtn.setBounds(mixArea.removeFromTop(32).removeFromLeft(220));
        mixArea.removeFromTop(18);

        const int kw = (mixArea.getWidth() - 24) / 4;
        auto placeMix = [&](KnobUnit& k)
        {
            auto col = mixArea.removeFromLeft(kw);
            k.label.setBounds(col.removeFromTop(20));
            k.slider.setBounds(col.removeFromTop(125));
            mixArea.removeFromLeft(8);
        };
        placeMix(cabLevelKnob);
        placeMix(inputGainKnob);
        placeMix(outputGainKnob);
        placeMix(masterVolKnob);
    }
}

} // namespace mcamp
