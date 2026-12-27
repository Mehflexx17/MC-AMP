#pragma once
#include <functional>

namespace mcamp
{
// The standalone host owns the device manager and its settings window.
inline std::function<void()> openStudioDeviceSettings;
}
