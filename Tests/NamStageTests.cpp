#include "Plugin/NamStage.h"
#include <array>

namespace mcamp::tests
{
class NamStageTests final : public juce::UnitTest
{
public:
    NamStageTests() : UnitTest("NAM model loading and audio", "MC AMP") {}

    void runTest() override
    {
        beginTest("Load and process an authored mono model, then reject mismatched rates");
        juce::TemporaryFile fixture(".nam");
        if (!fixture.getFile().replaceWithText(R"({
            "version":"0.5.4", "architecture":"Linear", "sample_rate":48000,
            "config":{"receptive_field":1,"bias":false}, "weights":[0.5]
        })"))
        {
            expect(false, "Could not write NAM fixture");
            return;
        }
        NamStage stage;
        stage.prepare(48000.0, 64, 0);
        stage.select(fixture.getFile().getFullPathName());
        const auto waitFor = [&stage](const juce::String& expected)
        {
            for (int attempt = 0; attempt < 200; ++attempt)
            {
                if (stage.getStatus().contains(expected))
                    return true;
                juce::Thread::sleep(5);
            }
            return false;
        };
        expect(waitFor("NAM: " + fixture.getFile().getFileName()), stage.getStatus());
        std::array<float, 64> input, left, right;
        input.fill(0.25f);
        for (int block = 0; block < 20; ++block)
        {
            left.fill(0.0f);
            right.fill(0.0f);
            stage.captureInput(input.data(), 64);
            stage.blend(left.data(), right.data(), 64);
        }
        expectWithinAbsoluteError(left.back(), 0.125f, 0.001f);
        expectWithinAbsoluteError(right.back(), 0.125f, 0.001f);

        std::array<float, 64> stereoRight;
        stereoRight.fill(0.75f);
        left.fill(0.0f);
        right.fill(0.0f);
        stage.captureStereoInput(input.data(), stereoRight.data(), 64);
        stage.blend(left.data(), right.data(), 64);
        expectWithinAbsoluteError(left.back(), 0.25f, 0.001f);
        expectWithinAbsoluteError(right.back(), 0.25f, 0.001f);

        stage.prepare(44100.0, 64, 0);
        expect(waitFor("requires 48000 Hz"), stage.getStatus());
        left.fill(0.0f);
        right.fill(0.0f);
        stage.captureInput(input.data(), 64);
        stage.blend(left.data(), right.data(), 64);
        expectEquals(left.back(), 0.0f);
    }
};

static NamStageTests namStageTests;
}
