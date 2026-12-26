#include "Amplifier/AmplifierEngine.h"
#include "Cabinet/CabinetSimulator.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginEditor.h"
#include "NamStage.h"
#include "PluginPedalRack.h"

namespace mcamp
{
class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor()
        : AudioProcessor(BusesProperties{}.withInput("Input", juce::AudioChannelSet::stereo(), true)
                                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          state(*this, nullptr, "MCAMP", makeLayout())
    {
    }

    const juce::String getName() const override { return "MC AMP FX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    bool isBusesLayoutSupported(const BusesLayout& layout) const override
    {
        const auto input = layout.getMainInputChannelSet();
        return layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
    }

    void prepareToPlay(double rate, int blockSize) override
    {
        capacity = juce::jmax(1, blockSize);
        oversampling.initProcessing(static_cast<size_t>(capacity));
        oversampling.reset();
        amp.prepare(rate * oversampling.getOversamplingFactor(),
                    capacity * static_cast<int>(oversampling.getOversamplingFactor()));
        cabinet.prepare(rate, capacity);
        pedals.prepare(rate, capacity);
        parallelRig.prepare(rate, capacity, true);
        wah.prepare({rate, static_cast<juce::uint32>(capacity), 2});
        wah.setType(juce::dsp::StateVariableTPTFilterType::bandpass);
        wah.setResonance(5.0f);
        wahPosition.reset(rate, 0.01);
        wahPosition.setCurrentAndTargetValue(wahControl->load());
        wahMix.reset(rate, 0.01);
        wahMix.setCurrentAndTargetValue(wahEnabled->load());
        const int latency = juce::roundToInt(oversampling.getLatencyInSamples());
        namStage.prepare(rate, capacity, latency);
        setLatencySamples(latency);
    }

    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        midi.clear();
        const int inputMode = static_cast<int>(inputChoice->load());
        amp.setGain(gain->load());
        amp.setBass(bass->load());
        amp.setMiddle(middle->load());
        amp.setTreble(treble->load());
        amp.setPresence(presence->load());
        amp.setMaster(master->load());
        amp.setModel(static_cast<AmpModel>(static_cast<int>(model->load())));
        const bool bypassAmp = ampBypass->load() >= 0.5f;
        amp.setBypassed(bypassAmp);
        amp.setDynamicMode(ampDynamics->load() >= 0.5f);
        cabinet.setBypassed(cabBypass->load() >= 0.5f);
        wahPosition.setTargetValue(wahControl->load());
        wahMix.setTargetValue(wahEnabled->load());
        parallelRig.setEnabled(branchEnabled->load() >= 0.5f);
        parallelRig.setMix(branchMix->load());
        parallelRig.setCab(static_cast<int>(branchCab->load()));
        parallelRig.getAmp().setModel(static_cast<AmpModel>(static_cast<int>(branchAmp->load())));
        pedals.sync();

        auto* left = buffer.getWritePointer(0);
        auto* right = buffer.getWritePointer(1);
        const bool stereo = getTotalNumInputChannels() > 1;
        const float input = juce::Decibels::decibelsToGain(inputGain->load());
        const float output = juce::Decibels::decibelsToGain(outputGain->load());
        const auto order = pluginStageOrders[static_cast<size_t>(juce::jlimit(0, 5, static_cast<int>(stageOrder->load())))];
        for (int start = 0; start < buffer.getNumSamples(); start += capacity)
        {
            const int count = juce::jmin(capacity, buffer.getNumSamples() - start);
            for (int i = start; i < start + count; ++i)
            {
                const float l = finite(left[i]);
                const float r = stereo ? finite(right[i]) : l;
                const float mono = inputMode == 0 ? l : (inputMode == 1 ? r : 0.5f * l + 0.5f * r);
                const float dry = juce::jlimit(-32.0f, 32.0f, mono * input);
                left[i] = right[i] = dry;
            }
            auto block = juce::dsp::AudioBlock<float>(buffer).getSubsetChannelBlock(0, 2)
                                                           .getSubBlock(static_cast<size_t>(start), static_cast<size_t>(count));
            pedals.process(EffectStage::Input, left + start, right + start, count);
            parallelRig.capture(left + start, right + start, count);
            for (const int stage : order)
            {
                if (stage == 0)
                {
                    namStage.captureInput(left + start, count);
                    auto upsampled = oversampling.processSamplesUp(block);
                    amp.process(upsampled.getChannelPointer(0), upsampled.getChannelPointer(1),
                                static_cast<int>(upsampled.getNumSamples()));
                    oversampling.processSamplesDown(block);
                    namStage.blend(left + start, right + start, count, bypassAmp);
                    pedals.process(EffectStage::Loop, left + start, right + start, count);
                }
                else if (stage == 1)
                {
                    for (int i = start; i < start + count; ++i)
                    {
                        const float position = wahPosition.getNextValue();
                        const float mix = wahMix.getNextValue();
                        if (mix <= 0.0f)
                            continue;
                        wah.setCutoffFrequency(425.0f * std::pow(2200.0f / 425.0f, position));
                        const float wetL = wah.processSample(0, left[i]) * 0.32f + left[i] * 0.25f;
                        const float wetR = wah.processSample(1, right[i]) * 0.32f + right[i] * 0.25f;
                        left[i] += (wetL - left[i]) * mix;
                        right[i] += (wetR - right[i]) * mix;
                    }
                }
                else
                    cabinet.process(left + start, right + start, count);
            }
            parallelRig.blend(left + start, right + start, count);
            pedals.process(EffectStage::Rack, left + start, right + start, count);
            for (int i = start; i < start + count; ++i)
            {
                left[i] = juce::jlimit(-1.0f, 1.0f, finite(left[i] * output));
                right[i] = juce::jlimit(-1.0f, 1.0f, finite(right[i] * output));
            }
        }
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override
    {
        return new PluginEditor(*this, state, [this](const juce::File& file)
        {
            const auto path = file.getFullPathName();
            state.state.setProperty("namPath", path, nullptr);
            namStage.select(path);
        }, [this] { return namStage.getStatus(); }, [this](juce::String path)
        {
            state.state.setProperty("branchIrPath", path, nullptr);
            parallelRig.getCustomIr().select(std::move(path));
        }, [this] { return parallelRig.getCustomIr().getStatus(); });
    }

    void getStateInformation(juce::MemoryBlock& data) override
    {
        if (const auto xml = state.copyState().createXml())
            copyXmlToBinary(*xml, data);
    }

    void setStateInformation(const void* data, int size) override
    {
        if (const auto xml = getXmlFromBinary(data, size))
            if (xml->hasTagName(state.state.getType()))
            {
                state.replaceState(juce::ValueTree::fromXml(*xml));
                namStage.select(state.state.getProperty("namPath").toString());
                parallelRig.getCustomIr().select(state.state.getProperty("branchIrPath").toString());
            }
    }

private:
    static float finite(float value) noexcept { return std::isfinite(value) ? value : 0.0f; }

    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        auto addFloat = [&](const char* id, const char* name, float low, float high, float value)
        {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{id, 1}, name, juce::NormalisableRange<float>{low, high, 0.1f}, value));
        };
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{"input", 1}, "Input channel", juce::StringArray{"Left", "Right", "Sum"}, 2));
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{"ampModel", 1}, "Amp model",
            juce::StringArray{"Clean", "Twin Jazz", "Blackface Clean", "Crunch", "Blues Tweed",
                              "AC-30 Chime", "Classic Rock", "British 80s", "Plexi Lead",
                              "High Gain", "Recto Heavy", "Modern Metal"}, 0));
        addFloat("inputGain", "Input gain (dB)", -24, 24, 0);
        addFloat("outputGain", "Output gain (dB)", -24, 24, 0);
        addFloat("gain", "Gain", 0, 10, 4.5f);
        addFloat("bass", "Bass", 0, 10, 5);
        addFloat("middle", "Middle", 0, 10, 5);
        addFloat("treble", "Treble", 0, 10, 5.5f);
        addFloat("presence", "Presence", 0, 10, 5);
        addFloat("master", "Amp master", 0, 10, 6.5f);
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{"wahPosition", 1}, "Wah position", juce::NormalisableRange<float>{0.0f, 1.0f}, 0.5f));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"wahEnabled", 1}, "Wah", false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{"stageOrder", 1}, "Signal order",
            juce::StringArray{"Wah > Amp > Cab", "Amp > Wah > Cab", "Amp > Cab > Wah",
                              "Wah > Cab > Amp", "Cab > Amp > Wah", "Cab > Wah > Amp"}, 0));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"ampBypass", 1}, "Amp bypass", false));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"ampDynamics", 1}, "Dynamic amp", false));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"branchEnabled", 1}, "Parallel B", false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{"branchAmp", 1}, "Amp B model", ParallelRig::ampNames(), 3));
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{"branchCab", 1}, "Cab B voice", ParallelRig::cabNames(), 1));
        addFloat("branchMix", "Parallel B mix", 0, 1, 0.5f);
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"cabBypass", 1}, "Cabinet bypass", false));
        PluginPedalRack::addParameters(layout);
        return layout;
    }

    AmplifierEngine amp;
    CabinetSimulator cabinet;
    ParallelRig parallelRig;
    NamStage namStage;
    juce::dsp::Oversampling<float> oversampling {
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true
    };
    juce::AudioProcessorValueTreeState state;
    PluginPedalRack pedals { state };
    std::atomic<float>* const inputChoice = state.getRawParameterValue("input");
    std::atomic<float>* const model = state.getRawParameterValue("ampModel");
    std::atomic<float>* const inputGain = state.getRawParameterValue("inputGain");
    std::atomic<float>* const outputGain = state.getRawParameterValue("outputGain");
    std::atomic<float>* const gain = state.getRawParameterValue("gain");
    std::atomic<float>* const bass = state.getRawParameterValue("bass");
    std::atomic<float>* const middle = state.getRawParameterValue("middle");
    std::atomic<float>* const treble = state.getRawParameterValue("treble");
    std::atomic<float>* const presence = state.getRawParameterValue("presence");
    std::atomic<float>* const master = state.getRawParameterValue("master");
    std::atomic<float>* const ampBypass = state.getRawParameterValue("ampBypass");
    std::atomic<float>* const ampDynamics = state.getRawParameterValue("ampDynamics");
    std::atomic<float>* const cabBypass = state.getRawParameterValue("cabBypass");
    std::atomic<float>* const wahControl = state.getRawParameterValue("wahPosition");
    std::atomic<float>* const wahEnabled = state.getRawParameterValue("wahEnabled");
    std::atomic<float>* const stageOrder = state.getRawParameterValue("stageOrder");
    std::atomic<float>* const branchEnabled = state.getRawParameterValue("branchEnabled");
    std::atomic<float>* const branchAmp = state.getRawParameterValue("branchAmp");
    std::atomic<float>* const branchCab = state.getRawParameterValue("branchCab");
    std::atomic<float>* const branchMix = state.getRawParameterValue("branchMix");
    juce::dsp::StateVariableTPTFilter<float> wah;
    juce::SmoothedValue<float> wahPosition;
    juce::SmoothedValue<float> wahMix;
    int capacity = 1;
};
} // namespace mcamp

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new mcamp::PluginProcessor();
}
