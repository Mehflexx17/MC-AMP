#pragma once

#include <cmath>
#include <algorithm>

namespace mcamp::dsp
{

constexpr float kPi = 3.14159265358979323846f;

inline float flushDenormal(float x) noexcept
{
    return (std::abs(x) < 1.0e-18f) ? 0.0f : x;
}

inline float softClipTanh(float x) noexcept
{
    return std::tanh(x);
}

inline float tubeAsymmetric(float x, float bias = 0.12f) noexcept
{
    const float shifted = x + bias;
    const float y = (shifted >= 0.0f)
        ? std::tanh(shifted * 1.15f)
        : std::tanh(shifted * 0.85f);
    return y - std::tanh(bias * 1.15f) * 0.5f;
}

inline float diodeClip(float x) noexcept
{
    return x / (1.0f + std::abs(x));
}

struct DcBlocker
{
    float x1 = 0.0f;
    float y1 = 0.0f;
    float r = 0.995f;

    void reset() noexcept { x1 = 0.0f; y1 = 0.0f; }

    float process(float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = flushDenormal(y);
        return y1;
    }
};

struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() noexcept { z1 = 0.0f; z2 = 0.0f; }

    float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = flushDenormal(b1 * x - a1 * y + z2);
        z2 = flushDenormal(b2 * x - a2 * y);
        return y;
    }

    void setLowPass(double sampleRate, float freq, float q = 0.707f) noexcept
    {
        const float w0 = 2.0f * kPi * juce::jlimit(20.0f, static_cast<float>(sampleRate * 0.45), freq) / static_cast<float>(sampleRate);
        const float cosW0 = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = ((1.0f - cosW0) * 0.5f) / a0;
        b1 = (1.0f - cosW0) / a0;
        b2 = b0;
        a1 = (-2.0f * cosW0) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void setHighPass(double sampleRate, float freq, float q = 0.707f) noexcept
    {
        const float w0 = 2.0f * kPi * juce::jlimit(10.0f, static_cast<float>(sampleRate * 0.45), freq) / static_cast<float>(sampleRate);
        const float cosW0 = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = ((1.0f + cosW0) * 0.5f) / a0;
        b1 = -(1.0f + cosW0) / a0;
        b2 = b0;
        a1 = (-2.0f * cosW0) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void setBandPass(double sampleRate, float freq, float q = 1.0f) noexcept
    {
        const float w0 = 2.0f * kPi * juce::jlimit(20.0f, static_cast<float>(sampleRate * 0.45), freq) / static_cast<float>(sampleRate);
        const float cosW0 = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = alpha / a0;
        b1 = 0.0f;
        b2 = -alpha / a0;
        a1 = (-2.0f * cosW0) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void setPeaking(double sampleRate, float freq, float q, float gainDb) noexcept
    {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * kPi * juce::jlimit(20.0f, static_cast<float>(sampleRate * 0.45), freq) / static_cast<float>(sampleRate);
        const float cosW0 = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * juce::jmax(0.1f, q));
        const float a0 = 1.0f + alpha / A;
        b0 = (1.0f + alpha * A) / a0;
        b1 = (-2.0f * cosW0) / a0;
        b2 = (1.0f - alpha * A) / a0;
        a1 = (-2.0f * cosW0) / a0;
        a2 = (1.0f - alpha / A) / a0;
    }

    void setLowShelf(double sampleRate, float freq, float gainDb, float slope = 0.707f) noexcept
    {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * kPi * juce::jlimit(20.0f, static_cast<float>(sampleRate * 0.45), freq) / static_cast<float>(sampleRate);
        const float cosW0 = std::cos(w0);
        const float sinW0 = std::sin(w0);
        const float alpha = sinW0 * 0.5f * std::sqrt((A + 1.0f / A) * (1.0f / slope - 1.0f) + 2.0f);
        const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
        const float a0 = (A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha;
        b0 = (A * ((A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha)) / a0;
        b1 = (2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosW0)) / a0;
        b2 = (A * ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha)) / a0;
        a1 = (-2.0f * ((A - 1.0f) + (A + 1.0f) * cosW0)) / a0;
        a2 = ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha) / a0;
    }

    void setHighShelf(double sampleRate, float freq, float gainDb, float slope = 0.707f) noexcept
    {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * kPi * juce::jlimit(20.0f, static_cast<float>(sampleRate * 0.45), freq) / static_cast<float>(sampleRate);
        const float cosW0 = std::cos(w0);
        const float sinW0 = std::sin(w0);
        const float alpha = sinW0 * 0.5f * std::sqrt((A + 1.0f / A) * (1.0f / slope - 1.0f) + 2.0f);
        const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
        const float a0 = (A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha;
        b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha)) / a0;
        b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW0)) / a0;
        b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha)) / a0;
        a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosW0)) / a0;
        a2 = ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha) / a0;
    }
};

} // namespace mcamp::dsp
