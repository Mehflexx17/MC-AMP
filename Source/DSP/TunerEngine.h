#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>

namespace mcamp
{

class TunerEngine
{
public:
    static constexpr int kBufferSize = 2048;

    void prepare(double sampleRateIn) noexcept
    {
        sampleRate = sampleRateIn > 0.0 ? sampleRateIn : 48000.0;
        writePos.store(0, std::memory_order_relaxed);
        detectedFreq.store(0.0f, std::memory_order_relaxed);
        detectedCents.store(0.0f, std::memory_order_relaxed);
        detectedMidiNote.store(-1, std::memory_order_relaxed);
    }

    // Audio-thread safe: lock-free copy into circular buffer
    void pushSamples(const float* samples, int numSamples) noexcept
    {
        if (samples == nullptr || numSamples <= 0) return;
        int pos = writePos.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            ringBuffer[static_cast<size_t>(pos)] = samples[i];
            pos = (pos + 1) & (kBufferSize - 1);
        }
        writePos.store(pos, std::memory_order_release);
    }

    // UI-thread safe: runs autocorrelation pitch detection
    void updatePitch() noexcept
    {
        std::array<float, kBufferSize> buf {};
        const int pos = writePos.load(std::memory_order_acquire);
        for (int i = 0; i < kBufferSize; ++i)
            buf[static_cast<size_t>(i)] = ringBuffer[static_cast<size_t>((pos + i) & (kBufferSize - 1))];

        double rms = 0.0;
        for (float s : buf) rms += static_cast<double>(s) * s;
        rms = std::sqrt(rms / kBufferSize);
        if (rms < 0.008)
        {
            detectedFreq.store(0.0f, std::memory_order_relaxed);
            detectedMidiNote.store(-1, std::memory_order_relaxed);
            detectedCents.store(0.0f, std::memory_order_relaxed);
            return;
        }

        const int minLag = juce::jmax(16, static_cast<int>(sampleRate / 1200.0));
        const int maxLag = juce::jmin(kBufferSize / 2, static_cast<int>(sampleRate / 55.0));

        int bestLag = -1;
        double bestCorr = 0.0;
        double zeroCorr = 0.0;
        for (int i = 0; i < kBufferSize / 2; ++i)
            zeroCorr += static_cast<double>(buf[static_cast<size_t>(i)]) * buf[static_cast<size_t>(i)];

        if (zeroCorr <= 1.0e-9) return;

        for (int lag = minLag; lag <= maxLag; ++lag)
        {
            double corr = 0.0;
            for (int i = 0; i < kBufferSize / 2; ++i)
                corr += static_cast<double>(buf[static_cast<size_t>(i)]) * buf[static_cast<size_t>(i + lag)];
            const double norm = corr / zeroCorr;
            if (norm > bestCorr)
            {
                bestCorr = norm;
                bestLag = lag;
            }
        }

        if (bestLag > 0 && bestCorr > 0.55)
        {
            const float freq = static_cast<float>(sampleRate / static_cast<double>(bestLag));
            const float midiFloat = 69.0f + 12.0f * std::log2(freq / 440.0f);
            const int midiNote = static_cast<int>(std::round(midiFloat));
            const float cents = (midiFloat - static_cast<float>(midiNote)) * 100.0f;

            detectedFreq.store(freq, std::memory_order_relaxed);
            detectedMidiNote.store(midiNote, std::memory_order_relaxed);
            detectedCents.store(juce::jlimit(-50.0f, 50.0f, cents), std::memory_order_relaxed);
        }
    }

    float getFrequencyHz() const noexcept { return detectedFreq.load(std::memory_order_relaxed); }
    float getCents() const noexcept { return detectedCents.load(std::memory_order_relaxed); }
    int getMidiNote() const noexcept { return detectedMidiNote.load(std::memory_order_relaxed); }

    juce::String getNoteName() const
    {
        const int m = getMidiNote();
        if (m < 0) return "--";
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int noteIdx = ((m % 12) + 12) % 12;
        const int octave = (m / 12) - 1;
        return juce::String(names[noteIdx]) + juce::String(octave);
    }

private:
    double sampleRate = 48000.0;
    std::array<float, kBufferSize> ringBuffer {};
    std::atomic<int> writePos { 0 };
    std::atomic<float> detectedFreq { 0.0f };
    std::atomic<float> detectedCents { 0.0f };
    std::atomic<int> detectedMidiNote { -1 };
};

} // namespace mcamp
