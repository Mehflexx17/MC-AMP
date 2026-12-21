#include "AppSettings.h"
#include "Localization/LocalizationManager.h"

namespace mcamp
{

AppSettings& AppSettings::getInstance()
{
    static AppSettings instance;
    return instance;
}

AppSettings::AppSettings()
{
    load();
}

juce::File AppSettings::getAppDataDirectory() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("MC AMP");
    if (!dir.exists())
        dir.createDirectory();
    return dir;
}

juce::File AppSettings::getSettingsFile() const
{
    if (customSettingsFile != juce::File())
        return customSettingsFile;
    return getAppDataDirectory().getChildFile("settings.json");
}

void AppSettings::setSettingsFileForTesting(const juce::File& file)
{
    customSettingsFile = file;
}

void AppSettings::load()
{
    auto file = getSettingsFile();
    if (!file.existsAsFile())
    {
        LocalizationManager::getInstance().setLanguageFromCode(languageCode);
        return;
    }

    auto parsed = juce::JSON::parse(file);
    if (!parsed.isObject())
        return;

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return;

    if (obj->hasProperty("language"))
        languageCode = obj->getProperty("language").toString();
    if (obj->hasProperty("uiScale"))
        uiScale = juce::jlimit(0.75f, 1.75f, static_cast<float>(obj->getProperty("uiScale")));
    if (obj->hasProperty("theme"))
        themeName = obj->getProperty("theme").toString();
    if (obj->hasProperty("windowWidth"))
        windowWidth = juce::jlimit(900, 3840, static_cast<int>(obj->getProperty("windowWidth")));
    if (obj->hasProperty("windowHeight"))
        windowHeight = juce::jlimit(600, 2160, static_cast<int>(obj->getProperty("windowHeight")));
    if (obj->hasProperty("autoConnectAudio"))
        autoConnectAudio = static_cast<bool>(obj->getProperty("autoConnectAudio"));
    if (obj->hasProperty("audioSetupXml"))
        audioSetupXml = obj->getProperty("audioSetupXml").toString();
    if (obj->hasProperty("midiInputDeviceId"))
        midiInputDeviceId = obj->getProperty("midiInputDeviceId").toString();
    if (obj->hasProperty("presetDirectory"))
        presetDirectoryPath = obj->getProperty("presetDirectory").toString();

    LocalizationManager::getInstance().setLanguageFromCode(languageCode);
}

void AppSettings::save() const
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("version", 1);
    obj->setProperty("language", languageCode);
    obj->setProperty("uiScale", uiScale);
    obj->setProperty("theme", themeName);
    obj->setProperty("windowWidth", windowWidth);
    obj->setProperty("windowHeight", windowHeight);
    obj->setProperty("autoConnectAudio", autoConnectAudio);
    obj->setProperty("audioSetupXml", audioSetupXml);
    obj->setProperty("midiInputDeviceId", midiInputDeviceId);
    obj->setProperty("presetDirectory", presetDirectoryPath);

    juce::var json(obj);
    auto file = getSettingsFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText(juce::JSON::toString(json, false));
}

void AppSettings::setLanguageCode(const juce::String& code)
{
    languageCode = code.equalsIgnoreCase("en") ? "en" : "tr";
    LocalizationManager::getInstance().setLanguageFromCode(languageCode);
    save();
}

void AppSettings::setUiScale(float scale)
{
    uiScale = juce::jlimit(0.75f, 1.75f, scale);
    save();
}

void AppSettings::setThemeName(const juce::String& name)
{
    themeName = name;
    save();
}

void AppSettings::setWindowSize(int w, int h)
{
    windowWidth = juce::jlimit(900, 3840, w);
    windowHeight = juce::jlimit(600, 2160, h);
    save();
}

void AppSettings::setAutoConnectAudio(bool enabled)
{
    autoConnectAudio = enabled;
    save();
}

void AppSettings::setAudioSetupXml(const juce::String& xml)
{
    audioSetupXml = xml;
    save();
}

void AppSettings::setMidiInputDeviceId(const juce::String& id)
{
    midiInputDeviceId = id;
    save();
}

juce::File AppSettings::getPresetDirectory() const
{
    if (presetDirectoryPath.isNotEmpty())
    {
        juce::File dir(presetDirectoryPath);
        if (!dir.exists())
            dir.createDirectory();
        return dir;
    }

    auto defaultDir = getAppDataDirectory().getChildFile("Presets");
    if (!defaultDir.exists())
        defaultDir.createDirectory();
    return defaultDir;
}

void AppSettings::setPresetDirectory(const juce::File& dir)
{
    presetDirectoryPath = dir.getFullPathName();
    if (!dir.exists())
        dir.createDirectory();
    save();
}

} // namespace mcamp
