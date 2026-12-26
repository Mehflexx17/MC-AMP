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

        beginTest("Import AmpliTube settings into a new preset and restore the selected speaker");
        const auto foreign = tempDir.getChildFile("Import test.at5p");
        expect(foreign.replaceWithText(R"(<Preset Format="at5p"><Chain>
          <AmpA Bypass="0"><Amp Bass_MesaMarkIICPlus="2" LeadDrive_MesaMarkIICPlus="7.5"/></AmpA>
          <CabA Bypass="0"><Cab Mic0Speaker="2" Mic0XAxis="0.3" Mic0YAxis="0.4" Mic0Distance="0.2"/></CabA>
          <LoopFxA><Slot0 DelayTime="350" Feedback="30" Filter="4000" Mix="20"/></LoopFxA>
          <RackA><Slot0 Bypass="1" DecayTime="4" Density="70" Mix="15"/></RackA>
        </Chain></Preset>)"));
        expect(pm.importPreset(foreign, err));
        const auto imported = tempDir.getChildFile("Import test (AT import).mcamp.json");
        expect(pm.loadPreset(imported, err));
        expect(engine.getAmplifier().getModel() == AmpModel::HighGain);
        expectWithinAbsoluteError(engine.getAmplifier().getGain(), 7.5f, 0.001f);
        expectEquals(engine.getCabinet().getMicSpeaker(), 2);
        expectWithinAbsoluteError(engine.getCabinet().getMicAxis(), 0.5f, 0.001f);
        auto& fx = engine.getEffectsChain();
        expectEquals(fx.getNumEffects(), 2);
        const auto* delay = fx.getEffect(0);
        const auto* reverb = fx.getEffect(1);
        if (delay != nullptr && reverb != nullptr)
        {
            expect(delay->getType() == EffectType::Delay && delay->getStage() == EffectStage::Loop);
            expectWithinAbsoluteError(delay->getParameterValue(3), 0.20f, 0.001f);
            expect(reverb->getType() == EffectType::Reverb && reverb->getStage() == EffectStage::Rack);
            expect(reverb->isBypassed());
        }
        const auto originalImport = imported.loadFileAsString();
        expect(pm.importPreset(foreign, err));
        expectEquals(imported.loadFileAsString(), originalImport);

        tempDir.deleteRecursively();
    }
};

static MidiAndPresetTests midiAndPresetTests;

} // namespace mcamp::tests
