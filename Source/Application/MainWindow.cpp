#include "MainWindow.h"
#include "UI/MainComponent.h"
#include "Settings/AppSettings.h"

namespace mcamp
{

MainWindow::MainWindow(const juce::String& name)
    : DocumentWindow(name,
                     juce::Colour(0xFF14171C),
                     DocumentWindow::allButtons)
{
    setUsingNativeTitleBar(true);
    setContentOwned(new MainComponent(), true);

    setResizable(true, true);
    setResizeLimits(960, 620, 3840, 2160);

    auto& settings = AppSettings::getInstance();
    centreWithSize(settings.getWindowWidth(), settings.getWindowHeight());
    setVisible(true);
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
