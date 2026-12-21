#include "AmplifierView.h"
#include "LookAndFeel_McAmp.h"

namespace mcamp
{

AmplifierView::AmplifierView(AudioEngine& audioEngineIn)
    : audioEngine(audioEngineIn)
{
    LocalizationManager::getInstance().addChangeListener(this);

    titleLabel.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addAndMakeVisible(titleLabel);

    modelLabel.setFont(juce::FontOptions(13.5f, juce::Font::bold));
    modelLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(modelLabel);

    modelCombo.onChange = [this]
    {
        if (updatingUi) return;
        const int id = modelCombo.getSelectedId();
        if (id >= 1 && id <= 5)
            audioEngine.getAmplifier().setModel(static_cast<AmpModel>(id - 1));
    };
    addAndMakeVisible(modelCombo);

    ampBypassButton.setClickingTogglesState(true);
    ampBypassButton.onClick = [this]
    {
        audioEngine.getAmplifier().setBypassed(ampBypassButton.getToggleState());
    };
    addAndMakeVisible(ampBypassButton);

    for (int i = 0; i < 6; ++i)
    {
        auto& k = ampKnobs[static_cast<size_t>(i)];
        k.label.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        k.label.setColour(juce::Label::textColourId, Theme::textPrimary);
        k.label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(k.label);

        k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 22);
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

    // Cabinet
    cabTitleLabel.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    cabTitleLabel.setColour(juce::Label::textColourId, Theme::accentOrange);
    addAndMakeVisible(cabTitleLabel);

    cabModelLabel.setFont(juce::FontOptions(13.5f, juce::Font::bold));
    cabModelLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(cabModelLabel);

    cabCombo.onChange = [this]
    {
        if (updatingUi) return;
        const int id = cabCombo.getSelectedId();
        if (id >= 1 && id <= 4)
        {
            audioEngine.getCabinet().selectBuiltinCabinet(static_cast<BuiltinCabinet>(id - 1));
            refreshFromEngine();
        }
    };
    addAndMakeVisible(cabCombo);

    cabBypassButton.setClickingTogglesState(true);
    cabBypassButton.onClick = [this]
    {
        audioEngine.getCabinet().setBypassed(cabBypassButton.getToggleState());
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

    cabIrStatusLabel.setFont(juce::FontOptions(12.5f));
    cabIrStatusLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(cabIrStatusLabel);

    cabLevelKnob.label.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    cabLevelKnob.label.setColour(juce::Label::textColourId, Theme::textPrimary);
    cabLevelKnob.label.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(cabLevelKnob.label);

    cabLevelKnob.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    cabLevelKnob.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 22);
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
    LocalizationManager::getInstance().removeChangeListener(this);
}

void AmplifierView::changeListenerCallback(juce::ChangeBroadcaster*)
{
    updateTexts();
}

void AmplifierView::updateTexts()
{
    updatingUi = true;
    titleLabel.setText(tr("amp.title"), juce::dontSendNotification);
    modelLabel.setText(tr("amp.model"), juce::dontSendNotification);
    ampBypassButton.setButtonText(tr("common.bypass"));

    modelCombo.clear(juce::dontSendNotification);
    modelCombo.addItem(tr("amp.model.clean"), 1);
    modelCombo.addItem(tr("amp.model.crunch"), 2);
    modelCombo.addItem(tr("amp.model.classic_rock"), 3);
    modelCombo.addItem(tr("amp.model.high_gain"), 4);
    modelCombo.addItem(tr("amp.model.modern_metal"), 5);

    ampKnobs[0].label.setText(tr("amp.gain"), juce::dontSendNotification);
    ampKnobs[1].label.setText(tr("amp.bass"), juce::dontSendNotification);
    ampKnobs[2].label.setText(tr("amp.middle"), juce::dontSendNotification);
    ampKnobs[3].label.setText(tr("amp.treble"), juce::dontSendNotification);
    ampKnobs[4].label.setText(tr("amp.presence"), juce::dontSendNotification);
    ampKnobs[5].label.setText(tr("amp.master"), juce::dontSendNotification);

    cabTitleLabel.setText(tr("cab.title"), juce::dontSendNotification);
    cabModelLabel.setText(tr("cab.model"), juce::dontSendNotification);
    cabBypassButton.setButtonText(tr("common.bypass"));
    loadIrButton.setButtonText(tr("cab.load_ir"));
    cabLevelKnob.label.setText(tr("cab.level"), juce::dontSendNotification);

    cabCombo.clear(juce::dontSendNotification);
    cabCombo.addItem(tr("cab.builtin_1x12"), 1);
    cabCombo.addItem(tr("cab.builtin_2x12"), 2);
    cabCombo.addItem(tr("cab.builtin_4x12_classic"), 3);
    cabCombo.addItem(tr("cab.builtin_4x12_modern"), 4);

    updatingUi = false;
    refreshFromEngine();
}

void AmplifierView::refreshFromEngine()
{
    updatingUi = true;
    const auto& amp = audioEngine.getAmplifier();
    modelCombo.setSelectedId(static_cast<int>(amp.getModel()) + 1, juce::dontSendNotification);
    ampBypassButton.setToggleState(amp.isBypassed(), juce::dontSendNotification);

    ampKnobs[0].slider.setValue(amp.getGain(), juce::dontSendNotification);
    ampKnobs[1].slider.setValue(amp.getBass(), juce::dontSendNotification);
    ampKnobs[2].slider.setValue(amp.getMiddle(), juce::dontSendNotification);
    ampKnobs[3].slider.setValue(amp.getTreble(), juce::dontSendNotification);
    ampKnobs[4].slider.setValue(amp.getPresence(), juce::dontSendNotification);
    ampKnobs[5].slider.setValue(amp.getMaster(), juce::dontSendNotification);

    const auto& cab = audioEngine.getCabinet();
    cabBypassButton.setToggleState(cab.isBypassed(), juce::dontSendNotification);
    cabLevelKnob.slider.setValue(cab.getLevel() * 100.0, juce::dontSendNotification);

    if (cab.getSelectedCabinet() == BuiltinCabinet::CustomIR)
    {
        cabCombo.setSelectedId(0, juce::dontSendNotification);
        cabIrStatusLabel.setText(tr("cab.custom_ir", cab.getCustomIrFile().getFileName()), juce::dontSendNotification);
    }
    else
    {
        cabCombo.setSelectedId(static_cast<int>(cab.getSelectedCabinet()) + 1, juce::dontSendNotification);
        cabIrStatusLabel.setText("", juce::dontSendNotification);
    }

    updatingUi = false;
    repaint();
}

void AmplifierView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(42);

    auto ampPanel = area.removeFromTop(260).toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(ampPanel, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(ampPanel, 10.0f, 1.0f);

    area.removeFromTop(14);
    auto cabPanel = area.toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(cabPanel, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(cabPanel, 10.0f, 1.0f);
}

void AmplifierView::resized()
{
    auto area = getLocalBounds().reduced(20);
    titleLabel.setBounds(area.removeFromTop(34));
    area.removeFromTop(8);

    auto ampArea = area.removeFromTop(260).reduced(18);
    auto topBar = ampArea.removeFromTop(34);
    modelLabel.setBounds(topBar.removeFromLeft(120));
    modelCombo.setBounds(topBar.removeFromLeft(220));
    topBar.removeFromLeft(14);
    ampBypassButton.setBounds(topBar.removeFromLeft(105));

    ampArea.removeFromTop(20);
    const int knobW = (ampArea.getWidth() - 50) / 6;
    for (int i = 0; i < 6; ++i)
    {
        auto col = ampArea.removeFromLeft(knobW);
        ampKnobs[static_cast<size_t>(i)].label.setBounds(col.removeFromTop(22));
        ampKnobs[static_cast<size_t>(i)].slider.setBounds(col.removeFromTop(145));
        ampArea.removeFromLeft(10);
    }

    area.removeFromTop(14);
    auto cabArea = area.reduced(18);
    cabTitleLabel.setBounds(cabArea.removeFromTop(28));
    cabArea.removeFromTop(10);

    auto cabRight = cabArea.removeFromRight(170);
    cabLevelKnob.label.setBounds(cabRight.removeFromTop(22));
    cabLevelKnob.slider.setBounds(cabRight.removeFromTop(135));

    auto cabRow = cabArea.removeFromTop(34);
    cabModelLabel.setBounds(cabRow.removeFromLeft(120));
    cabCombo.setBounds(cabRow.removeFromLeft(240));
    cabRow.removeFromLeft(12);
    cabBypassButton.setBounds(cabRow.removeFromLeft(105));

    cabArea.removeFromTop(14);
    auto irRow = cabArea.removeFromTop(34);
    loadIrButton.setBounds(irRow.removeFromLeft(220));
    irRow.removeFromLeft(14);
    cabIrStatusLabel.setBounds(irRow);
}

} // namespace mcamp
