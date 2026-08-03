#pragma once

#include <cstdint>
#include <optional>

#include "driver/gpio.h"

#include "morse_application/ports/ports.hpp"

namespace concretion {

// Configured-adapter pattern (AJA paper section IV-B3): pins are compile-time
// configuration, passed as a non-type template parameter.
struct StrokeInputConfig {
    gpio_num_t key_pin;
    gpio_num_t backspace_pin;
    gpio_num_t wordspace_pin;
    gpio_num_t led_pin;
};

namespace detail {
// Non-template indirection: GPIO/queue/timer setup, the periodic debounce
// poll, key-press duration timing, and direct LED control are internal to
// this adapter and never need to appear in a header instantiated per
// StrokeInputConfig. Defined in
// stroke_input_adapter.cpp. Only one stroke-input adapter exists in this
// firmware, so state lives as plain static storage here rather than behind
// a genuine multi-instance object.
void init_stroke_input(gpio_num_t key_pin, gpio_num_t backspace_pin,
                        gpio_num_t wordspace_pin, gpio_num_t led_pin);
std::optional<ports::Stroke> receive_stroke(std::uint32_t max_wait_ms);
} // namespace detail

template <StrokeInputConfig config>
class GpioStrokeInputAdapter {
public:
    static void init() {
        detail::init_stroke_input(config.key_pin, config.backspace_pin,
                                   config.wordspace_pin, config.led_pin);
    }

    static std::optional<ports::Stroke> receive_stroke(std::uint32_t max_wait_ms) {
        return detail::receive_stroke(max_wait_ms);
    }
};

namespace detail {
inline constexpr StrokeInputConfig kAssertConfig{GPIO_NUM_0, GPIO_NUM_1, GPIO_NUM_2, GPIO_NUM_3};
}
static_assert(ports::StrokeInputPort<GpioStrokeInputAdapter<detail::kAssertConfig>>);

} // namespace concretion
