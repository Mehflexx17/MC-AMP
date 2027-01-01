#include "CabinetArray.h"
#include "Amplifier/AmplifierEngine.h"
#include "Cabinet/CabinetSimulator.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginEditor.h"
#include "WahExpression.h"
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
        loopAudio.setSize(2, juce::jmax(1, int(rate * 30)));
        loopLength = loopIndex = 0;
        previousLoopMode = -1;
        oversampling.initProcessing(static_cast<size_t>(capacity));
        oversampling.reset();
        amp.prepare(rate * oversampling.getOversamplingFactor(),
                    capacity * static_cast<int>(oversampling.getOversamplingFactor()));
        for (size_t i = 0; i < cabinets.size(); ++i)
        {
            cabinets[i].selectBuiltinCabinet(static_cast<BuiltinCabinet>(i));
            cabinets[i].prepare(rate, capacity);
        }
        for (auto& channel : mixer)
            channel.prepare(rate, capacity);
        for (auto& voice : speakerVoices)
            voice.prepare(rate);
        dry.setSize(2, capacity);
        pedals.prepare(rate, capacity);
        parallelRig.prepare(rate, capacity, true);
        wah.prepare({rate, static_cast<juce::uint32>(capacity), 2});
        wah.setType(juce::dsp::StateVariableTPTFilterType::bandpass);
        wah.setResonance(5.0f);
        wahPosition.reset(rate, 0.01);
        wahPosition.setCurrentAndTargetValue(wahControl->load());
        expression.reset(wahPosition.getCurrentValue());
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
        if (buffer.getNumChannels() < 2 || capacity <= 0)
        {
            buffer.clear();
            midi.clear();
            return;
        }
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
        auto& cabinet = cabinets[static_cast<size_t>(juce::jlimit(0, 9, static_cast<int>(cabIndex->load())))];
        const int drivers = CabinetSimulator::speakerCount(cabinet.getSelectedCabinet());
        cabinet.setMicModel(static_cast<MicModel>(static_cast<int>(microphone->load())));
        cabinet.setMicAxis(axis->load());
        cabinet.setMicDistance(distance->load());
        cabinet.setRoomMix(room->load());
        cabinet.setLevel(level->load());
        cabinet.setBypassed(cabBypass->load() >= 0.5f);
        if (restoreWah.exchange(false))
            expression.reset(wahControl->load());
        expression.beginBlock(wahControl->load(), midi);
        wahMix.setTargetValue(wahEnabled->load());
        parallelRig.setEnabled(branchEnabled->load() >= 0.5f);
        parallelRig.setMix(branchMix->load());
        parallelRig.setCab(static_cast<int>(branchCab->load()));
        parallelRig.getAmp().setModel(static_cast<AmpModel>(static_cast<int>(branchAmp->load())));
        pedals.sync();

        peaks[0].store(buffer.getMagnitude(0, buffer.getNumSamples()), std::memory_order_relaxed);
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
            dry.copyFrom(0, 0, left + start, count);
            dry.copyFrom(1, 0, right + start, count);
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
                        wahPosition.setTargetValue(expression.at(i));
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
                {
                    if (!cabinet.isBypassed())
                    {
                        cabinet.processSpeaker(left + start, right + start, count);
                        mixChannels(cabinet, drivers, left + start, right + start, count);
                        const float balance = pan->load();
                        juce::FloatVectorOperations::multiply(left + start, 1.0f - juce::jmax(0.0f, balance), count);
                        juce::FloatVectorOperations::multiply(right + start, 1.0f + juce::jmin(0.0f, balance), count);
                    }
                    else
                    {
                        cabinet.process(left + start, right + start, count);
                    }
                }
            }
            parallelRig.blend(left + start, right + start, count);
            pedals.process(EffectStage::Rack, left + start, right + start, count);
            for (int i = start; i < start + count; ++i)
            {
                left[i] = juce::jlimit(-1.0f, 1.0f, finite(left[i] * output));
                right[i] = juce::jlimit(-1.0f, 1.0f, finite(right[i] * output));
            }
        }
        const int mode = int(loopMode->load());
        if (mode != previousLoopMode)
        {
            loopIndex = 0;
            if (mode == 1) loopLength = 0;
            previousLoopMode = mode;
        }
        for (int n = 0; mode && n < buffer.getNumSamples(); ++n)
        {
            if (mode == 1 && loopLength >= loopAudio.getNumSamples()) break;
            if (mode != 1 && loopLength == 0) break;
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& live = buffer.getWritePointer(ch)[n];
                auto& saved = loopAudio.getWritePointer(ch)[mode == 1 ? loopLength : loopIndex];
                if (mode == 1) saved = live;
                else
                {
                    live = juce::jlimit(-1.0f, 1.0f, live + saved);
                    if (mode == 3) saved = live;
                }
            }
            if (mode == 1) ++loopLength;
            else if (++loopIndex == loopLength) loopIndex = 0;
        }
        peaks[1].store(buffer.getMagnitude(0, buffer.getNumSamples()), std::memory_order_relaxed);
        liveWah.store(wahPosition.getTargetValue(), std::memory_order_relaxed);
        midi.clear();
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override
    {
        return new PluginEditor(*this, state, liveWah, peaks, [this](const juce::File& file)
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
                restoreWah.store(true);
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
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"cabModel", 1}, "Cabinet A",
            juce::StringArray{"1x12 Vintage","1x12 Tweed","1x12 Alnico","2x12 Studio","2x12 Boutique",
                              "2x12 Jazz","4x12 Classic","4x12 Green","4x12 Metal","4x12 Modern"}, 3));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"microphone", 1}, "Microphone",
            juce::StringArray{"Dynamic 57", "Condenser 414", "Ribbon 121", "Tube 47"}, 0));
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"speaker", 1}, "Speaker", 0, 3, 0));
        const juce::StringArray speakerModels{"Brit V30", "Green 25", "Cream 65", "Alnico Blue", "US Jensen", "Modern 75"};
        for (int s = 0; s < 4; ++s)
        {
            layout.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID{juce::String("speaker") + juce::String(s), 1},
                juce::String("Speaker ") + juce::String(s + 1),
                speakerModels, s % 2));
        }
        auto continuous = [&](const char* id, const char* label, float lo, float hi, float initial)
        {
            layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, 1}, label, lo, hi, initial));
        };
        continuous("axis", "Axis", 0, 1, 0.25f);
        continuous("distance", "Distance", 0, 1, 0.15f);
        continuous("room", "Room", 0, 1, 0.15f);
        continuous("cabLevel", "Cab level", 0, 1.5f, 1);
        continuous("cabPan", "Cab pan", -1, 1, 0);
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"mixActive", 1}, "Studio mixer", false));
        for (int i = 0; i < 5; ++i)
        {
            const auto prefix = juce::String("strip") + juce::String(i);
            const auto title = juce::StringArray{"Main", "Close", "Room L", "Room R", "DI"}[i];
            layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{prefix + "gain", 1},
                // Single-microphone default: the selected Main mic is audible;
                // Close/Room/DI strips stay silent until explicitly enabled.
                title + " level", 0.0f, 1.0f, i == 0 ? 0.6f : 0.0f));
            layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{prefix + "pan", 1},
                title + " balance", -1.0f, 1.0f, i == 2 ? -0.6f : i == 3 ? 0.6f : 0.0f));
            for (const auto* field : {"mute", "solo", "invert"})
                layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{prefix + field, 1},
                    title + " " + field, false));
        }
        continuous("secondAxis", "Condenser axis", 0, 1, 0.32f);
        continuous("secondDistance", "Condenser distance", 0, 1, 0.24f);
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"loopMode", 1}, "Looper", juce::StringArray{"Stop","Record","Play","Overdub"}, 0));
        return layout;
    }

    juce::AudioProcessorValueTreeState state;
    std::atomic<float>* const loopMode = state.getRawParameterValue("loopMode");
    juce::AudioBuffer<float> loopAudio;
    int loopIndex = 0, loopLength = 0, previousLoopMode = -1;
    AmplifierEngine amp;
    struct Strip
    {
        Strip(juce::AudioProcessorValueTreeState& tree, int index)
        {
            const auto prefix = juce::String("strip") + juce::String(index);
            gain = tree.getRawParameterValue(prefix + "gain");
            balance = tree.getRawParameterValue(prefix + "pan");
            mute = tree.getRawParameterValue(prefix + "mute");
            solo = tree.getRawParameterValue(prefix + "solo");
            invert = tree.getRawParameterValue(prefix + "invert");
        }
        std::atomic<float> *gain, *balance, *mute, *solo, *invert;
        juce::AudioBuffer<float> buffer;
        CabinetSimulator mic;
        CabinetArray array;
        void prepare(double rate, int size)
        {
            buffer.setSize(2, size);
            mic.prepare(rate, size);
            array.prepare(rate);
        }
    };
    std::array<Strip, 5> mixer {{{state, 0}, {state, 1}, {state, 2}, {state, 3}, {state, 4}}};
    juce::AudioBuffer<float> dry;
    std::atomic<float>* const mixActive = state.getRawParameterValue("mixActive");

    void mixChannels(CabinetSimulator& mainMic, int drivers, float* left, float* right, int count)
    {
        const bool manual = mixActive->load() > 0.5f;
        const bool soloing = std::any_of(mixer.begin(), mixer.end(), [](const Strip& strip)
        {
            return strip.solo->load() > 0.5f;
        });
        for (auto& strip : mixer)
        {
            strip.buffer.copyFrom(0, 0, left, count);
            strip.buffer.copyFrom(1, 0, right, count);
        }
        juce::FloatVectorOperations::clear(left, count);
        juce::FloatVectorOperations::clear(right, count);
        const int activeSpk = juce::jlimit(0, juce::jmax(0, drivers - 1),
                                           juce::roundToInt(speakerSlot->load()));
        for (size_t i = 0; i < mixer.size(); ++i)
        {
            auto& strip = mixer[i];
            if (!manual && !soloing && i == 1 && drivers == 1)
                continue;
            if (strip.gain->load() <= 0.0001f)
                continue;
            if (strip.mute->load() > 0.5f || (soloing && strip.solo->load() < 0.5f))
                continue;
            if (i == 4)
            {
                for (int ch = 0; ch < 2; ++ch)
                    strip.buffer.copyFrom(ch, 0, dry, ch, 0, count);
            }
            else
            {
                auto& mic = i == 0 ? mainMic : strip.mic;
                if (i != 0)
                {
                    mic.setMicModel(static_cast<MicModel>(i));
                    mic.setMicDistance(i == 1 ? secondDistance->load() : 0.85f);
                    mic.setMicAxis(i == 1 ? secondAxis->load() : 0.25f);
                    mic.setLevel(level->load());
                    mic.setRoomMix(i == 1 ? 0.0f : 0.88f);
                }
                if (i < 2 && drivers > 1)
                    strip.array.process(strip.buffer.getWritePointer(0), strip.buffer.getWritePointer(1),
                                        count, drivers, i == 1, i == 0 ? distance->load() : secondDistance->load());
                const int spkIdx = (i == 0) ? activeSpk : (i == 1 && drivers > 1 ? (activeSpk + 1) % drivers : 0);
                const int spkModel = juce::jlimit(0, 5, juce::roundToInt(speakerModels[static_cast<size_t>(spkIdx)]->load()));
                speakerVoices[i].process(spkModel, strip.buffer.getWritePointer(0), strip.buffer.getWritePointer(1), count);
                mic.processMicrophone(strip.buffer.getWritePointer(0), strip.buffer.getWritePointer(1), count);
            }
            const float scale = strip.gain->load() * (strip.invert->load() > 0.5f ? -1.0f : 1.0f);
            const float position = strip.balance->load();
            juce::FloatVectorOperations::addWithMultiply(left, strip.buffer.getReadPointer(0), scale * (1.0f - juce::jmax(0.0f, position)), count);
            juce::FloatVectorOperations::addWithMultiply(right, strip.buffer.getReadPointer(1), scale * (1.0f + juce::jmin(0.0f, position)), count);
        }
    }

    struct SpeakerVoice
    {
        double sampleRate = 48000.0;
        int lastModel = -1;
        std::array<dsp::Biquad, 2> lowBody;
        std::array<dsp::Biquad, 2> midPeak;
        std::array<dsp::Biquad, 2> highRoll;

        void prepare(double rate)
        {
            sampleRate = rate > 0.0 ? rate : 48000.0;
            lastModel = -1;
            for (int c = 0; c < 2; ++c)
            {
                lowBody[c].reset();
                midPeak[c].reset();
                highRoll[c].reset();
            }
        }

        void process(int modelIdx, float* left, float* right, int count)
        {
            if (modelIdx != lastModel)
            {
                lastModel = modelIdx;
                float lowF = 140.0f, lowDb = 0.0f, midF = 1800.0f, midDb = 0.0f, hiF = 4800.0f;
                switch (modelIdx)
                {
                    case 0: lowF = 135.0f; lowDb = 1.5f;  midF = 2400.0f; midDb = 3.2f;  hiF = 4900.0f; break; // Brit V30
                    case 1: lowF = 155.0f; lowDb = 2.0f;  midF = 1400.0f; midDb = 1.8f;  hiF = 4200.0f; break; // Green 25
                    case 2: lowF = 125.0f; lowDb = 2.5f;  midF = 1150.0f; midDb = 1.2f;  hiF = 4500.0f; break; // Cream 65
                    case 3: lowF = 160.0f; lowDb = -1.0f; midF = 2800.0f; midDb = 3.6f;  hiF = 5600.0f; break; // Alnico Blue
                    case 4: lowF = 115.0f; lowDb = 0.8f;  midF = 950.0f;  midDb = -1.5f; hiF = 5800.0f; break; // US Jensen
                    default:lowF = 105.0f; lowDb = 3.0f;  midF = 3100.0f; midDb = 2.4f;  hiF = 5400.0f; break; // Modern 75
                }
                for (int c = 0; c < 2; ++c)
                {
                    lowBody[c].setPeaking(sampleRate, lowF, 1.1f, lowDb);
                    midPeak[c].setPeaking(sampleRate, midF, 1.4f, midDb);
                    highRoll[c].setLowPass(sampleRate, hiF, 0.78f);
                }
            }
            for (int i = 0; i < count; ++i)
            {
                left[i] = highRoll[0].process(midPeak[0].process(lowBody[0].process(left[i])));
                right[i] = highRoll[1].process(midPeak[1].process(lowBody[1].process(right[i])));
            }
        }
    };
    std::array<SpeakerVoice, 5> speakerVoices;
    std::atomic<float>* const speakerSlot = state.getRawParameterValue("speaker");
    std::array<std::atomic<float>*, 4> speakerModels {{
        state.getRawParameterValue("speaker0"),
        state.getRawParameterValue("speaker1"),
        state.getRawParameterValue("speaker2"),
        state.getRawParameterValue("speaker3")
    }};

    std::array<CabinetSimulator, 10> cabinets;
    std::atomic<float>* const cabIndex = state.getRawParameterValue("cabModel");
    std::atomic<float>* const microphone = state.getRawParameterValue("microphone");
    std::atomic<float>* const secondAxis = state.getRawParameterValue("secondAxis");
    std::atomic<float>* const secondDistance = state.getRawParameterValue("secondDistance");
    std::atomic<float>* const axis = state.getRawParameterValue("axis");
    std::atomic<float>* const distance = state.getRawParameterValue("distance");
    std::atomic<float>* const room = state.getRawParameterValue("room");
    std::atomic<float>* const level = state.getRawParameterValue("cabLevel");
    std::atomic<float>* const pan = state.getRawParameterValue("cabPan");
    ParallelRig parallelRig;
    NamStage namStage;
    juce::dsp::Oversampling<float> oversampling {
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true
    };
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
    std::array<std::atomic<float>, 2> peaks {{0.0f, 0.0f}};
    WahExpression expression;
    std::atomic<bool> restoreWah {false};
    std::atomic<float> liveWah {0.5f};
    juce::SmoothedValue<float> wahPosition;
    juce::SmoothedValue<float> wahMix;
    int capacity = 1;
};
} // namespace mcamp

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new mcamp::PluginProcessor();
}
