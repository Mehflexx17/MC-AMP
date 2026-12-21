#include "MidiController.h"
#include "Audio/AudioEngine.h"
#include "Settings/AppSettings.h"
#include "Localization/LocalizationManager.h"

namespace mcamp
{

MidiController::MidiController(AudioEngine& audioEngineIn)
    : audioEngine(audioEngineIn)
{
}

MidiController::~MidiController()
{
    shutdown();
}

void MidiController::initialise()
{
    loadMappings();
    const auto savedId = AppSettings::getInstance().getMidiInputDeviceId();
    if (savedId.isNotEmpty())
        openDevice(savedId);
}

void MidiController::shutdown()
{
    saveMappings();
    closeDevice();
}

juce::Array<juce::MidiDeviceInfo> MidiController::getAvailableDevices() const
{
    return juce::MidiInput::getAvailableDevices();
}

bool MidiController::openDevice(const juce::String& deviceIdentifier)
{
    closeDevice();
    if (deviceIdentifier.isEmpty())
        return false;

    auto devices = juce::MidiInput::getAvailableDevices();
    for (const auto& d : devices)
    {
        if (d.identifier == deviceIdentifier)
        {
            midiInput = juce::MidiInput::openDevice(d.identifier, this);
            if (midiInput != nullptr)
            {
                currentDeviceId = d.identifier;
                currentDeviceName = d.name;
                midiInput->start();
                AppSettings::getInstance().setMidiInputDeviceId(currentDeviceId);
                sendChangeMessage();
                return true;
            }
        }
    }
    return false;
}

void MidiController::closeDevice()
{
    if (midiInput != nullptr)
    {
        midiInput->stop();
        midiInput.reset();
    }
    currentDeviceId.clear();
    currentDeviceName.clear();
    sendChangeMessage();
}

juce::String MidiController::getCurrentDeviceName() const
{
    return currentDeviceName;
}

juce::String MidiController::getCurrentDeviceId() const
{
    return currentDeviceId;
}

void MidiController::startLearn(MidiTargetType target)
{
    learnTarget = target;
    learning.store(true, std::memory_order_release);
    sendChangeMessage();
}

void MidiController::cancelLearn()
{
    learning.store(false, std::memory_order_release);
    sendChangeMessage();
}

void MidiController::addOrUpdateMapping(const MidiCcMapping& mapping)
{
    const juce::ScopedLock sl(mappingLock);
    for (auto& m : mappings)
    {
        if (m.ccNumber == mapping.ccNumber && m.channel == mapping.channel)
        {
            m.target = mapping.target;
            saveMappings();
            sendChangeMessage();
            return;
        }
    }
    mappings.push_back(mapping);
    saveMappings();
    sendChangeMessage();
}

void MidiController::removeMapping(int index)
{
    const juce::ScopedLock sl(mappingLock);
    if (index >= 0 && index < static_cast<int>(mappings.size()))
    {
        mappings.erase(mappings.begin() + index);
        saveMappings();
        sendChangeMessage();
    }
}

void MidiController::clearMappings()
{
    const juce::ScopedLock sl(mappingLock);
    mappings.clear();
    saveMappings();
    sendChangeMessage();
}

std::vector<MidiCcMapping> MidiController::getMappings() const
{
    const juce::ScopedLock sl(mappingLock);
    return mappings;
}

juce::File MidiController::getMappingsFile() const
{
    if (customMappingsFile != juce::File())
        return customMappingsFile;
    return AppSettings::getInstance().getAppDataDirectory().getChildFile("midi_mappings.json");
}

void MidiController::setMappingsFileForTesting(const juce::File& file)
{
    customMappingsFile = file;
}

void MidiController::saveMappings() const
{
    const juce::ScopedLock sl(mappingLock);
    juce::Array<juce::var> arr;
    for (const auto& m : mappings)
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("cc", m.ccNumber);
        obj->setProperty("channel", m.channel);
        obj->setProperty("target", static_cast<int>(m.target));
        arr.add(juce::var(obj));
    }

    auto* root = new juce::DynamicObject();
    root->setProperty("version", 1);
    root->setProperty("mappings", arr);

    auto f = getMappingsFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(juce::JSON::toString(juce::var(root), false));
}

void MidiController::loadMappings()
{
    auto f = getMappingsFile();
    if (!f.existsAsFile())
        return;

    auto parsed = juce::JSON::parse(f);
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return;

    const juce::ScopedLock sl(mappingLock);
    mappings.clear();
    if (auto* arr = root->getProperty("mappings").getArray())
    {
        for (const auto& item : *arr)
        {
            if (auto* obj = item.getDynamicObject())
            {
                MidiCcMapping m;
                m.ccNumber = juce::jlimit(0, 127, static_cast<int>(obj->getProperty("cc")));
                m.channel = juce::jlimit(0, 16, static_cast<int>(obj->getProperty("channel")));
                m.target = static_cast<MidiTargetType>(
                    juce::jlimit(0, static_cast<int>(MidiTargetType::CabBypass),
                                 static_cast<int>(obj->getProperty("target"))));
                mappings.push_back(m);
            }
        }
    }
}

bool MidiController::wasRecentlyActive() const noexcept
{
    const auto now = juce::Time::currentTimeMillis();
    return (now - lastActivityMs.load(std::memory_order_relaxed)) < 350;
}

juce::String MidiController::getLastMessageSummary() const
{
    const juce::ScopedLock sl(summaryLock);
    return lastSummary;
}

void MidiController::applyTargetValue(MidiTargetType target, float norm01)
{
    const float v = juce::jlimit(0.0f, 1.0f, norm01);
    auto& amp = audioEngine.getAmplifier();
    auto& cab = audioEngine.getCabinet();

    switch (target)
    {
        case MidiTargetType::MasterVolume: audioEngine.setMasterVolume(v); break;
        case MidiTargetType::InputGain:    audioEngine.setInputGainDb(-24.0f + v * 48.0f); break;
        case MidiTargetType::OutputGain:   audioEngine.setOutputGainDb(-24.0f + v * 48.0f); break;
        case MidiTargetType::AmpGain:      amp.setGain(v * 10.0f); break;
        case MidiTargetType::AmpBass:      amp.setBass(v * 10.0f); break;
        case MidiTargetType::AmpMiddle:    amp.setMiddle(v * 10.0f); break;
        case MidiTargetType::AmpTreble:    amp.setTreble(v * 10.0f); break;
        case MidiTargetType::AmpPresence:  amp.setPresence(v * 10.0f); break;
        case MidiTargetType::AmpMaster:    amp.setMaster(v * 10.0f); break;
        case MidiTargetType::AmpBypass:    amp.setBypassed(v >= 0.5f); break;
        case MidiTargetType::CabLevel:     cab.setLevel(v * 1.5f); break;
        case MidiTargetType::CabBypass:    cab.setBypassed(v >= 0.5f); break;
    }
}

void MidiController::handleIncomingMidiMessage(juce::MidiInput* /*source*/, const juce::MidiMessage& message)
{
    lastActivityMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);

    if (message.isController())
    {
        const int cc = message.getControllerNumber();
        const int val = message.getControllerValue();
        const int ch = message.getChannel();

        {
            const juce::ScopedLock sl(summaryLock);
            lastSummary = "Ch " + juce::String(ch) + " | CC #" + juce::String(cc) + " = " + juce::String(val);
        }

        if (learning.exchange(false, std::memory_order_acq_rel))
        {
            addOrUpdateMapping({ cc, 0, learnTarget });
            return;
        }

        const juce::ScopedLock sl(mappingLock);
        const float norm = static_cast<float>(val) / 127.0f;
        for (const auto& m : mappings)
        {
            if (m.ccNumber == cc && (m.channel == 0 || m.channel == ch))
                applyTargetValue(m.target, norm);
        }
    }
    else if (message.isProgramChange())
    {
        const int prog = message.getProgramChangeNumber();
        {
            const juce::ScopedLock sl(summaryLock);
            lastSummary = "Ch " + juce::String(message.getChannel()) + " | PC #" + juce::String(prog);
        }
        if (onProgramChange)
        {
            auto cb = onProgramChange;
            juce::MessageManager::callAsync([cb, prog] { cb(prog); });
        }
    }
}

juce::String MidiController::getTargetDisplayName(MidiTargetType target)
{
    switch (target)
    {
        case MidiTargetType::MasterVolume: return tr("home.master_volume");
        case MidiTargetType::InputGain:    return tr("home.input_gain");
        case MidiTargetType::OutputGain:   return tr("home.output_gain");
        case MidiTargetType::AmpGain:      return tr("amp.gain");
        case MidiTargetType::AmpBass:      return tr("amp.bass");
        case MidiTargetType::AmpMiddle:    return tr("amp.middle");
        case MidiTargetType::AmpTreble:    return tr("amp.treble");
        case MidiTargetType::AmpPresence:  return tr("amp.presence");
        case MidiTargetType::AmpMaster:    return tr("amp.master");
        case MidiTargetType::AmpBypass:    return tr("nav.amplifier") + " " + tr("common.bypass");
        case MidiTargetType::CabLevel:     return tr("cab.level");
        case MidiTargetType::CabBypass:    return tr("cab.title") + " " + tr("common.bypass");
        default:                           return "";
    }
}

} // namespace mcamp
