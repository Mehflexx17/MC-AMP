#include "MainComponent.h"
#include "AmplifierView.h"
#include "MidiView.h"
#include "PresetsView.h"
#include "SettingsView.h"
#include "Settings/AppSettings.h"

namespace mcamp
{

MainComponent::MainComponent()
{
    setLookAndFeel(&lookAndFeel);
    LocalizationManager::getInstance().addChangeListener(this);

    audioEngine.initialise();
    presetManager.initialise();
    midiController.initialise();

    auto syncAllViews = [this]
    {
        if (auto* a = dynamic_cast<AmplifierView*>(views[0].get())) a->refreshFromEngine();
    };

    midiController.onProgramChange = [this, syncAllViews](int prog)
    {
        juce::String err;
        if (presetManager.loadPresetByIndex(prog, err))
            syncAllViews();
    };

    for (int i = 0; i < 4; ++i)
    {
        navButtons[static_cast<size_t>(i)].setClickingTogglesState(false);
        navButtons[static_cast<size_t>(i)].onClick = [this, i] { selectSection(i); };
        addAndMakeVisible(navButtons[static_cast<size_t>(i)]);
    }

    views[0] = std::make_unique<AmplifierView>(audioEngine, presetManager);
    views[1] = std::make_unique<PresetsView>(presetManager, syncAllViews);
    views[2] = std::make_unique<MidiView>(midiController);
    views[3] = std::make_unique<SettingsView>(audioEngine);

    for (auto& v : views)
        addChildComponent(*v);

    langQuickButton.onClick = []
    {
        const auto cur = LocalizationManager::getInstance().getLanguage();
        AppSettings::getInstance().setLanguageCode(cur == Language::Turkish ? "en" : "tr");
    };
    addAndMakeVisible(langQuickButton);

    addAndMakeVisible(miniInMeter);
    addAndMakeVisible(miniOutMeter);

    tunerQuickButton.onClick = [this]
    {
        selectSection(0);
        if (auto* a = dynamic_cast<AmplifierView*>(views[0].get()))
            a->openTunerStage();
    };
    addAndMakeVisible(tunerQuickButton);

    statusLabel.setFont(juce::FontOptions(11.5f));
    statusLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(statusLabel);

    githubPromoButton.setURL(juce::URL("https://github.com/Mehflexx17/MC-AMP"));
    githubPromoButton.setColour(juce::HyperlinkButton::textColourId, Theme::accentOrange);
    githubPromoButton.setFont(juce::FontOptions(12.0f, juce::Font::bold), false);
    addAndMakeVisible(githubPromoButton);

    versionLabel.setFont(juce::FontOptions(11.5f));
    versionLabel.setColour(juce::Label::textColourId, Theme::textMuted);
    versionLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(versionLabel);

    updateTexts();
    selectSection(0);
    startTimerHz(25);
}

MainComponent::~MainComponent()
{
    stopTimer();
    midiController.shutdown();
    audioEngine.shutdown();
    LocalizationManager::getInstance().removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void MainComponent::timerCallback()
{
    miniInMeter.setLevels(audioEngine.getInputLevelL(), audioEngine.getInputLevelR(), audioEngine.isInputClipping());
    miniOutMeter.setLevels(audioEngine.getOutputLevelL(), audioEngine.getOutputLevelR(), audioEngine.isOutputClipping());

    audioEngine.getTuner().updatePitch();
    const auto note = audioEngine.getTuner().getNoteName();
    tunerQuickButton.setButtonText("TUNER: " + note);
}

void MainComponent::changeListenerCallback(juce::ChangeBroadcaster*)
{
    updateTexts();
}

void MainComponent::updateTexts()
{
    navButtons[0].setButtonText(tr("nav.home"));
    navButtons[1].setButtonText(tr("nav.presets"));
    navButtons[2].setButtonText(tr("nav.midi"));
    navButtons[3].setButtonText(tr("nav.settings"));

    const bool isTr = LocalizationManager::getInstance().getLanguage() == Language::Turkish;
    langQuickButton.setButtonText(isTr ? "TR / EN" : "EN / TR");
    miniInMeter.setTitle("IN");
    miniOutMeter.setTitle("OUT");
    statusLabel.setText(tr("app.ready"), juce::dontSendNotification);
    githubPromoButton.setButtonText(tr("footer.github_promo"));
    versionLabel.setText(tr("app.version", MC_AMP_VERSION_STR), juce::dontSendNotification);
    repaint();
}

void MainComponent::selectSection(int index)
{
    if (index < 0 || index >= 4)
        return;

    activeSection = index;
    for (int i = 0; i < 4; ++i)
    {
        navButtons[static_cast<size_t>(i)].setToggleState(i == activeSection, juce::dontSendNotification);
        views[static_cast<size_t>(i)]->setVisible(i == activeSection);
    }
    repaint();
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(Theme::bgBase);

    auto topBar = getLocalBounds().removeFromTop(48);
    g.setColour(juce::Colour(0xFF0B0D10));
    g.fillRect(topBar);

    g.setColour(Theme::borderSubtle);
    g.drawLine(0.0f, 48.0f, static_cast<float>(getWidth()), 48.0f, 1.0f);

    auto logoBounds = topBar.reduced(14, 6).removeFromLeft(150).toFloat();
    LookAndFeel_McAmp::drawMcAmpLogo(g, logoBounds);

    auto bottomBar = getLocalBounds().removeFromBottom(40);
    g.setColour(juce::Colour(0xFF0B0D10));
    g.fillRect(bottomBar);
    g.setColour(Theme::borderSubtle);
    g.drawLine(0.0f, static_cast<float>(bottomBar.getY()), static_cast<float>(getWidth()), static_cast<float>(bottomBar.getY()), 1.0f);
}

void MainComponent::resized()
{
    auto bounds = getLocalBounds();
    auto topBar = bounds.removeFromTop(48);
    topBar.removeFromLeft(175);
    topBar.reduce(10, 9);

    langQuickButton.setBounds(topBar.removeFromRight(80));
    topBar.removeFromRight(10);

    const int btnWidth = 115;
    for (int i = 0; i < 4; ++i)
    {
        navButtons[static_cast<size_t>(i)].setBounds(topBar.removeFromLeft(btnWidth));
        topBar.removeFromLeft(6);
    }

    auto bottomBar = bounds.removeFromBottom(40).reduced(12, 4);
    miniInMeter.setBounds(bottomBar.removeFromLeft(130));
    bottomBar.removeFromLeft(8);
    tunerQuickButton.setBounds(bottomBar.removeFromLeft(105));
    bottomBar.removeFromLeft(8);
    miniOutMeter.setBounds(bottomBar.removeFromRight(130));
    bottomBar.removeFromRight(10);
    versionLabel.setBounds(bottomBar.removeFromRight(95));
    statusLabel.setBounds(bottomBar.removeFromLeft(60));
    githubPromoButton.setBounds(bottomBar);

    for (auto& v : views)
        v->setBounds(bounds);
}

} // namespace mcamp
