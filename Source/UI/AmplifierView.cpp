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

    auto setupHeader = [this](juce::Label& l, juce::Colour col = Theme::accentOrange)
    {
        l.setFont(juce::FontOptions(13.5f, juce::Font::bold));
        l.setColour(juce::Label::textColourId, col);
        addAndMakeVisible(l);
    };

    setupHeader(sidePedalsHeader);
    setupHeader(sidePresetsHeader);
    setupHeader(chainHeaderLabel, Theme::textSecondary);
    setupHeader(cabTitleLabel);

    sidePresetCombo.onChange = [this]
    {
        if (updatingUi) return;
        const int idx = sidePresetCombo.getSelectedId() - 1;
        if (idx >= 0)
        {
            juce::String err;
            presetManager.loadPresetByIndex(idx, err);
            refreshFromEngine();
        }
    };
    addAndMakeVisible(sidePresetCombo);

    modelLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    modelLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(modelLabel);

    for (int m = 0; m < 8; ++m)
    {
        modelButtons[static_cast<size_t>(m)] = std::make_unique<juce::TextButton>();
        auto* btn = modelButtons[static_cast<size_t>(m)].get();
        btn->onClick = [this, m]
        {
            audioEngine.getAmplifier().setModel(static_cast<AmpModel>(m));
            refreshFromEngine();
        };
        addAndMakeVisible(*btn);
    }

    ampLiveReadoutLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    ampLiveReadoutLabel.setColour(juce::Label::textColourId, Theme::accentOrange);
    ampLiveReadoutLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(ampLiveReadoutLabel);

    ampBypassButton.setClickingTogglesState(true);
    ampBypassButton.onClick = [this]
    {
        audioEngine.getAmplifier().setBypassed(ampBypassButton.getToggleState());
        repaint();
    };
    addAndMakeVisible(ampBypassButton);

    for (int i = 0; i < 6; ++i)
    {
        auto& k = ampKnobs[static_cast<size_t>(i)];
        k.label.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        k.label.setColour(juce::Label::textColourId, Theme::textPrimary);
        k.label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(k.label);

        k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 18);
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
            ampLiveReadoutLabel.setText(ampKnobs[static_cast<size_t>(i)].label.getText() + ": " + juce::String(val, 1),
                                        juce::dontSendNotification);
        };
        addAndMakeVisible(k.slider);
    }

    // Stompbox Pedalboard Viewport
    pedalboardViewport.setViewedComponent(&pedalboardContainer, false);
    pedalboardViewport.setScrollBarsShown(false, true);
    addAndMakeVisible(pedalboardViewport);

    emptyPedalboardLabel.setFont(juce::FontOptions(13.5f));
    emptyPedalboardLabel.setColour(juce::Label::textColourId, Theme::textMuted);
    emptyPedalboardLabel.setJustificationType(juce::Justification::centred);
    addChildComponent(emptyPedalboardLabel);

    // Right Sidebar: Cabinets
    for (int c = 0; c < 6; ++c)
    {
        cabModelButtons[static_cast<size_t>(c)] = std::make_unique<juce::TextButton>();
        auto* btn = cabModelButtons[static_cast<size_t>(c)].get();
        btn->onClick = [this, c]
        {
            audioEngine.getCabinet().selectBuiltinCabinet(static_cast<BuiltinCabinet>(c));
            refreshFromEngine();
        };
        addAndMakeVisible(*btn);
    }

    cabBypassButton.setClickingTogglesState(true);
    cabBypassButton.onClick = [this]
    {
        audioEngine.getCabinet().setBypassed(cabBypassButton.getToggleState());
        repaint();
    };
    addAndMakeVisible(cabBypassButton);

    loadIrButton.onClick = [this]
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
                                           cabIrStatusLabel.setText(err, juce::dontSendNotification);
                                       else
                                           refreshFromEngine();
                                   }
                               });
    };
    addAndMakeVisible(loadIrButton);

    cabIrStatusLabel.setFont(juce::FontOptions(11.5f));
    cabIrStatusLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(cabIrStatusLabel);

    cabLevelKnob.label.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    cabLevelKnob.label.setColour(juce::Label::textColourId, Theme::textPrimary);
    cabLevelKnob.label.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(cabLevelKnob.label);

    cabLevelKnob.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    cabLevelKnob.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 18);
    cabLevelKnob.slider.setRange(0.0, 150.0, 1.0);
    cabLevelKnob.slider.setTextValueSuffix(" %");
    cabLevelKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.getCabinet().setLevel(static_cast<float>(cabLevelKnob.slider.getValue() / 100.0));
    };
    addAndMakeVisible(cabLevelKnob.slider);

    updateTexts();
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
        rebuildSidePresets();
}

void AmplifierView::updateTexts()
{
    updatingUi = true;
    sidePedalsHeader.setText(tr("studio.pedals_rack"), juce::dontSendNotification);
    sidePresetsHeader.setText(tr("studio.quick_presets"), juce::dontSendNotification);
    chainHeaderLabel.setText(tr("studio.signal_flow"), juce::dontSendNotification);
    emptyPedalboardLabel.setText(tr("fx.empty_chain"), juce::dontSendNotification);

    modelLabel.setText(tr("amp.model"), juce::dontSendNotification);
    modelButtons[0]->setButtonText(tr("amp.model.clean"));
    modelButtons[1]->setButtonText(tr("amp.model.twin_jazz"));
    modelButtons[2]->setButtonText(tr("amp.model.crunch"));
    modelButtons[3]->setButtonText(tr("amp.model.blues_tweed"));
    modelButtons[4]->setButtonText(tr("amp.model.classic_rock"));
    modelButtons[5]->setButtonText(tr("amp.model.british_80s"));
    modelButtons[6]->setButtonText(tr("amp.model.high_gain"));
    modelButtons[7]->setButtonText(tr("amp.model.modern_metal"));
    ampBypassButton.setButtonText(tr("common.bypass"));

    ampKnobs[0].label.setText(tr("amp.gain"), juce::dontSendNotification);
    ampKnobs[1].label.setText(tr("amp.bass"), juce::dontSendNotification);
    ampKnobs[2].label.setText(tr("amp.middle"), juce::dontSendNotification);
    ampKnobs[3].label.setText(tr("amp.treble"), juce::dontSendNotification);
    ampKnobs[4].label.setText(tr("amp.presence"), juce::dontSendNotification);
    ampKnobs[5].label.setText(tr("amp.master"), juce::dontSendNotification);

    cabTitleLabel.setText(tr("studio.cabinets_rack"), juce::dontSendNotification);
    cabModelButtons[0]->setButtonText(tr("cab.builtin_1x12"));
    cabModelButtons[1]->setButtonText(tr("cab.builtin_1x12_tweed"));
    cabModelButtons[2]->setButtonText(tr("cab.builtin_2x12"));
    cabModelButtons[3]->setButtonText(tr("cab.builtin_2x12_boutique"));
    cabModelButtons[4]->setButtonText(tr("cab.builtin_4x12_classic"));
    cabModelButtons[5]->setButtonText(tr("cab.builtin_4x12_modern"));
    cabBypassButton.setButtonText(tr("common.bypass"));
    loadIrButton.setButtonText(tr("cab.load_ir"));
    cabLevelKnob.label.setText(tr("cab.level"), juce::dontSendNotification);

    updatingUi = false;
    rebuildSidePedals();
    rebuildSidePresets();
    refreshFromEngine();
}

void AmplifierView::rebuildSidePedals()
{
    pedalAddButtons.clear();
    for (int i = 0; i <= static_cast<int>(EffectType::Wah); ++i)
    {
        auto btn = std::make_unique<juce::TextButton>("+ " + tr(getEffectNameKey(static_cast<EffectType>(i))));
        btn->onClick = [this, i]
        {
            selectedChainIndex = audioEngine.getEffectsChain().addEffect(static_cast<EffectType>(i));
            rebuildActiveChainStrip();
            rebuildPedalboard();
        };
        addAndMakeVisible(*btn);
        pedalAddButtons.push_back(std::move(btn));
    }
    resized();
}

void AmplifierView::rebuildSidePresets()
{
    updatingUi = true;
    sidePresetCombo.clear(juce::dontSendNotification);
    quickPresetButtons.clear();

    auto all = presetManager.getAllPresets();
    int sel = 0;
    for (int i = 0; i < static_cast<int>(all.size()); ++i)
    {
        sidePresetCombo.addItem(all[static_cast<size_t>(i)].name, i + 1);
        if (all[static_cast<size_t>(i)].name == presetManager.getCurrentPresetName())
            sel = i + 1;
    }
    if (sel > 0)
        sidePresetCombo.setSelectedId(sel, juce::dontSendNotification);

    const int maxQuick = juce::jmin(5, static_cast<int>(all.size()));
    for (int i = 0; i < maxQuick; ++i)
    {
        auto btn = std::make_unique<juce::TextButton>(all[static_cast<size_t>(i)].name);
        btn->setToggleState(all[static_cast<size_t>(i)].name == presetManager.getCurrentPresetName(), juce::dontSendNotification);
        btn->onClick = [this, f = all[static_cast<size_t>(i)].file]
        {
            juce::String err;
            presetManager.loadPreset(f, err);
            refreshFromEngine();
        };
        addAndMakeVisible(*btn);
        quickPresetButtons.push_back(std::move(btn));
    }

    updatingUi = false;
    resized();
}

void AmplifierView::rebuildActiveChainStrip()
{
    chainNodeButtons.clear();
    auto& chain = audioEngine.getEffectsChain();
    const int n = chain.getNumEffects();
    if (selectedChainIndex >= n) selectedChainIndex = n - 1;
    if (selectedChainIndex < 0 && n > 0) selectedChainIndex = 0;

    for (int i = 0; i < n; ++i)
    {
        auto* fx = chain.getEffect(i);
        auto btn = std::make_unique<juce::TextButton>(tr(fx->getNameKey()) + (fx->isBypassed() ? " [OFF]" : ""));
        btn->setToggleState(i == selectedChainIndex, juce::dontSendNotification);
        btn->onClick = [this, i]
        {
            selectedChainIndex = i;
            rebuildActiveChainStrip();
            rebuildPedalboard();
        };
        addAndMakeVisible(*btn);
        chainNodeButtons.push_back(std::move(btn));
    }
    resized();
}

void AmplifierView::rebuildPedalboard()
{
    pedalComponents.clear();
    auto& chain = audioEngine.getEffectsChain();
    const int n = chain.getNumEffects();
    emptyPedalboardLabel.setVisible(n == 0);

    for (int i = 0; i < n; ++i)
    {
        auto* fx = chain.getEffect(i);
        auto pedal = std::make_unique<StompboxPedalComponent>(
            *fx, i, n, (i == selectedChainIndex),
            [this]
            {
                rebuildActiveChainStrip();
                rebuildPedalboard();
            },
            [this](int idx)
            {
                selectedChainIndex = idx;
                rebuildActiveChainStrip();
                rebuildPedalboard();
            },
            [this](int from, int to)
            {
                if (audioEngine.getEffectsChain().moveEffect(from, to))
                {
                    selectedChainIndex = to;
                    rebuildActiveChainStrip();
                    rebuildPedalboard();
                }
            },
            [this](int idx)
            {
                audioEngine.getEffectsChain().removeEffect(idx);
                selectedChainIndex = juce::jmin(selectedChainIndex, audioEngine.getEffectsChain().getNumEffects() - 1);
                rebuildActiveChainStrip();
                rebuildPedalboard();
            });
        pedalboardContainer.addAndMakeVisible(*pedal);
        pedalComponents.push_back(std::move(pedal));
    }

    const int pedalW = 148;
    const int gap = 10;
    const int viewH = juce::jmax(195, pedalboardViewport.getHeight() - 10);
    const int totalW = juce::jmax(pedalboardViewport.getWidth(), n * (pedalW + gap) + gap);
    pedalboardContainer.setSize(totalW, viewH);

    int x = gap;
    for (auto& p : pedalComponents)
    {
        p->setBounds(x, 4, pedalW, viewH - 8);
        x += pedalW + gap;
    }
}

void AmplifierView::refreshFromEngine()
{
    updatingUi = true;
    const auto& amp = audioEngine.getAmplifier();
    const int mIdx = static_cast<int>(amp.getModel());
    for (int m = 0; m < 8; ++m)
        modelButtons[static_cast<size_t>(m)]->setToggleState(m == mIdx, juce::dontSendNotification);

    ampBypassButton.setToggleState(amp.isBypassed(), juce::dontSendNotification);
    ampKnobs[0].slider.setValue(amp.getGain(), juce::dontSendNotification);
    ampKnobs[1].slider.setValue(amp.getBass(), juce::dontSendNotification);
    ampKnobs[2].slider.setValue(amp.getMiddle(), juce::dontSendNotification);
    ampKnobs[3].slider.setValue(amp.getTreble(), juce::dontSendNotification);
    ampKnobs[4].slider.setValue(amp.getPresence(), juce::dontSendNotification);
    ampKnobs[5].slider.setValue(amp.getMaster(), juce::dontSendNotification);

    const auto& cab = audioEngine.getCabinet();
    const int cIdx = static_cast<int>(cab.getSelectedCabinet());
    for (int c = 0; c < 6; ++c)
        cabModelButtons[static_cast<size_t>(c)]->setToggleState(c == cIdx, juce::dontSendNotification);

    cabBypassButton.setToggleState(cab.isBypassed(), juce::dontSendNotification);
    cabLevelKnob.slider.setValue(cab.getLevel() * 100.0, juce::dontSendNotification);
    cabIrStatusLabel.setText(cab.getSelectedCabinet() == BuiltinCabinet::CustomIR
                                 ? tr("cab.custom_ir", cab.getCustomIrFile().getFileName())
                                 : "",
                             juce::dontSendNotification);

    updatingUi = false;
    rebuildActiveChainStrip();
    rebuildPedalboard();
    rebuildSidePresets();
    repaint();
}

void AmplifierView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(12);

    auto leftRack = area.removeFromLeft(224).toFloat();
    area.removeFromLeft(10);
    auto rightRack = area.removeFromRight(235).toFloat();
    area.removeFromRight(10);
    auto centerArea = area;

    for (const auto& panel : { leftRack, rightRack })
    {
        g.setColour(Theme::bgPanel);
        g.fillRoundedRectangle(panel, 10.0f);
        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(panel, 10.0f, 1.0f);
    }

    // Visual speaker cone icon in Right Cabinet Rack
    auto cabArt = rightRack.withTrimmedTop(rightRack.getHeight() - 125.0f).reduced(18.0f, 10.0f);
    g.setColour(Theme::bgDarkest);
    g.fillRoundedRectangle(cabArt, 8.0f);
    g.setColour(audioEngine.getCabinet().isBypassed() ? Theme::borderSubtle : Theme::accentOrange);
    g.drawRoundedRectangle(cabArt, 8.0f, 1.2f);

    auto drawSpeaker = [&g](juce::Rectangle<float> r)
    {
        g.setColour(juce::Colour(0xFF22262E));
        g.fillEllipse(r);
        g.setColour(Theme::borderStrong);
        g.drawEllipse(r, 1.4f);
        g.setColour(juce::Colour(0xFF101216));
        g.fillEllipse(r.reduced(r.getWidth() * 0.34f));
    };

    const auto cabType = audioEngine.getCabinet().getSelectedCabinet();
    if (cabType == BuiltinCabinet::Cab1x12Vintage || cabType == BuiltinCabinet::Cab1x12Tweed)
    {
        const float sz = juce::jmin(cabArt.getWidth(), cabArt.getHeight()) * 0.72f;
        drawSpeaker(juce::Rectangle<float>(cabArt.getCentreX() - sz * 0.5f, cabArt.getCentreY() - sz * 0.5f, sz, sz));
    }
    else if (cabType == BuiltinCabinet::Cab2x12Studio || cabType == BuiltinCabinet::Cab2x12Boutique)
    {
        const float sz = cabArt.getHeight() * 0.62f;
        drawSpeaker(juce::Rectangle<float>(cabArt.getCentreX() - sz - 4.0f, cabArt.getCentreY() - sz * 0.5f, sz, sz));
        drawSpeaker(juce::Rectangle<float>(cabArt.getCentreX() + 4.0f, cabArt.getCentreY() - sz * 0.5f, sz, sz));
    }
    else
    {
        const float sz = cabArt.getHeight() * 0.40f;
        for (int row = 0; row < 2; ++row)
            for (int col = 0; col < 2; ++col)
            {
                const float sx = cabArt.getCentreX() + (col == 0 ? -sz - 3.0f : 3.0f);
                const float sy = cabArt.getCentreY() + (row == 0 ? -sz - 2.0f : 2.0f);
                drawSpeaker(juce::Rectangle<float>(sx, sy, sz, sz));
            }
    }

    // Center Top: Signal Chain Strip
    auto chainStrip = centerArea.removeFromTop(58).toFloat();
    g.setColour(Theme::bgDarkest);
    g.fillRoundedRectangle(chainStrip, 8.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(chainStrip, 8.0f, 1.0f);

    // Center Middle: Realistic Amp Head
    centerArea.removeFromTop(8);
    auto ampHead = centerArea.removeFromTop(245).toFloat();
    g.setColour(juce::Colour(0xFF121418));
    g.fillRoundedRectangle(ampHead, 10.0f);

    // Upper Amp Grille Cloth texture
    auto grille = ampHead.withHeight(86.0f).reduced(8.0f, 6.0f);
    g.setColour(juce::Colour(0xFF1A1D24));
    g.fillRoundedRectangle(grille, 6.0f);
    g.setColour(juce::Colours::white.withAlpha(0.03f));
    for (float y = grille.getY() + 4.0f; y < grille.getBottom(); y += 5.0f)
        g.drawHorizontalLine(static_cast<int>(y), grille.getX() + 4.0f, grille.getRight() - 4.0f);

    // Power Jewel LED on Amp Head
    const bool ampOn = !audioEngine.getAmplifier().isBypassed();
    auto jewel = juce::Rectangle<float>(ampHead.getRight() - 26.0f, ampHead.getY() + 18.0f, 11.0f, 11.0f);
    g.setColour(ampOn ? Theme::accentOrange : Theme::bgPanel);
    g.fillEllipse(jewel);

    // Lower Brushed Metal Control Faceplate
    auto faceplate = ampHead.withTrimmedTop(90.0f).reduced(8.0f, 6.0f);
    juce::ColourGradient plateGrad(Theme::bgPanelRaised, faceplate.getX(), faceplate.getY(),
                                   Theme::bgDarkest, faceplate.getX(), faceplate.getBottom(), false);
    g.setGradientFill(plateGrad);
    g.fillRoundedRectangle(faceplate, 6.0f);

    g.setColour(ampOn ? Theme::accentOrange : Theme::borderSubtle);
    g.drawRoundedRectangle(ampHead, 10.0f, 1.5f);

    // Center Bottom: Pedalboard Carpet Floor
    centerArea.removeFromTop(8);
    auto pedalFloor = centerArea.toFloat();
    g.setColour(juce::Colour(0xFF111317));
    g.fillRoundedRectangle(pedalFloor, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(pedalFloor, 10.0f, 1.0f);
}

void AmplifierView::resized()
{
    auto area = getLocalBounds().reduced(12);

    // Left Sidebar
    auto leftRack = area.removeFromLeft(224).reduced(10);
    sidePresetsHeader.setBounds(leftRack.removeFromTop(18));
    leftRack.removeFromTop(4);
    sidePresetCombo.setBounds(leftRack.removeFromTop(26));
    leftRack.removeFromTop(5);
    for (auto& qb : quickPresetButtons)
    {
        qb->setBounds(leftRack.removeFromTop(22));
        leftRack.removeFromTop(3);
    }

    leftRack.removeFromTop(6);
    sidePedalsHeader.setBounds(leftRack.removeFromTop(18));
    leftRack.removeFromTop(4);

    const int btnW = (leftRack.getWidth() - 6) / 2;
    for (size_t i = 0; i < pedalAddButtons.size(); i += 2)
    {
        auto row = leftRack.removeFromTop(23);
        pedalAddButtons[i]->setBounds(row.removeFromLeft(btnW));
        row.removeFromLeft(6);
        if (i + 1 < pedalAddButtons.size())
            pedalAddButtons[i + 1]->setBounds(row);
        leftRack.removeFromTop(3);
    }

    area.removeFromLeft(10);

    // Right Sidebar
    auto rightRack = area.removeFromRight(235).reduced(12);
    cabTitleLabel.setBounds(rightRack.removeFromTop(20));
    rightRack.removeFromTop(4);
    for (auto& cb : cabModelButtons)
    {
        cb->setBounds(rightRack.removeFromTop(24));
        rightRack.removeFromTop(3);
    }
    rightRack.removeFromTop(2);
    loadIrButton.setBounds(rightRack.removeFromTop(25));
    rightRack.removeFromTop(2);
    cabIrStatusLabel.setBounds(rightRack.removeFromTop(16));
    rightRack.removeFromTop(2);
    cabBypassButton.setBounds(rightRack.removeFromTop(24));
    rightRack.removeFromTop(4);
    cabLevelKnob.label.setBounds(rightRack.removeFromTop(16));
    cabLevelKnob.slider.setBounds(rightRack.removeFromTop(92));

    area.removeFromRight(10);

    // Center Top: Chain Strip
    auto chainStrip = area.removeFromTop(58).reduced(10, 5);
    ampLiveReadoutLabel.setBounds(chainStrip.removeFromRight(150).removeFromTop(18));
    chainHeaderLabel.setBounds(chainStrip.removeFromTop(15));
    chainStrip.removeFromTop(3);
    for (auto& nb : chainNodeButtons)
    {
        nb->setBounds(chainStrip.removeFromLeft(102));
        chainStrip.removeFromLeft(5);
    }

    // Center Middle: Amp Head (8 models in 2 compact rows on grille)
    area.removeFromTop(8);
    auto ampHead = area.removeFromTop(245).reduced(16, 10);
    auto ampRow1 = ampHead.removeFromTop(24);
    modelLabel.setBounds(ampRow1.removeFromLeft(82));
    ampBypassButton.setBounds(ampRow1.removeFromRight(84));
    ampRow1.removeFromRight(24);
    const int mW1 = (ampRow1.getWidth() - 18) / 4;
    for (int m = 0; m < 4; ++m)
    {
        modelButtons[static_cast<size_t>(m)]->setBounds(ampRow1.removeFromLeft(mW1));
        ampRow1.removeFromLeft(6);
    }

    ampHead.removeFromTop(4);
    auto ampRow2 = ampHead.removeFromTop(24);
    ampRow2.removeFromLeft(82);
    ampRow2.removeFromRight(108);
    const int mW2 = (ampRow2.getWidth() - 18) / 4;
    for (int m = 4; m < 8; ++m)
    {
        modelButtons[static_cast<size_t>(m)]->setBounds(ampRow2.removeFromLeft(mW2));
        ampRow2.removeFromLeft(6);
    }

    ampHead.removeFromTop(34); // grille -> faceplate knobs
    const int kW = (ampHead.getWidth() - 40) / 6;
    for (int i = 0; i < 6; ++i)
    {
        auto col = ampHead.removeFromLeft(kW);
        ampKnobs[static_cast<size_t>(i)].label.setBounds(col.removeFromTop(18));
        ampKnobs[static_cast<size_t>(i)].slider.setBounds(col.removeFromTop(115));
        ampHead.removeFromLeft(8);
    }

    // Center Bottom: Stompbox Pedalboard
    area.removeFromTop(8);
    auto pedalFloor = area.reduced(8);
    pedalboardViewport.setBounds(pedalFloor);
    emptyPedalboardLabel.setBounds(pedalFloor);

    const int n = static_cast<int>(pedalComponents.size());
    const int pedalW = 148;
    const int gap = 10;
    const int viewH = juce::jmax(195, pedalFloor.getHeight() - 10);
    const int totalW = juce::jmax(pedalFloor.getWidth(), n * (pedalW + gap) + gap);
    pedalboardContainer.setSize(totalW, viewH);

    int x = gap;
    for (auto& p : pedalComponents)
    {
        p->setBounds(x, 4, pedalW, viewH - 8);
        x += pedalW + gap;
    }
}

} // namespace mcamp
