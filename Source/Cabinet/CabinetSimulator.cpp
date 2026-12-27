#include "CabinetSimulator.h"
#include "Localization/LocalizationManager.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace mcamp
{

CabinetSimulator::CabinetSimulator()
{
    prepare(48000.0, 512);
}

void CabinetSimulator::prepare(double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    currentBlockSize = maxBlockSize > 0 ? maxBlockSize : 512;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(currentBlockSize);
    spec.numChannels = 2;

    convolution.prepare(spec);
    studioRoom.setSampleRate(currentSampleRate);
    lastMicModel = -1;
    reset();

    if (getSelectedCabinet() == BuiltinCabinet::CustomIR && customIrFile.existsAsFile())
    {
        juce::String dummy;
        loadImpulseResponse(customIrFile, dummy);
    }
    else
    {
        loadBuiltinIrBuffer(getSelectedCabinet());
    }
}

void CabinetSimulator::reset()
{
    convolution.reset();
    studioRoom.reset();
    for (int i = 0; i < 2; ++i)
    {
        micCharFilter[i].reset();
        micAxisLpf[i].reset();
        micProxShelf[i].reset();
    }
}

void CabinetSimulator::selectBuiltinCabinet(BuiltinCabinet cab)
{
    if (cab == BuiltinCabinet::CustomIR)
        return;
    selectedCab.store(static_cast<int>(cab), std::memory_order_relaxed);
    loadBuiltinIrBuffer(cab);
}

juce::AudioBuffer<float> CabinetSimulator::synthesiseCabinetIr(BuiltinCabinet cab, double sampleRate)
{
    const int length = static_cast<int>(sampleRate * 0.04);
    juce::AudioBuffer<float> ir(1, length);
    ir.clear();
    ir.setSample(0, 0, 1.0f);

    dsp::Biquad hpf, lpf, resonance, notch;
    switch (cab)
    {
        case BuiltinCabinet::Cab1x12Vintage:
            hpf.setHighPass(sampleRate, 95.0f, 0.9f); resonance.setPeaking(sampleRate, 165.0f, 2.2f, 4.5f); notch.setPeaking(sampleRate, 1850.0f, 2.5f, -3.5f); lpf.setLowPass(sampleRate, 4600.0f, 0.85f); break;
        case BuiltinCabinet::Cab1x12Tweed:
            hpf.setHighPass(sampleRate, 105.0f, 0.95f); resonance.setPeaking(sampleRate, 185.0f, 2.0f, 4.0f); notch.setPeaking(sampleRate, 2100.0f, 2.2f, -2.5f); lpf.setLowPass(sampleRate, 4300.0f, 0.85f); break;
        case BuiltinCabinet::Cab1x12Alnico:
            hpf.setHighPass(sampleRate, 90.0f, 0.9f); resonance.setPeaking(sampleRate, 150.0f, 1.9f, 3.8f); notch.setPeaking(sampleRate, 2600.0f, 2.0f, -2.0f); lpf.setLowPass(sampleRate, 5100.0f, 0.85f); break;
        case BuiltinCabinet::Cab2x12Studio:
            hpf.setHighPass(sampleRate, 80.0f, 0.85f); resonance.setPeaking(sampleRate, 135.0f, 1.8f, 3.5f); notch.setPeaking(sampleRate, 2400.0f, 2.0f, -2.5f); lpf.setLowPass(sampleRate, 5200.0f, 0.8f); break;
        case BuiltinCabinet::Cab2x12Boutique:
            hpf.setHighPass(sampleRate, 76.0f, 0.9f); resonance.setPeaking(sampleRate, 145.0f, 2.0f, 4.2f); notch.setPeaking(sampleRate, 1600.0f, 2.0f, -3.0f); lpf.setLowPass(sampleRate, 5500.0f, 0.82f); break;
        case BuiltinCabinet::Cab2x12Jazz:
            hpf.setHighPass(sampleRate, 68.0f, 0.8f); resonance.setPeaking(sampleRate, 125.0f, 1.6f, 2.8f); notch.setPeaking(sampleRate, 3200.0f, 2.0f, -1.8f); lpf.setLowPass(sampleRate, 6200.0f, 0.78f); break;
        case BuiltinCabinet::Cab4x12Classic:
            hpf.setHighPass(sampleRate, 72.0f, 1.0f); resonance.setPeaking(sampleRate, 115.0f, 2.0f, 5.0f); notch.setPeaking(sampleRate, 1400.0f, 2.2f, -3.0f); lpf.setLowPass(sampleRate, 4900.0f, 0.9f); break;
        case BuiltinCabinet::Cab4x12Green:
            hpf.setHighPass(sampleRate, 78.0f, 1.0f); resonance.setPeaking(sampleRate, 125.0f, 2.1f, 4.6f); notch.setPeaking(sampleRate, 1250.0f, 2.0f, -3.4f); lpf.setLowPass(sampleRate, 4700.0f, 0.92f); break;
        case BuiltinCabinet::Cab4x12Metal:
            hpf.setHighPass(sampleRate, 84.0f, 1.05f); resonance.setPeaking(sampleRate, 110.0f, 2.3f, 5.2f); notch.setPeaking(sampleRate, 1050.0f, 1.9f, -4.0f); lpf.setLowPass(sampleRate, 5600.0f, 0.95f); break;
        case BuiltinCabinet::Cab4x12Modern:
        default:
            hpf.setHighPass(sampleRate, 88.0f, 1.1f); resonance.setPeaking(sampleRate, 105.0f, 2.4f, 4.8f); notch.setPeaking(sampleRate, 950.0f, 1.8f, -4.2f); lpf.setLowPass(sampleRate, 5800.0f, 0.95f); break;
    }

    auto* data = ir.getWritePointer(0);
    for (int i = 0; i < length; ++i)
    {
        float x = data[i];
        x = hpf.process(x);
        x = resonance.process(x);
        x = notch.process(x);
        x = lpf.process(x);
        if (i == static_cast<int>(sampleRate * 0.0022))
            x += 0.14f;
        data[i] = x;
    }

    return ir;
}

void CabinetSimulator::loadBuiltinIrBuffer(BuiltinCabinet cab)
{
    auto ir = synthesiseCabinetIr(cab, currentSampleRate);
    convolution.loadImpulseResponse(std::move(ir),
                                    currentSampleRate,
                                    juce::dsp::Convolution::Stereo::no,
                                    juce::dsp::Convolution::Trim::yes,
                                    juce::dsp::Convolution::Normalise::yes);
}

bool CabinetSimulator::loadImpulseResponse(const juce::File& wavFile, juce::String& errorOut)
{
    if (!wavFile.existsAsFile())
    {
        errorOut = tr("err.ir_load", wavFile.getFullPathName());
        return false;
    }

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(wavFile));
    if (reader == nullptr || reader->lengthInSamples <= 0)
    {
        errorOut = tr("err.ir_load", wavFile.getFileName());
        return false;
    }

    customIrFile = wavFile;
    selectedCab.store(static_cast<int>(BuiltinCabinet::CustomIR), std::memory_order_relaxed);

    convolution.loadImpulseResponse(wavFile,
                                    juce::dsp::Convolution::Stereo::yes,
                                    juce::dsp::Convolution::Trim::yes,
                                    0,
                                    juce::dsp::Convolution::Normalise::yes);
    return true;
}

int CabinetSimulator::speakerCount(BuiltinCabinet cab) noexcept
{
    if (cab <= BuiltinCabinet::Cab1x12Alnico || cab == BuiltinCabinet::CustomIR)
        return 1;
    return cab <= BuiltinCabinet::Cab2x12Jazz ? 2 : 4;
}

int CabinetSimulator::getMicSpeaker() const noexcept
{
    return juce::jlimit(0, speakerCount(getSelectedCabinet()) - 1, micSpeaker.load(std::memory_order_relaxed));
}

void CabinetSimulator::setMicSpeaker(int speaker) noexcept
{
    micSpeaker.store(juce::jlimit(0, speakerCount(getSelectedCabinet()) - 1, speaker), std::memory_order_relaxed);
}

void CabinetSimulator::updateMicFiltersIfNeeded() noexcept
{
    const int mm = micModel.load(std::memory_order_relaxed);
    const float ax = micAxis.load(std::memory_order_relaxed);
    const float dt = micDistance.load(std::memory_order_relaxed);
    const int speaker = getMicSpeaker();
    const int driver = getSpeakerDriver();

    if (mm == lastMicModel && ax == lastAxis && dt == lastDist && speaker == lastMicSpeaker)
        return;

    lastMicModel = mm;
    lastAxis = ax;
    lastDist = dt;
    lastMicSpeaker = speaker;

    float charFreq = 2800.0f;
    float charGain = 3.0f;
    switch (static_cast<MicModel>(mm))
    {
        case MicModel::Dynamic57:    charFreq = 3100.0f; charGain = 3.5f; break;
        case MicModel::Condenser414: charFreq = 5200.0f; charGain = 2.8f; break;
        case MicModel::Ribbon121:    charFreq = 1400.0f; charGain = -2.2f; break;
        case MicModel::Tube47:       charFreq = 2100.0f; charGain = 2.2f; break;
    }
    static constexpr float driverFreq[] = { 0.98f, 1.05f, 0.91f, 1.12f, 0.88f, 1.18f };
    charFreq *= driverFreq[juce::jlimit(0, 5, driver)];

    // Moving mic from center cap (0) to cone edge (1) softens harsh highs
    const float axisCutoff = 7600.0f - ax * 4200.0f - 180.0f * static_cast<float>(speaker);
    // Close mic (0) has proximity bass boost (+4 dB), far mic (1) reduces proximity
    const float proxGain = (1.0f - dt) * 4.0f - 1.0f;

    for (int ch = 0; ch < 2; ++ch)
    {
        micCharFilter[ch].setPeaking(currentSampleRate, charFreq, 1.1f, charGain);
        micAxisLpf[ch].setLowPass(currentSampleRate, axisCutoff, 0.707f);
        micProxShelf[ch].setLowShelf(currentSampleRate, 145.0f, proxGain, 0.75f);
    }
}

void CabinetSimulator::process(float* left, float* right, int numSamples)
{
    if (bypassed.load(std::memory_order_relaxed) || left == nullptr || numSamples <= 0)
        return;

    processSpeaker(left, right, numSamples);
    processMicrophone(left, right, numSamples);
}

void CabinetSimulator::processSpeaker(float* left, float* right, int numSamples)
{
    float* chans[2] = { left, right != nullptr ? right : left };
    juce::dsp::AudioBlock<float> block(chans, right != nullptr ? 2u : 1u, static_cast<size_t>(numSamples));
    juce::dsp::ProcessContextReplacing<float> ctx(block);
    convolution.process(ctx);
}

void CabinetSimulator::processMicrophone(float* left, float* right, int numSamples)
{
    updateMicFiltersIfNeeded();

    const float lvl = level.load(std::memory_order_relaxed);
    const float distAtten = 1.0f - micDistance.load(std::memory_order_relaxed) * 0.22f;
    const float totalGain = lvl * distAtten;

    for (int i = 0; i < numSamples; ++i)
    {
        float l = micProxShelf[0].process(micAxisLpf[0].process(micCharFilter[0].process(left[i])));
        left[i] = juce::jlimit(-1.0f, 1.0f, l * totalGain);
        if (right != nullptr)
        {
            float r = micProxShelf[1].process(micAxisLpf[1].process(micCharFilter[1].process(right[i])));
            right[i] = juce::jlimit(-1.0f, 1.0f, r * totalGain);
        }
    }

    const float rm = juce::jlimit(0.0f, 0.75f, roomMix.load(std::memory_order_relaxed) * 0.45f + micDistance.load(std::memory_order_relaxed) * 0.25f);
    if (rm > 0.01f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.35f + micDistance.load(std::memory_order_relaxed) * 0.35f;
        rp.damping = 0.55f;
        rp.width = 0.8f;
        rp.wetLevel = rm;
        rp.dryLevel = 1.0f - rm * 0.3f;
        studioRoom.setParameters(rp);
        if (right != nullptr)
            studioRoom.processStereo(left, right, numSamples);
        else
            studioRoom.processMono(left, numSamples);
    }
}

juce::var CabinetSimulator::toJson() const
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("cabinet", static_cast<int>(getSelectedCabinet()));
    obj->setProperty("bypassed", isBypassed());
    obj->setProperty("level", getLevel());
    obj->setProperty("customIrPath", customIrFile.getFullPathName());
    obj->setProperty("micModel", static_cast<int>(getMicModel()));
    obj->setProperty("micAxis", getMicAxis());
    obj->setProperty("micSpeaker", getMicSpeaker());
    obj->setProperty("speakerDriver", getSpeakerDriver());
    obj->setProperty("micDistance", getMicDistance());
    obj->setProperty("roomMix", getRoomMix());
    return juce::var(obj);
}

void CabinetSimulator::fromJson(const juce::var& v)
{
    if (auto* obj = v.getDynamicObject())
    {
        if (obj->hasProperty("bypassed"))
            setBypassed(static_cast<bool>(obj->getProperty("bypassed")));
        if (obj->hasProperty("level"))
            setLevel(static_cast<float>(obj->getProperty("level")));
        if (obj->hasProperty("micModel"))
            setMicModel(static_cast<MicModel>(juce::jlimit(0, 3, static_cast<int>(obj->getProperty("micModel")))));
        if (obj->hasProperty("micAxis"))
            setMicAxis(static_cast<float>(obj->getProperty("micAxis")));
        if (obj->hasProperty("micDistance"))
            setMicDistance(static_cast<float>(obj->getProperty("micDistance")));
        if (obj->hasProperty("roomMix"))
            setRoomMix(static_cast<float>(obj->getProperty("roomMix")));

        const int cabIdx = obj->hasProperty("cabinet") ? static_cast<int>(obj->getProperty("cabinet")) : 1;
        if (cabIdx == static_cast<int>(BuiltinCabinet::CustomIR) && obj->hasProperty("customIrPath"))
        {
            juce::File f(obj->getProperty("customIrPath").toString());
            juce::String err;
            if (!loadImpulseResponse(f, err))
                selectBuiltinCabinet(BuiltinCabinet::Cab2x12Studio);
        }
        else
        {
            selectBuiltinCabinet(static_cast<BuiltinCabinet>(juce::jlimit(0, 9, cabIdx)));
        }
        setMicSpeaker(static_cast<int>(obj->getProperty("micSpeaker")));
        if (obj->hasProperty("speakerDriver"))
            setSpeakerDriver(static_cast<int>(obj->getProperty("speakerDriver")));
    }
}

} // namespace mcamp
