#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <memory>

namespace mcamp
{

/**
 * Clean-room, GPL-3.0 compatible Windows ASIO AudioIODeviceType bridge.
 * Discovers ASIO drivers (including ASIO4ALL v2) via HKLM\SOFTWARE\ASIO
 * and communicates directly with the driver's COM IASIO vtable on Windows x64.
 */
std::unique_ptr<juce::AudioIODeviceType> createWindowsAsioDeviceType();

} // namespace mcamp
