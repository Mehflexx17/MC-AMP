#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <unordered_map>

namespace mcamp
{

enum class Language
{
    Turkish = 0,
    English = 1
};

class LocalizationManager : public juce::ChangeBroadcaster
{
public:
    static LocalizationManager& getInstance();

    void setLanguage(Language lang);
    Language getLanguage() const noexcept { return currentLanguage; }

    juce::String getLanguageCode() const noexcept;
    void setLanguageFromCode(const juce::String& code);

    juce::String translate(const juce::String& key) const;
    juce::String translate(const juce::String& key, const juce::String& arg1) const;
    juce::String translate(const juce::String& key, const juce::String& arg1, const juce::String& arg2) const;

    bool hasKey(const juce::String& key) const;
    juce::StringArray getAllKeys() const;

private:
    LocalizationManager();
    void initializeDictionaries();

    Language currentLanguage = Language::Turkish;
    std::unordered_map<juce::String, juce::String> turkishStrings;
    std::unordered_map<juce::String, juce::String> englishStrings;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LocalizationManager)
};

inline juce::String tr(const juce::String& key)
{
    return LocalizationManager::getInstance().translate(key);
}

inline juce::String tr(const juce::String& key, const juce::String& arg1)
{
    return LocalizationManager::getInstance().translate(key, arg1);
}

inline juce::String tr(const juce::String& key, const juce::String& arg1, const juce::String& arg2)
{
    return LocalizationManager::getInstance().translate(key, arg1, arg2);
}

} // namespace mcamp
