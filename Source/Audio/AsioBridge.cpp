#include "AsioBridge.h"

#if JUCE_WINDOWS

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>
#include <atomic>
#include <vector>
#include <cstring>

namespace mcamp
{
namespace
{

// Standard IASIO binary-compatible structs (clean-room definitions matching Windows x64 COM ABI)
using ASIOBool = long;
using ASIOError = long;
using ASIOSampleRate = double;
using ASIOSampleType = long;

constexpr ASIOError ASE_OK = 0;
constexpr ASIOBool ASIOTrue = 1;
constexpr ASIOBool ASIOFalse = 0;

constexpr ASIOSampleType ASIOSTInt16LSB   = 16;
constexpr ASIOSampleType ASIOSTInt24LSB   = 17;
constexpr ASIOSampleType ASIOSTInt32LSB   = 18;
constexpr ASIOSampleType ASIOSTFloat32LSB = 19;
constexpr ASIOSampleType ASIOSTFloat64LSB = 20;
constexpr ASIOSampleType ASIOSTInt32LSB16 = 24;
constexpr ASIOSampleType ASIOSTInt32LSB18 = 25;
constexpr ASIOSampleType ASIOSTInt32LSB20 = 26;
constexpr ASIOSampleType ASIOSTInt32LSB24 = 27;

int validPcmBits(ASIOSampleType type) noexcept
{
    switch (type)
    {
        case ASIOSTInt32LSB16: return 16;
        case ASIOSTInt32LSB18: return 18;
        case ASIOSTInt32LSB20: return 20;
        case ASIOSTInt32LSB24: return 24;
        default: return 0;
    }
}

struct ASIOSamples { unsigned long hi; unsigned long lo; };
struct ASIOTimeStamp { unsigned long hi; unsigned long lo; };

struct ASIOChannelInfo
{
    long channel;
    ASIOBool isInput;
    ASIOBool isActive;
    long channelGroup;
    ASIOSampleType type;
    char name[32];
};

struct ASIOBufferInfo
{
    ASIOBool isInput;
    long channelNum;
    void* buffers[2];
};

struct ASIOTimeCode
{
    double speed;
    ASIOSamples timeCodeSamples;
    unsigned long flags;
    char future[64];
};

struct ASIOTimeInfo
{
    double speed;
    ASIOTimeStamp systemTime;
    ASIOSamples samplePosition;
    ASIOSampleRate sampleRate;
    unsigned long flags;
    char reserved[12];
};

struct ASIOTime
{
    long reserved[4];
    ASIOTimeInfo timeInfo;
    ASIOTimeCode timeCode;
};

struct ASIOCallbacks
{
    void (*bufferSwitch)(long doubleBufferIndex, ASIOBool directProcess);
    void (*sampleRateDidChange)(ASIOSampleRate sRate);
    long (*asioMessage)(long selector, long value, void* message, double* opt);
    ASIOTime* (*bufferSwitchTimeInfo)(ASIOTime* params, long doubleBufferIndex, ASIOBool directProcess);
};

// IASIO COM interface (inherits IUnknown)
struct IASIO : public IUnknown
{
    virtual ASIOBool init(void* sysHandle) = 0;
    virtual void getDriverName(char* name) = 0;
    virtual long getDriverVersion() = 0;
    virtual void getErrorMessage(char* string) = 0;
    virtual ASIOError start() = 0;
    virtual ASIOError stop() = 0;
    virtual ASIOError getChannels(long* numInputChannels, long* numOutputChannels) = 0;
    virtual ASIOError getLatencies(long* inputLatency, long* outputLatency) = 0;
    virtual ASIOError getBufferSize(long* minSize, long* maxSize, long* preferredSize, long* granularity) = 0;
    virtual ASIOError canSampleRate(ASIOSampleRate sampleRate) = 0;
    virtual ASIOError getSampleRate(ASIOSampleRate* sampleRate) = 0;
    virtual ASIOError setSampleRate(ASIOSampleRate sampleRate) = 0;
    virtual ASIOError getClockSources(void* clocks, long* numSources) = 0;
    virtual ASIOError setClockSource(long reference) = 0;
    virtual ASIOError getSamplePosition(ASIOSamples* sPos, ASIOTimeStamp* tStamp) = 0;
    virtual ASIOError getChannelInfo(ASIOChannelInfo* info) = 0;
    virtual ASIOError createBuffers(ASIOBufferInfo* bufferInfos, long numChannels, long bufferSize, ASIOCallbacks* callbacks) = 0;
    virtual ASIOError disposeBuffers() = 0;
    virtual ASIOError controlPanel() = 0;
    virtual ASIOError future(long selector, void* opt) = 0;
    virtual ASIOError outputReady() = 0;
};

struct AsioDriverEntry
{
    juce::String name;
    CLSID clsid {};
};

std::vector<AsioDriverEntry> enumerateAsioDrivers()
{
    std::vector<AsioDriverEntry> drivers;
    HKEY asioKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ASIO", 0, KEY_READ, &asioKey) != ERROR_SUCCESS)
        return drivers;

    wchar_t subkeyName[256] {};
    DWORD index = 0;
    while (true)
    {
        DWORD nameLen = 256;
        if (RegEnumKeyExW(asioKey, index++, subkeyName, &nameLen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
            break;

        HKEY drvKey = nullptr;
        if (RegOpenKeyExW(asioKey, subkeyName, 0, KEY_READ, &drvKey) == ERROR_SUCCESS)
        {
            wchar_t clsidStr[128] {};
            DWORD clsidSize = sizeof(clsidStr);
            DWORD type = 0;
            if (RegQueryValueExW(drvKey, L"CLSID", nullptr, &type, reinterpret_cast<LPBYTE>(clsidStr), &clsidSize) == ERROR_SUCCESS)
            {
                CLSID clsid {};
                if (SUCCEEDED(CLSIDFromString(clsidStr, &clsid)))
                {
                    wchar_t desc[256] {};
                    DWORD descSize = sizeof(desc);
                    juce::String drvName(subkeyName);
                    if (RegQueryValueExW(drvKey, L"Description", nullptr, &type, reinterpret_cast<LPBYTE>(desc), &descSize) == ERROR_SUCCESS)
                    {
                        juce::String descStr(desc);
                        if (descStr.isNotEmpty())
                            drvName = descStr;
                    }
                    drivers.push_back({ drvName, clsid });
                }
            }
            RegCloseKey(drvKey);
        }
    }
    RegCloseKey(asioKey);
    return drivers;
}

class WindowsAsioAudioIODevice;
static std::atomic<WindowsAsioAudioIODevice*> gActiveAsioDevice { nullptr };

class WindowsAsioAudioIODevice : public juce::AudioIODevice
{
public:
    WindowsAsioAudioIODevice(const juce::String& deviceName, const CLSID& clsidIn)
        : AudioIODevice(deviceName, "ASIO"), clsid(clsidIn)
    {
        loadDriverMetadata();
    }

    ~WindowsAsioAudioIODevice() override
    {
        close();
        unloadDriver();
    }

    juce::StringArray getOutputChannelNames() override { return outputChannelNames; }
    juce::StringArray getInputChannelNames() override  { return inputChannelNames; }
    juce::Array<double> getAvailableSampleRates() override { return sampleRates; }
    juce::Array<int> getAvailableBufferSizes() override { return bufferSizes; }
    int getDefaultBufferSize() override { return preferredBufferSize > 0 ? preferredBufferSize : 256; }

    juce::String open(const juce::BigInteger& inputChannels,
                      const juce::BigInteger& outputChannels,
                      double sampleRate,
                      int bufferSizeSamples) override
    {
        close();

        if (!ensureDriverLoaded())
            return lastError.isNotEmpty() ? lastError : "Failed to load ASIO driver.";

        if (sampleRate <= 0.0)
            sampleRate = 48000.0;

        if (driver->canSampleRate(sampleRate) == ASE_OK)
            driver->setSampleRate(sampleRate);

        ASIOSampleRate actualSr = sampleRate;
        if (driver->getSampleRate(&actualSr) == ASE_OK && actualSr > 0.0)
            currentSampleRate = actualSr;
        else
            currentSampleRate = sampleRate;

        if (bufferSizeSamples <= 0)
            bufferSizeSamples = getDefaultBufferSize();
        currentBufferSize = juce::jlimit(static_cast<int>(minBufferSize), static_cast<int>(maxBufferSize), bufferSizeSamples);

        activeInputIndices.clear();
        activeOutputIndices.clear();
        bufferInfos.clear();
        channelSampleTypes.clear();

        for (int i = 0; i < totalInputChannels; ++i)
        {
            if (inputChannels[i])
            {
                activeInputIndices.add(i);
                ASIOBufferInfo info {};
                info.isInput = ASIOTrue;
                info.channelNum = i;
                bufferInfos.push_back(info);

                ASIOChannelInfo chInfo {};
                chInfo.channel = i;
                chInfo.isInput = ASIOTrue;
                if (driver->getChannelInfo(&chInfo) != ASE_OK)
                    return "Could not identify the ASIO input sample format.";
                channelSampleTypes.push_back(chInfo.type);
            }
        }

        for (int i = 0; i < totalOutputChannels; ++i)
        {
            if (outputChannels[i])
            {
                activeOutputIndices.add(i);
                ASIOBufferInfo info {};
                info.isInput = ASIOFalse;
                info.channelNum = i;
                bufferInfos.push_back(info);

                ASIOChannelInfo chInfo {};
                chInfo.channel = i;
                chInfo.isInput = ASIOFalse;
                if (driver->getChannelInfo(&chInfo) != ASE_OK)
                    return "Could not identify the ASIO output sample format.";
                if ((chInfo.type < ASIOSTInt16LSB || chInfo.type > ASIOSTFloat64LSB) && validPcmBits(chInfo.type) == 0)
                    return "Unsupported ASIO output sample format: " + juce::String(chInfo.type);
                channelSampleTypes.push_back(chInfo.type);
            }
        }

        if (bufferInfos.empty())
            return "No ASIO input or output channels selected.";

        asioCallbacks.bufferSwitch = &staticBufferSwitch;
        asioCallbacks.sampleRateDidChange = &staticSampleRateDidChange;
        asioCallbacks.asioMessage = &staticAsioMessage;
        asioCallbacks.bufferSwitchTimeInfo = &staticBufferSwitchTimeInfo;

        gActiveAsioDevice.store(this, std::memory_order_release);

        ASIOError err = driver->createBuffers(bufferInfos.data(),
                                              static_cast<long>(bufferInfos.size()),
                                              currentBufferSize,
                                              &asioCallbacks);
        if (err != ASE_OK)
        {
            gActiveAsioDevice.store(nullptr, std::memory_order_release);
            char errMsg[128] {};
            driver->getErrorMessage(errMsg);
            return juce::String("ASIO createBuffers failed: ") + juce::String(errMsg);
        }

        buffersCreated = true;

        long inLat = 0, outLat = 0;
        if (driver->getLatencies(&inLat, &outLat) == ASE_OK)
        {
            inputLatency = static_cast<int>(inLat);
            outputLatency = static_cast<int>(outLat);
        }

        tempInputData.assign(static_cast<size_t>(activeInputIndices.size()), std::vector<float>(static_cast<size_t>(currentBufferSize), 0.0f));
        tempOutputData.assign(static_cast<size_t>(activeOutputIndices.size()), std::vector<float>(static_cast<size_t>(currentBufferSize), 0.0f));
        inputPtrs.resize(static_cast<size_t>(activeInputIndices.size()));
        outputPtrs.resize(static_cast<size_t>(activeOutputIndices.size()));
        for (size_t i = 0; i < tempInputData.size(); ++i) inputPtrs[i] = tempInputData[i].data();
        for (size_t i = 0; i < tempOutputData.size(); ++i) outputPtrs[i] = tempOutputData[i].data();

        deviceIsOpen = true;
        return {};
    }

    void close() override
    {
        stop();

        if (driver != nullptr && buffersCreated)
        {
            driver->disposeBuffers();
            buffersCreated = false;
        }

        if (gActiveAsioDevice.load(std::memory_order_acquire) == this)
            gActiveAsioDevice.store(nullptr, std::memory_order_release);

        deviceIsOpen = false;
    }

    bool isOpen() override { return deviceIsOpen; }

    void start(juce::AudioIODeviceCallback* callback) override
    {
        if (!deviceIsOpen || driver == nullptr)
            return;

        if (deviceIsPlaying)
            stop();

        currentCallback.store(callback, std::memory_order_release);
        if (callback != nullptr)
            callback->audioDeviceAboutToStart(this);

        if (driver->start() == ASE_OK)
            deviceIsPlaying = true;
        else
            currentCallback.store(nullptr, std::memory_order_release);
    }

    void stop() override
    {
        if (!deviceIsPlaying)
            return;

        deviceIsPlaying = false;
        if (driver != nullptr)
            driver->stop();

        if (auto* cb = currentCallback.exchange(nullptr, std::memory_order_acq_rel))
            cb->audioDeviceStopped();
    }

    bool isPlaying() override { return deviceIsPlaying; }
    juce::String getLastError() override { return lastError; }
    int getCurrentBufferSizeSamples() override { return currentBufferSize; }
    double getCurrentSampleRate() override { return currentSampleRate; }
    int getCurrentBitDepth() override { return 32; }

    juce::BigInteger getActiveOutputChannels() const override
    {
        juce::BigInteger b;
        for (int idx : activeOutputIndices) b.setBit(idx);
        return b;
    }

    juce::BigInteger getActiveInputChannels() const override
    {
        juce::BigInteger b;
        for (int idx : activeInputIndices) b.setBit(idx);
        return b;
    }

    int getOutputLatencyInSamples() override { return outputLatency; }
    int getInputLatencyInSamples() override { return inputLatency; }

    bool hasControlPanel() const override { return true; }
    bool showControlPanel() override
    {
        if (!ensureDriverLoaded())
            return false;
        return driver->controlPanel() == ASE_OK;
    }

private:
    CLSID clsid {};
    IASIO* driver = nullptr;
    bool comInitialised = false;
    bool deviceIsOpen = false;
    bool buffersCreated = false;
    std::atomic<bool> deviceIsPlaying { false };
    std::atomic<juce::AudioIODeviceCallback*> currentCallback { nullptr };

    juce::String lastError;
    juce::StringArray inputChannelNames;
    juce::StringArray outputChannelNames;
    juce::Array<double> sampleRates;
    juce::Array<int> bufferSizes;

    long totalInputChannels = 0;
    long totalOutputChannels = 0;
    long minBufferSize = 64;
    long maxBufferSize = 2048;
    long preferredBufferSize = 256;
    long granularity = 0;

    double currentSampleRate = 48000.0;
    int currentBufferSize = 256;
    int inputLatency = 0;
    int outputLatency = 0;

    juce::Array<int> activeInputIndices;
    juce::Array<int> activeOutputIndices;
    std::vector<ASIOBufferInfo> bufferInfos;
    std::vector<ASIOSampleType> channelSampleTypes;
    ASIOCallbacks asioCallbacks {};

    std::vector<std::vector<float>> tempInputData;
    std::vector<std::vector<float>> tempOutputData;
    std::vector<float*> inputPtrs;
    std::vector<float*> outputPtrs;

    bool ensureDriverLoaded()
    {
        if (driver != nullptr)
            return true;

        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(hr))
            comInitialised = true;

        IASIO* instance = nullptr;
        hr = CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, clsid, reinterpret_cast<void**>(&instance));
        if (FAILED(hr) || instance == nullptr)
        {
            lastError = "CoCreateInstance failed for ASIO driver.";
            return false;
        }

        if (instance->init(GetDesktopWindow()) != ASIOTrue)
        {
            char errBuf[128] {};
            instance->getErrorMessage(errBuf);
            lastError = juce::String("ASIO init failed: ") + juce::String(errBuf);
            instance->Release();
            return false;
        }

        driver = instance;
        return true;
    }

    void unloadDriver()
    {
        if (driver != nullptr)
        {
            driver->Release();
            driver = nullptr;
        }
        if (comInitialised)
        {
            CoUninitialize();
            comInitialised = false;
        }
    }

    void loadDriverMetadata()
    {
        if (!ensureDriverLoaded())
            return;

        driver->getChannels(&totalInputChannels, &totalOutputChannels);

        inputChannelNames.clear();
        for (long i = 0; i < totalInputChannels; ++i)
        {
            ASIOChannelInfo info {};
            info.channel = i;
            info.isInput = ASIOTrue;
            if (driver->getChannelInfo(&info) == ASE_OK)
                inputChannelNames.add(juce::String(info.name));
            else
                inputChannelNames.add("Input " + juce::String(i + 1));
        }

        outputChannelNames.clear();
        for (long i = 0; i < totalOutputChannels; ++i)
        {
            ASIOChannelInfo info {};
            info.channel = i;
            info.isInput = ASIOFalse;
            if (driver->getChannelInfo(&info) == ASE_OK)
                outputChannelNames.add(juce::String(info.name));
            else
                outputChannelNames.add("Output " + juce::String(i + 1));
        }

        driver->getBufferSize(&minBufferSize, &maxBufferSize, &preferredBufferSize, &granularity);
        if (minBufferSize <= 0) minBufferSize = 64;
        if (maxBufferSize < minBufferSize) maxBufferSize = 2048;

        bufferSizes.clear();
        for (int sz : { 64, 128, 192, 256, 384, 512, 1024, 2048 })
        {
            if (sz >= minBufferSize && sz <= maxBufferSize)
                bufferSizes.add(sz);
        }
        if (bufferSizes.isEmpty())
            bufferSizes.add(static_cast<int>(preferredBufferSize > 0 ? preferredBufferSize : 256));

        sampleRates.clear();
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 })
        {
            if (driver->canSampleRate(sr) == ASE_OK)
                sampleRates.add(sr);
        }
        if (sampleRates.isEmpty())
            sampleRates.add(48000.0);
    }

    static void convertInputToFloat(const void* src, float* dst, int numSamples, ASIOSampleType type) noexcept
    {
        if (src == nullptr)
        {
            std::memset(dst, 0, static_cast<size_t>(numSamples) * sizeof(float));
            return;
        }

        switch (type)
        {
            case ASIOSTInt16LSB:
            {
                const auto* s = static_cast<const int16_t*>(src);
                constexpr float scale = 1.0f / 32768.0f;
                for (int i = 0; i < numSamples; ++i) dst[i] = static_cast<float>(s[i]) * scale;
                break;
            }
            case ASIOSTInt24LSB:
            {
                const auto* s = static_cast<const uint8_t*>(src);
                constexpr float scale = 1.0f / 8388608.0f;
                for (int i = 0; i < numSamples; ++i)
                {
                    int32_t v = (s[i * 3] << 8) | (s[i * 3 + 1] << 16) | (s[i * 3 + 2] << 24);
                    v >>= 8;
                    dst[i] = static_cast<float>(v) * scale;
                }
                break;
            }
            case ASIOSTInt32LSB:
            {
                const auto* s = static_cast<const int32_t*>(src);
                constexpr float scale = 1.0f / 2147483648.0f;
                for (int i = 0; i < numSamples; ++i) dst[i] = static_cast<float>(s[i]) * scale;
                break;
            }
            case ASIOSTFloat32LSB:
                std::memcpy(dst, src, static_cast<size_t>(numSamples) * sizeof(float));
                break;
            case ASIOSTFloat64LSB:
            {
                const auto* s = static_cast<const double*>(src);
                for (int i = 0; i < numSamples; ++i) dst[i] = static_cast<float>(s[i]);
                break;
            }
            case ASIOSTInt32LSB16:
            case ASIOSTInt32LSB18:
            case ASIOSTInt32LSB20:
            case ASIOSTInt32LSB24:
            {
                const auto* samples = static_cast<const uint32_t*>(src);
                const uint32_t sign = uint32_t{1} << (validPcmBits(type) - 1);
                const uint32_t mask = (sign << 1) - 1;
                for (int i = 0; i < numSamples; ++i)
                {
                    const auto value = static_cast<int32_t>(((samples[i] & mask) ^ sign) - sign);
                    dst[i] = static_cast<float>(value) / static_cast<float>(sign);
                }
                break;
            }
            default:
                std::memset(dst, 0, static_cast<size_t>(numSamples) * sizeof(float));
                break;
        }
    }

    static void convertFloatToOutput(const float* src, void* dst, int numSamples, ASIOSampleType type) noexcept
    {
        if (dst == nullptr)
            return;

        switch (type)
        {
            case ASIOSTInt16LSB:
            {
                auto* d = static_cast<int16_t*>(dst);
                for (int i = 0; i < numSamples; ++i)
                    d[i] = static_cast<int16_t>(juce::jlimit(-1.0f, 1.0f, src[i]) * 32767.0f);
                break;
            }
            case ASIOSTInt24LSB:
            {
                auto* d = static_cast<uint8_t*>(dst);
                for (int i = 0; i < numSamples; ++i)
                {
                    int32_t v = static_cast<int32_t>(juce::jlimit(-1.0f, 1.0f, src[i]) * 8388607.0f);
                    d[i * 3]     = static_cast<uint8_t>(v & 0xFF);
                    d[i * 3 + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
                    d[i * 3 + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
                }
                break;
            }
            case ASIOSTInt32LSB:
            {
                auto* d = static_cast<int32_t*>(dst);
                for (int i = 0; i < numSamples; ++i)
                    d[i] = static_cast<int32_t>(juce::jlimit(-1.0f, 1.0f, src[i]) * 2147483647.0);
                break;
            }
            case ASIOSTFloat32LSB:
                std::memcpy(dst, src, static_cast<size_t>(numSamples) * sizeof(float));
                break;
            case ASIOSTFloat64LSB:
            {
                auto* d = static_cast<double*>(dst);
                for (int i = 0; i < numSamples; ++i) d[i] = static_cast<double>(src[i]);
                break;
            }
            case ASIOSTInt32LSB16:
            case ASIOSTInt32LSB18:
            case ASIOSTInt32LSB20:
            case ASIOSTInt32LSB24:
            {
                auto* samples = static_cast<int32_t*>(dst);
                const auto maximum = static_cast<float>((uint32_t{1} << (validPcmBits(type) - 1)) - 1);
                for (int i = 0; i < numSamples; ++i)
                    samples[i] = static_cast<int32_t>(juce::jlimit(-1.0f, 1.0f, src[i]) * maximum);
                break;
            }
            default:
                break;
        }
    }

    void processBufferSwitch(long doubleBufferIndex) noexcept
    {
        if (!deviceIsPlaying.load(std::memory_order_acquire))
            return;

        auto* cb = currentCallback.load(std::memory_order_acquire);
        const int numIn = activeInputIndices.size();
        const int numOut = activeOutputIndices.size();
        const int idx = (doubleBufferIndex == 0) ? 0 : 1;

        for (int i = 0; i < numIn; ++i)
        {
            convertInputToFloat(bufferInfos[static_cast<size_t>(i)].buffers[idx],
                                inputPtrs[static_cast<size_t>(i)],
                                currentBufferSize,
                                channelSampleTypes[static_cast<size_t>(i)]);
        }

        if (cb != nullptr)
        {
            juce::AudioIODeviceCallbackContext ctx {};
            cb->audioDeviceIOCallbackWithContext(
                numIn > 0 ? inputPtrs.data() : nullptr, numIn,
                numOut > 0 ? outputPtrs.data() : nullptr, numOut,
                currentBufferSize, ctx);
        }
        else
        {
            for (int i = 0; i < numOut; ++i)
                std::memset(outputPtrs[static_cast<size_t>(i)], 0, static_cast<size_t>(currentBufferSize) * sizeof(float));
        }

        for (int i = 0; i < numOut; ++i)
        {
            const size_t bufIdx = static_cast<size_t>(numIn + i);
            convertFloatToOutput(outputPtrs[static_cast<size_t>(i)],
                                 bufferInfos[bufIdx].buffers[idx],
                                 currentBufferSize,
                                 channelSampleTypes[bufIdx]);
        }

        if (driver != nullptr)
            driver->outputReady();
    }

    static void staticBufferSwitch(long doubleBufferIndex, ASIOBool /*directProcess*/)
    {
        if (auto* dev = gActiveAsioDevice.load(std::memory_order_acquire))
            dev->processBufferSwitch(doubleBufferIndex);
    }

    static ASIOTime* staticBufferSwitchTimeInfo(ASIOTime* params, long doubleBufferIndex, ASIOBool directProcess)
    {
        staticBufferSwitch(doubleBufferIndex, directProcess);
        return params;
    }

    static void staticSampleRateDidChange(ASIOSampleRate /*sRate*/) {}

    static long staticAsioMessage(long selector, long value, void* /*message*/, double* /*opt*/)
    {
        constexpr long kAsioSelectorSupported = 1;
        constexpr long kAsioEngineVersion = 2;
        constexpr long kAsioSupportsTimeInfo = 7;

        switch (selector)
        {
            case kAsioSelectorSupported:
                return (value == kAsioEngineVersion || value == kAsioSupportsTimeInfo) ? 1 : 0;
            case kAsioEngineVersion:
                return 2;
            case kAsioSupportsTimeInfo:
                return 1;
            default:
                return 0;
        }
    }
};

class WindowsAsioDeviceType : public juce::AudioIODeviceType
{
public:
    WindowsAsioDeviceType() : AudioIODeviceType("ASIO") {}

    void scanForDevices() override
    {
        drivers = enumerateAsioDrivers();
        deviceNames.clear();
        for (const auto& d : drivers)
            deviceNames.add(d.name);
    }

    juce::StringArray getDeviceNames(bool /*wantInputNames*/) const override
    {
        return deviceNames;
    }

    int getDefaultDeviceIndex(bool /*forInput*/) const override
    {
        return deviceNames.isEmpty() ? -1 : 0;
    }

    int getIndexOfDevice(juce::AudioIODevice* device, bool /*asInput*/) const override
    {
        return device != nullptr ? deviceNames.indexOf(device->getName()) : -1;
    }

    bool hasSeparateInputsAndOutputs() const override { return false; }

    juce::AudioIODevice* createDevice(const juce::String& outputDeviceName,
                                      const juce::String& inputDeviceName) override
    {
        const auto targetName = outputDeviceName.isNotEmpty() ? outputDeviceName : inputDeviceName;
        for (const auto& d : drivers)
        {
            if (d.name == targetName)
                return new WindowsAsioAudioIODevice(d.name, d.clsid);
        }
        return nullptr;
    }

private:
    std::vector<AsioDriverEntry> drivers;
    juce::StringArray deviceNames;
};

} // namespace

std::unique_ptr<juce::AudioIODeviceType> createWindowsAsioDeviceType()
{
    return std::make_unique<WindowsAsioDeviceType>();
}

} // namespace mcamp

#else

namespace mcamp
{
std::unique_ptr<juce::AudioIODeviceType> createWindowsAsioDeviceType()
{
    return nullptr;
}
}

#endif
