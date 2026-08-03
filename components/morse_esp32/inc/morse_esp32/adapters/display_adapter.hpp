#pragma once

#include <cstdint>

#include "driver/i2c_master.h"

#include "morse_application/ports/ports.hpp"
#include "morse_domain/display_buffer.hpp"

namespace concretion {

    class Hd44780Pcf8574DisplayAdapter {
    public:
        explicit Hd44780Pcf8574DisplayAdapter(i2c_master_dev_handle_t dev);

        // Full rewrite: writes s (up to 32 chars) starting at cell 0, and
        // blanks every remaining cell. Used for every render, since
        // routines::render() always redraws the complete display.
        void display_string(const char* s);

    private:
        static constexpr std::uint8_t kCols = domain::MorseDisplayBuffer::kCols;

        void write_nibble(std::uint8_t nibble, bool rs);
        void write_byte(std::uint8_t value, bool rs);
        void write_command(std::uint8_t command);
        void write_data(std::uint8_t value);
        void set_ddram_address(std::uint8_t address);

        i2c_master_dev_handle_t dev_;
    };
    static_assert(ports::DisplayPort<Hd44780Pcf8574DisplayAdapter>);

} // namespace concretion
