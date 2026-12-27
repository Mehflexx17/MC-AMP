#include "EffectsChain.h"

namespace mcamp
{

void EffectsChain::prepare(double sampleRate, int maxBlockSize)
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    currentMaxBlockSize = maxBlockSize > 0 ? maxBlockSize : 512;
    for (auto& fx : effects)
        fx->prepare(currentSampleRate, currentMaxBlockSize);
}

void EffectsChain::reset()
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    for (auto& fx : effects)
        fx->reset();
}

void EffectsChain::process(float* left, float* right, int numSamples) noexcept
{
    const juce::SpinLock::ScopedTryLockType tryLock(chainLock);
    if (!tryLock.isLocked())
        return;

    for (auto& fx : effects)
        fx->process(left, right, numSamples);
}

int EffectsChain::addEffect(EffectType type)
{
    auto fx = createEffectByType(type);
    fx->prepare(currentSampleRate, currentMaxBlockSize);

    const juce::SpinLock::ScopedLockType lock(chainLock);
    effects.push_back(std::move(fx));
    return static_cast<int>(effects.size()) - 1;
}

void EffectsChain::removeEffect(int index)
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    if (index >= 0 && index < static_cast<int>(effects.size()))
        effects.erase(effects.begin() + index);
}

bool EffectsChain::moveEffect(int fromIndex, int toIndex, std::optional<EffectStage> stage)
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    const int n = static_cast<int>(effects.size());
    if (fromIndex < 0 || fromIndex >= n || toIndex < 0 || toIndex >= n)
        return false;

    auto& source = effects[static_cast<size_t>(fromIndex)];
    const bool changedStage = stage.has_value() && source->getStage() != *stage;
    if (changedStage)
        source->setStage(*stage);
    if (fromIndex == toIndex)
        return changedStage;

    auto item = std::move(effects[static_cast<size_t>(fromIndex)]);
    effects.erase(effects.begin() + fromIndex);
    effects.insert(effects.begin() + toIndex, std::move(item));
    return true;
}

void EffectsChain::clear()
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    effects.clear();
}

int EffectsChain::getNumEffects() const
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    return static_cast<int>(effects.size());
}

EffectBase* EffectsChain::getEffect(int index) const
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    if (index >= 0 && index < static_cast<int>(effects.size()))
        return effects[static_cast<size_t>(index)].get();
    return nullptr;
}

void EffectsChain::setEffectBypassed(int index, bool bypassed)
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    if (index >= 0 && index < static_cast<int>(effects.size()))
        effects[static_cast<size_t>(index)]->setBypassed(bypassed);
}

void EffectsChain::setEffectParameter(int effectIndex, int paramIndex, float value)
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    if (effectIndex >= 0 && effectIndex < static_cast<int>(effects.size()))
        effects[static_cast<size_t>(effectIndex)]->setParameterValue(paramIndex, value);
}

juce::var EffectsChain::toJson() const
{
    const juce::SpinLock::ScopedLockType lock(chainLock);
    juce::Array<juce::var> arr;
    for (const auto& fx : effects)
        arr.add(fx->toJson());
    return juce::var(arr);
}

void EffectsChain::fromJson(const juce::var& v)
{
    std::vector<std::unique_ptr<EffectBase>> newEffects;
    if (auto* arr = v.getArray())
    {
        for (const auto& item : *arr)
        {
            if (auto* obj = item.getDynamicObject())
            {
                const int t = juce::jlimit(0, static_cast<int>(EffectType::TapeEcho),
                                           static_cast<int>(obj->getProperty("type")));
                auto fx = createEffectByType(static_cast<EffectType>(t));
                fx->prepare(currentSampleRate, currentMaxBlockSize);
                fx->fromJson(item);
                newEffects.push_back(std::move(fx));
            }
        }
    }

    const juce::SpinLock::ScopedLockType lock(chainLock);
    effects = std::move(newEffects);
}

} // namespace mcamp
