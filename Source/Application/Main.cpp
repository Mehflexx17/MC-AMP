#include <juce_gui_basics/juce_gui_basics.h>
#include "MainWindow.h"
#include "Settings/AppSettings.h"

namespace mcamp
{

class McAmpApplication : public juce::JUCEApplication
{
public:
    McAmpApplication() = default;

    const juce::String getApplicationName() override       { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override             { return false; }

    void initialise(const juce::String& /*commandLine*/) override
    {
        AppSettings::getInstance().load();
        mainWindow = std::make_unique<MainWindow>(getApplicationName());
    }

    void shutdown() override
    {
        mainWindow.reset();
        AppSettings::getInstance().save();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    std::unique_ptr<MainWindow> mainWindow;
};

} // namespace mcamp

START_JUCE_APPLICATION(mcamp::McAmpApplication)
