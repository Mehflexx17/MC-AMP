#include "MainComponent.h"
#include "AmplifierView.h"
#include "MidiView.h"
#include "PresetsView.h"
#include "SettingsView.h"
#include "Settings/AppSettings.h"
#include "Settings/UpdateChecker.h"

namespace mcamp
{
namespace
{
constexpr int toolbarHeight = 56;
constexpr int statusHeight = 28;
}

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

    // Updates are requested explicitly from Settings; never terminate a recording.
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
    githubPromoButton.setButtonText("GitHub");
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

    auto topBar = getLocalBounds().removeFromTop(toolbarHeight);
    g.setColour(juce::Colour(0xff16191d));
    g.fillRect(topBar);
    g.setColour(Theme::borderSubtle);
    g.drawHorizontalLine(toolbarHeight - 1, 0.0f, static_cast<float>(getWidth()));
    g.setColour(Theme::textPrimary);
    g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    g.drawText("MC AMP", topBar.reduced(16, 0).removeFromLeft(125), juce::Justification::centredLeft);

    auto bottomBar = getLocalBounds().removeFromBottom(statusHeight);
    g.setColour(juce::Colour(0xff101316));
    g.fillRect(bottomBar);
    g.setColour(Theme::borderStrong);
    g.drawHorizontalLine(bottomBar.getY(), 0.0f, static_cast<float>(getWidth()));
}

void MainComponent::resized()
{
    auto bounds = getLocalBounds();
    auto topBar = bounds.removeFromTop(toolbarHeight).reduced(10, 8);
    topBar.removeFromLeft(142);

    langQuickButton.setBounds(topBar.removeFromRight(66));
    topBar.removeFromRight(8);

    const int btnWidth = 86;
    for (int i = 0; i < 4; ++i)
    {
        navButtons[static_cast<size_t>(i)].setBounds(topBar.removeFromLeft(btnWidth));
        topBar.removeFromLeft(4);
    }

    const int meterWidth = juce::jlimit(82, 145, (topBar.getWidth() - 112) / 2);
    miniOutMeter.setBounds(topBar.removeFromRight(meterWidth));
    topBar.removeFromRight(6);
    miniInMeter.setBounds(topBar.removeFromRight(meterWidth));
    topBar.removeFromRight(8);
    tunerQuickButton.setBounds(topBar.removeFromRight(98));

    auto bottomBar = bounds.removeFromBottom(statusHeight).reduced(10, 2);
    versionLabel.setBounds(bottomBar.removeFromRight(86));
    githubPromoButton.setBounds(bottomBar.removeFromRight(70));
    statusLabel.setBounds(bottomBar);

    for (auto& v : views)
        v->setBounds(bounds);
}

} // namespace mcamp
