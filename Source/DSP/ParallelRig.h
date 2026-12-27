#pragma once

#include "Amplifier/AmplifierEngine.h"
#include "ParallelCabinetIr.h"
#include <juce_dsp/juce_dsp.h>

namespace mcamp
{
// Branch B. The three cabinet voices are lightweight filter models.
class ParallelRig
{
public:
    static juce::StringArray ampNames()
    {
        return {"Clean", "Twin Jazz", "Blackface Clean", "Crunch", "Blues Tweed", "AC-30 Chime",
                "Classic Rock", "British 80s", "Plexi Lead", "High Gain", "Recto Heavy", "Modern Metal"};
    }

    static juce::StringArray cabNames()
    {
        return {juce::String::fromUTF8("1\xC3\x97" "12 Open"),
                juce::String::fromUTF8("2\xC3\x97" "12 Studio"),
                juce::String::fromUTF8("4\xC3\x97" "12 Closed")};
    }

    void prepare(double rate, int maximumSamples, bool useOversampling)
    {
        sampleRate = rate;
        oversampled = useOversampling;
        scratch.setSize(2, juce::jmax(1, maximumSamples));
        nativeCab.setSize(2, juce::jmax(1, maximumSamples));
        customIr.prepare(rate, maximumSamples);
        size_t factor = 1;
        if (oversampled)
        {
            oversampling.initProcessing(static_cast<size_t>(maximumSamples));
            oversampling.reset();
            factor = oversampling.getOversamplingFactor();
        }
        amp.prepare(rate * factor, maximumSamples * static_cast<int>(factor));
        amp.setDynamicMode(true);
        smoothing.reset(rate, 0.015);
        smoothing.setCurrentAndTargetValue(0.0f);
        lastVoice = -1;
        for (auto& channel : filters)
            for (auto& filter : channel)
                filter.reset();
    }

    void setEnabled(bool value) noexcept { enabled.store(value, std::memory_order_relaxed); }
    bool isEnabled() const noexcept { return enabled.load(std::memory_order_relaxed); }
    void setMix(float value) noexcept { mix.store(juce::jlimit(0.0f, 1.0f, value), std::memory_order_relaxed); }
    float getMix() const noexcept { return mix.load(std::memory_order_relaxed); }
    void setCab(int cab) noexcept { cabinet.store(juce::jlimit(0, 2, cab), std::memory_order_relaxed); }
    int getCab() const noexcept { return cabinet.load(std::memory_order_relaxed); }
    AmplifierEngine& getAmp() noexcept { return amp; }
    const AmplifierEngine& getAmp() const noexcept { return amp; }
    ParallelCabinetIr& getCustomIr() noexcept { return customIr; }
    const ParallelCabinetIr& getCustomIr() const noexcept { return customIr; }

    // Called before the first branch mutates the input, then blend() combines both branches.
    void capture(const float* left, const float* right, int count) noexcept
    {
        smoothing.setTargetValue(isEnabled() ? getMix() : 0.0f);
        captured = count > 0 && count <= scratch.getNumSamples()
                   && (smoothing.isSmoothing() || smoothing.getCurrentValue() > 0.0f);
        if (captured)
        {
            scratch.copyFrom(0, 0, left, count);
            scratch.copyFrom(1, 0, right, count);
        }
    }

    void blend(float* left, float* right, int count) noexcept
    {
        if (!captured)
            return;
        captured = false;
        auto* bL = scratch.getWritePointer(0);
        auto* bR = scratch.getWritePointer(1);
        if (oversampled)
        {
            auto block = juce::dsp::AudioBlock<float>(scratch).getSubBlock(0, static_cast<size_t>(count));
            auto up = oversampling.processSamplesUp(block);
            amp.process(up.getChannelPointer(0), up.getChannelPointer(1), static_cast<int>(up.getNumSamples()));
            oversampling.processSamplesDown(block);
        }
        else
            amp.process(bL, bR, count);

        const int voice = getCab();
        if (voice != lastVoice)
        {
            lastVoice = voice;
            constexpr float low[] = {95.0f, 80.0f, 72.0f};
            constexpr float mid[] = {165.0f, 135.0f, 115.0f};
            constexpr float high[] = {4600.0f, 5200.0f, 4900.0f};
            for (auto& channel : filters)
            {
                channel[0].setHighPass(sampleRate, low[voice], 0.88f);
                channel[1].setPeaking(sampleRate, mid[voice], 1.9f, 3.5f);
                channel[2].setLowPass(sampleRate, high[voice], 0.82f);
            }
        }
        auto* nativeL = nativeCab.getWritePointer(0);
        auto* nativeR = nativeCab.getWritePointer(1);
        for (int i = 0; i < count; ++i)
        {
            float l = bL[i], r = bR[i];
            for (size_t n = 0; n < filters[0].size(); ++n)
            {
                l = filters[0][n].process(l);
                r = filters[1][n].process(r);
            }
            nativeL[i] = l;
            nativeR[i] = r;
        }
        customIr.process(juce::dsp::AudioBlock<float>(scratch).getSubBlock(0, static_cast<size_t>(count)),
                         nativeL, nativeR, count);
        for (int i = 0; i < count; ++i)
        {
            const float amount = smoothing.getNextValue();
            left[i] += (nativeL[i] - left[i]) * amount;
            right[i] += (nativeR[i] - right[i]) * amount;
        }
    }

private:
    AmplifierEngine amp;
    juce::AudioBuffer<float> scratch;
    juce::AudioBuffer<float> nativeCab;
    ParallelCabinetIr customIr;
    juce::dsp::Oversampling<float> oversampling {
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true
    };
    juce::SmoothedValue<float> smoothing;
    std::array<std::array<dsp::Biquad, 3>, 2> filters;
    std::atomic<bool> enabled { false };
    std::atomic<float> mix { 0.5f };
    std::atomic<int> cabinet { 1 };
    double sampleRate = 48000.0;
    bool oversampled = false, captured = false;
    int lastVoice = -1;
};
}
