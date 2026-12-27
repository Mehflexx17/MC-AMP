#include "AudioEngine.h"
#include "AsioBridge.h"
#include "Settings/AppSettings.h"
#include "Localization/LocalizationManager.h"
#include "Plugin/NamStage.h"
#include <cmath>

namespace mcamp
{

AudioEngine::AudioEngine() : namStage(std::make_unique<NamStage>())
{
    workBufL.assign(4096, 0.0f);
    workBufR.assign(4096, 0.0f);
    namStage->prepare(48000.0, static_cast<int>(workBufL.size()), 0);
    parallelRig.prepare(48000.0, 4096, false);
}

AudioEngine::~AudioEngine()
{
    shutdown();
}

void AudioEngine::selectNam(juce::String path)
{
    namStage->select(std::move(path));
}

juce::String AudioEngine::getNamPath() const
{
    return namStage->getPath();
}

juce::String AudioEngine::getNamStatus() const
{
    return namStage->getStatus();
}

void AudioEngine::initialise()
{
    // Register clean-room ASIO driver discovery (supports ASIO4ALL v2 and hardware ASIO)
    if (auto asioType = createWindowsAsioDeviceType())
        deviceManager.addAudioDeviceType(std::move(asioType));

    deviceManager.addChangeListener(this);
    deviceManager.addAudioCallback(this);

    auto& settings = AppSettings::getInstance();
    juce::String error;

    if (settings.getAutoConnectAudio() && settings.getAudioSetupXml().isNotEmpty())
    {
        if (auto xml = juce::XmlDocument::parse(settings.getAudioSetupXml()))
            error = deviceManager.initialise(2, 2, xml.get(), true);
    }

    if (deviceManager.getCurrentAudioDevice() == nullptr)
    {
        error = deviceManager.initialiseWithDefaultDevices(2, 2);
    }

    if (error.isNotEmpty())
    {
        lastErrorMessage = tr("err.audio_init", error);
        juce::Logger::writeToLog("MC AMP AudioEngine init error: " + error);
    }
    else
    {
        lastErrorMessage.clear();
    }
}

void AudioEngine::shutdown()
{
    stopRecording();
    writerThread.stopThread(1500);
    saveAudioSetup();
    deviceManager.removeAudioCallback(this);
    deviceManager.removeChangeListener(this);
    deviceManager.closeAudioDevice();
}

juce::String AudioEngine::reconnectDevices()
{
    for (auto* type : deviceManager.getAvailableDeviceTypes())
        type->scanForDevices();

    auto setup = deviceManager.getAudioDeviceSetup();
    auto err = deviceManager.setAudioDeviceSetup(setup, true);
    if (err.isNotEmpty())
        lastErrorMessage = tr("err.audio_init", err);
    else
        lastErrorMessage.clear();

    return lastErrorMessage;
}

juce::String AudioEngine::setAudioDeviceType(const juce::String& typeName)
{
    deviceManager.setCurrentAudioDeviceType(typeName, true);
    saveAudioSetup();
    if (deviceManager.getCurrentAudioDevice() == nullptr)
    {
        lastErrorMessage = tr("err.audio_init", typeName);
        return lastErrorMessage;
    }
    lastErrorMessage.clear();
    return {};
}

juce::String AudioEngine::applyAudioSetup(const juce::AudioDeviceManager::AudioDeviceSetup& setup)
{
    auto err = deviceManager.setAudioDeviceSetup(setup, true);
    if (err.isNotEmpty())
    {
        lastErrorMessage = tr("err.audio_init", err);
        return lastErrorMessage;
    }
    lastErrorMessage.clear();
    saveAudioSetup();
    return {};
}

void AudioEngine::saveAudioSetup()
{
    if (auto xml = deviceManager.createStateXml())
        AppSettings::getInstance().setAudioSetupXml(xml->toString());
}

void AudioEngine::setInputGainDb(float db) noexcept
{
    const float clamped = juce::jlimit(-24.0f, 24.0f, db);
    inputGainDb.store(clamped, std::memory_order_relaxed);
    inputGainLinear.store(std::pow(10.0f, clamped / 20.0f), std::memory_order_relaxed);
}

void AudioEngine::setOutputGainDb(float db) noexcept
{
    const float clamped = juce::jlimit(-24.0f, 24.0f, db);
    outputGainDb.store(clamped, std::memory_order_relaxed);
    outputGainLinear.store(std::pow(10.0f, clamped / 20.0f), std::memory_order_relaxed);
}

void AudioEngine::setMasterVolume(float norm) noexcept
{
    masterVolume.store(juce::jlimit(0.0f, 1.0f, norm), std::memory_order_relaxed);
}

void AudioEngine::resetClipIndicators() noexcept
{
    inputClip.store(false, std::memory_order_relaxed);
    outputClip.store(false, std::memory_order_relaxed);
}

float AudioEngine::autoCalibrateNoiseGate()
{
    const float peak = juce::jmax(inputLevelL.load(std::memory_order_relaxed),
                                  inputLevelR.load(std::memory_order_relaxed));
    const float floorDb = 20.0f * std::log10(juce::jmax(0.0002f, peak));
    const float targetThreshDb = juce::jlimit(-72.0f, -22.0f, floorDb + 8.0f);

    int gateIdx = -1;
    for (int i = 0; i < effectsChain.getNumEffects(); ++i)
    {
        if (auto* fx = effectsChain.getEffect(i))
        {
            if (fx->getType() == EffectType::NoiseGate)
            {
                gateIdx = i;
                break;
            }
        }
    }

    if (gateIdx < 0)
    {
        gateIdx = effectsChain.addEffect(EffectType::NoiseGate);
        if (gateIdx > 0)
            effectsChain.moveEffect(gateIdx, 0);
        gateIdx = 0;
    }

    if (auto* gate = effectsChain.getEffect(gateIdx))
    {
        gate->setBypassed(false);
        gate->setParameterValue(0, targetThreshDb); // threshold
        gate->setParameterValue(1, 1.2f);           // fast attack
        gate->setParameterValue(2, 85.0f);          // smooth hold
        gate->setParameterValue(3, 130.0f);         // natural release
    }

    return targetThreshDb;
}

bool AudioEngine::loadBackingTrack(const juce::File& file, juce::String& errorOut)
{
    if (!file.existsAsFile())
    {
        errorOut = tr("err.ir_load", file.getFileName());
        return false;
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
    {
        errorOut = tr("err.ir_load", file.getFileName());
        return false;
    }

    const double targetSr = activeSampleRate.load(std::memory_order_relaxed);
    const int srcLen = static_cast<int>(reader->lengthInSamples);
    const int srcChans = juce::jlimit(1, 2, static_cast<int>(reader->numChannels));

    juce::AudioBuffer<float> rawBuf(srcChans, srcLen);
    reader->read(&rawBuf, 0, srcLen, 0, true, srcChans > 1);

    const double ratio = reader->sampleRate / (targetSr > 0.0 ? targetSr : 48000.0);
    const int outLen = juce::jmax(1, static_cast<int>(std::ceil(static_cast<double>(srcLen) / ratio)));
    auto resampled = std::make_shared<juce::AudioBuffer<float>>(2, outLen);

    for (int ch = 0; ch < 2; ++ch)
    {
        const int srcCh = (srcChans > 1) ? ch : 0;
        if (std::abs(ratio - 1.0) < 1.0e-4)
        {
            const int copyCount = juce::jmin(srcLen, outLen);
            juce::FloatVectorOperations::copy(resampled->getWritePointer(ch), rawBuf.getReadPointer(srcCh), copyCount);
        }
        else
        {
            juce::LagrangeInterpolator interp;
            interp.process(ratio, rawBuf.getReadPointer(srcCh), resampled->getWritePointer(ch), outLen);
        }
    }

    {
        const juce::SpinLock::ScopedLockType lock(backingLock);
        backingBuffer = std::move(resampled);
        backingPlayhead.store(0, std::memory_order_relaxed);
        backingPlaying.store(false, std::memory_order_relaxed);
        backingTrackName = file.getFileName();
    }
    return true;
}

void AudioEngine::stopBackingTrack() noexcept
{
    backingPlaying.store(false, std::memory_order_relaxed);
    backingPlayhead.store(0, std::memory_order_relaxed);
}

bool AudioEngine::hasBackingTrack() const noexcept
{
    const juce::SpinLock::ScopedTryLockType lock(backingLock);
    return lock.isLocked() && backingBuffer != nullptr && backingBuffer->getNumSamples() > 0;
}

double AudioEngine::getBackingPositionSeconds() const noexcept
{
    const double sr = activeSampleRate.load(std::memory_order_relaxed);
    return sr > 0.0 ? static_cast<double>(backingPlayhead.load(std::memory_order_relaxed)) / sr : 0.0;
}

double AudioEngine::getBackingDurationSeconds() const noexcept
{
    const juce::SpinLock::ScopedTryLockType lock(backingLock);
    if (!lock.isLocked() || backingBuffer == nullptr) return 0.0;
    const double sr = activeSampleRate.load(std::memory_order_relaxed);
    return sr > 0.0 ? static_cast<double>(backingBuffer->getNumSamples()) / sr : 0.0;
}

bool AudioEngine::startRecording(const juce::File& outputWavFile, juce::String& errorOut)
{
    stopRecording();
    outputWavFile.getParentDirectory().createDirectory();
    outputWavFile.deleteFile();

    if (!writerThread.isThreadRunning())
        writerThread.startThread();

    auto fileStream = std::unique_ptr<juce::FileOutputStream>(outputWavFile.createOutputStream());
    if (fileStream == nullptr || !fileStream->openedOk())
    {
        errorOut = "Could not open output file for recording.";
        return false;
    }

    juce::WavAudioFormat wavFormat;
    const double sr = activeSampleRate.load(std::memory_order_relaxed);
    std::unique_ptr<juce::AudioFormatWriter> writer(
        wavFormat.createWriterFor(fileStream.get(), sr > 0.0 ? sr : 48000.0, 2, 24, {}, 0));

    if (writer == nullptr)
    {
        errorOut = "Failed to initialize WAV writer.";
        return false;
    }

    fileStream.release(); // writer owns the stream now
    auto tw = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(writer.release(), writerThread, 32768);

    {
        const juce::SpinLock::ScopedLockType lock(recorderLock);
        threadedWriter = std::move(tw);
        recordedSamples.store(0, std::memory_order_relaxed);
        lastRecordedFile = outputWavFile;
        recordingActive.store(true, std::memory_order_release);
    }
    return true;
}

void AudioEngine::stopRecording()
{
    recordingActive.store(false, std::memory_order_release);
    const juce::SpinLock::ScopedLockType lock(recorderLock);
    threadedWriter.reset();
}

double AudioEngine::getRecordedSeconds() const noexcept
{
    const double sr = activeSampleRate.load(std::memory_order_relaxed);
    return sr > 0.0 ? static_cast<double>(recordedSamples.load(std::memory_order_relaxed)) / sr : 0.0;
}

double AudioEngine::getCpuUsagePercent() const noexcept
{
    return deviceManager.getCpuUsage() * 100.0;
}

double AudioEngine::getCurrentSampleRate() const noexcept
{
    return activeSampleRate.load(std::memory_order_relaxed);
}

int AudioEngine::getCurrentBufferSize() const noexcept
{
    return activeBufferSize.load(std::memory_order_relaxed);
}

juce::String AudioEngine::getCurrentDeviceName() const
{
    if (auto* dev = deviceManager.getCurrentAudioDevice())
        return dev->getName();
    return {};
}

juce::String AudioEngine::getCurrentDriverTypeName() const
{
    return deviceManager.getCurrentAudioDeviceType();
}

bool AudioEngine::isDeviceRunning() const noexcept
{
    return running.load(std::memory_order_relaxed);
}

void AudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    if (device != nullptr)
    {
        const double sr = device->getCurrentSampleRate();
        const int bs = device->getCurrentBufferSizeSamples();
        activeSampleRate.store(sr, std::memory_order_relaxed);
        activeBufferSize.store(bs, std::memory_order_relaxed);

        const size_t maxWork = static_cast<size_t>(juce::jmax(4096, bs * 2));
        workBufL.assign(maxWork, 0.0f);
        workBufR.assign(maxWork, 0.0f);

        effectsChain.prepare(sr, bs);
        amplifier.prepare(sr, bs);
        namStage->prepare(sr, static_cast<int>(maxWork), 0);
        cabinet.prepare(sr, bs);
        parallelRig.prepare(sr, static_cast<int>(workBufL.size()), false);
        tuner.prepare(sr);

        running.store(true, std::memory_order_relaxed);
    }
}

void AudioEngine::audioDeviceStopped()
{
    running.store(false, std::memory_order_relaxed);
    inputLevelL.store(0.0f, std::memory_order_relaxed);
    inputLevelR.store(0.0f, std::memory_order_relaxed);
    outputLevelL.store(0.0f, std::memory_order_relaxed);
    outputLevelR.store(0.0f, std::memory_order_relaxed);
}

void AudioEngine::audioDeviceError(const juce::String& errorMessage)
{
    running.store(false, std::memory_order_relaxed);
    lastErrorMessage = tr("err.device_lost") + " (" + errorMessage + ")";
}

void AudioEngine::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &deviceManager)
        saveAudioSetup();
}

void AudioEngine::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                                   int numInputChannels,
                                                   float* const* outputChannelData,
                                                   int numOutputChannels,
                                                   int numSamples,
                                                   const juce::AudioIODeviceCallbackContext& /*context*/)
{
    const float inGain = inputGainLinear.load(std::memory_order_relaxed);
    const float outGain = outputGainLinear.load(std::memory_order_relaxed)
                        * masterVolume.load(std::memory_order_relaxed);

    float peakInL = 0.0f;
    float peakInR = 0.0f;
    float peakOutL = 0.0f;
    float peakOutR = 0.0f;

    const float* inL = (numInputChannels > 0 && inputChannelData != nullptr) ? inputChannelData[0] : nullptr;
    const float* inR = (numInputChannels > 1 && inputChannelData != nullptr) ? inputChannelData[1] : nullptr;
    if (inL == nullptr) inL = inR;
    if (inR == nullptr) inR = inL;

    float* outL = (numOutputChannels > 0 && outputChannelData != nullptr) ? outputChannelData[0] : nullptr;
    float* outR = (numOutputChannels > 1 && outputChannelData != nullptr) ? outputChannelData[1] : nullptr;
    const bool monoOutput = (outL == nullptr) != (outR == nullptr);

    const int safeSamples = juce::jmin(numSamples, static_cast<int>(workBufL.size()));
    const bool hasWorkBuffers = (safeSamples == numSamples && !workBufL.empty() && !workBufR.empty());

    for (int i = 0; i < numSamples; ++i)
    {
        const float sL = (inL != nullptr ? inL[i] : 0.0f) * inGain;
        const float sR = (inR != nullptr ? inR[i] : 0.0f) * inGain;

        const float absInL = std::abs(sL);
        const float absInR = std::abs(sR);
        if (absInL > peakInL) peakInL = absInL;
        if (absInR > peakInR) peakInR = absInR;

        if (hasWorkBuffers)
        {
            workBufL[static_cast<size_t>(i)] = sL;
            workBufR[static_cast<size_t>(i)] = sR;
        }
        else
        {
            const float mono = (0.5f * sL + 0.5f * sR) * outGain;
            if (outL != nullptr) outL[i] = juce::jlimit(-1.0f, 1.0f, monoOutput ? mono : sL * outGain);
            if (outR != nullptr) outR[i] = juce::jlimit(-1.0f, 1.0f, monoOutput ? mono : sR * outGain);
        }
    }

    if (hasWorkBuffers)
    {
        tuner.pushSamples(workBufL.data(), numSamples);
        auto* left = workBufL.data();
        auto* right = workBufR.data();
        effectsChain.processRig(left, right, numSamples,
            [&]
            {
                parallelRig.capture(left, right, numSamples);
                namStage->captureStereoInput(left, right, numSamples);
                amplifier.process(left, right, numSamples);
                namStage->blend(left, right, numSamples, amplifier.isBypassed());
            },
            [&] { cabinet.process(left, right, numSamples); parallelRig.blend(left, right, numSamples); });

        for (int i = 0; i < numSamples; ++i)
        {
            const float sL = workBufL[static_cast<size_t>(i)] * outGain;
            const float sR = workBufR[static_cast<size_t>(i)] * outGain;

            workBufL[static_cast<size_t>(i)] = sL;
            workBufR[static_cast<size_t>(i)] = sR;
        }

        // Mix Backing Track AFTER pedals, amp & cabinet (completely unaffected by guitar DSP!)
        if (backingPlaying.load(std::memory_order_relaxed))
        {
            const juce::SpinLock::ScopedTryLockType bLock(backingLock);
            if (bLock.isLocked() && backingBuffer != nullptr && backingBuffer->getNumSamples() > 0)
            {
                const int total = backingBuffer->getNumSamples();
                const float* bL = backingBuffer->getReadPointer(0);
                const float* bR = backingBuffer->getNumChannels() > 1 ? backingBuffer->getReadPointer(1) : bL;
                const float bVol = backingVolume.load(std::memory_order_relaxed);
                int pos = backingPlayhead.load(std::memory_order_relaxed);
                const bool loop = backingLooping.load(std::memory_order_relaxed);

                for (int i = 0; i < numSamples; ++i)
                {
                    if (pos >= total)
                    {
                        if (loop)
                            pos = 0;
                        else
                        {
                            backingPlaying.store(false, std::memory_order_relaxed);
                            break;
                        }
                    }
                    workBufL[static_cast<size_t>(i)] += bL[pos] * bVol;
                    workBufR[static_cast<size_t>(i)] += bR[pos] * bVol;
                    ++pos;
                }
                backingPlayhead.store(pos, std::memory_order_relaxed);
            }
        }

        for (int i = 0; i < numSamples; ++i)
        {
            const float sL = juce::jlimit(-1.0f, 1.0f, workBufL[static_cast<size_t>(i)]);
            const float sR = juce::jlimit(-1.0f, 1.0f, workBufR[static_cast<size_t>(i)]);

            workBufL[static_cast<size_t>(i)] = sL;
            workBufR[static_cast<size_t>(i)] = sR;

            const float mono = 0.5f * sL + 0.5f * sR;
            const float absOutL = outL == nullptr ? 0.0f : std::abs(monoOutput ? mono : sL);
            const float absOutR = outR == nullptr ? 0.0f : std::abs(monoOutput ? mono : sR);
            if (absOutL > peakOutL) peakOutL = absOutL;
            if (absOutR > peakOutR) peakOutR = absOutR;

            if (outL != nullptr) outL[i] = monoOutput ? mono : sL;
            if (outR != nullptr) outR[i] = monoOutput ? mono : sR;
        }

        // Real-time safe WAV Recording
        if (recordingActive.load(std::memory_order_acquire))
        {
            const juce::SpinLock::ScopedTryLockType rLock(recorderLock);
            if (rLock.isLocked() && threadedWriter != nullptr)
            {
                const float* recPtrs[2] = { workBufL.data(), workBufR.data() };
                threadedWriter->write(recPtrs, numSamples);
                recordedSamples.fetch_add(numSamples, std::memory_order_relaxed);
            }
        }
    }
    else
    {
        peakOutL = peakInL * outGain;
        peakOutR = peakInR * outGain;
    }

    // Clear any extra output channels beyond stereo
    for (int ch = 2; ch < numOutputChannels; ++ch)
    {
        if (outputChannelData[ch] != nullptr)
            std::memset(outputChannelData[ch], 0, static_cast<size_t>(numSamples) * sizeof(float));
    }

    // Smooth decay for meter readability
    constexpr float decay = 0.85f;
    inputLevelL.store(juce::jmax(peakInL, inputLevelL.load(std::memory_order_relaxed) * decay), std::memory_order_relaxed);
    inputLevelR.store(juce::jmax(peakInR, inputLevelR.load(std::memory_order_relaxed) * decay), std::memory_order_relaxed);
    outputLevelL.store(juce::jmax(peakOutL, outputLevelL.load(std::memory_order_relaxed) * decay), std::memory_order_relaxed);
    outputLevelR.store(juce::jmax(peakOutR, outputLevelR.load(std::memory_order_relaxed) * decay), std::memory_order_relaxed);

    if (peakInL >= 0.99f || peakInR >= 0.99f)
        inputClip.store(true, std::memory_order_relaxed);
    if (peakOutL >= 0.99f || peakOutR >= 0.99f)
        outputClip.store(true, std::memory_order_relaxed);
}

} // namespace mcamp
