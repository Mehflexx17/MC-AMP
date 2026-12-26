#include "AmplifierEngine.h"

namespace mcamp
{

AmplifierEngine::AmplifierEngine()
{
    prepare(48000.0, 512);
}

void AmplifierEngine::prepare(double sampleRate, int /*maxBlockSize*/)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    lastModel = -1;
    reset();
    updateFiltersIfNeeded();
}

void AmplifierEngine::reset()
{
    for (auto& ch : channels)
        ch.reset();
}

void AmplifierEngine::setModel(AmpModel model) noexcept
{
    modelIndex.store(static_cast<int>(model), std::memory_order_relaxed);
}

void AmplifierEngine::updateFiltersIfNeeded() noexcept
{
    const int m = modelIndex.load(std::memory_order_relaxed);
    const float b = bass.load(std::memory_order_relaxed);
    const float mid = middle.load(std::memory_order_relaxed);
    const float t = treble.load(std::memory_order_relaxed);
    const float p = presence.load(std::memory_order_relaxed);

    if (m == lastModel && b == lastBass && mid == lastMid && t == lastTreble && p == lastPresence)
        return;

    lastModel = m;
    lastBass = b;
    lastMid = mid;
    lastTreble = t;
    lastPresence = p;

    const float bassDb = (b - 5.0f) * 2.4f;
    const float midDb = (mid - 5.0f) * 2.2f;
    const float trebleDb = (t - 5.0f) * 2.4f;
    const float presDb = (p - 5.0f) * 2.0f;

    float hpfFreq = 65.0f;
    float preMidFreq = 800.0f;
    float preMidGain = 0.0f;
    float lpfFreq = 7500.0f;

    switch (static_cast<AmpModel>(m))
    {
        case AmpModel::Clean:
            hpfFreq = 55.0f; preMidFreq = 650.0f; preMidGain = -1.5f; lpfFreq = 9500.0f; break;
        case AmpModel::TwinJazz:
            hpfFreq = 50.0f; preMidFreq = 520.0f; preMidGain = -2.5f; lpfFreq = 8600.0f; break;
        case AmpModel::BlackfaceClean:
            hpfFreq = 60.0f; preMidFreq = 700.0f; preMidGain = -3.0f; lpfFreq = 9800.0f; break;
        case AmpModel::Crunch:
            hpfFreq = 75.0f; preMidFreq = 900.0f; preMidGain = 2.5f; lpfFreq = 7800.0f; break;
        case AmpModel::BluesTweed:
            hpfFreq = 70.0f; preMidFreq = 780.0f; preMidGain = 3.2f; lpfFreq = 7400.0f; break;
        case AmpModel::Ac30Chime:
            hpfFreq = 80.0f; preMidFreq = 1350.0f; preMidGain = 4.0f; lpfFreq = 8500.0f; break;
        case AmpModel::ClassicRock:
            hpfFreq = 85.0f; preMidFreq = 1050.0f; preMidGain = 4.5f; lpfFreq = 7000.0f; break;
        case AmpModel::British80s:
            hpfFreq = 95.0f; preMidFreq = 1150.0f; preMidGain = 5.5f; lpfFreq = 6900.0f; break;
        case AmpModel::PlexiLead:
            hpfFreq = 90.0f; preMidFreq = 1100.0f; preMidGain = 5.0f; lpfFreq = 7200.0f; break;
        case AmpModel::HighGain:
            hpfFreq = 110.0f; preMidFreq = 1200.0f; preMidGain = 6.0f; lpfFreq = 6500.0f; break;
        case AmpModel::RectoHeavy:
            hpfFreq = 120.0f; preMidFreq = 1000.0f; preMidGain = 4.0f; lpfFreq = 6400.0f; break;
        case AmpModel::ModernMetal:
            hpfFreq = 135.0f; preMidFreq = 1450.0f; preMidGain = 7.5f; lpfFreq = 6800.0f; break;
    }

    for (auto& ch : channels)
    {
        ch.inputHpf.setHighPass(currentSampleRate, hpfFreq, 0.707f);
        ch.preEmphasis.setPeaking(currentSampleRate, preMidFreq, 0.9f, preMidGain);
        ch.bassFilter.setLowShelf(currentSampleRate, 130.0f, bassDb, 0.75f);
        ch.midFilter.setPeaking(currentSampleRate, 720.0f, 0.85f, midDb);
        ch.trebleFilter.setHighShelf(currentSampleRate, 2600.0f, trebleDb, 0.75f);
        ch.presenceFilter.setHighShelf(currentSampleRate, 4200.0f, presDb, 0.85f);
        ch.postLpf.setLowPass(currentSampleRate, lpfFreq, 0.707f);
        ch.couplingHpf.setHighPass(currentSampleRate, hpfFreq * 1.15f, 0.707f);
        ch.transformerShelf.setLowShelf(currentSampleRate, 125.0f, 2.4f - 0.32f * static_cast<float>(m));
    }
}

void AmplifierEngine::process(float* left, float* right, int numSamples) noexcept
{
    if (bypassed.load(std::memory_order_relaxed))
        return;

    updateFiltersIfNeeded();

    const int m = modelIndex.load(std::memory_order_relaxed);
    const float gNorm = gain.load(std::memory_order_relaxed) * 0.1f;
    const float mNorm = master.load(std::memory_order_relaxed) * 0.1f;

    float preDrive = 1.0f;
    float stage2Drive = 1.0f;
    float asymBias = 0.08f;
    bool twoStage = false;

    switch (static_cast<AmpModel>(m))
    {
        case AmpModel::Clean:
            preDrive = 0.8f + gNorm * 2.2f; stage2Drive = 0.9f; asymBias = 0.04f; break;
        case AmpModel::TwinJazz:
            preDrive = 0.7f + gNorm * 1.8f; stage2Drive = 0.85f; asymBias = 0.03f; break;
        case AmpModel::BlackfaceClean:
            preDrive = 0.9f + gNorm * 2.6f; stage2Drive = 1.0f; asymBias = 0.05f; break;
        case AmpModel::Crunch:
            preDrive = 1.5f + gNorm * 6.5f; stage2Drive = 1.4f + gNorm * 1.5f; asymBias = 0.12f; twoStage = true; break;
        case AmpModel::BluesTweed:
            preDrive = 1.8f + gNorm * 7.5f; stage2Drive = 1.5f + gNorm * 1.8f; asymBias = 0.15f; twoStage = true; break;
        case AmpModel::Ac30Chime:
            preDrive = 1.6f + gNorm * 7.0f; stage2Drive = 1.45f + gNorm * 1.6f; asymBias = 0.10f; twoStage = true; break;
        case AmpModel::ClassicRock:
            preDrive = 2.2f + gNorm * 10.5f; stage2Drive = 1.8f + gNorm * 2.6f; asymBias = 0.16f; twoStage = true; break;
        case AmpModel::British80s:
            preDrive = 2.8f + gNorm * 14.0f; stage2Drive = 2.1f + gNorm * 3.4f; asymBias = 0.18f; twoStage = true; break;
        case AmpModel::PlexiLead:
            preDrive = 2.5f + gNorm * 12.5f; stage2Drive = 2.0f + gNorm * 3.0f; asymBias = 0.17f; twoStage = true; break;
        case AmpModel::HighGain:
            preDrive = 3.5f + gNorm * 18.0f; stage2Drive = 2.4f + gNorm * 4.5f; asymBias = 0.20f; twoStage = true; break;
        case AmpModel::RectoHeavy:
            preDrive = 4.0f + gNorm * 21.0f; stage2Drive = 2.7f + gNorm * 5.2f; asymBias = 0.18f; twoStage = true; break;
        case AmpModel::ModernMetal:
            preDrive = 4.5f + gNorm * 24.0f; stage2Drive = 3.0f + gNorm * 6.0f; asymBias = 0.14f; twoStage = true; break;
    }

    const float masterGain = 0.25f + mNorm * 1.15f;
    const bool dynamic = getDynamicMode();
    const auto coefficient = [this](float seconds) noexcept
    {
        return 1.0f - std::exp(-1.0f / (static_cast<float>(currentSampleRate) * seconds));
    };
    const float biasAttack = dynamic ? coefficient(0.012f) : 0.0f;
    const float biasRelease = dynamic ? coefficient(0.075f) : 0.0f;
    const float supplyAttack = dynamic ? coefficient(0.022f) : 0.0f;
    const float supplyRelease = dynamic ? coefficient(0.14f) : 0.0f;
    const float sagDepth = 0.13f + 0.035f * static_cast<float>(m % 4);
    // Balanced output trim per amp model so Clean/Crunch/HighGain sit at consistent loudness
    float modelTrim = 0.72f;
    if (m <= 2) modelTrim = 0.88f;
    else if (m <= 5) modelTrim = 0.76f;
    else if (m <= 8) modelTrim = 0.68f;
    else modelTrim = 0.60f;

    auto processChannel = [&](float* buf, ChannelState& ch) noexcept
    {
        if (buf == nullptr) return;
        for (int i = 0; i < numSamples; ++i)
        {
            float x = ch.inputHpf.process(buf[i]);
            x = ch.preEmphasis.process(x);

            // Stage 1 preamp
            float bias = asymBias;
            if (dynamic)
            {
                const float level = juce::jmin(1.0f, std::abs(x * preDrive));
                const float speed = level > ch.biasEnvelope ? biasAttack : biasRelease;
                ch.biasEnvelope = dsp::flushDenormal(ch.biasEnvelope + speed * (level - ch.biasEnvelope));
                bias += 0.16f * ch.biasEnvelope;
            }
            x = dsp::tubeAsymmetric(x * preDrive, bias);
            x = ch.dc1.process(x);

            // Stage 2 preamp (for crunch/rock/high-gain/metal)
            if (twoStage)
            {
                if (dynamic)
                    x = ch.couplingHpf.process(x);
                x = dsp::tubeAsymmetric(x * stage2Drive, -bias * 0.6f);
                x = ch.dc2.process(x);
            }

            // Tone stack
            x = ch.bassFilter.process(x);
            x = ch.midFilter.process(x);
            x = ch.trebleFilter.process(x);

            // Power amp Presence + Master saturation + smooth limiter
            x = ch.presenceFilter.process(x);
            if (dynamic)
            {
                const float demand = juce::jmin(1.0f, std::abs(x * masterGain));
                const float speed = demand > ch.supplyEnvelope ? supplyAttack : supplyRelease;
                ch.supplyEnvelope = dsp::flushDenormal(ch.supplyEnvelope + speed * (demand - ch.supplyEnvelope));
                const float supply = 1.0f - sagDepth * ch.supplyEnvelope;
                x = ch.transformerShelf.process(std::tanh(x * masterGain / supply) * supply);
            }
            else
                x = dsp::softClipTanh(x * masterGain);
            x = ch.postLpf.process(x);

            buf[i] = juce::jlimit(-0.96f, 0.96f, std::tanh(x * modelTrim * 1.15f));
        }
    };

    processChannel(left, channels[0]);
    processChannel(right, channels[1]);
}

juce::var AmplifierEngine::toJson() const
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("model", getModel() == AmpModel::Clean ? 0 : static_cast<int>(getModel()));
    obj->setProperty("bypassed", isBypassed());
    obj->setProperty("dynamicMode", getDynamicMode());
    obj->setProperty("gain", getGain());
    obj->setProperty("bass", getBass());
    obj->setProperty("middle", getMiddle());
    obj->setProperty("treble", getTreble());
    obj->setProperty("presence", getPresence());
    obj->setProperty("master", getMaster());
    return juce::var(obj);
}

void AmplifierEngine::fromJson(const juce::var& v)
{
    if (auto* obj = v.getDynamicObject())
    {
        setDynamicMode(static_cast<bool>(obj->getProperty("dynamicMode")));
        if (obj->hasProperty("model"))
            setModel(static_cast<AmpModel>(juce::jlimit(0, 11, static_cast<int>(obj->getProperty("model")))));
        if (obj->hasProperty("bypassed"))
            setBypassed(static_cast<bool>(obj->getProperty("bypassed")));
        if (obj->hasProperty("gain"))     setGain(static_cast<float>(obj->getProperty("gain")));
        if (obj->hasProperty("bass"))     setBass(static_cast<float>(obj->getProperty("bass")));
        if (obj->hasProperty("middle"))   setMiddle(static_cast<float>(obj->getProperty("middle")));
        if (obj->hasProperty("treble"))   setTreble(static_cast<float>(obj->getProperty("treble")));
        if (obj->hasProperty("presence")) setPresence(static_cast<float>(obj->getProperty("presence")));
        if (obj->hasProperty("master"))   setMaster(static_cast<float>(obj->getProperty("master")));
    }
}

} // namespace mcamp
