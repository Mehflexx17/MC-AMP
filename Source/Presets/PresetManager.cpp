#include "PresetManager.h"
#include "Audio/AudioEngine.h"
#include "Settings/AppSettings.h"
#include "Localization/LocalizationManager.h"
#include <charconv>
#include <optional>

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
    root->setProperty("namPath", audioEngine.getNamPath());
    root->setProperty("cabinet", audioEngine.getCabinet().toJson());
    root->setProperty("effectsChain", audioEngine.getEffectsChain().toJson());
    const auto& branch = audioEngine.getParallelRig();
    root->setProperty("parallelEnabled", branch.isEnabled());
    root->setProperty("parallelMix", branch.getMix());
    root->setProperty("parallelCab", branch.getCab());
    root->setProperty("parallelAmp", static_cast<int>(branch.getAmp().getModel()));
    root->setProperty("parallelIrPath", branch.getCustomIr().getPath());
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
    audioEngine.selectNam(root->getProperty("namPath").toString());
    if (root->hasProperty("cabinet"))
        audioEngine.getCabinet().fromJson(root->getProperty("cabinet"));
    if (root->hasProperty("effectsChain"))
        audioEngine.getEffectsChain().fromJson(root->getProperty("effectsChain"));
    auto& branch = audioEngine.getParallelRig();
    branch.setEnabled(static_cast<bool>(root->getProperty("parallelEnabled")));
    branch.setMix(root->hasProperty("parallelMix") ? static_cast<float>(root->getProperty("parallelMix")) : 0.5f);
    branch.setCab(root->hasProperty("parallelCab") ? static_cast<int>(root->getProperty("parallelCab")) : 1);
    branch.getAmp().setModel(static_cast<AmpModel>(juce::jlimit(0, 11, static_cast<int>(root->getProperty("parallelAmp")))));
    branch.getCustomIr().select(root->getProperty("parallelIrPath").toString());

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

namespace
{
juce::var convertAmpliTubePreset(const juce::File& file)
{
    if (file.getSize() <= 0 || file.getSize() > 8 * 1024 * 1024)
        return {};
    const auto text = file.loadFileAsString();
    if (text.containsIgnoreCase("<!DOCTYPE") || text.containsIgnoreCase("<!ENTITY"))
        return {};
    const auto xml = juce::XmlDocument::parse(text);
    if (!xml || !xml->hasTagName("Preset"))
        return {};
    const auto format = xml->getStringAttribute("Format");
    if (format != "at4p" && format != "at5p")
        return {};
    const auto* chain = xml->getChildByName("Chain");
    if (chain == nullptr)
        return {};
    const auto* ampNode = chain->getChildByName("AmpA");
    const auto* cabNode = chain->getChildByName("CabA");
    const auto* amp = ampNode != nullptr ? ampNode->getChildByName("Amp") : nullptr;
    const auto* cab = cabNode != nullptr ? cabNode->getChildByName("Cab") : nullptr;
    if (amp == nullptr && cab == nullptr)
        return {};

    const auto control = [](const juce::XmlElement& node, const char* prefix, float low, float high)
        -> std::optional<float>
    {
        for (int index = 0; index < node.getNumAttributes(); ++index)
        {
            const auto key = node.getAttributeName(index);
            if (!key.equalsIgnoreCase(prefix) && !key.startsWithIgnoreCase(juce::String(prefix) + "_"))
                continue;
            const auto value = node.getAttributeValue(index).trim().toStdString();
            float number = 0.0f;
            const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
            if (error == std::errc{} && end == value.data() + value.size() && std::isfinite(number))
                return juce::jlimit(low, high, number);
        }
        return {};
    };

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("version", 1);
    root->setProperty("name", file.getFileNameWithoutExtension() + " (AT import)");
    root->setProperty("category", "Custom");
    root->setProperty("favorite", false);
    root->setProperty("sourceFormat", format);
    root->setProperty("inputGainDb", 0.0f);
    root->setProperty("outputGainDb", 0.0f);
    root->setProperty("masterVolume", 0.75f);
    juce::Array<juce::var> effects;
    const auto importEffects = [&](const char* section, EffectStage stage)
    {
        const auto* group = chain->getChildByName(section);
        if (group == nullptr || group->getBoolAttribute("Bypass") || group->getBoolAttribute("Mute"))
            return;
        for (const auto* slot : group->getChildIterator())
        {
            if (!slot->getTagName().startsWith("Slot") || effects.size() >= 24)
                continue;
            const auto has = [&](const char* key) { return slot->hasAttribute(key); };
            std::optional<EffectType> type;
            if (has("DelayTime") && has("Feedback") && has("Filter"))
                type = EffectType::Delay;
            else if (has("DecayTime") && has("Density") && has("Mix"))
                type = EffectType::Reverb;
            else if (has("BassFreq") && has("MidQ") && has("HighFreq"))
                type = EffectType::ParametricEQ;
            else if (has("Attack") && has("Release") && has("Ratio"))
                type = EffectType::Compressor;
            if (!type.has_value())
                continue;
            auto effect = createEffectByType(*type);
            effect->setBypassed(slot->getBoolAttribute("Bypass"));
            effect->setStage(stage);
            const auto set = [&](int index, const char* key, float min, float max, float scale = 1.0f)
            {
                if (const auto value = control(*slot, key, min, max))
                    effect->setParameterValue(index, *value * scale);
            };
            const auto setDb = [&](int index, const char* key)
            {
                if (const auto value = control(*slot, key, 0.0001f, 8.0f))
                    effect->setParameterValue(index, 20.0f * std::log10(*value));
            };
            switch (*type)
            {
                case EffectType::Delay:
                    set(0, "DelayTime", 40.0f, 1200.0f);
                    set(1, "Feedback", 0.0f, 90.0f, 0.01f);
                    set(2, "Filter", 800.0f, 9000.0f);
                    set(3, "Mix", 0.0f, 100.0f, 0.01f);
                    break;
                case EffectType::Reverb:
                    set(0, "DecayTime", 0.0f, 10.0f, 0.10f);
                    set(3, "Mix", 0.0f, 100.0f, 0.01f);
                    break;
                case EffectType::ParametricEQ:
                    set(0, "BassFreq", 40.0f, 300.0f);
                    setDb(1, "BassGain");
                    set(2, "MidFreq", 300.0f, 3500.0f);
                    setDb(3, "MidGain");
                    set(4, "MidQ", 0.4f, 6.0f);
                    set(5, "HighFreq", 2000.0f, 10000.0f);
                    setDb(6, "HighGain");
                    break;
                case EffectType::Compressor:
                    set(1, "Ratio", 1.0f, 12.0f);
                    set(2, "Attack", 1.0f, 80.0f);
                    set(3, "Release", 20.0f, 600.0f);
                    setDb(4, "OutLevel");
                    break;
                default: break;
            }
            effects.add(effect->toJson());
        }
    };
    importEffects("StompA", EffectStage::Input);
    importEffects("LoopFxA", EffectStage::Loop);
    importEffects("RackA", EffectStage::Rack);
    root->setProperty("effectsChain", juce::var(effects));

    auto ampState = std::make_unique<juce::DynamicObject>();
    ampState->setProperty("gain", 4.5f);
    ampState->setProperty("bass", 5.0f);
    ampState->setProperty("middle", 5.0f);
    ampState->setProperty("treble", 5.5f);
    ampState->setProperty("presence", 5.0f);
    ampState->setProperty("master", 6.5f);
    ampState->setProperty("bypassed", ampNode == nullptr || ampNode->getBoolAttribute("Bypass") || ampNode->getBoolAttribute("Mute"));
    auto model = AmpModel::Clean;
    if (amp != nullptr)
    {
        juce::String signature;
        for (int index = 0; index < amp->getNumAttributes(); ++index)
            signature += amp->getAttributeName(index).toLowerCase() + " ";
        if (signature.contains("rectif")) model = AmpModel::RectoHeavy;
        else if (signature.contains("mesamark") || signature.contains("soldano")) model = AmpModel::HighGain;
        else if (signature.contains("plexi") || signature.contains("jmp")) model = AmpModel::PlexiLead;
        else if (signature.contains("ac30")) model = AmpModel::Ac30Chime;
        else if (signature.contains("tweed")) model = AmpModel::BluesTweed;
        else if (signature.contains("twin")) model = AmpModel::TwinJazz;
        const std::pair<const char*, const char*> controls[] = {
            {"Gain", "gain"}, {"Bass", "bass"}, {"Middle", "middle"},
            {"Treble", "treble"}, {"Presence", "presence"}, {"Master", "master"}
        };
        for (const auto& [source, target] : controls)
            if (const auto value = control(*amp, source, 0.0f, 10.0f))
                ampState->setProperty(target, *value);
        if (!control(*amp, "Gain", 0.0f, 10.0f))
            ampState->setProperty("gain", control(*amp, "LeadDrive", 0.0f, 10.0f)
                .value_or(control(*amp, "Volume", 0.0f, 10.0f).value_or(4.5f)));
        if (!control(*amp, "Middle", 0.0f, 10.0f))
            ampState->setProperty("middle", control(*amp, "Mid", 0.0f, 10.0f).value_or(5.0f));
    }
    ampState->setProperty("model", static_cast<int>(model));
    root->setProperty("amplifier", juce::var(ampState.release()));

    auto cabState = std::make_unique<juce::DynamicObject>();
    cabState->setProperty("bypassed", cabNode == nullptr || cabNode->getBoolAttribute("Bypass") || cabNode->getBoolAttribute("Mute"));
    cabState->setProperty("cabinet", static_cast<int>(BuiltinCabinet::Cab2x12Studio));
    cabState->setProperty("level", 1.0f);
    cabState->setProperty("micModel", 0);
    if (cab != nullptr)
    {
        const float x = control(*cab, "Mic0XAxis", -1.0f, 1.0f).value_or(0.0f);
        const float y = control(*cab, "Mic0YAxis", -1.0f, 1.0f).value_or(0.0f);
        const int speaker = static_cast<int>(control(*cab, "Mic0Speaker", 0.0f, 3.0f).value_or(0.0f));
        if (speaker > 1)
            cabState->setProperty("cabinet", static_cast<int>(BuiltinCabinet::Cab4x12Classic));
        cabState->setProperty("micSpeaker", speaker);
        cabState->setProperty("micAxis", juce::jlimit(0.0f, 1.0f, std::hypot(x, y)));
        cabState->setProperty("micDistance", control(*cab, "Mic0Distance", 0.0f, 1.0f).value_or(0.15f));
        cabState->setProperty("roomMix", control(*cab, "RoomLevel", 0.0f, 1.0f).value_or(0.0f));
    }
    root->setProperty("cabinet", juce::var(cabState.release()));
    return juce::var(root.release());
}
}

bool PresetManager::importPreset(const juce::File& sourceFile, juce::String& errorOut)
{
    constexpr bool enableAmpliTubeImport = false;
    if (!enableAmpliTubeImport && sourceFile.hasFileExtension("at4p;at5p"))
    {
        errorOut = tr("err.preset_invalid");
        return false;
    }
    const bool ampliTube = sourceFile.hasFileExtension("at4p;at5p");
    auto parsed = ampliTube ? convertAmpliTubePreset(sourceFile) : juce::JSON::parse(sourceFile);
    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr || !obj->hasProperty("version"))
    {
        errorOut = tr("err.preset_invalid");
        return false;
    }

    const auto name = obj->hasProperty("name") ? obj->getProperty("name").toString() : sourceFile.getFileNameWithoutExtension();
    auto dest = ampliTube ? getPresetDirectory().getNonexistentChildFile(sanitizeFileName(name), ".mcamp.json")
                          : getPresetDirectory().getChildFile(sanitizeFileName(name) + ".mcamp.json");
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
