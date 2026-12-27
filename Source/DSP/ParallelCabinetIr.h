#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace mcamp
{
class ParallelCabinetIr final : private juce::Thread
{
public:
    ParallelCabinetIr() : Thread("MC AMP cabinet B IR") {}
    ~ParallelCabinetIr() override
    {
        signalThreadShouldExit();
        notify();
        waitForThreadToExit(-1);
        delete offered.exchange(nullptr);
        delete retired.exchange(nullptr);
        delete active;
        delete next;
    }

    void select(juce::String filePath)
    {
        const juce::ScopedLock lock(requestLock);
        if (path == filePath)
            return;
        path = std::move(filePath);
        ++request;
        status = path.isEmpty() ? "IR off" : "Loading IR…";
        wakeLoader();
    }

    juce::String getPath() const
    {
        const juce::ScopedLock lock(requestLock);
        return path;
    }

    juce::String getStatus() const
    {
        const juce::ScopedLock lock(requestLock);
        return status;
    }

    void prepare(double rate, int count)
    {
        spec = {rate, static_cast<juce::uint32>(juce::jmax(1, count)), 2};
        fade.reset(rate, 0.015);
        fade.setCurrentAndTargetValue(0.0f);
        const juce::ScopedLock lock(requestLock);
        requestSpec = spec;
        ++request;
        if (path.isNotEmpty() || isThreadRunning())
            wakeLoader();
    }

    // wet contains the amp output. native contains the continuously processed fallback.
    void process(juce::dsp::AudioBlock<float> wet, float* nativeL, float* nativeR, int count) noexcept
    {
        if (next == nullptr && retired.load(std::memory_order_acquire) == nullptr)
            next = offered.exchange(nullptr, std::memory_order_acq_rel);
        if (next != nullptr)
        {
            fade.setTargetValue(0.0f);
            if (!fade.isSmoothing())
            {
                retired.store(active, std::memory_order_release);
                active = std::exchange(next, nullptr);
            }
        }
        if (active == nullptr || !active->convolution || active->processingSpec.sampleRate != spec.sampleRate
            || active->processingSpec.maximumBlockSize != spec.maximumBlockSize)
            return;
        if (next == nullptr)
            fade.setTargetValue(1.0f);
        active->convolution->process(juce::dsp::ProcessContextReplacing<float>(wet));
        const auto* wetL = wet.getChannelPointer(0);
        const auto* wetR = wet.getChannelPointer(1);
        for (int i = 0; i < count; ++i)
        {
            const float amount = fade.getNextValue();
            nativeL[i] += (wetL[i] - nativeL[i]) * amount;
            nativeR[i] += (wetR[i] - nativeR[i]) * amount;
        }
    }

private:
    struct Prepared
    {
        juce::dsp::ProcessSpec processingSpec {};
        std::unique_ptr<juce::dsp::Convolution> convolution;
    };

    void wakeLoader()
    {
        if (!isThreadRunning())
            startThread();
        notify();
    }

    void run() override
    {
        unsigned handled = 0;
        while (!threadShouldExit())
        {
            delete retired.exchange(nullptr, std::memory_order_acq_rel);
            juce::String requestedPath;
            juce::dsp::ProcessSpec requestedSpec {};
            {
                const juce::ScopedLock lock(requestLock);
                if (request != handled && requestSpec.maximumBlockSize > 0)
                {
                    handled = request;
                    requestedPath = path;
                    requestedSpec = requestSpec;
                }
            }
            if (requestedSpec.maximumBlockSize > 0)
            {
                auto result = std::make_unique<Prepared>();
                result->processingSpec = requestedSpec;
                juce::String message = "IR off";
                if (requestedPath.isNotEmpty() && !juce::File::isAbsolutePath(requestedPath))
                    message = "IR unavailable: absolute path required";
                else if (requestedPath.isNotEmpty())
                {
                    juce::WavAudioFormat format;
                    const juce::File file(requestedPath);
                    auto stream = file.createInputStream();
                    std::unique_ptr<juce::AudioFormatReader> reader(stream != nullptr
                        ? format.createReaderFor(stream.release(), true) : nullptr);
                    message = "IR unavailable: " + file.getFileName();
                    if (reader && reader->sampleRate >= 8000.0 && reader->sampleRate <= 384000.0
                        && reader->lengthInSamples > 0 && reader->lengthInSamples <= reader->sampleRate * 4.0
                        && (reader->numChannels == 1 || reader->numChannels == 2))
                    {
                        const int samples = static_cast<int>(reader->lengthInSamples);
                        const bool stereo = reader->numChannels == 2;
                        juce::AudioBuffer<float> buffer(stereo ? 2 : 1, samples);
                        if (reader->read(&buffer, 0, samples, 0, true, stereo))
                        {
                            auto convolution = std::make_unique<juce::dsp::Convolution>();
                            convolution->loadImpulseResponse(std::move(buffer), reader->sampleRate,
                                stereo ? juce::dsp::Convolution::Stereo::yes : juce::dsp::Convolution::Stereo::no,
                                juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::yes);
                            convolution->prepare(requestedSpec);
                            result->convolution = std::move(convolution);
                            message = file.getFileName();
                        }
                    }
                }
                const juce::ScopedLock lock(requestLock);
                if (request == handled)
                {
                    status = std::move(message);
                    delete offered.exchange(result.release(), std::memory_order_acq_rel);
                }
            }
            wait(25);
        }
    }

    mutable juce::CriticalSection requestLock;
    juce::String path, status { "IR off" };
    unsigned request = 0;
    juce::dsp::ProcessSpec requestSpec {}, spec {};
    std::atomic<Prepared*> offered { nullptr }, retired { nullptr };
    Prepared* active = nullptr;
    Prepared* next = nullptr;
    juce::SmoothedValue<float> fade;
};
}
