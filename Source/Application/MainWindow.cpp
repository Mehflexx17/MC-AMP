#include "MainWindow.h"
#include "UI/MainComponent.h"
#include "Settings/AppSettings.h"

namespace mcamp
{

namespace
{
juce::Image createMcaTaskbarIcon()
{
    juce::Image img(juce::Image::ARGB, 128, 128, true);
    juce::Graphics g(img);
    g.fillAll(juce::Colours::white);
    g.setColour(juce::Colour(0xFF2D3340));
    g.drawRect(0.0f, 0.0f, 128.0f, 128.0f, 5.0f);
    g.setColour(juce::Colours::black);
    g.setFont(juce::FontOptions(44.0f, juce::Font::bold));
    g.drawText("MCA", 0, 0, 128, 128, juce::Justification::centred, false);
    return img;
}
} // namespace

MainWindow::MainWindow(const juce::String& name)
    : DocumentWindow(name,
                     juce::Colour(0xFF14171C),
                     DocumentWindow::allButtons)
{
    setUsingNativeTitleBar(true);
    setIcon(createMcaTaskbarIcon());
    setContentOwned(new MainComponent(), true);

    setResizable(true, true);
    setResizeLimits(960, 620, 3840, 2160);

    auto& settings = AppSettings::getInstance();
    centreWithSize(settings.getWindowWidth(), settings.getWindowHeight());
    setVisible(true);

    if (auto* peer = getPeer())
        peer->setIcon(createMcaTaskbarIcon());
}

MainWindow::~MainWindow() = default;

void MainWindow::closeButtonPressed()
{
    AppSettings::getInstance().setWindowSize(getWidth(), getHeight());
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}

void MainWindow::resized()
{
    DocumentWindow::resized();
}

} // namespace mcamp
