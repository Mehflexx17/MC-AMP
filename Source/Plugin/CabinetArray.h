#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>

namespace mcamp
{
// Relative path lengths from 12-inch drivers to a close microphone.
// The direct path stays at sample zero to preserve host latency.
class CabinetArray
{
public:
    void prepare(double rate)
    {
        samplesPerMetre = rate / 343.0;
        history.setSize(2, juce::jmax(2, static_cast<int>(std::ceil(samplesPerMetre)) + 2));
        history.clear();
        cursor = 0;
    }

    void process(float* left, float* right, int count, int drivers, bool condenser, float distance)
    {
        if (drivers != 2 && drivers != 4)
            return;
        const float depth = 0.05f + 0.45f * distance;
        std::array<int, 4> offsets {};
        std::array<float, 4> weights {};
        float total = 0;
        const int length = history.getNumSamples();
        for (int d = 0; d < drivers; ++d)
        {
            const float x = (d % 2 == 0 ? -0.17f : 0.17f) - (condenser ? 0.17f : -0.17f);
            const float y = (d / 2) * 0.34f;
            const float path = std::sqrt(x*x + y*y + depth*depth);
            offsets[d] = juce::jlimit(0, length - 1, juce::roundToInt((path - depth) * samplesPerMetre));
            weights[d] = depth / path;
            total += weights[d];
        }
        auto* l = history.getWritePointer(0);
        auto* r = history.getWritePointer(1);
        for (int i = 0; i < count; ++i)
        {
            l[cursor] = left[i];
            r[cursor] = right[i];
            float a = 0, b = 0;
            for (int d = 0; d < drivers; ++d)
            {
                const int index = cursor >= offsets[d] ? cursor - offsets[d] : cursor - offsets[d] + length;
                a += l[index] * weights[d];
                b += r[index] * weights[d];
            }
            left[i] = a / total;
            right[i] = b / total;
            if (++cursor == length)
                cursor = 0;
        }
    }

private:
    juce::AudioBuffer<float> history;
    double samplesPerMetre = 0;
    int cursor = 0;
};
}
