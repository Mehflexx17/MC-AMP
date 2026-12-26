#pragma once

#include "AllEffects.h"
#include <juce_core/juce_core.h>
#include <vector>
#include <memory>
#include <optional>

namespace mcamp
{

class EffectsChain
{
public:
    EffectsChain() = default;

    void prepare(double sampleRate, int maxBlockSize);
    void reset();
    void process(float* left, float* right, int numSamples) noexcept;

    template <typename Amp, typename Cab>
    void processRig(float* left, float* right, int count, Amp&& amp, Cab&& cab) noexcept
    {
        const juce::SpinLock::ScopedTryLockType lock(chainLock);
        const auto runStage = [&](EffectStage stage)
        {
            if (!lock.isLocked())
                return;
            for (auto& effect : effects)
                if (effect->getStage() == stage)
                    effect->process(left, right, count);
        };
        runStage(EffectStage::Input);
        amp();
        runStage(EffectStage::Loop);
        cab();
        runStage(EffectStage::Rack);
    }

    int addEffect(EffectType type);
    void removeEffect(int index);
    bool moveEffect(int fromIndex, int toIndex, std::optional<EffectStage> stage = {});
    void clear();

    int getNumEffects() const;
    EffectBase* getEffect(int index) const;

    void setEffectBypassed(int index, bool bypassed);
    void setEffectParameter(int effectIndex, int paramIndex, float value);

    juce::var toJson() const;
    void fromJson(const juce::var& v);

private:
    mutable juce::SpinLock chainLock;
    std::vector<std::unique_ptr<EffectBase>> effects;
    double currentSampleRate = 48000.0;
    int currentMaxBlockSize = 512;
};

} // namespace mcamp
