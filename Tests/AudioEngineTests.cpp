#include <juce_core/juce_core.h>
#include "Audio/AudioEngine.h"
#include "Audio/AsioBridge.h"
#include <cmath>
#include <vector>

namespace mcamp::tests
{

class AudioEngineTests : public juce::UnitTest
{
public:
    AudioEngineTests() : UnitTest("AudioEngineTests", "MC AMP") {}

    void runTest() override
    {
        beginTest("Gain, Master Volume and Clipping Processing");
        AudioEngine engine;
        engine.getAmplifier().setBypassed(true);
        engine.getCabinet().setBypassed(true);
        engine.setInputGainDb(0.0f);
        engine.setOutputGainDb(0.0f);
        engine.setMasterVolume(0.5f);

        constexpr int numSamples = 128;
        std::vector<float> inL(numSamples, 0.8f);
        std::vector<float> inR(numSamples, 0.8f);
        std::vector<float> outL(numSamples, 0.0f);
        std::vector<float> outR(numSamples, 0.0f);

        const float* inPtrs[2] = { inL.data(), inR.data() };
        float* outPtrs[2] = { outL.data(), outR.data() };
        juce::AudioIODeviceCallbackContext ctx {};

        engine.audioDeviceIOCallbackWithContext(inPtrs, 2, outPtrs, 2, numSamples, ctx);

        expectWithinAbsoluteError(outL[0], 0.4f, 0.001f);
        expectWithinAbsoluteError(outR[0], 0.4f, 0.001f);
        expect(engine.getInputLevelL() > 0.75f);
        expect(engine.getOutputLevelL() > 0.35f);
        expect(!engine.isInputClipping());

        beginTest("Right-only input reaches a mono output");
        std::fill(inL.begin(), inL.end(), 0.0f);
        float* monoOut[] = { outL.data() };
        engine.audioDeviceIOCallbackWithContext(inPtrs, 2, monoOut, 1, numSamples, ctx);
        expectWithinAbsoluteError(outL[0], 0.2f, 0.001f);
        const float* sparseInputs[] = { nullptr, inR.data() };
        engine.audioDeviceIOCallbackWithContext(sparseInputs, 2, monoOut, 1, numSamples, ctx);
        expectWithinAbsoluteError(outL[0], 0.4f, 0.001f);

        beginTest("Clipping detection at >= 0.99");
        std::fill(inL.begin(), inL.end(), 1.0f);
        engine.setMasterVolume(1.0f);
        engine.audioDeviceIOCallbackWithContext(inPtrs, 2, outPtrs, 2, numSamples, ctx);
        expect(engine.isInputClipping());
        engine.resetClipIndicators();
        expect(!engine.isInputClipping());

        beginTest("Cabinet B IR applies a generated WAV impulse and preserves its delay");
        {
            juce::TemporaryFile fixture(".wav");
            auto stream = fixture.getFile().createOutputStream();
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> writer(stream
                ? format.createWriterFor(stream.get(), 48000.0, 1, 24, {}, 0) : nullptr);
            if (writer != nullptr)
            {
                stream.release();
                juce::AudioBuffer<float> impulse(1, 64);
                impulse.clear();
                impulse.setSample(0, 12, 0.5f);
                expect(writer->writeFromAudioSampleBuffer(impulse, 0, 64));
                writer.reset();

                ParallelCabinetIr ir;
                ir.prepare(48000.0, numSamples);
                ir.select(fixture.getFile().getFullPathName());
                const auto fileName = fixture.getFile().getFileName();
                for (int attempt = 0; attempt < 200 && ir.getStatus() != fileName; ++attempt)
                    juce::Thread::sleep(5);
                expectEquals(ir.getStatus(), fileName);
                juce::AudioBuffer<float> block(2, numSamples);
                for (int i = 0; i < 12; ++i)
                {
                    block.clear();
                    std::fill(outL.begin(), outL.end(), 0.0f);
                    std::fill(outR.begin(), outR.end(), 0.0f);
                    ir.process(juce::dsp::AudioBlock<float>(block), outL.data(), outR.data(), numSamples);
                }
                block.clear();
                block.setSample(0, 0, 1.0f);
                block.setSample(1, 0, 1.0f);
                ir.process(juce::dsp::AudioBlock<float>(block), outL.data(), outR.data(), numSamples);
                expectWithinAbsoluteError(outL[0], 0.0f, 0.001f);
                expect(std::abs(outL[12]) > 0.01f && std::abs(outR[12]) > 0.01f);
            }
            else
                expect(false, "Could not create the WAV fixture");
        }

        beginTest("ASIO device type scan does not crash");
        if (auto asioType = createWindowsAsioDeviceType())
        {
            asioType->scanForDevices();
            auto names = asioType->getDeviceNames(false);
            logMessage("Detected ASIO devices: " + juce::String(names.size()));
            for (const auto& n : names)
                logMessage("  ASIO: " + n);
        }

        beginTest("Backing track plays cleanly unaffected by guitar amp/effects + WAV recording");
        auto wavTemp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("mcamp_test_backing.wav");
        {
            wavTemp.deleteFile();
            juce::WavAudioFormat wavFmt;
            if (auto fos = std::unique_ptr<juce::FileOutputStream>(wavTemp.createOutputStream()))
            {
                if (auto writer = std::unique_ptr<juce::AudioFormatWriter>(wavFmt.createWriterFor(fos.get(), 48000.0, 2, 16, {}, 0)))
                {
                    fos.release();
                    juce::AudioBuffer<float> tone(2, 512);
                    for (int i = 0; i < 512; ++i)
                    {
                        tone.setSample(0, i, 0.5f);
                        tone.setSample(1, i, 0.5f);
                    }
                    writer->writeFromAudioSampleBuffer(tone, 0, 512);
                }
            }
        }

        juce::String err;
        expect(engine.loadBackingTrack(wavTemp, err));
        expect(engine.hasBackingTrack());
        engine.setBackingVolume(1.0f);
        engine.setBackingPlaying(true);

        // Even with input = 0 and amp gain = 10, backing track still outputs 0.5 cleanly
        std::fill(inL.begin(), inL.end(), 0.0f);
        std::fill(inR.begin(), inR.end(), 0.0f);
        engine.getAmplifier().setGain(10.0f);

        auto recTemp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("mcamp_test_rec.wav");
        expect(engine.startRecording(recTemp, err));
        engine.audioDeviceIOCallbackWithContext(inPtrs, 2, outPtrs, 2, numSamples, ctx);
        expectWithinAbsoluteError(outL[0], 0.5f, 0.05f);
        engine.stopRecording();
        expect(recTemp.existsAsFile());

        wavTemp.deleteFile();
        recTemp.deleteFile();
    }
};

static AudioEngineTests audioEngineTests;

} // namespace mcamp::tests
