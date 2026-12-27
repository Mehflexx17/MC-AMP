#include "Audio/AsioBridge.h"
#include "StudioDeviceSettings.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace mcamp
{
class StudioApplication final : public juce::JUCEApplication, private juce::Timer
{
public:
    StudioApplication()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "MC AMP FX";
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        properties.setStorageParameters(options);
    }

    const juce::String getApplicationName() override { return "MC AMP FX"; }
    const juce::String getApplicationVersion() override { return MC_AMP_VERSION_STR; }

    void initialise(const juce::String&) override
    {
        auto holder = std::make_unique<juce::StandalonePluginHolder>(
            properties.getUserSettings(), false, juce::String{}, nullptr);
        if (auto asio = createWindowsAsioDeviceType())
        {
            holder->deviceManager.addAudioDeviceType(std::move(asio));
            holder->reloadAudioDeviceState(true, {}, nullptr);
        }

        window = std::make_unique<juce::StandaloneFilterWindow>(
            getApplicationName(), juce::Colour(0xff101113), std::move(holder));
        if (auto* settings = properties.getUserSettings())
        {
            const auto winState = settings->getValue("windowState");
            if (winState.isNotEmpty())
                window->restoreWindowStateFromString(winState);
        }
        openStudioDeviceSettings = [this]
        {
            if (window != nullptr)
            {
                window->getPluginHolder()->showAudioSettingsDialog();
                saveAllSettings();
            }
        };
        window->setVisible(true);
        startTimer(3000);
    }

    void systemRequestedQuit() override
    {
        stopTimer();
        saveAllSettings();
        juce::JUCEApplication::systemRequestedQuit();
    }

    void shutdown() override
    {
        stopTimer();
        saveAllSettings();
        openStudioDeviceSettings = {};
        window.reset();
        properties.saveIfNeeded();
    }

private:
    void timerCallback() override { saveAllSettings(); }

    void saveAllSettings()
    {
        if (window != nullptr)
        {
            window->getPluginHolder()->saveAudioDeviceState();
            window->getPluginHolder()->savePluginState();
            if (auto* settings = properties.getUserSettings())
                settings->setValue("windowState", window->getWindowStateAsString());
        }
        if (auto* settings = properties.getUserSettings())
            settings->save();
    }

    juce::ApplicationProperties properties;
    std::unique_ptr<juce::StandaloneFilterWindow> window;
};
}

JUCE_CREATE_APPLICATION_DEFINE(mcamp::StudioApplication)
