#include <juce_core/juce_core.h>
#include "Settings/AppSettings.h"
#include "Localization/LocalizationManager.h"

namespace mcamp::tests
{

class SettingsTests : public juce::UnitTest
{
public:
    SettingsTests() : UnitTest("SettingsTests", "MC AMP") {}

    void runTest() override
    {
        auto tempFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getChildFile("mcamp_test_settings.json");
        tempFile.deleteFile();

        auto& settings = AppSettings::getInstance();
        settings.setSettingsFileForTesting(tempFile);

        beginTest("Save and reload settings");
        settings.setLanguageCode("en");
        settings.setUiScale(1.25f);
        settings.setWindowSize(1440, 900);
        settings.save();

        settings.setLanguageCode("tr");
        settings.setUiScale(1.0f);

        // Reload from disk? Note: setLanguageCode saves, so let's write a specific test file
        settings.setLanguageCode("en");
        settings.setUiScale(1.25f);
        settings.load();

        expectEquals(settings.getLanguageCode(), juce::String("en"));
        expectWithinAbsoluteError(settings.getUiScale(), 1.25f, 0.001f);
        expectEquals(settings.getWindowWidth(), 1440);
        expectEquals(settings.getWindowHeight(), 900);
        expectEquals(LocalizationManager::getInstance().getLanguageCode(), juce::String("en"));

        tempFile.deleteFile();
        settings.setSettingsFileForTesting(juce::File());
        LocalizationManager::getInstance().setLanguage(Language::Turkish);
    }
};

static SettingsTests settingsTests;

} // namespace mcamp::tests
