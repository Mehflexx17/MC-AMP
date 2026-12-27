#pragma once

#include "EffectBase.h"
#include "DSP/DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

namespace mcamp
{

std::unique_ptr<EffectBase> createEffectByType(EffectType type);
juce::String getEffectNameKey(EffectType type);
juce::String getEffectDescriptionKey(EffectType type);

class NoiseGateEffect final : public EffectBase
{
public:
    NoiseGateEffect();
    juce::String getNameKey() const override { return "fx.noise_gate"; }
    juce::String getDescriptionKey() const override { return "fx.noise_gate.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    float envelope = 0.0f;
    float gain = 1.0f;
    int holdCounter = 0;
    bool gateOpen = false;
};

class CompressorEffect final : public EffectBase
{
public:
    CompressorEffect();
    juce::String getNameKey() const override { return "fx.compressor"; }
    juce::String getDescriptionKey() const override { return "fx.compressor.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    float env = 0.0f;
};

class OverdriveEffect final : public EffectBase
{
public:
    OverdriveEffect();
    juce::String getNameKey() const override { return "fx.overdrive"; }
    juce::String getDescriptionKey() const override { return "fx.overdrive.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::array<dsp::Biquad, 2> toneFilter;
    std::array<dsp::DcBlocker, 2> dc;
};

class DistortionEffect final : public EffectBase
{
public:
    DistortionEffect();
    juce::String getNameKey() const override { return "fx.distortion"; }
    juce::String getDescriptionKey() const override { return "fx.distortion.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::array<dsp::Biquad, 2> preHpf;
    std::array<dsp::Biquad, 2> toneFilter;
    std::array<dsp::DcBlocker, 2> dc;
};

class FuzzEffect final : public EffectBase
{
public:
    FuzzEffect();
    juce::String getNameKey() const override { return "fx.fuzz"; }
    juce::String getDescriptionKey() const override { return "fx.fuzz.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::array<dsp::Biquad, 2> toneFilter;
    std::array<dsp::DcBlocker, 2> dc;
};

class EqualizerEffect final : public EffectBase
{
public:
    EqualizerEffect();
    juce::String getNameKey() const override { return "fx.equalizer"; }
    juce::String getDescriptionKey() const override { return "fx.equalizer.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::array<std::array<dsp::Biquad, 5>, 2> bands;
    std::array<float, 5> lastGains { 0, 0, 0, 0, 0 };
};

class ParametricEqEffect final : public EffectBase
{
public:
    ParametricEqEffect();
    juce::String getNameKey() const override { return "fx.parametric_eq"; }
    juce::String getDescriptionKey() const override { return "fx.parametric_eq.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::array<dsp::Biquad, 2> lowShelf, midPeak, highShelf;
    float lastVals[7] {};
};

class ChorusEffect final : public EffectBase
{
public:
    ChorusEffect();
    juce::String getNameKey() const override { return "fx.chorus"; }
    juce::String getDescriptionKey() const override { return "fx.chorus.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::vector<float> bufL, bufR;
    int writePos = 0;
    float lfoPhase = 0.0f;
};

class FlangerEffect final : public EffectBase
{
public:
    FlangerEffect();
    juce::String getNameKey() const override { return "fx.flanger"; }
    juce::String getDescriptionKey() const override { return "fx.flanger.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::vector<float> bufL, bufR;
    int writePos = 0;
    float lfoPhase = 0.0f;
};

class PhaserEffect final : public EffectBase
{
public:
    PhaserEffect();
    juce::String getNameKey() const override { return "fx.phaser"; }
    juce::String getDescriptionKey() const override { return "fx.phaser.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::array<std::array<float, 4>, 2> apState {};
    std::array<float, 2> lastOut {};
    float lfoPhase = 0.0f;
};

class DelayEffect final : public EffectBase
{
public:
    DelayEffect();
    juce::String getNameKey() const override { return "fx.delay"; }
    juce::String getDescriptionKey() const override { return "fx.delay.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::vector<float> bufL, bufR;
    int writePos = 0;
    std::array<dsp::Biquad, 2> fbLpf;
};

class ReverbEffect final : public EffectBase
{
public:
    ReverbEffect();
    juce::String getNameKey() const override { return "fx.reverb"; }
    juce::String getDescriptionKey() const override { return "fx.reverb.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    juce::Reverb reverb;
};

class TremoloEffect final : public EffectBase
{
public:
    TremoloEffect();
    juce::String getNameKey() const override { return "fx.tremolo"; }
    juce::String getDescriptionKey() const override { return "fx.tremolo.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    float lfoPhase = 0.0f;
};

class VolumeEffect final : public EffectBase
{
public:
    VolumeEffect();
    juce::String getNameKey() const override { return "fx.volume"; }
    juce::String getDescriptionKey() const override { return "fx.volume.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
};

class WahEffect final : public EffectBase
{
public:
    WahEffect();
    juce::String getNameKey() const override { return "fx.wah"; }
    juce::String getDescriptionKey() const override { return "fx.wah.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    juce::dsp::StateVariableTPTFilter<float> sweepFilter;
    juce::SmoothedValue<float> pedalPosition;
    float env = 0.0f;
};

class CleanBoostEffect final : public EffectBase
{
public:
    CleanBoostEffect();
    juce::String getNameKey() const override { return "fx.clean_boost"; }
    juce::String getDescriptionKey() const override { return "fx.clean_boost.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::array<dsp::Biquad, 2> midBoost;
};

class OctaverEffect final : public EffectBase
{
public:
    OctaverEffect();
    juce::String getNameKey() const override { return "fx.octaver"; }
    juce::String getDescriptionKey() const override { return "fx.octaver.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    float prevSample = 0.0f;
    float subFlip = 1.0f;
    std::array<dsp::Biquad, 2> subLpf;
};

class TapeEchoEffect final : public EffectBase
{
public:
    TapeEchoEffect();
    juce::String getNameKey() const override { return "fx.tape_echo"; }
    juce::String getDescriptionKey() const override { return "fx.tape_echo.desc"; }
    void prepare(double sr, int maxBlock) override;
    void reset() override;
    void process(float* left, float* right, int numSamples) noexcept override;
private:
    std::vector<float> bufL, bufR;
    int writePos = 0;
    float wowPhase = 0.0f;
    std::array<dsp::Biquad, 2> tapeLpf;
};

} // namespace mcamp
