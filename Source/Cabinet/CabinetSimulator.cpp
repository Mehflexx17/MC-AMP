#include "CabinetSimulator.h"
#include "DSP/DspUtils.h"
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
    // Synthesise original zero-copyright guitar speaker impulse responses
    const int length = static_cast<int>(sampleRate * 0.04); // 40ms IR
    juce::AudioBuffer<float> ir(1, length);
    ir.clear();

    // Unit impulse shaped by speaker cone resonance, midrange coloration, and cab roll-off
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
        // Subtle early cabinet reflection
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

void CabinetSimulator::process(float* left, float* right, int numSamples)
{
    if (bypassed.load(std::memory_order_relaxed) || left == nullptr || numSamples <= 0)
        return;

    float* chans[2] = { left, right != nullptr ? right : left };
    juce::dsp::AudioBlock<float> block(chans, right != nullptr ? 2u : 1u, static_cast<size_t>(numSamples));
    juce::dsp::ProcessContextReplacing<float> ctx(block);
    convolution.process(ctx);

    const float lvl = level.load(std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = juce::jlimit(-1.0f, 1.0f, left[i] * lvl);
        if (right != nullptr)
            right[i] = juce::jlimit(-1.0f, 1.0f, right[i] * lvl);
    }
}

juce::var CabinetSimulator::toJson() const
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("cabinet", static_cast<int>(getSelectedCabinet()));
    obj->setProperty("bypassed", isBypassed());
    obj->setProperty("level", getLevel());
    obj->setProperty("customIrPath", customIrFile.getFullPathName());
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
    }
}

} // namespace mcamp
