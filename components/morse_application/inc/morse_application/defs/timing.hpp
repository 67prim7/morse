#pragma once

#include <cstdint>

namespace defs {

    // Press-and-release duration at/above which a key-button press is
    // classified as a dash rather than a dot (external spec's Morse Input
    // Timing).
    inline constexpr std::uint32_t kDashThresholdMs = 300;

    // How long the key must stay unpressed after a key-button release
    // before the pending dot/dash sequence commits as a decoded character
    // (external spec's letter gap).
    inline constexpr std::uint32_t kLetterGapMs = 1000;

    // Total pause, measured from the same key-button release as
    // kLetterGapMs, after which (in addition to committing the letter)
    // a word space is also inserted (external spec's word gap).
    inline constexpr std::uint32_t kWordGapMs = 4000;

    // How long the blinking display cursor stays visible per cycle.
    inline constexpr std::uint32_t kCursorBlinkOnMs = 500;

    // How long the blinking display cursor stays hidden per cycle.
    inline constexpr std::uint32_t kCursorBlinkOffMs = 500;

    // Render loop tick rate, ~1/60s (rounded up so it never renders faster
    // than 60Hz).
    inline constexpr std::uint32_t kRenderIntervalMs = 17;

} // namespace defs
