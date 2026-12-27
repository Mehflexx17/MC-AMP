#include <juce_core/juce_core.h>
#include "Audio/AudioEngine.h"
#include "MIDI/MidiController.h"
#include "Presets/PresetManager.h"

namespace mcamp::tests
{

class MidiAndPresetTests : public juce::UnitTest
{
public:
    MidiAndPresetTests() : UnitTest("MidiAndPresetTests", "MC AMP") {}

    void runTest() override
    {
        AudioEngine engine;
        MidiController midi(engine);

        auto mapFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                           .getChildFile("mcamp_test_midi.json");
        mapFile.deleteFile();
        midi.setMappingsFileForTesting(mapFile);

        beginTest("MIDI Learn and CC Parameter Mapping");
        midi.startLearn(MidiTargetType::AmpGain);
        expect(midi.isLearning());

        midi.handleIncomingMidiMessage(nullptr, juce::MidiMessage::controllerEvent(1, 21, 64));
        expect(!midi.isLearning());
        expectEquals(static_cast<int>(midi.getMappings().size()), 1);

        midi.handleIncomingMidiMessage(nullptr, juce::MidiMessage::controllerEvent(1, 21, 127));
        expectWithinAbsoluteError(engine.getAmplifier().getGain(), 10.0f, 0.01f);

        beginTest("MIDI Mappings persistence");
        MidiController midiReloaded(engine);
        midiReloaded.setMappingsFileForTesting(mapFile);
        midiReloaded.loadMappings();
        expectEquals(static_cast<int>(midiReloaded.getMappings().size()), 1);
        expectEquals(midiReloaded.getMappings()[0].ccNumber, 21);
        mapFile.deleteFile();

        beginTest("PresetManager factory presets, search, favorite, rename, duplicate, corrupt recovery");
        auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                           .getChildFile("mcamp_test_presets");
        tempDir.deleteRecursively();
        tempDir.createDirectory();

        PresetManager pm(engine);
        pm.setCustomDirectoryForTesting(tempDir);
        pm.createFactoryPresetsIfEmpty();

        auto all = pm.getAllPresets();
        expectEquals(static_cast<int>(all.size()), 18);

        auto metalSearch = pm.getFilteredPresets("Metal", "", false);
        expect(metalSearch.size() >= 2);

        engine.getAmplifier().setModel(AmpModel::ModernMetal);
        engine.getAmplifier().setGain(9.1f);
        expect(pm.savePreset("My Test Tone", "Modern Metal", true));

        auto favs = pm.getFilteredPresets("", "", true);
        expectEquals(static_cast<int>(favs.size()), 1);
        expectEquals(favs[0].name, juce::String("My Test Tone"));

        expect(pm.duplicatePreset(favs[0].file));
        expectEquals(static_cast<int>(pm.getAllPresets().size()), 20);

        beginTest("Rename preserves presets on name collision");
        const auto original = favs[0].file;
        const auto originalText = original.loadFileAsString();
        expect(!pm.renamePreset(original, "Clean Studio"));
        expect(original.existsAsFile());
        expectEquals(original.loadFileAsString(), originalText);
        expect(pm.renamePreset(original, "Renamed Test Tone"));
        expect(!original.existsAsFile());
        const auto renamed = tempDir.getChildFile("Renamed Test Tone.mcamp.json");
        expect(renamed.existsAsFile());
        expectEquals(juce::JSON::parse(renamed)["name"].toString(), juce::String("Renamed Test Tone"));

        // Corrupt file handling
        auto badFile = tempDir.getChildFile("corrupt.mcamp.json");
        badFile.replaceWithText("{ invalid json !!!");
        juce::String err;
        expect(!pm.loadPreset(badFile, err));
        expect(err.isNotEmpty());

        beginTest("Suspend AmpliTube import and keep native parallel settings");
        const auto foreign = tempDir.getChildFile("Import test.at5p");
        expect(foreign.replaceWithText(R"(<Preset Format="at5p"><Chain><AmpA><Amp Gain="5"/></AmpA></Chain></Preset>)"));
        expect(!pm.importPreset(foreign, err));
        auto& branch = engine.getParallelRig();
        branch.setEnabled(true);
        branch.setMix(0.65f);
        branch.setCab(2);
        branch.getAmp().setModel(AmpModel::British80s);
        expect(pm.savePreset("Parallel test", "Custom"));
        branch.setEnabled(false);
        branch.setCab(0);
        expect(pm.loadPreset(tempDir.getChildFile("Parallel test.mcamp.json"), err));
        expect(branch.isEnabled());
        expectEquals(branch.getCab(), 2);
        expectWithinAbsoluteError(branch.getMix(), 0.65f, 0.001f);
        expect(branch.getAmp().getModel() == AmpModel::British80s);

        beginTest("Restore the Standalone NAM path from a preset and clear it for older presets");
        const auto modelPath = tempDir.getChildFile("Cabless capture.nam").getFullPathName();
        engine.selectNam(modelPath);
        expect(pm.savePreset("NAM test", "Custom"));
        engine.selectNam({});
        expect(pm.loadPreset(tempDir.getChildFile("NAM test.mcamp.json"), err));
        expectEquals(engine.getNamPath(), modelPath);
        const auto oldPreset = tempDir.getChildFile("Legacy no NAM.mcamp.json");
        expect(oldPreset.replaceWithText(R"({"version":1,"name":"Legacy no NAM"})"));
        expect(pm.loadPreset(oldPreset, err));
        expect(engine.getNamPath().isEmpty());

        tempDir.deleteRecursively();
    }
};

static MidiAndPresetTests midiAndPresetTests;

} // namespace mcamp::tests
