#include <juce_core/juce_core.h>
#include "Localization/LocalizationManager.h"

namespace mcamp::tests
{

class LocalizationTests : public juce::UnitTest
{
public:
    LocalizationTests() : UnitTest("LocalizationTests", "MC AMP") {}

    void runTest() override
    {
        beginTest("Default language is Turkish");
        auto& loc = LocalizationManager::getInstance();
        loc.setLanguage(Language::Turkish);
        expectEquals(loc.getLanguageCode(), juce::String("tr"));
        expectEquals(loc.translate("nav.home"), juce::String::fromUTF8("ANA SAYFA"));
        expectEquals(loc.translate("nav.amplifier"), juce::String::fromUTF8("AMFİ"));

        beginTest("Switch to English dynamically");
        loc.setLanguage(Language::English);
        expectEquals(loc.getLanguageCode(), juce::String("en"));
        expectEquals(loc.translate("nav.home"), juce::String("HOME"));
        expectEquals(loc.translate("nav.amplifier"), juce::String("AMPLIFIER"));

        beginTest("All registered keys have both Turkish and English translations");
        for (const auto& key : loc.getAllKeys())
        {
            expect(loc.hasKey(key), "Missing translation for key: " + key);
            loc.setLanguage(Language::Turkish);
            expect(!loc.translate(key).startsWith("["), "Missing TR for: " + key);
            loc.setLanguage(Language::English);
            expect(!loc.translate(key).startsWith("["), "Missing EN for: " + key);
        }

        // Restore default
        loc.setLanguage(Language::Turkish);
    }
};

static LocalizationTests localizationTests;

} // namespace mcamp::tests
