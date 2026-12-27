#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace mcamp
{
class WahExpression
{
public:
    void reset(float value) noexcept { target = lastHost = value; }

    void beginBlock(float host, const juce::MidiBuffer& midi) noexcept
    {
        if (host != lastHost)
            reset(host);
        cursor = midi.cbegin();
        end = midi.cend();
    }

    float at(int sample) noexcept
    {
        while (cursor != end && (*cursor).samplePosition <= sample)
        {
            const auto event = *cursor;
            ++cursor;
            if (event.numBytes == 3 && (event.data[0] & 0xf0) == 0xb0 && event.data[1] == 11)
                target = (event.data[2] & 0x7f) / 127.0f;
        }
        return target;
    }

private:
    juce::MidiBufferIterator cursor, end;
    float lastHost = 0.5f, target = 0.5f;
};
}
