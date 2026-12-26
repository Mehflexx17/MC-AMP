#pragma once

#include <get_dsp.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <filesystem>

namespace mcamp
{
class NamStage final : private juce::Thread
{
public:
    NamStage() : Thread("MC AMP NAM loader") { startThread(); }

    ~NamStage() override
    {
        signalThreadShouldExit();
        notify();
        waitForThreadToExit(-1);
        delete offered.exchange(nullptr);
        delete retired.exchange(nullptr);
        delete active;
        delete next;
    }

    void prepare(double sampleRate, int blockSize, int latency)
    {
        rate = sampleRate;
        capacity = blockSize;
        input.resize(static_cast<size_t>(capacity));
        output.resize(static_cast<size_t>(capacity));
        delay.assign(static_cast<size_t>(juce::jmax(0, latency)), 0.0f);
        delayHead = 0;
        fade.reset(rate, 0.015);
        fade.setCurrentAndTargetValue(0.0f);
        const juce::ScopedLock lock(requestLock);
        requestRate = rate;
        requestSize = capacity;
        ++serial;
        notify();
    }

    void select(juce::String path)
    {
        const juce::ScopedLock lock(requestLock);
        selectedPath = std::move(path);
        status = selectedPath.isEmpty() ? "NAM off" : "Loading " + juce::File(selectedPath).getFileName();
        ++serial;
        notify();
    }

    juce::String getStatus()
    {
        const juce::ScopedLock lock(requestLock);
        return status;
    }

    juce::String getPath()
    {
        const juce::ScopedLock lock(requestLock);
        return selectedPath;
    }

    void captureInput(const float* mono, int samples) noexcept
    {
        std::copy_n(mono, samples, input.data());
    }

    void captureStereoInput(const float* left, const float* right, int samples) noexcept
    {
        for (int i = 0; i < samples; ++i)
            input[static_cast<size_t>(i)] = 0.5f * left[i] + 0.5f * right[i];
    }

    void blend(float* left, float* right, int samples, bool bypassed = false) noexcept
    {
        if (next == nullptr && retired.load(std::memory_order_acquire) == nullptr)
            next = offered.exchange(nullptr, std::memory_order_acq_rel);

        const bool activeMatches = active != nullptr && active->dsp != nullptr
                                && active->rate == rate && active->size == capacity;
        if (next != nullptr || !activeMatches || bypassed)
            fade.setTargetValue(0.0f);
        if (next != nullptr && !fade.isSmoothing() && fade.getCurrentValue() == 0.0f)
        {
            retired.store(active, std::memory_order_release);
            active = std::exchange(next, nullptr);
            std::fill(delay.begin(), delay.end(), 0.0f);
        }

        if (active == nullptr || active->dsp == nullptr || active->rate != rate || active->size != capacity)
            return;

        if (next == nullptr && !bypassed)
            fade.setTargetValue(1.0f);
        auto* in = input.data();
        auto* out = output.data();
        active->dsp->process(&in, &out, samples);
        for (int i = 0; i < samples; ++i)
        {
            float wet = std::isfinite(out[i]) ? out[i] : 0.0f;
            if (!delay.empty())
            {
                std::swap(wet, delay[delayHead]);
                if (++delayHead == delay.size())
                    delayHead = 0;
            }
            const float amount = fade.getNextValue();
            left[i] += (wet - left[i]) * amount;
            right[i] += (wet - right[i]) * amount;
        }
    }

private:
    struct Model
    {
        std::unique_ptr<nam::DSP> dsp;
        double rate = 0.0;
        int size = 0;
    };

    void run() override
    {
        unsigned handled = 0;
        while (!threadShouldExit())
        {
            delete retired.exchange(nullptr, std::memory_order_acq_rel);
            juce::String path;
            auto model = std::unique_ptr<Model>{};
            {
                const juce::ScopedLock lock(requestLock);
                if (handled != serial && requestSize > 0)
                {
                    handled = serial;
                    path = selectedPath;
                    model = std::make_unique<Model>();
                    model->rate = requestRate;
                    model->size = requestSize;
                }
            }

            if (model != nullptr)
            {
                juce::String message = "NAM off";
                try
                {
                    if (path.isNotEmpty())
                    {
                        const auto nativePath = std::filesystem::u8path(path.toRawUTF8());
                        if (!std::filesystem::is_regular_file(nativePath) || std::filesystem::file_size(nativePath) > 64 * 1024 * 1024)
                            throw std::runtime_error("missing model or file exceeds 64 MiB");
                        model->dsp = nam::get_dsp(nativePath);
                        if (!model->dsp || model->dsp->NumInputChannels() != 1 || model->dsp->NumOutputChannels() != 1)
                            throw std::runtime_error("a mono NAM model is required");
                        const double expected = model->dsp->GetExpectedSampleRate();
                        if (expected > 0.0 && std::abs(expected - model->rate) > 0.5)
                            throw std::runtime_error("model requires " + std::to_string(static_cast<int>(expected)) + " Hz");
                        model->dsp->Reset(model->rate, model->size);
                        message = "NAM: " + juce::File(path).getFileName();
                    }
                }
                catch (const std::exception& error)
                {
                    model->dsp.reset();
                    message = "NAM: " + juce::String::fromUTF8(error.what());
                }
                const juce::ScopedLock lock(requestLock);
                if (handled == serial)
                {
                    status = std::move(message);
                    delete offered.exchange(model.release(), std::memory_order_acq_rel);
                }
            }
            wait(30);
        }
    }

    juce::CriticalSection requestLock;
    juce::String selectedPath, status { "NAM off" };
    unsigned serial = 0;
    double requestRate = 0.0, rate = 0.0;
    int requestSize = 0, capacity = 0;
    std::atomic<Model*> offered { nullptr }, retired { nullptr };
    Model* active = nullptr;
    Model* next = nullptr;
    std::vector<float> input, output;
    std::vector<float> delay;
    size_t delayHead = 0;
    juce::SmoothedValue<float> fade;
};
}
