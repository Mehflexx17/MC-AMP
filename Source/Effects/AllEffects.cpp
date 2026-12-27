#include "AllEffects.h"
#include <cmath>
#include <algorithm>

namespace mcamp
{

std::unique_ptr<EffectBase> createEffectByType(EffectType type)
{
    switch (type)
    {
        case EffectType::NoiseGate:    return std::make_unique<NoiseGateEffect>();
        case EffectType::Compressor:   return std::make_unique<CompressorEffect>();
        case EffectType::Overdrive:    return std::make_unique<OverdriveEffect>();
        case EffectType::Distortion:   return std::make_unique<DistortionEffect>();
        case EffectType::Fuzz:         return std::make_unique<FuzzEffect>();
        case EffectType::Equalizer:    return std::make_unique<EqualizerEffect>();
        case EffectType::ParametricEQ: return std::make_unique<ParametricEqEffect>();
        case EffectType::Chorus:       return std::make_unique<ChorusEffect>();
        case EffectType::Flanger:      return std::make_unique<FlangerEffect>();
        case EffectType::Phaser:       return std::make_unique<PhaserEffect>();
        case EffectType::Delay:        return std::make_unique<DelayEffect>();
        case EffectType::Reverb:       return std::make_unique<ReverbEffect>();
        case EffectType::Tremolo:      return std::make_unique<TremoloEffect>();
        case EffectType::Volume:       return std::make_unique<VolumeEffect>();
        case EffectType::Wah:          return std::make_unique<WahEffect>();
        case EffectType::CleanBoost:   return std::make_unique<CleanBoostEffect>();
        case EffectType::Octaver:      return std::make_unique<OctaverEffect>();
        case EffectType::TapeEcho:     return std::make_unique<TapeEchoEffect>();
        default:                       return std::make_unique<VolumeEffect>();
    }
}

juce::String getEffectNameKey(EffectType type)
{
    return createEffectByType(type)->getNameKey();
}

juce::String getEffectDescriptionKey(EffectType type)
{
    return createEffectByType(type)->getDescriptionKey();
}

// 1. Noise Gate (Hysteresis + Hold + Smooth Attack/Release + Attenuation Range)
NoiseGateEffect::NoiseGateEffect() : EffectBase(EffectType::NoiseGate)
{
    addParam("threshold", "Threshold", "dB", -80.0f, -10.0f, -48.0f, 0.5f);
    addParam("attack",    "Attack",    "ms", 0.2f, 25.0f, 1.5f, 0.2f);
    addParam("hold",      "Hold",      "ms", 10.0f, 400.0f, 75.0f, 5.0f);
    addParam("release",   "Release",   "ms", 15.0f, 600.0f, 120.0f, 5.0f);
}

void NoiseGateEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reset(); }
void NoiseGateEffect::reset() { envelope = 0.0f; gain = 1.0f; holdCounter = 0; gateOpen = false; }

void NoiseGateEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;

    const float openThresh  = std::pow(10.0f, params[0].get() / 20.0f);
    const float closeThresh = openThresh * 0.5f; // -6 dB hysteresis prevents chatter
    const float attCoeff = std::exp(-1.0f / (static_cast<float>(sampleRate) * juce::jmax(0.0002f, params[1].get() * 0.001f)));
    const int holdSamples = static_cast<int>(sampleRate * params[2].get() * 0.001);
    const float relCoeff = std::exp(-1.0f / (static_cast<float>(sampleRate) * juce::jmax(0.01f, params[3].get() * 0.001f)));

    const float envAtt = std::exp(-1.0f / (static_cast<float>(sampleRate) * 0.0015f));
    const float envRel = std::exp(-1.0f / (static_cast<float>(sampleRate) * 0.040f));

    for (int i = 0; i < numSamples; ++i)
    {
        const float peak = juce::jmax(std::abs(left[i]), right != nullptr ? std::abs(right[i]) : 0.0f);
        const float eCoeff = (peak > envelope) ? envAtt : envRel;
        envelope = dsp::flushDenormal(peak + eCoeff * (envelope - peak));

        if (envelope >= openThresh)
        {
            gateOpen = true;
            holdCounter = holdSamples;
        }
        else if (gateOpen)
        {
            if (envelope >= closeThresh)
            {
                holdCounter = holdSamples;
            }
            else if (holdCounter > 0)
            {
                --holdCounter;
            }
            else
            {
                gateOpen = false;
            }
        }

        const float targetGain = gateOpen ? 1.0f : 0.0f;
        const float gCoeff = (targetGain > gain) ? attCoeff : relCoeff;
        gain = dsp::flushDenormal(targetGain + gCoeff * (gain - targetGain));

        left[i] *= gain;
        if (right != nullptr) right[i] *= gain;
    }
}

// 2. Compressor
CompressorEffect::CompressorEffect() : EffectBase(EffectType::Compressor)
{
    addParam("threshold", "Threshold", "dB", -40.0f, 0.0f, -18.0f, 0.5f);
    addParam("ratio", "Ratio", ":1", 1.0f, 12.0f, 4.0f, 0.5f);
    addParam("attack", "Attack", "ms", 1.0f, 80.0f, 10.0f, 1.0f);
    addParam("release", "Release", "ms", 20.0f, 600.0f, 150.0f, 5.0f);
    addParam("makeup", "Makeup", "dB", 0.0f, 18.0f, 3.0f, 0.5f);
}

void CompressorEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reset(); }
void CompressorEffect::reset() { env = 0.0f; }

void CompressorEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float threshDb = params[0].get();
    const float ratio = params[1].get();
    const float att = std::exp(-1.0f / (static_cast<float>(sampleRate) * params[2].get() * 0.001f));
    const float rel = std::exp(-1.0f / (static_cast<float>(sampleRate) * params[3].get() * 0.001f));
    const float makeup = std::pow(10.0f, params[4].get() / 20.0f);

    for (int i = 0; i < numSamples; ++i)
    {
        const float peak = juce::jmax(std::abs(left[i]), right != nullptr ? std::abs(right[i]) : 0.0f);
        const float coeff = (peak > env) ? att : rel;
        env = dsp::flushDenormal(peak + coeff * (env - peak));
        const float envDb = 20.0f * std::log10(juce::jmax(1.0e-6f, env));
        float gainDb = 0.0f;
        if (envDb > threshDb)
            gainDb = (threshDb + (envDb - threshDb) / ratio) - envDb;
        const float g = std::pow(10.0f, gainDb / 20.0f) * makeup;
        left[i] = juce::jlimit(-1.0f, 1.0f, left[i] * g);
        if (right != nullptr) right[i] = juce::jlimit(-1.0f, 1.0f, right[i] * g);
    }
}

// 3. Overdrive
OverdriveEffect::OverdriveEffect() : EffectBase(EffectType::Overdrive)
{
    addParam("drive", "Drive", "", 0.0f, 10.0f, 4.5f, 0.1f);
    addParam("tone", "Tone", "Hz", 800.0f, 6500.0f, 3200.0f, 50.0f);
    addParam("level", "Level", "", 0.0f, 1.5f, 0.8f, 0.02f);
}

void OverdriveEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reset(); }
void OverdriveEffect::reset() { for (int i = 0; i < 2; ++i) { toneFilter[i].reset(); dc[i].reset(); } }

void OverdriveEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float drive = 1.5f + params[0].get() * 2.2f;
    const float toneFreq = params[1].get();
    const float level = params[2].get();
    for (int ch = 0; ch < 2; ++ch) toneFilter[ch].setLowPass(sampleRate, toneFreq, 0.707f);

    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = toneFilter[0].process(dc[0].process(dsp::tubeAsymmetric(left[i] * drive, 0.12f))) * level;
        if (right != nullptr)
            right[i] = toneFilter[1].process(dc[1].process(dsp::tubeAsymmetric(right[i] * drive, 0.12f))) * level;
    }
}

// 4. Distortion
DistortionEffect::DistortionEffect() : EffectBase(EffectType::Distortion)
{
    addParam("gain", "Gain", "", 0.0f, 10.0f, 6.0f, 0.1f);
    addParam("tone", "Tone", "Hz", 900.0f, 7000.0f, 3800.0f, 50.0f);
    addParam("level", "Level", "", 0.0f, 1.5f, 0.75f, 0.02f);
}

void DistortionEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reset(); }
void DistortionEffect::reset() { for (int i = 0; i < 2; ++i) { preHpf[i].reset(); toneFilter[i].reset(); dc[i].reset(); } }

void DistortionEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float drive = 2.5f + params[0].get() * 4.5f;
    const float toneFreq = params[1].get();
    const float level = params[2].get();
    for (int ch = 0; ch < 2; ++ch)
    {
        preHpf[ch].setHighPass(sampleRate, 110.0f, 0.707f);
        toneFilter[ch].setLowPass(sampleRate, toneFreq, 0.75f);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        float l = dsp::diodeClip(preHpf[0].process(left[i]) * drive);
        left[i] = toneFilter[0].process(dc[0].process(dsp::softClipTanh(l * 2.2f))) * level;
        if (right != nullptr)
        {
            float r = dsp::diodeClip(preHpf[1].process(right[i]) * drive);
            right[i] = toneFilter[1].process(dc[1].process(dsp::softClipTanh(r * 2.2f))) * level;
        }
    }
}

// 5. Fuzz
FuzzEffect::FuzzEffect() : EffectBase(EffectType::Fuzz)
{
    addParam("fuzz", "Fuzz", "", 0.0f, 10.0f, 7.0f, 0.1f);
    addParam("tone", "Tone", "Hz", 600.0f, 5500.0f, 2600.0f, 50.0f);
    addParam("level", "Level", "", 0.0f, 1.5f, 0.7f, 0.02f);
}

void FuzzEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reset(); }
void FuzzEffect::reset() { for (int i = 0; i < 2; ++i) { toneFilter[i].reset(); dc[i].reset(); } }

void FuzzEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float drive = 4.0f + params[0].get() * 8.0f;
    const float toneFreq = params[1].get();
    const float level = params[2].get();
    for (int ch = 0; ch < 2; ++ch) toneFilter[ch].setLowPass(sampleRate, toneFreq, 0.8f);

    for (int i = 0; i < numSamples; ++i)
    {
        float l = juce::jlimit(-0.85f, 0.85f, std::tanh(left[i] * drive) * 1.4f);
        left[i] = toneFilter[0].process(dc[0].process(l)) * level;
        if (right != nullptr)
        {
            float r = juce::jlimit(-0.85f, 0.85f, std::tanh(right[i] * drive) * 1.4f);
            right[i] = toneFilter[1].process(dc[1].process(r)) * level;
        }
    }
}

// 6. Graphic Equalizer (5-band)
EqualizerEffect::EqualizerEffect() : EffectBase(EffectType::Equalizer)
{
    addParam("b80",  "80 Hz",  "dB", -12.0f, 12.0f, 0.0f, 0.5f);
    addParam("b250", "250 Hz", "dB", -12.0f, 12.0f, 0.0f, 0.5f);
    addParam("b800", "800 Hz", "dB", -12.0f, 12.0f, 0.0f, 0.5f);
    addParam("b2k5", "2.5 kHz","dB", -12.0f, 12.0f, 0.0f, 0.5f);
    addParam("b6k",  "6 kHz",  "dB", -12.0f, 12.0f, 0.0f, 0.5f);
}

void EqualizerEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; lastGains.fill(-99.0f); reset(); }
void EqualizerEffect::reset() { for (auto& ch : bands) for (auto& b : ch) b.reset(); }

void EqualizerEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    constexpr float freqs[5] = { 80.0f, 250.0f, 800.0f, 2500.0f, 6000.0f };
    for (int b = 0; b < 5; ++b)
    {
        const float g = params[b].get();
        if (g != lastGains[static_cast<size_t>(b)])
        {
            lastGains[static_cast<size_t>(b)] = g;
            bands[0][static_cast<size_t>(b)].setPeaking(sampleRate, freqs[b], 1.1f, g);
            bands[1][static_cast<size_t>(b)].setPeaking(sampleRate, freqs[b], 1.1f, g);
        }
    }
    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i];
        for (int b = 0; b < 5; ++b) l = bands[0][static_cast<size_t>(b)].process(l);
        left[i] = l;
        if (right != nullptr)
        {
            float r = right[i];
            for (int b = 0; b < 5; ++b) r = bands[1][static_cast<size_t>(b)].process(r);
            right[i] = r;
        }
    }
}

// 7. Parametric EQ
ParametricEqEffect::ParametricEqEffect() : EffectBase(EffectType::ParametricEQ)
{
    addParam("lowFreq",  "Low Freq",  "Hz", 40.0f, 300.0f, 110.0f, 5.0f);
    addParam("lowGain",  "Low Gain",  "dB", -12.0f, 12.0f, 0.0f, 0.5f);
    addParam("midFreq",  "Mid Freq",  "Hz", 300.0f, 3500.0f, 950.0f, 25.0f);
    addParam("midGain",  "Mid Gain",  "dB", -12.0f, 12.0f, 0.0f, 0.5f);
    addParam("midQ",     "Mid Q",     "",   0.4f, 6.0f, 1.2f, 0.1f);
    addParam("highFreq", "High Freq", "Hz", 2000.0f, 10000.0f, 4200.0f, 100.0f);
    addParam("highGain", "High Gain", "dB", -12.0f, 12.0f, 0.0f, 0.5f);
}

void ParametricEqEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; std::fill(std::begin(lastVals), std::end(lastVals), -999.0f); reset(); }
void ParametricEqEffect::reset() { for (int i = 0; i < 2; ++i) { lowShelf[i].reset(); midPeak[i].reset(); highShelf[i].reset(); } }

void ParametricEqEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    bool changed = false;
    for (int i = 0; i < 7; ++i)
    {
        if (params[i].get() != lastVals[i]) { lastVals[i] = params[i].get(); changed = true; }
    }
    if (changed)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            lowShelf[ch].setLowShelf(sampleRate, lastVals[0], lastVals[1], 0.707f);
            midPeak[ch].setPeaking(sampleRate, lastVals[2], lastVals[4], lastVals[3]);
            highShelf[ch].setHighShelf(sampleRate, lastVals[5], lastVals[6], 0.707f);
        }
    }
    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = highShelf[0].process(midPeak[0].process(lowShelf[0].process(left[i])));
        if (right != nullptr)
            right[i] = highShelf[1].process(midPeak[1].process(lowShelf[1].process(right[i])));
    }
}

// Helper for fractional delay read
namespace
{
inline float readDelayLinear(const std::vector<float>& buf, int writePos, float delaySamples) noexcept
{
    const int size = static_cast<int>(buf.size());
    if (size <= 0) return 0.0f;
    float readPos = static_cast<float>(writePos) - delaySamples;
    while (readPos < 0.0f) readPos += static_cast<float>(size);
    const int i0 = static_cast<int>(readPos) % size;
    const int i1 = (i0 + 1) % size;
    const float frac = readPos - std::floor(readPos);
    return buf[static_cast<size_t>(i0)] * (1.0f - frac) + buf[static_cast<size_t>(i1)] * frac;
}
}

// 8. Chorus
ChorusEffect::ChorusEffect() : EffectBase(EffectType::Chorus)
{
    addParam("rate",  "Rate",  "Hz", 0.1f, 5.0f, 1.2f, 0.05f);
    addParam("depth", "Depth", "ms", 0.5f, 12.0f, 4.0f, 0.2f);
    addParam("mix",   "Mix",   "",   0.0f, 1.0f, 0.45f, 0.02f);
}

void ChorusEffect::prepare(double sr, int)
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    const size_t sz = static_cast<size_t>(sampleRate * 0.1);
    bufL.assign(sz, 0.0f);
    bufR.assign(sz, 0.0f);
    reset();
}
void ChorusEffect::reset() { std::fill(bufL.begin(), bufL.end(), 0.0f); std::fill(bufR.begin(), bufR.end(), 0.0f); writePos = 0; lfoPhase = 0.0f; }

void ChorusEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr || bufL.empty()) return;
    const float rate = params[0].get();
    const float depthSamp = params[1].get() * 0.001f * static_cast<float>(sampleRate);
    const float baseSamp = 0.012f * static_cast<float>(sampleRate);
    const float mix = params[2].get();
    const float phaseInc = rate / static_cast<float>(sampleRate);

    for (int i = 0; i < numSamples; ++i)
    {
        const float lfoL = 0.5f + 0.5f * std::sin(2.0f * dsp::kPi * lfoPhase);
        const float lfoR = 0.5f + 0.5f * std::sin(2.0f * dsp::kPi * (lfoPhase + 0.25f));
        lfoPhase += phaseInc;
        if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

        const float inL = left[i];
        bufL[static_cast<size_t>(writePos)] = inL;
        const float wetL = readDelayLinear(bufL, writePos, baseSamp + lfoL * depthSamp);
        left[i] = inL * (1.0f - mix) + wetL * mix;

        if (right != nullptr)
        {
            const float inR = right[i];
            bufR[static_cast<size_t>(writePos)] = inR;
            const float wetR = readDelayLinear(bufR, writePos, baseSamp + lfoR * depthSamp);
            right[i] = inR * (1.0f - mix) + wetR * mix;
        }
        writePos = (writePos + 1) % static_cast<int>(bufL.size());
    }
}

// 9. Flanger
FlangerEffect::FlangerEffect() : EffectBase(EffectType::Flanger)
{
    addParam("rate",     "Rate",     "Hz", 0.05f, 4.0f, 0.45f, 0.05f);
    addParam("depth",    "Depth",    "ms", 0.2f, 6.0f, 2.5f, 0.1f);
    addParam("feedback", "Feedback", "",  -0.85f, 0.85f, 0.5f, 0.02f);
    addParam("mix",      "Mix",      "",   0.0f, 1.0f, 0.5f, 0.02f);
}

void FlangerEffect::prepare(double sr, int)
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    const size_t sz = static_cast<size_t>(sampleRate * 0.05);
    bufL.assign(sz, 0.0f);
    bufR.assign(sz, 0.0f);
    reset();
}
void FlangerEffect::reset() { std::fill(bufL.begin(), bufL.end(), 0.0f); std::fill(bufR.begin(), bufR.end(), 0.0f); writePos = 0; lfoPhase = 0.0f; }

void FlangerEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr || bufL.empty()) return;
    const float rate = params[0].get();
    const float depthSamp = params[1].get() * 0.001f * static_cast<float>(sampleRate);
    const float baseSamp = 0.0015f * static_cast<float>(sampleRate);
    const float fb = params[2].get();
    const float mix = params[3].get();
    const float phaseInc = rate / static_cast<float>(sampleRate);

    for (int i = 0; i < numSamples; ++i)
    {
        const float lfo = 0.5f + 0.5f * std::sin(2.0f * dsp::kPi * lfoPhase);
        lfoPhase += phaseInc;
        if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

        const float dSamp = baseSamp + lfo * depthSamp;
        const float delL = readDelayLinear(bufL, writePos, dSamp);
        bufL[static_cast<size_t>(writePos)] = juce::jlimit(-1.0f, 1.0f, left[i] + delL * fb);
        left[i] = left[i] * (1.0f - mix) + delL * mix;

        if (right != nullptr)
        {
            const float delR = readDelayLinear(bufR, writePos, dSamp);
            bufR[static_cast<size_t>(writePos)] = juce::jlimit(-1.0f, 1.0f, right[i] + delR * fb);
            right[i] = right[i] * (1.0f - mix) + delR * mix;
        }
        writePos = (writePos + 1) % static_cast<int>(bufL.size());
    }
}

// 10. Phaser
PhaserEffect::PhaserEffect() : EffectBase(EffectType::Phaser)
{
    addParam("rate",     "Rate",     "Hz", 0.1f, 5.0f, 0.7f, 0.05f);
    addParam("depth",    "Depth",    "",   0.0f, 1.0f, 0.7f, 0.02f);
    addParam("feedback", "Feedback", "",   0.0f, 0.85f, 0.45f, 0.02f);
    addParam("mix",      "Mix",      "",   0.0f, 1.0f, 0.5f, 0.02f);
}

void PhaserEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reset(); }
void PhaserEffect::reset() { for (auto& ch : apState) ch.fill(0.0f); lastOut.fill(0.0f); lfoPhase = 0.0f; }

void PhaserEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float rate = params[0].get();
    const float depth = params[1].get();
    const float fb = params[2].get();
    const float mix = params[3].get();
    const float phaseInc = rate / static_cast<float>(sampleRate);

    for (int i = 0; i < numSamples; ++i)
    {
        const float lfo = 0.5f + 0.5f * std::sin(2.0f * dsp::kPi * lfoPhase);
        lfoPhase += phaseInc;
        if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

        const float freq = 250.0f + lfo * depth * 2200.0f;
        const float t = std::tan(dsp::kPi * freq / static_cast<float>(sampleRate));
        const float coeff = (t - 1.0f) / (t + 1.0f);

        auto runStages = [&](float x, int ch) noexcept
        {
            float y = x + lastOut[static_cast<size_t>(ch)] * fb;
            for (int s = 0; s < 4; ++s)
            {
                const float apOut = coeff * y + apState[static_cast<size_t>(ch)][static_cast<size_t>(s)];
                apState[static_cast<size_t>(ch)][static_cast<size_t>(s)] = dsp::flushDenormal(y - coeff * apOut);
                y = apOut;
            }
            lastOut[static_cast<size_t>(ch)] = y;
            return x * (1.0f - mix) + y * mix;
        };

        left[i] = runStages(left[i], 0);
        if (right != nullptr) right[i] = runStages(right[i], 1);
    }
}

// 11. Delay
DelayEffect::DelayEffect() : EffectBase(EffectType::Delay)
{
    addParam("time",     "Time",     "ms", 40.0f, 1200.0f, 380.0f, 5.0f);
    addParam("feedback", "Feedback", "",   0.0f, 0.9f, 0.4f, 0.02f);
    addParam("tone",     "Tone",     "Hz", 800.0f, 9000.0f, 4500.0f, 100.0f);
    addParam("mix",      "Mix",      "",   0.0f, 1.0f, 0.32f, 0.02f);
}

void DelayEffect::prepare(double sr, int)
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    const size_t sz = static_cast<size_t>(sampleRate * 1.5);
    bufL.assign(sz, 0.0f);
    bufR.assign(sz, 0.0f);
    reset();
}
void DelayEffect::reset()
{
    std::fill(bufL.begin(), bufL.end(), 0.0f);
    std::fill(bufR.begin(), bufR.end(), 0.0f);
    writePos = 0;
    fbLpf[0].reset();
    fbLpf[1].reset();
}

void DelayEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr || bufL.empty()) return;
    const float delaySamp = juce::jlimit(1.0f, static_cast<float>(bufL.size() - 2),
                                         params[0].get() * 0.001f * static_cast<float>(sampleRate));
    const float fb = params[1].get();
    const float tone = params[2].get();
    const float mix = params[3].get();
    fbLpf[0].setLowPass(sampleRate, tone, 0.707f);
    fbLpf[1].setLowPass(sampleRate, tone, 0.707f);

    for (int i = 0; i < numSamples; ++i)
    {
        const float delL = readDelayLinear(bufL, writePos, delaySamp);
        bufL[static_cast<size_t>(writePos)] = fbLpf[0].process(left[i] + delL * fb);
        left[i] = left[i] * (1.0f - mix) + delL * mix;

        if (right != nullptr)
        {
            const float delR = readDelayLinear(bufR, writePos, delaySamp);
            bufR[static_cast<size_t>(writePos)] = fbLpf[1].process(right[i] + delR * fb);
            right[i] = right[i] * (1.0f - mix) + delR * mix;
        }
        writePos = (writePos + 1) % static_cast<int>(bufL.size());
    }
}

// 12. Reverb
ReverbEffect::ReverbEffect() : EffectBase(EffectType::Reverb)
{
    addParam("size",    "Size",    "", 0.0f, 1.0f, 0.55f, 0.02f);
    addParam("damping", "Damping", "", 0.0f, 1.0f, 0.45f, 0.02f);
    addParam("width",   "Width",   "", 0.0f, 1.0f, 0.85f, 0.02f);
    addParam("mix",     "Mix",     "", 0.0f, 1.0f, 0.30f, 0.02f);
}

void ReverbEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reverb.setSampleRate(sampleRate); reset(); }
void ReverbEffect::reset() { reverb.reset(); }

void ReverbEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    juce::Reverb::Parameters p;
    p.roomSize = params[0].get();
    p.damping  = params[1].get();
    p.width    = params[2].get();
    p.wetLevel = params[3].get();
    p.dryLevel = 1.0f - p.wetLevel * 0.5f;
    reverb.setParameters(p);

    if (right != nullptr)
        reverb.processStereo(left, right, numSamples);
    else
        reverb.processMono(left, numSamples);
}

// 13. Tremolo
TremoloEffect::TremoloEffect() : EffectBase(EffectType::Tremolo)
{
    addParam("rate",  "Rate",  "Hz", 0.5f, 14.0f, 4.5f, 0.1f);
    addParam("depth", "Depth", "",   0.0f, 1.0f, 0.6f, 0.02f);
    addParam("shape", "Shape", "",   0.0f, 1.0f, 0.25f, 0.02f);
}

void TremoloEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reset(); }
void TremoloEffect::reset() { lfoPhase = 0.0f; }

void TremoloEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float phaseInc = params[0].get() / static_cast<float>(sampleRate);
    const float depth = params[1].get();
    const float shape = params[2].get();

    for (int i = 0; i < numSamples; ++i)
    {
        const float sine = 0.5f + 0.5f * std::sin(2.0f * dsp::kPi * lfoPhase);
        const float sq = (lfoPhase < 0.5f) ? 1.0f : 0.0f;
        const float lfo = sine * (1.0f - shape) + sq * shape;
        const float mod = 1.0f - depth * (1.0f - lfo);

        lfoPhase += phaseInc;
        if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

        left[i] *= mod;
        if (right != nullptr) right[i] *= mod;
    }
}

// 14. Volume
VolumeEffect::VolumeEffect() : EffectBase(EffectType::Volume)
{
    addParam("level", "Level", "",   0.0f, 1.5f, 1.0f, 0.02f);
    addParam("boost", "Boost", "dB", 0.0f, 12.0f, 0.0f, 0.5f);
}

void VolumeEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; }
void VolumeEffect::reset() {}

void VolumeEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float g = params[0].get() * std::pow(10.0f, params[1].get() / 20.0f);
    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = juce::jlimit(-1.0f, 1.0f, left[i] * g);
        if (right != nullptr) right[i] = juce::jlimit(-1.0f, 1.0f, right[i] * g);
    }
}

// 15. Wah (Warm Resonant Cry-Style Pedal + Auto-Wah Envelope)
WahEffect::WahEffect() : EffectBase(EffectType::Wah)
{
    addParam("position", "Pedal", "",  0.0f, 1.0f, 0.50f, 0.02f);
    addParam("auto",     "Auto",  "",  0.0f, 1.0f, 0.0f, 0.02f);
    addParam("q",        "Q",     "",  1.2f, 6.0f, 2.8f,  0.1f);
    addParam("mix",      "Mix",   "",  0.0f, 1.0f, 0.90f, 0.02f);
}

void WahEffect::prepare(double sr, int blockSize)
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    sweepFilter.prepare({sampleRate, static_cast<juce::uint32>(juce::jmax(1, blockSize)), 2});
    sweepFilter.setType(juce::dsp::StateVariableTPTFilterType::bandpass);
    pedalPosition.reset(sampleRate, 0.012);
    reset();
}

void WahEffect::reset()
{
    sweepFilter.reset();
    pedalPosition.setCurrentAndTargetValue(params[0].get());
    env = 0.0f;
}

void WahEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr)
        return;

    pedalPosition.setTargetValue(params[0].get());
    const float autoAmount = params[1].get();
    const float mix = params[3].get();
    sweepFilter.setResonance(params[2].get());
    const float attack = std::exp(-1.0f / static_cast<float>(sampleRate * 0.010));
    const float release = std::exp(-1.0f / static_cast<float>(sampleRate * 0.110));

    for (int i = 0; i < numSamples; ++i)
    {
        const float peak = juce::jmax(std::abs(left[i]), right != nullptr ? std::abs(right[i]) : 0.0f);
        env = dsp::flushDenormal(peak + (peak > env ? attack : release) * (env - peak));
        const float position = juce::jlimit(0.0f, 1.0f, pedalPosition.getNextValue() + env * autoAmount * 2.2f);
        const float cutoff = 425.0f * std::pow(2200.0f / 425.0f, position);
        sweepFilter.setCutoffFrequency(juce::jmin(cutoff, static_cast<float>(sampleRate * 0.45)));

        auto apply = [&](float sample, int channel)
        {
            const float wet = 0.38f * sweepFilter.processSample(channel, sample) + 0.21f * sample;
            return juce::jlimit(-1.0f, 1.0f, sample + mix * (wet - sample));
        };
        left[i] = apply(left[i], 0);
        if (right != nullptr)
            right[i] = apply(right[i], 1);
    }
}

// 16. Clean Boost
CleanBoostEffect::CleanBoostEffect() : EffectBase(EffectType::CleanBoost)
{
    addParam("boost", "Boost", "dB", 0.0f, 20.0f, 6.0f, 0.5f);
    addParam("mid",   "Mid",   "dB", -6.0f, 9.0f, 2.0f, 0.5f);
}

void CleanBoostEffect::prepare(double sr, int) { sampleRate = sr > 0.0 ? sr : 48000.0; reset(); }
void CleanBoostEffect::reset() { midBoost[0].reset(); midBoost[1].reset(); }

void CleanBoostEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float gain = std::pow(10.0f, params[0].get() / 20.0f);
    midBoost[0].setPeaking(sampleRate, 900.0f, 0.8f, params[1].get());
    midBoost[1].setPeaking(sampleRate, 900.0f, 0.8f, params[1].get());

    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = dsp::softClipTanh(midBoost[0].process(left[i]) * gain);
        if (right != nullptr)
            right[i] = dsp::softClipTanh(midBoost[1].process(right[i]) * gain);
    }
}

// 17. Octaver (Sub-octave divider + Octave Up rectifier)
OctaverEffect::OctaverEffect() : EffectBase(EffectType::Octaver)
{
    addParam("dry",    "Dry",    "", 0.0f, 1.0f, 0.8f, 0.02f);
    addParam("sub",    "Sub -1", "", 0.0f, 1.0f, 0.5f, 0.02f);
    addParam("octUp",  "Oct +1", "", 0.0f, 1.0f, 0.2f, 0.02f);
}

void OctaverEffect::prepare(double sr, int)
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    subLpf[0].setLowPass(sampleRate, 260.0f, 0.707f);
    subLpf[1].setLowPass(sampleRate, 260.0f, 0.707f);
    reset();
}
void OctaverEffect::reset() { prevSample = 0.0f; subFlip = 1.0f; subLpf[0].reset(); subLpf[1].reset(); }

void OctaverEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr) return;
    const float dry = params[0].get();
    const float sub = params[1].get();
    const float oct = params[2].get();

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i];
        if (prevSample <= 0.0f && inL > 0.0f)
            subFlip = -subFlip;
        prevSample = inL;

        const float subTone = subLpf[0].process(std::abs(inL) * subFlip);
        const float upTone = std::abs(inL) - 0.1f * inL;
        left[i] = juce::jlimit(-1.0f, 1.0f, inL * dry + subTone * sub + upTone * oct);

        if (right != nullptr)
        {
            const float inR = right[i];
            const float subR = subLpf[1].process(std::abs(inR) * subFlip);
            const float upR = std::abs(inR) - 0.1f * inR;
            right[i] = juce::jlimit(-1.0f, 1.0f, inR * dry + subR * sub + upR * oct);
        }
    }
}

// 18. Tape Echo (Warm analog delay with wow/flutter modulation)
TapeEchoEffect::TapeEchoEffect() : EffectBase(EffectType::TapeEcho)
{
    addParam("time",     "Time",     "ms", 60.0f, 1000.0f, 340.0f, 5.0f);
    addParam("feedback", "Feedback", "",   0.0f, 0.90f, 0.45f, 0.02f);
    addParam("flutter",  "Flutter",  "",   0.0f, 1.0f, 0.35f, 0.02f);
    addParam("mix",      "Mix",      "",   0.0f, 1.0f, 0.38f, 0.02f);
}

void TapeEchoEffect::prepare(double sr, int)
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    const size_t sz = static_cast<size_t>(sampleRate * 1.2);
    bufL.assign(sz, 0.0f);
    bufR.assign(sz, 0.0f);
    reset();
}
void TapeEchoEffect::reset()
{
    std::fill(bufL.begin(), bufL.end(), 0.0f);
    std::fill(bufR.begin(), bufR.end(), 0.0f);
    writePos = 0;
    wowPhase = 0.0f;
    tapeLpf[0].reset();
    tapeLpf[1].reset();
}

void TapeEchoEffect::process(float* left, float* right, int numSamples) noexcept
{
    if (isBypassed() || left == nullptr || bufL.empty()) return;
    const float baseSamp = params[0].get() * 0.001f * static_cast<float>(sampleRate);
    const float fb = params[1].get();
    const float flutter = params[2].get() * 18.0f;
    const float mix = params[3].get();
    const float phaseInc = 1.8f / static_cast<float>(sampleRate);

    tapeLpf[0].setLowPass(sampleRate, 2800.0f, 0.707f);
    tapeLpf[1].setLowPass(sampleRate, 2800.0f, 0.707f);

    for (int i = 0; i < numSamples; ++i)
    {
        const float mod = std::sin(2.0f * dsp::kPi * wowPhase) * flutter;
        wowPhase += phaseInc;
        if (wowPhase >= 1.0f) wowPhase -= 1.0f;

        const float dSamp = juce::jlimit(2.0f, static_cast<float>(bufL.size() - 2), baseSamp + mod);
        const float delL = readDelayLinear(bufL, writePos, dSamp);
        bufL[static_cast<size_t>(writePos)] = dsp::softClipTanh(tapeLpf[0].process(left[i] + delL * fb));
        left[i] = left[i] * (1.0f - mix) + delL * mix;

        if (right != nullptr)
        {
            const float delR = readDelayLinear(bufR, writePos, dSamp);
            bufR[static_cast<size_t>(writePos)] = dsp::softClipTanh(tapeLpf[1].process(right[i] + delR * fb));
            right[i] = right[i] * (1.0f - mix) + delR * mix;
        }
        writePos = (writePos + 1) % static_cast<int>(bufL.size());
    }
}

} // namespace mcamp
