#pragma once

#include "morse_application/ports/ports.hpp"
#include "morse_esp32/adapters/display_adapter.hpp"
#include "morse_esp32/adapters/mutex_adapter.hpp"
#include "morse_esp32/adapters/stroke_input_adapter.hpp"
#include "morse_esp32/adapters/wait_adapter.hpp"

namespace concretion {

    // One factory type names every adapter role for an ESP32 build (CTP
    // Abstract Factory: a type, not an object). Templated on
    // StrokeInputConfig, the same "configured adapter" pattern (AJA paper
    // section IV-B3) GpioStrokeInputAdapter itself uses, since the pin
    // config has to be fixed at compile time; composition picks the pins
    // and instantiates this factory with them.
    template <StrokeInputConfig config>
    struct Esp32AdapterFactory {
        using display_type = Hd44780Pcf8574DisplayAdapter;
        using stroke_input_type = GpioStrokeInputAdapter<config>;
        using wait_type = WaitAdapter;
        using mutex_type = FreeRtosMutexAdapter;
    };
    static_assert(ports::AdapterFactory<Esp32AdapterFactory<detail::kAssertConfig>>);

} // namespace concretion
