#pragma once

#include "morse_application/ports/ports.hpp"
#include "morse_domain/display_buffer.hpp"

namespace routines {

    // Redraws the full 2-row display from display_buffer's current state.
    // MorseDisplayBuffer::get_display_string() always returns the complete,
    // fixed-size two-row picture (no scroll/dirty signal), so there is no
    // cheaper incremental update available anymore: every state change is
    // followed by a full display_string() rewrite.
    template <ports::DisplayPort Display>
    void render(Display& display, const domain::MorseDisplayBuffer& display_buffer) {
        const auto str = display_buffer.get_display_string();
        display.display_string(str.data());
    }

} // namespace routines
