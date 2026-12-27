#pragma once

#include "Effects/EffectBase.h"
#include "GearArt.h"
#include <juce_graphics/juce_graphics.h>

namespace mcamp
{
inline juce::Image getPedalArt(EffectType type)
{
    const auto index = juce::jlimit(0, static_cast<int>(EffectType::TapeEcho), static_cast<int>(type));
    const auto name = "pedal_" + juce::String(index).paddedLeft('0', 2) + "_png";
    int size = 0;
    const auto* data = GearArt::getNamedResource(name.toRawUTF8(), size);
    return data != nullptr ? juce::ImageCache::getFromMemory(data, size) : juce::Image{};
}
}
