#pragma once

#include <cstdint>

namespace utils {

    // Pure timing classification against defs::kDashThresholdMs
    // (press_duration_ms is the key button's press-to-release duration).
    // Not a Routine: it's only ever called by the concretion stroke-input
    // adapter, never by a Job.
    bool is_dash(std::uint32_t press_duration_ms);

} // namespace utils
