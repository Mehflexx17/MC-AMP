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

        beginTest("Clipping detection at >= 0.99");
        std::fill(inL.begin(), inL.end(), 1.0f);
        engine.setMasterVolume(1.0f);
        engine.audioDeviceIOCallbackWithContext(inPtrs, 2, outPtrs, 2, numSamples, ctx);
        expect(engine.isInputClipping());
        engine.resetClipIndicators();
        expect(!engine.isInputClipping());

        beginTest("ASIO device type scan does not crash");
        if (auto asioType = createWindowsAsioDeviceType())
        {
            asioType->scanForDevices();
            auto names = asioType->getDeviceNames(false);
            logMessage("Detected ASIO devices: " + juce::String(names.size()));
            for (const auto& n : names)
                logMessage("  ASIO: " + n);
        }
    }
};

static AudioEngineTests audioEngineTests;

} // namespace mcamp::tests
