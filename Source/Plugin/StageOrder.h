#pragma once
#include <array>

namespace mcamp
{
// Index zero preserves earlier projects: wah, amp, cabinet.
inline constexpr std::array<std::array<int, 3>, 6> pluginStageOrders {{
    {1, 0, 2}, {0, 1, 2}, {0, 2, 1}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}
}};
}
