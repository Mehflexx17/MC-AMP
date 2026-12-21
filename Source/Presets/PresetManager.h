#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <vector>

namespace mcamp
{

class AudioEngine;

struct PresetInfo
{
    juce::String name;
    juce::String category;
    bool favorite = false;
    juce::File file;
};

class PresetManager : public juce::ChangeBroadcaster
{
public:
    explicit PresetManager(AudioEngine& audioEngineIn);

    void initialise();
    void setCustomDirectoryForTesting(const juce::File& dir);

    std::vector<PresetInfo> getAllPresets() const;
    std::vector<PresetInfo> getFilteredPresets(const juce::String& searchText,
                                               const juce::String& category,
                                               bool favoritesOnly) const;
    juce::StringArray getCategories() const;

    bool savePreset(const juce::String& name, const juce::String& category, bool favorite = false);
    bool loadPreset(const juce::File& file, juce::String& errorOut);
    bool loadPresetByIndex(int index, juce::String& errorOut);
    bool deletePreset(const juce::File& file);
    bool renamePreset(const juce::File& file, const juce::String& newName);
    bool duplicatePreset(const juce::File& file);
    bool toggleFavorite(const juce::File& file);

    bool exportPreset(const juce::File& sourceFile, const juce::File& destFile);
    bool importPreset(const juce::File& sourceFile, juce::String& errorOut);

    juce::String getCurrentPresetName() const { return currentPresetName; }

    void createFactoryPresetsIfEmpty();

private:
    juce::File getPresetDirectory() const;
    static juce::String sanitizeFileName(const juce::String& name);
    juce::var buildCurrentStateJson(const juce::String& name, const juce::String& category, bool favorite) const;
    bool applyStateJson(const juce::var& json, juce::String& errorOut);

    AudioEngine& audioEngine;
    juce::File customDir;
    juce::String currentPresetName = "Clean Studio";

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetManager)
};

} // namespace mcamp
