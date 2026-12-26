#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <vector>
#include <memory>

namespace mcamp
{

enum class EffectType
{
    NoiseGate = 0,
    Compressor,
    Overdrive,
    Distortion,
    Fuzz,
    Equalizer,
    ParametricEQ,
    Chorus,
    Flanger,
    Phaser,
    Delay,
    Reverb,
    Tremolo,
    Volume,
    Wah,
    CleanBoost,
    Octaver,
    TapeEcho
};

struct EffectParameter
{
    juce::String id;
    juce::String label;
    juce::String unit;
    float minVal = 0.0f;
    float maxVal = 1.0f;
    float defaultVal = 0.5f;
    float step = 0.01f;
    std::atomic<float> value { 0.5f };

    EffectParameter(juce::String idIn, juce::String labelIn, juce::String unitIn,
                    float minIn, float maxIn, float defIn, float stepIn = 0.01f)
        : id(std::move(idIn)), label(std::move(labelIn)), unit(std::move(unitIn)),
          minVal(minIn), maxVal(maxIn), defaultVal(defIn), step(stepIn), value(defIn)
    {}

    EffectParameter(const EffectParameter& other)
        : id(other.id), label(other.label), unit(other.unit),
          minVal(other.minVal), maxVal(other.maxVal), defaultVal(other.defaultVal),
          step(other.step), value(other.value.load(std::memory_order_relaxed))
    {}

    float get() const noexcept { return value.load(std::memory_order_relaxed); }
    void set(float v) noexcept { value.store(juce::jlimit(minVal, maxVal, v), std::memory_order_relaxed); }
    void reset() noexcept { value.store(defaultVal, std::memory_order_relaxed); }
};

enum class EffectStage { Input, Loop, Rack };

class EffectBase
{
public:
    explicit EffectBase(EffectType typeIn) : type(typeIn) {}
    virtual ~EffectBase() = default;

    EffectType getType() const noexcept { return type; }
    virtual juce::String getNameKey() const = 0;
    virtual juce::String getDescriptionKey() const = 0;

    virtual void prepare(double sampleRate, int maxBlockSize) = 0;
    virtual void reset() = 0;
    virtual void process(float* left, float* right, int numSamples) noexcept = 0;

    void setBypassed(bool b) noexcept { bypassed.store(b, std::memory_order_relaxed); }
    bool isBypassed() const noexcept { return bypassed.load(std::memory_order_relaxed); }
    EffectStage getStage() const noexcept { return stage.load(std::memory_order_relaxed); }
    void setStage(EffectStage value) noexcept { stage.store(value, std::memory_order_relaxed); }

    int getNumParameters() const noexcept { return static_cast<int>(params.size()); }
    EffectParameter& getParameter(int index) { return params.at(static_cast<size_t>(index)); }
    const EffectParameter& getParameter(int index) const { return params.at(static_cast<size_t>(index)); }

    void setParameterValue(int index, float val) noexcept
    {
        if (index >= 0 && index < static_cast<int>(params.size()))
            params[static_cast<size_t>(index)].set(val);
    }

    float getParameterValue(int index) const noexcept
    {
        if (index >= 0 && index < static_cast<int>(params.size()))
            return params[static_cast<size_t>(index)].get();
        return 0.0f;
    }

    void resetAllParameters() noexcept
    {
        for (auto& p : params)
            p.reset();
    }

    juce::var toJson() const
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("type", static_cast<int>(type));
        obj->setProperty("bypassed", isBypassed());
        obj->setProperty("stage", static_cast<int>(getStage()));

        auto* pObj = new juce::DynamicObject();
        for (const auto& p : params)
            pObj->setProperty(p.id, p.get());
        obj->setProperty("params", juce::var(pObj));
        return juce::var(obj);
    }

    void fromJson(const juce::var& v)
    {
        if (auto* obj = v.getDynamicObject())
        {
            setStage(static_cast<EffectStage>(juce::jlimit(0, 2, static_cast<int>(obj->getProperty("stage")))));
            if (obj->hasProperty("bypassed"))
                setBypassed(static_cast<bool>(obj->getProperty("bypassed")));

            if (auto* pObj = obj->getProperty("params").getDynamicObject())
            {
                for (auto& p : params)
                {
                    if (pObj->hasProperty(p.id))
                        p.set(static_cast<float>(pObj->getProperty(p.id)));
                }
            }
        }
    }

protected:
    void addParam(const juce::String& id, const juce::String& label, const juce::String& unit,
                  float minVal, float maxVal, float defaultVal, float step = 0.01f)
    {
        params.emplace_back(id, label, unit, minVal, maxVal, defaultVal, step);
    }

    double sampleRate = 48000.0;
    std::vector<EffectParameter> params;

private:
    EffectType type;
    std::atomic<bool> bypassed { false };
    std::atomic<EffectStage> stage { EffectStage::Input };
};

} // namespace mcamp
