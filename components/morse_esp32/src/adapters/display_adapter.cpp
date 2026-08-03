#include "morse_esp32/adapters/display_adapter.hpp"

#include "esp_log.h"
#include "esp_rom_sys.h"

namespace concretion {

namespace {
constexpr const char* kTag = "display_adapter";

// PCF8574 "LCM1602" backpack bit map: bit0=RS, bit1=RW(tied low), bit2=E,
// bit3=Backlight, bits4-7=D4-D7. This is the de facto convention used by
// the near-universal commodity PCF8574 HD44780 I2C backpacks.
constexpr std::uint8_t kRsBit = 0x01;
constexpr std::uint8_t kEnableBit = 0x04;
constexpr std::uint8_t kBacklightBit = 0x08;

// HD44780 timing (datasheet minimums, with margin): enable pulse width
// >=450ns, instruction execution time >=37us, clear/return-home >=1.52ms.
constexpr std::uint32_t kEnablePulseUs = 10;
constexpr std::uint32_t kShortDelayUs = 100;
constexpr std::uint32_t kLongDelayUs = 3'000;
} // namespace

Hd44780Pcf8574DisplayAdapter::Hd44780Pcf8574DisplayAdapter(i2c_master_dev_handle_t dev)
    : dev_(dev) {
    // Standard HD44780 4-bit-mode bring-up sequence: reset-by-instruction
    // (three 0x03 nibbles, 5ms apart) then switch to 4-bit mode with 0x02.
    esp_rom_delay_us(50'000);
    write_nibble(0x03, false);
    esp_rom_delay_us(5'000);
    write_nibble(0x03, false);
    esp_rom_delay_us(5'000);
    write_nibble(0x03, false);
    esp_rom_delay_us(5'000);
    write_nibble(0x02, false);
    esp_rom_delay_us(kShortDelayUs);

    write_command(0x28); // 4-bit interface, 2 lines, 5x8 dots
    write_command(0x08); // display off
    write_command(0x01); // clear display
    esp_rom_delay_us(kLongDelayUs);
    write_command(0x06); // entry mode: increment, no shift
    write_command(0x0C); // display on, cursor off, blink off
}

void Hd44780Pcf8574DisplayAdapter::write_nibble(std::uint8_t nibble, bool rs) {
    const auto base = static_cast<std::uint8_t>((nibble << 4) | (rs ? kRsBit : 0) | kBacklightBit);
    const std::uint8_t en_high = static_cast<std::uint8_t>(base | kEnableBit);
    // Two separate transactions (not one 2-byte transmit) so the enable
    // pulse has an explicit, guaranteed gap instead of relying on whatever
    // incidental delay the I2C driver happens to leave between bytes.
    esp_err_t err = i2c_master_transmit(dev_, &en_high, 1, -1);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "i2c write failed: %s", esp_err_to_name(err));
    }
    esp_rom_delay_us(kEnablePulseUs);
    err = i2c_master_transmit(dev_, &base, 1, -1);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "i2c write failed: %s", esp_err_to_name(err));
    }
}

void Hd44780Pcf8574DisplayAdapter::write_byte(std::uint8_t value, bool rs) {
    write_nibble(static_cast<std::uint8_t>(value >> 4), rs);
    write_nibble(static_cast<std::uint8_t>(value & 0x0F), rs);
    esp_rom_delay_us(kShortDelayUs); // HD44780 instruction execution time (>=37us)
}

void Hd44780Pcf8574DisplayAdapter::write_command(std::uint8_t command) {
    write_byte(command, false);
}

void Hd44780Pcf8574DisplayAdapter::write_data(std::uint8_t value) {
    write_byte(value, true);
}

void Hd44780Pcf8574DisplayAdapter::set_ddram_address(std::uint8_t address) {
    write_command(static_cast<std::uint8_t>(0x80 | address));
}

void Hd44780Pcf8574DisplayAdapter::display_string(const char* s) {
    set_ddram_address(0x00);
    std::size_t i = 0;
    for (; i < kCols && s[i] != '\0'; ++i) {
        write_data(static_cast<std::uint8_t>(s[i]));
    }
    for (std::size_t pad = i; pad < kCols; ++pad) {
        write_data(' ');
    }

    set_ddram_address(0x40); // HD44780 line-2 DDRAM base is not contiguous with line 1
    for (; i < 2 * kCols && s[i] != '\0'; ++i) {
        write_data(static_cast<std::uint8_t>(s[i]));
    }
    for (std::size_t pad = i; pad < 2 * kCols; ++pad) {
        write_data(' ');
    }
}

} // namespace concretion
