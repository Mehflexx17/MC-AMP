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

    for (int m = 0; m < 5; ++m)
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
        k.label.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        k.label.setColour(juce::Label::textColourId, Theme::textPrimary);
        k.label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(k.label);

        k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 20);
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
        };
        addAndMakeVisible(k.slider);
    }

    // Active pedal inspector controls
    activePedalTitle.setFont(juce::FontOptions(14.5f, juce::Font::bold));
    activePedalTitle.setColour(juce::Label::textColourId, Theme::accentOrange);
    addAndMakeVisible(activePedalTitle);

    activePedalBypassBtn.onClick = [this]
    {
        if (auto* fx = audioEngine.getEffectsChain().getEffect(selectedChainIndex))
        {
            fx->setBypassed(!fx->isBypassed());
            rebuildActiveChainStrip();
            rebuildSelectedPedalParams();
        }
    };
    addChildComponent(activePedalBypassBtn);

    activePedalRemoveBtn.onClick = [this]
    {
        if (selectedChainIndex >= 0)
        {
            audioEngine.getEffectsChain().removeEffect(selectedChainIndex);
            selectedChainIndex = juce::jmin(selectedChainIndex, audioEngine.getEffectsChain().getNumEffects() - 1);
            rebuildActiveChainStrip();
            rebuildSelectedPedalParams();
        }
    };
    addChildComponent(activePedalRemoveBtn);

    activePedalLeftBtn.setButtonText("<");
    activePedalLeftBtn.onClick = [this]
    {
        if (audioEngine.getEffectsChain().moveEffect(selectedChainIndex, selectedChainIndex - 1))
        {
            --selectedChainIndex;
            rebuildActiveChainStrip();
            rebuildSelectedPedalParams();
        }
    };
    addChildComponent(activePedalLeftBtn);

    activePedalRightBtn.setButtonText(">");
    activePedalRightBtn.onClick = [this]
    {
        if (audioEngine.getEffectsChain().moveEffect(selectedChainIndex, selectedChainIndex + 1))
        {
            ++selectedChainIndex;
            rebuildActiveChainStrip();
            rebuildSelectedPedalParams();
        }
    };
    addChildComponent(activePedalRightBtn);

    // Right Sidebar: Cabinets
    for (int c = 0; c < 4; ++c)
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

    cabIrStatusLabel.setFont(juce::FontOptions(12.0f));
    cabIrStatusLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(cabIrStatusLabel);

    cabLevelKnob.label.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    cabLevelKnob.label.setColour(juce::Label::textColourId, Theme::textPrimary);
    cabLevelKnob.label.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(cabLevelKnob.label);

    cabLevelKnob.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    cabLevelKnob.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 20);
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

    modelLabel.setText(tr("amp.model"), juce::dontSendNotification);
    modelButtons[0]->setButtonText(tr("amp.model.clean"));
    modelButtons[1]->setButtonText(tr("amp.model.crunch"));
    modelButtons[2]->setButtonText(tr("amp.model.classic_rock"));
    modelButtons[3]->setButtonText(tr("amp.model.high_gain"));
    modelButtons[4]->setButtonText(tr("amp.model.modern_metal"));
    ampBypassButton.setButtonText(tr("common.bypass"));

    ampKnobs[0].label.setText(tr("amp.gain"), juce::dontSendNotification);
    ampKnobs[1].label.setText(tr("amp.bass"), juce::dontSendNotification);
    ampKnobs[2].label.setText(tr("amp.middle"), juce::dontSendNotification);
    ampKnobs[3].label.setText(tr("amp.treble"), juce::dontSendNotification);
    ampKnobs[4].label.setText(tr("amp.presence"), juce::dontSendNotification);
    ampKnobs[5].label.setText(tr("amp.master"), juce::dontSendNotification);

    activePedalRemoveBtn.setButtonText(tr("common.remove"));

    cabTitleLabel.setText(tr("studio.cabinets_rack"), juce::dontSendNotification);
    cabModelButtons[0]->setButtonText(tr("cab.builtin_1x12"));
    cabModelButtons[1]->setButtonText(tr("cab.builtin_2x12"));
    cabModelButtons[2]->setButtonText(tr("cab.builtin_4x12_classic"));
    cabModelButtons[3]->setButtonText(tr("cab.builtin_4x12_modern"));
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
    for (int i = 0; i <= static_cast<int>(EffectType::Volume); ++i)
    {
        auto btn = std::make_unique<juce::TextButton>("+ " + tr(getEffectNameKey(static_cast<EffectType>(i))));
        btn->onClick = [this, i]
        {
            selectedChainIndex = audioEngine.getEffectsChain().addEffect(static_cast<EffectType>(i));
            rebuildActiveChainStrip();
            rebuildSelectedPedalParams();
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
            rebuildSelectedPedalParams();
        };
        addAndMakeVisible(*btn);
        chainNodeButtons.push_back(std::move(btn));
    }
    resized();
}

void AmplifierView::rebuildSelectedPedalParams()
{
    pedalParamKnobs.clear();
    auto& chain = audioEngine.getEffectsChain();
    auto* fx = chain.getEffect(selectedChainIndex);

    if (fx == nullptr)
    {
        activePedalTitle.setText(tr("fx.empty_chain"), juce::dontSendNotification);
        activePedalBypassBtn.setVisible(false);
        activePedalRemoveBtn.setVisible(false);
        activePedalLeftBtn.setVisible(false);
        activePedalRightBtn.setVisible(false);
        resized();
        return;
    }

    activePedalTitle.setText(tr(fx->getNameKey()), juce::dontSendNotification);
    activePedalBypassBtn.setVisible(true);
    activePedalBypassBtn.setButtonText(fx->isBypassed() ? tr("common.off") : tr("common.on"));
    activePedalBypassBtn.setToggleState(!fx->isBypassed(), juce::dontSendNotification);
    activePedalRemoveBtn.setVisible(true);
    activePedalLeftBtn.setVisible(true);
    activePedalLeftBtn.setEnabled(selectedChainIndex > 0);
    activePedalRightBtn.setVisible(true);
    activePedalRightBtn.setEnabled(selectedChainIndex + 1 < chain.getNumEffects());

    const int count = juce::jmin(5, fx->getNumParameters());
    for (int p = 0; p < count; ++p)
    {
        const auto& param = fx->getParameter(p);
        PedalParamKnob pk;
        pk.label = std::make_unique<juce::Label>();
        pk.label->setText(param.label, juce::dontSendNotification);
        pk.label->setFont(juce::FontOptions(11.5f, juce::Font::bold));
        pk.label->setColour(juce::Label::textColourId, Theme::textSecondary);
        pk.label->setJustificationType(juce::Justification::centred);
        addAndMakeVisible(*pk.label);

        pk.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
        pk.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 18);
        pk.slider->setRange(param.minVal, param.maxVal, param.step);
        pk.slider->setValue(param.get(), juce::dontSendNotification);
        if (param.unit.isNotEmpty())
            pk.slider->setTextValueSuffix(" " + param.unit);
        pk.slider->onValueChange = [this, p, sld = pk.slider.get()]
        {
            audioEngine.getEffectsChain().setEffectParameter(selectedChainIndex, p, static_cast<float>(sld->getValue()));
        };
        addAndMakeVisible(*pk.slider);
        pedalParamKnobs.push_back(std::move(pk));
    }

    resized();
}

void AmplifierView::refreshFromEngine()
{
    updatingUi = true;
    const auto& amp = audioEngine.getAmplifier();
    const int mIdx = static_cast<int>(amp.getModel());
    for (int m = 0; m < 5; ++m)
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
    for (int c = 0; c < 4; ++c)
        cabModelButtons[static_cast<size_t>(c)]->setToggleState(c == cIdx, juce::dontSendNotification);

    cabBypassButton.setToggleState(cab.isBypassed(), juce::dontSendNotification);
    cabLevelKnob.slider.setValue(cab.getLevel() * 100.0, juce::dontSendNotification);
    cabIrStatusLabel.setText(cab.getSelectedCabinet() == BuiltinCabinet::CustomIR
                                 ? tr("cab.custom_ir", cab.getCustomIrFile().getFileName())
                                 : "",
                             juce::dontSendNotification);

    updatingUi = false;
    rebuildActiveChainStrip();
    rebuildSelectedPedalParams();
    rebuildSidePresets();
    repaint();
}

void AmplifierView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(12);

    auto leftRack = area.removeFromLeft(220).toFloat();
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

    auto chainStrip = centerArea.removeFromTop(62).toFloat();
    g.setColour(Theme::bgDarkest);
    g.fillRoundedRectangle(chainStrip, 8.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(chainStrip, 8.0f, 1.0f);

    centerArea.removeFromTop(10);
    auto ampHead = centerArea.removeFromTop(265).toFloat();
    // Brushed metallic amp head chassis
    juce::ColourGradient ampGrad(Theme::bgPanelRaised, ampHead.getX(), ampHead.getY(),
                                 Theme::bgDarkest, ampHead.getX(), ampHead.getBottom(), false);
    g.setGradientFill(ampGrad);
    g.fillRoundedRectangle(ampHead, 10.0f);
    g.setColour(audioEngine.getAmplifier().isBypassed() ? Theme::borderSubtle : Theme::accentOrange);
    g.drawRoundedRectangle(ampHead, 10.0f, 1.5f);

    centerArea.removeFromTop(10);
    auto pedalRack = centerArea.toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(pedalRack, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(pedalRack, 10.0f, 1.0f);
}

void AmplifierView::resized()
{
    auto area = getLocalBounds().reduced(12);

    // Left Sidebar: Pedals & Presets
    auto leftRack = area.removeFromLeft(220).reduced(10);
    sidePresetsHeader.setBounds(leftRack.removeFromTop(20));
    leftRack.removeFromTop(4);
    sidePresetCombo.setBounds(leftRack.removeFromTop(26));
    leftRack.removeFromTop(6);
    for (auto& qb : quickPresetButtons)
    {
        qb->setBounds(leftRack.removeFromTop(24));
        leftRack.removeFromTop(3);
    }

    leftRack.removeFromTop(8);
    sidePedalsHeader.setBounds(leftRack.removeFromTop(20));
    leftRack.removeFromTop(4);

    // Two-column compact pedal grid in sidebar
    const int btnW = (leftRack.getWidth() - 6) / 2;
    for (size_t i = 0; i < pedalAddButtons.size(); i += 2)
    {
        auto row = leftRack.removeFromTop(24);
        pedalAddButtons[i]->setBounds(row.removeFromLeft(btnW));
        row.removeFromLeft(6);
        if (i + 1 < pedalAddButtons.size())
            pedalAddButtons[i + 1]->setBounds(row);
        leftRack.removeFromTop(4);
    }

    area.removeFromLeft(10);

    // Right Sidebar: Cabinets & IR
    auto rightRack = area.removeFromRight(235).reduced(12);
    cabTitleLabel.setBounds(rightRack.removeFromTop(24));
    rightRack.removeFromTop(8);
    for (auto& cb : cabModelButtons)
    {
        cb->setBounds(rightRack.removeFromTop(32));
        rightRack.removeFromTop(6);
    }
    rightRack.removeFromTop(4);
    loadIrButton.setBounds(rightRack.removeFromTop(30));
    rightRack.removeFromTop(4);
    cabIrStatusLabel.setBounds(rightRack.removeFromTop(22));
    rightRack.removeFromTop(6);
    cabBypassButton.setBounds(rightRack.removeFromTop(28));
    rightRack.removeFromTop(10);
    cabLevelKnob.label.setBounds(rightRack.removeFromTop(18));
    cabLevelKnob.slider.setBounds(rightRack.removeFromTop(120));

    area.removeFromRight(10);

    // Center: Chain strip + Amp Head + Stompbox Inspector
    auto chainStrip = area.removeFromTop(62).reduced(10, 6);
    chainHeaderLabel.setBounds(chainStrip.removeFromTop(16));
    chainStrip.removeFromTop(4);
    for (auto& nb : chainNodeButtons)
    {
        nb->setBounds(chainStrip.removeFromLeft(106));
        chainStrip.removeFromLeft(6);
    }

    area.removeFromTop(10);
    auto ampHead = area.removeFromTop(265).reduced(16);
    auto ampTop = ampHead.removeFromTop(30);
    modelLabel.setBounds(ampTop.removeFromLeft(88));
    ampBypassButton.setBounds(ampTop.removeFromRight(92));
    ampTop.removeFromRight(8);
    const int mBtnW = (ampTop.getWidth() - 24) / 5;
    for (int m = 0; m < 5; ++m)
    {
        modelButtons[static_cast<size_t>(m)]->setBounds(ampTop.removeFromLeft(mBtnW));
        ampTop.removeFromLeft(6);
    }

    ampHead.removeFromTop(22);
    const int kW = (ampHead.getWidth() - 40) / 6;
    for (int i = 0; i < 6; ++i)
    {
        auto col = ampHead.removeFromLeft(kW);
        ampKnobs[static_cast<size_t>(i)].label.setBounds(col.removeFromTop(20));
        ampKnobs[static_cast<size_t>(i)].slider.setBounds(col.removeFromTop(135));
        ampHead.removeFromLeft(8);
    }

    area.removeFromTop(10);
    auto pedalRack = area.reduced(14);
    auto pTop = pedalRack.removeFromTop(28);
    activePedalRemoveBtn.setBounds(pTop.removeFromRight(76));
    pTop.removeFromRight(6);
    activePedalRightBtn.setBounds(pTop.removeFromRight(28));
    pTop.removeFromRight(4);
    activePedalLeftBtn.setBounds(pTop.removeFromRight(28));
    pTop.removeFromRight(6);
    activePedalBypassBtn.setBounds(pTop.removeFromRight(64));
    activePedalTitle.setBounds(pTop);

    pedalRack.removeFromTop(8);
    if (!pedalParamKnobs.empty())
    {
        const int pkW = juce::jmin(120, (pedalRack.getWidth() - 32) / static_cast<int>(pedalParamKnobs.size()));
        for (auto& pk : pedalParamKnobs)
        {
            auto col = pedalRack.removeFromLeft(pkW);
            pk.label->setBounds(col.removeFromTop(18));
            pk.slider->setBounds(col.removeFromTop(105));
            pedalRack.removeFromLeft(8);
        }
    }
}

} // namespace mcamp
