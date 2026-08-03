#include "morse_application/utils/classify.hpp"

#include "morse_application/defs/timing.hpp"

namespace utils {

    bool is_dash(std::uint32_t press_duration_ms) {
        return press_duration_ms >= defs::kDashThresholdMs;
    }

} // namespace utils
