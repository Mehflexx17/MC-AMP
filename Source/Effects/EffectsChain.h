#pragma once

#include "AllEffects.h"
#include <juce_core/juce_core.h>
#include <vector>
#include <memory>

namespace mcamp
{

class EffectsChain
{
public:
    EffectsChain() = default;

    void prepare(double sampleRate, int maxBlockSize);
    void reset();
    void process(float* left, float* right, int numSamples) noexcept;

    int addEffect(EffectType type);
    void removeEffect(int index);
    bool moveEffect(int fromIndex, int toIndex);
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
