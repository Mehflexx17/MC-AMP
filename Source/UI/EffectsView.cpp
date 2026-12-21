#include "EffectsView.h"
#include "LookAndFeel_McAmp.h"

namespace mcamp
{

EffectsView::EffectsView(AudioEngine& audioEngineIn)
    : audioEngine(audioEngineIn)
{
    LocalizationManager::getInstance().addChangeListener(this);

    titleLabel.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addAndMakeVisible(titleLabel);

    addAndMakeVisible(addEffectCombo);

    addEffectButton.onClick = [this]
    {
        const int id = addEffectCombo.getSelectedId();
        if (id >= 1)
        {
            selectedIndex = audioEngine.getEffectsChain().addEffect(static_cast<EffectType>(id - 1));
            refreshChain();
        }
    };
    addAndMakeVisible(addEffectButton);

    emptyChainLabel.setFont(juce::FontOptions(13.5f));
    emptyChainLabel.setColour(juce::Label::textColourId, Theme::textMuted);
    emptyChainLabel.setJustificationType(juce::Justification::centred);
    addChildComponent(emptyChainLabel);

    selectedTitleLabel.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    selectedTitleLabel.setColour(juce::Label::textColourId, Theme::accentOrange);
    addAndMakeVisible(selectedTitleLabel);

    selectedDescLabel.setFont(juce::FontOptions(13.0f));
    selectedDescLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(selectedDescLabel);

    resetParamsButton.onClick = [this]
    {
        if (auto* fx = audioEngine.getEffectsChain().getEffect(selectedIndex))
        {
            fx->resetAllParameters();
            rebuildParamEditors();
        }
    };
    addChildComponent(resetParamsButton);

    updateTexts();
    refreshChain();
}

EffectsView::~EffectsView()
{
    LocalizationManager::getInstance().removeChangeListener(this);
}

void EffectsView::changeListenerCallback(juce::ChangeBroadcaster*)
{
    updateTexts();
}

void EffectsView::updateTexts()
{
    titleLabel.setText(tr("fx.title"), juce::dontSendNotification);
    addEffectButton.setButtonText(tr("common.add"));
    emptyChainLabel.setText(tr("fx.empty_chain"), juce::dontSendNotification);
    resetParamsButton.setButtonText(tr("common.reset"));

    const int prevSel = addEffectCombo.getSelectedId();
    addEffectCombo.clear(juce::dontSendNotification);
    for (int i = 0; i <= static_cast<int>(EffectType::TapeEcho); ++i)
        addEffectCombo.addItem(tr(getEffectNameKey(static_cast<EffectType>(i))), i + 1);
    addEffectCombo.setSelectedId(prevSel > 0 ? prevSel : 1, juce::dontSendNotification);

    refreshChain();
}

void EffectsView::refreshChain()
{
    chainRows.clear();
    auto& chain = audioEngine.getEffectsChain();
    const int n = chain.getNumEffects();

    if (selectedIndex >= n)
        selectedIndex = n - 1;
    if (selectedIndex < 0 && n > 0)
        selectedIndex = 0;

    emptyChainLabel.setVisible(n == 0);

    for (int i = 0; i < n; ++i)
    {
        auto* fx = chain.getEffect(i);
        ChainRow row;

        row.selectBtn = std::make_unique<juce::TextButton>(juce::String(i + 1) + ". " + tr(fx->getNameKey()));
        row.selectBtn->setClickingTogglesState(false);
        row.selectBtn->setToggleState(i == selectedIndex, juce::dontSendNotification);
        row.selectBtn->onClick = [this, i]
        {
            selectedIndex = i;
            refreshChain();
        };
        addAndMakeVisible(*row.selectBtn);

        row.bypassBtn = std::make_unique<juce::TextButton>(fx->isBypassed() ? tr("common.off") : tr("common.on"));
        row.bypassBtn->setToggleState(!fx->isBypassed(), juce::dontSendNotification);
        row.bypassBtn->onClick = [this, i]
        {
            if (auto* e = audioEngine.getEffectsChain().getEffect(i))
            {
                e->setBypassed(!e->isBypassed());
                refreshChain();
            }
        };
        addAndMakeVisible(*row.bypassBtn);

        row.upBtn = std::make_unique<juce::TextButton>("^");
        row.upBtn->setEnabled(i > 0);
        row.upBtn->onClick = [this, i]
        {
            if (audioEngine.getEffectsChain().moveEffect(i, i - 1))
            {
                selectedIndex = i - 1;
                refreshChain();
            }
        };
        addAndMakeVisible(*row.upBtn);

        row.downBtn = std::make_unique<juce::TextButton>("v");
        row.downBtn->setEnabled(i + 1 < n);
        row.downBtn->onClick = [this, i]
        {
            if (audioEngine.getEffectsChain().moveEffect(i, i + 1))
            {
                selectedIndex = i + 1;
                refreshChain();
            }
        };
        addAndMakeVisible(*row.downBtn);

        row.removeBtn = std::make_unique<juce::TextButton>("X");
        row.removeBtn->onClick = [this, i]
        {
            audioEngine.getEffectsChain().removeEffect(i);
            if (selectedIndex >= audioEngine.getEffectsChain().getNumEffects())
                selectedIndex = audioEngine.getEffectsChain().getNumEffects() - 1;
            refreshChain();
        };
        addAndMakeVisible(*row.removeBtn);

        chainRows.push_back(std::move(row));
    }

    rebuildParamEditors();
    resized();
    repaint();
}

void EffectsView::rebuildParamEditors()
{
    paramControls.clear();
    auto* fx = audioEngine.getEffectsChain().getEffect(selectedIndex);
    if (fx == nullptr)
    {
        selectedTitleLabel.setText("", juce::dontSendNotification);
        selectedDescLabel.setText("", juce::dontSendNotification);
        resetParamsButton.setVisible(false);
        return;
    }

    selectedTitleLabel.setText(tr(fx->getNameKey()), juce::dontSendNotification);
    selectedDescLabel.setText(tr(fx->getDescriptionKey()), juce::dontSendNotification);
    resetParamsButton.setVisible(true);

    for (int p = 0; p < fx->getNumParameters(); ++p)
    {
        const auto& param = fx->getParameter(p);
        ParamControl ctrl;

        ctrl.label = std::make_unique<juce::Label>();
        ctrl.label->setText(param.label, juce::dontSendNotification);
        ctrl.label->setFont(juce::FontOptions(13.0f, juce::Font::bold));
        ctrl.label->setColour(juce::Label::textColourId, Theme::textPrimary);
        addAndMakeVisible(*ctrl.label);

        ctrl.slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        ctrl.slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 84, 24);
        ctrl.slider->setRange(param.minVal, param.maxVal, param.step);
        ctrl.slider->setValue(param.get(), juce::dontSendNotification);
        if (param.unit.isNotEmpty())
            ctrl.slider->setTextValueSuffix(" " + param.unit);

        ctrl.slider->onValueChange = [this, p, sld = ctrl.slider.get()]
        {
            audioEngine.getEffectsChain().setEffectParameter(selectedIndex, p, static_cast<float>(sld->getValue()));
        };
        addAndMakeVisible(*ctrl.slider);

        paramControls.push_back(std::move(ctrl));
    }

    resized();
}

void EffectsView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(46);

    auto leftCol = area.removeFromLeft(400).toFloat();
    area.removeFromLeft(14);
    auto rightCol = area.toFloat();

    for (const auto& panel : { leftCol, rightCol })
    {
        g.setColour(Theme::bgPanel);
        g.fillRoundedRectangle(panel, 10.0f);
        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(panel, 10.0f, 1.0f);
    }
}

void EffectsView::resized()
{
    auto area = getLocalBounds().reduced(20);
    auto topBar = area.removeFromTop(34);
    addEffectButton.setBounds(topBar.removeFromRight(100));
    topBar.removeFromRight(8);
    addEffectCombo.setBounds(topBar.removeFromRight(220));
    titleLabel.setBounds(topBar);

    area.removeFromTop(12);
    auto leftCol = area.removeFromLeft(400).reduced(12);
    area.removeFromLeft(14);
    auto rightCol = area.reduced(18);

    emptyChainLabel.setBounds(leftCol);
    for (auto& row : chainRows)
    {
        auto r = leftCol.removeFromTop(34);
        row.removeBtn->setBounds(r.removeFromRight(32));
        r.removeFromRight(4);
        row.downBtn->setBounds(r.removeFromRight(30));
        r.removeFromRight(4);
        row.upBtn->setBounds(r.removeFromRight(30));
        r.removeFromRight(4);
        row.bypassBtn->setBounds(r.removeFromRight(58));
        r.removeFromRight(6);
        row.selectBtn->setBounds(r);
        leftCol.removeFromTop(6);
    }

    auto inspHeader = rightCol.removeFromTop(30);
    resetParamsButton.setBounds(inspHeader.removeFromRight(100));
    selectedTitleLabel.setBounds(inspHeader);
    rightCol.removeFromTop(4);
    selectedDescLabel.setBounds(rightCol.removeFromTop(36));
    rightCol.removeFromTop(12);

    for (auto& pc : paramControls)
    {
        auto r = rightCol.removeFromTop(34);
        pc.label->setBounds(r.removeFromLeft(120));
        pc.slider->setBounds(r);
        rightCol.removeFromTop(8);
    }
}

} // namespace mcamp
