#pragma once

#include <cstdint>

#include "morse_application/ports/ports.hpp"

namespace concretion {

    // Stateless driven port: a blocking delay, used by the cursor-blink and
    // render Jobs for their periodic tick.
    class WaitAdapter {
    public:
        static void wait_ms(std::uint32_t ms);
    };
    static_assert(ports::WaitPort<WaitAdapter>);

} // namespace concretion
