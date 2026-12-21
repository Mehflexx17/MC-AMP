#pragma once

#include <juce_core/juce_core.h>

namespace mcamp
{

class AppSettings
{
public:
    static AppSettings& getInstance();

    void load();
    void save() const;

    void setSettingsFileForTesting(const juce::File& file);

    // Language
    juce::String getLanguageCode() const { return languageCode; }
    void setLanguageCode(const juce::String& code);

    // UI
    float getUiScale() const noexcept { return uiScale; }
    void setUiScale(float scale);

    juce::String getThemeName() const { return themeName; }
    void setThemeName(const juce::String& name);

    int getWindowWidth() const noexcept { return windowWidth; }
    int getWindowHeight() const noexcept { return windowHeight; }
    void setWindowSize(int w, int h);

    // Audio
    bool getAutoConnectAudio() const noexcept { return autoConnectAudio; }
    void setAutoConnectAudio(bool enabled);

    juce::String getAudioSetupXml() const { return audioSetupXml; }
    void setAudioSetupXml(const juce::String& xml);

    // MIDI
    juce::String getMidiInputDeviceId() const { return midiInputDeviceId; }
    void setMidiInputDeviceId(const juce::String& id);

    // Presets
    juce::File getPresetDirectory() const;
    void setPresetDirectory(const juce::File& dir);

    juce::File getAppDataDirectory() const;

private:
    AppSettings();
    juce::File getSettingsFile() const;

    juce::File customSettingsFile;

    juce::String languageCode = "tr";
    float uiScale = 1.0f;
    juce::String themeName = "charcoal_orange";
    int windowWidth = 1280;
    int windowHeight = 800;

    bool autoConnectAudio = true;
    juce::String audioSetupXml;
    juce::String midiInputDeviceId;
    juce::String presetDirectoryPath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AppSettings)
};

} // namespace mcamp
