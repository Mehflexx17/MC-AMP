#include "PresetManager.h"
#include "Audio/AudioEngine.h"
#include "Settings/AppSettings.h"
#include "Localization/LocalizationManager.h"

namespace mcamp
{

PresetManager::PresetManager(AudioEngine& audioEngineIn)
    : audioEngine(audioEngineIn)
{
}

void PresetManager::initialise()
{
    createFactoryPresetsIfEmpty();
}

void PresetManager::setCustomDirectoryForTesting(const juce::File& dir)
{
    customDir = dir;
    if (!customDir.exists())
        customDir.createDirectory();
}

juce::File PresetManager::getPresetDirectory() const
{
    if (customDir != juce::File())
        return customDir;
    return AppSettings::getInstance().getPresetDirectory();
}

juce::String PresetManager::sanitizeFileName(const juce::String& name)
{
    auto clean = name.trim();
    for (juce::juce_wchar c : juce::String("\\/:*?\"<>|"))
        clean = clean.replaceCharacter(c, '_');
    return clean.isEmpty() ? "Preset" : clean;
}

std::vector<PresetInfo> PresetManager::getAllPresets() const
{
    std::vector<PresetInfo> list;
    auto dir = getPresetDirectory();
    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.mcamp.json");
    files.sort();

    for (const auto& f : files)
    {
        auto parsed = juce::JSON::parse(f);
        if (auto* obj = parsed.getDynamicObject())
        {
            PresetInfo info;
            info.name = obj->hasProperty("name") ? obj->getProperty("name").toString() : f.getFileNameWithoutExtension();
            info.category = obj->hasProperty("category") ? obj->getProperty("category").toString() : "Custom";
            info.favorite = obj->hasProperty("favorite") ? static_cast<bool>(obj->getProperty("favorite")) : false;
            info.file = f;
            list.push_back(std::move(info));
        }
    }
    return list;
}

std::vector<PresetInfo> PresetManager::getFilteredPresets(const juce::String& searchText,
                                                          const juce::String& category,
                                                          bool favoritesOnly) const
{
    std::vector<PresetInfo> out;
    const auto q = searchText.trim().toLowerCase();
    for (const auto& p : getAllPresets())
    {
        if (favoritesOnly && !p.favorite)
            continue;
        if (category.isNotEmpty() && category != tr("presets.all") && p.category != category)
            continue;
        if (q.isNotEmpty() && !p.name.toLowerCase().contains(q) && !p.category.toLowerCase().contains(q))
            continue;
        out.push_back(p);
    }
    return out;
}

juce::StringArray PresetManager::getCategories() const
{
    juce::StringArray cats;
    cats.add("Clean");
    cats.add("Blues");
    cats.add("Classic Rock");
    cats.add("Hard Rock");
    cats.add("Heavy Metal");
    cats.add("Modern Metal");
    cats.add("Ambient");
    cats.add("Custom");
    return cats;
}

juce::var PresetManager::buildCurrentStateJson(const juce::String& name, const juce::String& category, bool favorite) const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("version", 1);
    root->setProperty("name", name);
    root->setProperty("category", category);
    root->setProperty("favorite", favorite);
    root->setProperty("inputGainDb", audioEngine.getInputGainDb());
    root->setProperty("outputGainDb", audioEngine.getOutputGainDb());
    root->setProperty("masterVolume", audioEngine.getMasterVolume());
    root->setProperty("amplifier", audioEngine.getAmplifier().toJson());
    root->setProperty("cabinet", audioEngine.getCabinet().toJson());
    root->setProperty("effectsChain", audioEngine.getEffectsChain().toJson());
    return juce::var(root);
}

bool PresetManager::applyStateJson(const juce::var& json, juce::String& errorOut)
{
    auto* root = json.getDynamicObject();
    if (root == nullptr || !root->hasProperty("version"))
    {
        errorOut = tr("err.preset_invalid");
        return false;
    }

    if (root->hasProperty("inputGainDb"))
        audioEngine.setInputGainDb(static_cast<float>(root->getProperty("inputGainDb")));
    if (root->hasProperty("outputGainDb"))
        audioEngine.setOutputGainDb(static_cast<float>(root->getProperty("outputGainDb")));
    if (root->hasProperty("masterVolume"))
        audioEngine.setMasterVolume(static_cast<float>(root->getProperty("masterVolume")));

    if (root->hasProperty("amplifier"))
        audioEngine.getAmplifier().fromJson(root->getProperty("amplifier"));
    if (root->hasProperty("cabinet"))
        audioEngine.getCabinet().fromJson(root->getProperty("cabinet"));
    if (root->hasProperty("effectsChain"))
        audioEngine.getEffectsChain().fromJson(root->getProperty("effectsChain"));

    currentPresetName = root->hasProperty("name") ? root->getProperty("name").toString() : "Untitled";
    sendChangeMessage();
    return true;
}

bool PresetManager::savePreset(const juce::String& name, const juce::String& category, bool favorite)
{
    const auto safeName = sanitizeFileName(name);
    auto file = getPresetDirectory().getChildFile(safeName + ".mcamp.json");
    auto json = buildCurrentStateJson(name.trim(), category.isEmpty() ? "Custom" : category, favorite);
    if (file.replaceWithText(juce::JSON::toString(json, false)))
    {
        currentPresetName = name.trim();
        sendChangeMessage();
        return true;
    }
    return false;
}

bool PresetManager::loadPreset(const juce::File& file, juce::String& errorOut)
{
    if (!file.existsAsFile())
    {
        errorOut = tr("err.preset_load", file.getFileName());
        return false;
    }

    auto parsed = juce::JSON::parse(file);
    if (!parsed.isObject())
    {
        errorOut = tr("err.preset_invalid");
        return false;
    }

    return applyStateJson(parsed, errorOut);
}

bool PresetManager::loadPresetByIndex(int index, juce::String& errorOut)
{
    auto all = getAllPresets();
    if (index >= 0 && index < static_cast<int>(all.size()))
        return loadPreset(all[static_cast<size_t>(index)].file, errorOut);
    return false;
}

bool PresetManager::deletePreset(const juce::File& file)
{
    const bool ok = file.deleteFile();
    if (ok) sendChangeMessage();
    return ok;
}

bool PresetManager::renamePreset(const juce::File& file, const juce::String& newName)
{
    auto parsed = juce::JSON::parse(file);
    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr || newName.trim().isEmpty())
        return false;

    obj->setProperty("name", newName.trim());
    auto newFile = file.getParentDirectory().getChildFile(sanitizeFileName(newName) + ".mcamp.json");
    if (newFile != file && newFile.existsAsFile())
        return false;
    bool ok = newFile.replaceWithText(juce::JSON::toString(parsed, false));
    if (ok && newFile != file)
        ok = file.deleteFile();
    if (ok) sendChangeMessage();
    return ok;
}

bool PresetManager::duplicatePreset(const juce::File& file)
{
    auto parsed = juce::JSON::parse(file);
    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return false;

    const auto origName = obj->getProperty("name").toString();
    const auto copyName = origName + " Copy";
    obj->setProperty("name", copyName);
    auto copyFile = file.getParentDirectory().getChildFile(sanitizeFileName(copyName) + ".mcamp.json");
    const bool ok = copyFile.replaceWithText(juce::JSON::toString(parsed, false));
    if (ok) sendChangeMessage();
    return ok;
}

bool PresetManager::toggleFavorite(const juce::File& file)
{
    auto parsed = juce::JSON::parse(file);
    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return false;

    const bool fav = static_cast<bool>(obj->getProperty("favorite"));
    obj->setProperty("favorite", !fav);
    const bool ok = file.replaceWithText(juce::JSON::toString(parsed, false));
    if (ok) sendChangeMessage();
    return ok;
}

bool PresetManager::exportPreset(const juce::File& sourceFile, const juce::File& destFile)
{
    return sourceFile.copyFileTo(destFile);
}

bool PresetManager::importPreset(const juce::File& sourceFile, juce::String& errorOut)
{
    auto parsed = juce::JSON::parse(sourceFile);
    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr || !obj->hasProperty("version"))
    {
        errorOut = tr("err.preset_invalid");
        return false;
    }

    const auto name = obj->hasProperty("name") ? obj->getProperty("name").toString() : sourceFile.getFileNameWithoutExtension();
    auto dest = getPresetDirectory().getChildFile(sanitizeFileName(name) + ".mcamp.json");
    if (!dest.replaceWithText(juce::JSON::toString(parsed, false)))
    {
        errorOut = tr("err.preset_load", sourceFile.getFileName());
        return false;
    }
    sendChangeMessage();
    return true;
}

void PresetManager::createFactoryPresetsIfEmpty()
{
    if (!getAllPresets().empty())
        return;

    auto writeFactory = [&](const juce::String& name, const juce::String& category,
                            AmpModel ampModel, float gain, float bass, float mid, float treble, float pres, float master,
                            BuiltinCabinet cab, std::initializer_list<EffectType> fxs)
    {
        auto& amp = audioEngine.getAmplifier();
        amp.setModel(ampModel);
        amp.setBypassed(false);
        amp.setGain(gain);
        amp.setBass(bass);
        amp.setMiddle(mid);
        amp.setTreble(treble);
        amp.setPresence(pres);
        amp.setMaster(master);

        auto& c = audioEngine.getCabinet();
        c.selectBuiltinCabinet(cab);
        c.setBypassed(false);
        c.setLevel(1.0f);

        auto& chain = audioEngine.getEffectsChain();
        chain.clear();
        for (auto fx : fxs)
            chain.addEffect(fx);

        savePreset(name, category, false);
    };

    writeFactory("Clean Studio",       "Clean",        AmpModel::Clean,       3.0f, 5.2f, 4.8f, 6.0f, 5.5f, 7.0f, BuiltinCabinet::Cab2x12Studio,  { EffectType::Compressor, EffectType::Chorus, EffectType::Reverb });
    writeFactory("Clean Jazz Warm",    "Clean",        AmpModel::Clean,       2.2f, 6.4f, 5.8f, 3.8f, 4.0f, 7.2f, BuiltinCabinet::Cab1x12Vintage, { EffectType::Compressor, EffectType::Reverb });
    writeFactory("Crystal Chorus",     "Clean",        AmpModel::Clean,       2.8f, 4.8f, 4.4f, 7.0f, 6.5f, 7.0f, BuiltinCabinet::Cab2x12Studio,  { EffectType::Chorus, EffectType::Delay, EffectType::Reverb });
    writeFactory("Funky Strat",        "Clean",        AmpModel::Clean,       3.6f, 5.0f, 5.5f, 6.8f, 6.2f, 7.4f, BuiltinCabinet::Cab1x12Vintage, { EffectType::Compressor, EffectType::Phaser });

    writeFactory("Warm Blues",         "Blues",        AmpModel::Crunch,      4.8f, 5.8f, 6.2f, 5.4f, 5.0f, 6.8f, BuiltinCabinet::Cab1x12Vintage, { EffectType::Overdrive, EffectType::Reverb });
    writeFactory("Texas Crunch",       "Blues",        AmpModel::Crunch,      5.6f, 5.4f, 6.8f, 6.0f, 5.6f, 7.2f, BuiltinCabinet::Cab2x12Studio,  { EffectType::Overdrive, EffectType::Tremolo, EffectType::Reverb });
    writeFactory("Blues Lead",         "Blues",        AmpModel::Crunch,      6.5f, 5.6f, 7.0f, 5.8f, 5.5f, 7.0f, BuiltinCabinet::Cab2x12Studio,  { EffectType::Compressor, EffectType::Overdrive, EffectType::Delay });

    writeFactory("Vintage Classic",    "Classic Rock", AmpModel::ClassicRock, 6.2f, 5.5f, 6.5f, 6.2f, 5.8f, 7.0f, BuiltinCabinet::Cab4x12Classic, { EffectType::Overdrive, EffectType::Delay });
    writeFactory("70s Classic Crunch", "Classic Rock", AmpModel::ClassicRock, 5.8f, 5.8f, 6.8f, 6.0f, 5.4f, 7.2f, BuiltinCabinet::Cab4x12Classic, { EffectType::Phaser, EffectType::Reverb });
    writeFactory("British 80s",        "Classic Rock", AmpModel::ClassicRock, 7.4f, 5.2f, 6.4f, 6.8f, 6.4f, 7.0f, BuiltinCabinet::Cab4x12Classic, { EffectType::NoiseGate, EffectType::Chorus, EffectType::Delay });

    writeFactory("Arena Hard Rock",    "Hard Rock",    AmpModel::HighGain,    6.8f, 6.0f, 5.8f, 6.5f, 6.2f, 6.8f, BuiltinCabinet::Cab4x12Classic, { EffectType::NoiseGate, EffectType::Delay, EffectType::Reverb });
    writeFactory("Hard Rock Rhythm",   "Hard Rock",    AmpModel::HighGain,    7.4f, 6.2f, 5.6f, 6.4f, 6.0f, 6.8f, BuiltinCabinet::Cab4x12Modern,  { EffectType::NoiseGate, EffectType::Equalizer });

    writeFactory("Tight Heavy Metal",  "Heavy Metal",  AmpModel::HighGain,    8.2f, 6.4f, 4.5f, 7.0f, 6.8f, 6.5f, BuiltinCabinet::Cab4x12Modern,  { EffectType::NoiseGate, EffectType::Overdrive });
    writeFactory("Thrash Riff",        "Heavy Metal",  AmpModel::HighGain,    8.6f, 6.0f, 3.8f, 7.5f, 7.0f, 6.6f, BuiltinCabinet::Cab4x12Modern,  { EffectType::NoiseGate, EffectType::Distortion });

    writeFactory("Modern Djent Metal", "Modern Metal", AmpModel::ModernMetal, 8.8f, 5.8f, 4.0f, 7.4f, 7.2f, 6.6f, BuiltinCabinet::Cab4x12Modern,  { EffectType::NoiseGate, EffectType::Equalizer });
    writeFactory("Drop-A Chug",        "Modern Metal", AmpModel::ModernMetal, 9.2f, 5.5f, 4.6f, 7.8f, 7.4f, 6.5f, BuiltinCabinet::Cab4x12Modern,  { EffectType::NoiseGate, EffectType::Overdrive, EffectType::ParametricEQ });

    writeFactory("Shimmering Ambient", "Ambient",      AmpModel::Clean,       2.5f, 4.8f, 4.5f, 6.4f, 6.0f, 7.2f, BuiltinCabinet::Cab2x12Studio,  { EffectType::Chorus, EffectType::Delay, EffectType::Reverb });
    writeFactory("Post-Rock Swell",    "Ambient",      AmpModel::Crunch,      3.8f, 5.2f, 5.0f, 6.2f, 5.8f, 7.0f, BuiltinCabinet::Cab2x12Studio,  { EffectType::Flanger, EffectType::Delay, EffectType::Reverb });

    // Load Clean Studio as initial active preset
    juce::String err;
    loadPreset(getPresetDirectory().getChildFile("Clean Studio.mcamp.json"), err);
}

} // namespace mcamp
