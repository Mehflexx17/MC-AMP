#include "MainComponent.h"
#include "HomeView.h"
#include "AmplifierView.h"
#include "EffectsView.h"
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
        if (auto* h = dynamic_cast<HomeView*>(views[1].get())) h->syncFromEngine();
        if (auto* e = dynamic_cast<EffectsView*>(views[2].get())) e->refreshChain();
    };

    midiController.onProgramChange = [this, syncAllViews](int prog)
    {
        juce::String err;
        if (presetManager.loadPresetByIndex(prog, err))
            syncAllViews();
    };

    for (int i = 0; i < 6; ++i)
    {
        navButtons[i].setClickingTogglesState(false);
        navButtons[i].onClick = [this, i] { selectSection(i); };
        addAndMakeVisible(navButtons[i]);
    }

    views[0] = std::make_unique<AmplifierView>(audioEngine, presetManager);
    views[1] = std::make_unique<HomeView>(audioEngine, midiController, presetManager, [this](int idx) { selectSection(idx); });
    views[2] = std::make_unique<EffectsView>(audioEngine);
    views[3] = std::make_unique<MidiView>(midiController);
    views[4] = std::make_unique<PresetsView>(presetManager, syncAllViews);
    views[5] = std::make_unique<SettingsView>(audioEngine);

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
    navButtons[1].setButtonText(tr("home.audio_status").upToFirstOccurrenceOf(" ", false, false) + " / " + tr("home.title").upToFirstOccurrenceOf(" ", false, false));
    navButtons[2].setButtonText(tr("nav.effects"));
    navButtons[3].setButtonText(tr("nav.midi"));
    navButtons[4].setButtonText(tr("nav.presets"));
    navButtons[5].setButtonText(tr("nav.settings"));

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
    if (index < 0 || index >= 6)
        return;

    activeSection = index;
    for (int i = 0; i < 6; ++i)
    {
        navButtons[i].setToggleState(i == activeSection, juce::dontSendNotification);
        views[i]->setVisible(i == activeSection);
    }
    repaint();
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(Theme::bgBase);

    auto topBar = getLocalBounds().removeFromTop(62);
    g.setColour(Theme::bgDarkest);
    g.fillRect(topBar);

    g.setColour(Theme::borderSubtle);
    g.drawLine(0.0f, 62.0f, static_cast<float>(getWidth()), 62.0f, 1.0f);

    auto logoBounds = topBar.reduced(16, 10).removeFromLeft(160).toFloat();
    LookAndFeel_McAmp::drawMcAmpLogo(g, logoBounds);

    auto bottomBar = getLocalBounds().removeFromBottom(40);
    g.setColour(Theme::bgDarkest);
    g.fillRect(bottomBar);
    g.setColour(Theme::borderSubtle);
    g.drawLine(0.0f, static_cast<float>(bottomBar.getY()), static_cast<float>(getWidth()), static_cast<float>(bottomBar.getY()), 1.0f);
}

void MainComponent::resized()
{
    auto bounds = getLocalBounds();
    auto topBar = bounds.removeFromTop(62);
    topBar.removeFromLeft(184);
    topBar.reduce(12, 13);

    langQuickButton.setBounds(topBar.removeFromRight(84));
    topBar.removeFromRight(8);

    const int btnWidth = juce::jlimit(85, 130, (topBar.getWidth() - 50) / 6);
    for (int i = 0; i < 6; ++i)
    {
        navButtons[i].setBounds(topBar.removeFromLeft(btnWidth));
        topBar.removeFromLeft(8);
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
