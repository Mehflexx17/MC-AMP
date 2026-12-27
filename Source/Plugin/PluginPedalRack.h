#pragma once

#include "Effects/AllEffects.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace mcamp
{
class PluginPedalRack
{
public:
    static constexpr int size = static_cast<int>(EffectType::TapeEcho) + 1;

    static juce::String name(int type)
    {
        static const char* const names[] = { "Gate", "Compressor", "Overdrive", "Distortion", "Fuzz", "Graphic EQ",
            "Parametric EQ", "Chorus", "Flanger", "Phaser", "Delay", "Reverb", "Tremolo", "Volume",
            "Wah", "Boost", "Octaver", "Tape Echo" };
        return names[type];
    }

    static juce::String id(int type, const juce::String& field)
    {
        return "pedal" + juce::String(type) + "_" + field;
    }

    static void addParameters(juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        for (int i = 0; i < size; ++i)
        {
            const auto label = name(i);
            layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id(i, "present"), 1}, label + " in chain", false));
            layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id(i, "bypass"), 1}, label + " bypass", false));
            layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id(i, "rank"), 1}, label + " order", 0, size - 1, i));
            layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id(i, "zone"), 1}, label + " section",
                juce::StringArray{"Input", "FX Loop", "Rack"}, 0));
            const auto effect = createEffectByType(static_cast<EffectType>(i));
            for (int p = 0; p < effect->getNumParameters(); ++p)
            {
                const auto& control = effect->getParameter(p);
                layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id(i, control.id), 1},
                    label + " " + control.label,
                    juce::NormalisableRange<float>{control.minVal, control.maxVal, control.step}, control.defaultVal));
            }
        }
    }

    explicit PluginPedalRack(juce::AudioProcessorValueTreeState& state)
    {
        for (int i = 0; i < size; ++i)
        {
            auto& entry = entries[static_cast<size_t>(i)];
            entry.effect = createEffectByType(static_cast<EffectType>(i));
            entry.present = state.getRawParameterValue(id(i, "present"));
            entry.bypass = state.getRawParameterValue(id(i, "bypass"));
            entry.rank = state.getRawParameterValue(id(i, "rank"));
            entry.zone = state.getRawParameterValue(id(i, "zone"));
            for (int p = 0; p < entry.effect->getNumParameters(); ++p)
                entry.knobs.push_back(state.getRawParameterValue(id(i, entry.effect->getParameter(p).id)));
        }
    }

    void prepare(double rate, int blockSize)
    {
        for (auto& entry : entries)
        {
            entry.effect->prepare(rate, blockSize);
            entry.active = false;
        }
    }

    void sync() noexcept
    {
        count = 0;
        for (auto& entry : entries)
        {
            const bool active = entry.present->load(std::memory_order_relaxed) >= 0.5f;
            if (active && !entry.active)
                entry.effect->reset();
            entry.active = active;
            if (!active)
                continue;
            entry.effect->setBypassed(entry.bypass->load(std::memory_order_relaxed) >= 0.5f);
            entry.stage = static_cast<EffectStage>(static_cast<int>(entry.zone->load(std::memory_order_relaxed)));
            entry.order = static_cast<int>(entry.rank->load(std::memory_order_relaxed));
            for (size_t p = 0; p < entry.knobs.size(); ++p)
                entry.effect->setParameterValue(static_cast<int>(p), entry.knobs[p]->load(std::memory_order_relaxed));
            int index = count++;
            while (index > 0 && ordered[static_cast<size_t>(index - 1)]->order > entry.order)
            {
                ordered[static_cast<size_t>(index)] = ordered[static_cast<size_t>(index - 1)];
                --index;
            }
            ordered[static_cast<size_t>(index)] = &entry;
        }
    }

    void process(EffectStage stage, float* left, float* right, int samples) noexcept
    {
        for (int i = 0; i < count; ++i)
        {
            auto* entry = ordered[static_cast<size_t>(i)];
            if (entry->stage == stage)
                entry->effect->process(left, right, samples);
        }
    }

private:
    struct Entry
    {
        std::unique_ptr<EffectBase> effect;
        std::atomic<float>* present = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* rank = nullptr;
        std::atomic<float>* zone = nullptr;
        std::vector<std::atomic<float>*> knobs;
        bool active = false;
        EffectStage stage = EffectStage::Input;
        int order = 0;
    };
    std::array<Entry, size> entries;
    std::array<Entry*, size> ordered {};
    int count = 0;
};
}
