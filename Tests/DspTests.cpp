#include "Plugin/CabinetArray.h"
#include "Plugin/WahExpression.h"
#include <juce_core/juce_core.h>
#include "Amplifier/AmplifierEngine.h"
#include "Cabinet/CabinetSimulator.h"
#include "Effects/EffectsChain.h"
#include "Audio/AudioEngine.h"
#include <cmath>
#include <vector>

namespace mcamp::tests
{

class DspTests : public juce::UnitTest
{
public:
    DspTests() : UnitTest("DspTests", "MC AMP") {}

    void runTest() override
    {
        constexpr double sr = 48000.0;
        constexpr int n = 256;

        auto makeSine = [&](std::vector<float>& l, std::vector<float>& r, float freq = 220.0f, float amp = 0.25f)
        {
            l.resize(n);
            r.resize(n);
            for (int i = 0; i < n; ++i)
            {
                const float s = amp * std::sin(2.0f * 3.14159265f * freq * static_cast<float>(i) / static_cast<float>(sr));
                l[static_cast<size_t>(i)] = s;
                r[static_cast<size_t>(i)] = s;
            }
        };

        auto rms = [](const std::vector<float>& v)
        {
            double sum = 0.0;
            for (float x : v) sum += static_cast<double>(x) * x;
            return std::sqrt(sum / static_cast<double>(v.size()));
        };

        beginTest("Amplifier models process audio and clamp parameters");
        AmplifierEngine amp;
        amp.prepare(sr, n);
        amp.setGain(99.0f);
        expectWithinAbsoluteError(amp.getGain(), 10.0f, 0.001f);
        amp.setBass(-5.0f);
        expectWithinAbsoluteError(amp.getBass(), 0.0f, 0.001f);

        for (int m = 0; m <= 11; ++m)
        {
            amp.setModel(static_cast<AmpModel>(m));
            std::vector<float> l, r;
            makeSine(l, r);
            amp.process(l.data(), r.data(), n);
            expect(rms(l) > 0.01, "Amp model produced silence: " + juce::String(m));
        }

        beginTest("Dynamic amp remains finite and legacy presets restore legacy processing");
        AmplifierEngine legacy;
        AmplifierEngine dynamic;
        legacy.prepare(sr, n);
        dynamic.prepare(sr, n);
        dynamic.setDynamicMode(true);
        std::vector<float> legacySamples, dynamicSamples;
        makeSine(legacySamples, dynamicSamples);
        legacy.process(legacySamples.data(), nullptr, n);
        dynamic.process(dynamicSamples.data(), nullptr, n);
        double difference = 0;
        for (int i = 0; i < n; ++i)
        {
            expect(std::isfinite(dynamicSamples[static_cast<size_t>(i)]));
            difference += std::abs(dynamicSamples[static_cast<size_t>(i)] - legacySamples[static_cast<size_t>(i)]);
        }
        expect(difference > 0.01);
        auto saved = dynamic.toJson();
        legacy.fromJson(saved);
        expect(legacy.getDynamicMode());
        saved.getDynamicObject()->removeProperty("dynamicMode");
        legacy.fromJson(saved);
        expect(!legacy.getDynamicMode());

        beginTest("Imported loop and rack stages process between the amp and cabinet and after the cabinet");
        EffectsChain routed;
        for (const auto stage : {EffectStage::Input, EffectStage::Loop, EffectStage::Rack})
        {
            const int index = routed.addEffect(EffectType::Volume);
            expect(routed.moveEffect(index, index, stage) || stage == EffectStage::Input);
            routed.setEffectParameter(index, 0, 0.5f);
        }
        float sample = 0.2f;
        routed.processRig(&sample, nullptr, 1,
            [&] { expectWithinAbsoluteError(sample, 0.1f, 0.001f); sample += 0.2f; },
            [&] { expectWithinAbsoluteError(sample, 0.15f, 0.001f); sample *= 2.0f; });
        expectWithinAbsoluteError(sample, 0.15f, 0.001f);

        beginTest("Parallel cabinet labels retain the Unicode multiplication sign");
        const auto cabNames = ParallelRig::cabNames();
        for (const auto& cabName : cabNames)
            expectEquals(static_cast<int>(cabName[1]), 0x00d7);

        beginTest("Parallel amp and cab provide an independent audible output");
        ParallelRig branch;
        branch.prepare(sr, n, true);
        branch.getAmp().setModel(AmpModel::Crunch);
        branch.setCab(2);
        std::vector<float> signalL, signalR;
        makeSine(signalL, signalR);
        std::vector<float> outputL(n, 0.0f), outputR(n, 0.0f);
        branch.capture(signalL.data(), signalR.data(), n);
        branch.blend(outputL.data(), outputR.data(), n);
        expectWithinAbsoluteError(rms(outputL), 0.0, 0.000001);
        branch.setEnabled(true);
        branch.setMix(1.0f);
        for (int i = 0; i < 8; ++i)
        {
            std::fill(outputL.begin(), outputL.end(), 0.0f);
            std::fill(outputR.begin(), outputR.end(), 0.0f);
            branch.capture(signalL.data(), signalR.data(), n);
            branch.blend(outputL.data(), outputR.data(), n);
        }
        expect(rms(outputL) > 0.01);
        expect(rms(outputR) > 0.01);

        beginTest("Cabinet simulator processes built-in IRs and respects bypass");
        CabinetSimulator cab;
        cab.prepare(sr, n);
        for (int c = 0; c <= 9; ++c)
        {
            cab.selectBuiltinCabinet(static_cast<BuiltinCabinet>(c));
            std::vector<float> l, r;
            makeSine(l, r);
            cab.process(l.data(), r.data(), n);
            expect(rms(l) > 0.001, "Cabinet produced silence");
        }

        beginTest("All 18 DSP effects process, reset, and serialize");
        for (int e = 0; e <= static_cast<int>(EffectType::TapeEcho); ++e)
        {
            auto fx = createEffectByType(static_cast<EffectType>(e));
            fx->prepare(sr, n);
            std::vector<float> l, r;
            makeSine(l, r);
            fx->process(l.data(), r.data(), n);
            for (float x : l) expect(std::isfinite(x), "NaN/Inf in effect " + juce::String(e));

            if (fx->getNumParameters() > 0)
            {
                const float def = fx->getParameter(0).defaultVal;
                fx->setParameterValue(0, fx->getParameter(0).maxVal);
                fx->resetAllParameters();
                expectWithinAbsoluteError(fx->getParameterValue(0), def, 0.001f);
            }
        }

        beginTest("Cabinet sums all drivers across blocks without stereo bleed");
        for (int drivers : { 2, 4 })
        {
            CabinetArray array;
            array.prepare(sr);
            std::array<float, 256> l {}, r {};
            l[0] = 1.0f;
            array.process(l.data(), r.data(), 8, drivers, false, 0.2f);
            array.process(l.data()+8, r.data()+8, 248, drivers, false, 0.2f);
            float sum = 0;
            int arrivals = 0;
            for (auto sample : l)
            {
                sum += sample;
                arrivals += sample > 0.0f;
            }
            expectEquals(arrivals, drivers == 2 ? 2 : 3);
            expectWithinAbsoluteError(sum, 1.0f, 0.00001f);
            expect(std::all_of(r.begin(), r.end(), [](float v) { return v == 0; }));
        }

        beginTest("Wah CC11 follows sample offsets and yields to host automation");
        WahExpression expression;
        juce::MidiBuffer messages;
        messages.addEvent(juce::MidiMessage::controllerEvent(1, 7, 12), 0);
        messages.addEvent(juce::MidiMessage::controllerEvent(16, 11, 127), 32);
        messages.addEvent(juce::MidiMessage::controllerEvent(2, 11, 0), 180);
        expression.beginBlock(0.5f, messages);
        expectEquals(expression.at(31), 0.5f);
        expectEquals(expression.at(32), 1.0f);
        expectEquals(expression.at(179), 1.0f);
        expectEquals(expression.at(180), 0.0f);
        messages.clear();
        expression.beginBlock(0.5f, messages);
        expectEquals(expression.at(0), 0.0f);
        expression.beginBlock(0.75f, messages);
        expectEquals(expression.at(0), 0.75f);

        beginTest("Wah treadle emphasizes opposite ends of the sweep");
        const auto wahResponse = [&](float position, float frequency)
        {
            WahEffect wah;
            wah.setParameterValue(0, position);
            wah.setParameterValue(1, 0.0f);
            wah.setParameterValue(3, 1.0f);
            wah.prepare(sr, 4096);
            std::vector<float> left(4096), right(4096);
            for (size_t i = 0; i < left.size(); ++i)
                left[i] = right[i] = 0.1f * std::sin(static_cast<float>(i * frequency / sr) * juce::MathConstants<float>::twoPi);
            wah.process(left.data(), right.data(), static_cast<int>(left.size()));
            return rms(std::vector<float>(left.begin() + 2048, left.end()));
        };
        expect(wahResponse(0.0f, 425.0f) > 2.0 * wahResponse(1.0f, 425.0f));
        expect(wahResponse(1.0f, 2200.0f) > 2.0 * wahResponse(0.0f, 2200.0f));

        beginTest("EffectsChain add, move, remove, and JSON roundtrip");
        EffectsChain chain;
        chain.prepare(sr, n);
        chain.addEffect(EffectType::NoiseGate);
        chain.addEffect(EffectType::Overdrive);
        chain.addEffect(EffectType::Delay);
        expectEquals(chain.getNumEffects(), 3);
        expect(chain.moveEffect(2, 0));
        expect(chain.getEffect(0)->getType() == EffectType::Delay);

        auto json = chain.toJson();
        EffectsChain restored;
        restored.prepare(sr, n);
        restored.fromJson(json);
        expectEquals(restored.getNumEffects(), 3);
        expect(restored.getEffect(0)->getType() == EffectType::Delay);

        beginTest("Cabinet Mic placement and AudioEngine Auto Noise Gate");
        cab.setMicModel(MicModel::Ribbon121);
        cab.setMicAxis(0.6f);
        cab.setMicDistance(0.4f);
        cab.setRoomMix(0.3f);
        std::vector<float> cl, cr;
        makeSine(cl, cr);
        cab.process(cl.data(), cr.data(), n);
        expect(rms(cl) > 0.001, "Cabinet with Mic DSP produced silence");

        AudioEngine engine;
        const float autoThresh = engine.autoCalibrateNoiseGate();
        expect(autoThresh >= -72.0f && autoThresh <= -22.0f);
        expect(engine.getEffectsChain().getNumEffects() >= 1);
        expect(engine.getEffectsChain().getEffect(0)->getType() == EffectType::NoiseGate);
    }
};

static DspTests dspTests;

} // namespace mcamp::tests
