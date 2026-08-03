#include <cstdint>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "morse_domain/display_buffer.hpp"
#include "morse_esp32/adapter_factory.hpp"
#include "morse_esp32/adapters/display_adapter.hpp"
#include "morse_esp32/adapters/stroke_input_adapter.hpp"
#include "morse_application/jobs/jobs.hpp"

namespace {

constexpr gpio_num_t kKeyPin = GPIO_NUM_1;
constexpr gpio_num_t kBackspacePin = GPIO_NUM_2;
constexpr gpio_num_t kWordSpacePin = GPIO_NUM_21;
constexpr gpio_num_t kLedPin = GPIO_NUM_16;
constexpr gpio_num_t kSdaPin = GPIO_NUM_22;
constexpr gpio_num_t kSclPin = GPIO_NUM_23;
constexpr std::uint16_t kLcdI2cAddress = 0x27;
constexpr std::uint32_t kJobTaskStackBytes = 4096;
constexpr UBaseType_t kJobTaskPriority = 5;

constexpr concretion::StrokeInputConfig kStrokeInputConfig{
    .key_pin = kKeyPin,
    .backspace_pin = kBackspacePin,
    .wordspace_pin = kWordSpacePin,
    .led_pin = kLedPin,
};

// The factory type (picked once here) names every adapter role for this
// build; threaded through all three Jobs via a single template parameter
// each. Definition lives in morse_esp32 (concretion), since it's a fixed
// mapping of roles to ESP32 adapter types, not a composition decision:
// only the pin config below is composition's to choose.
using Factory = concretion::Esp32AdapterFactory<kStrokeInputConfig>;

using StrokeInput = Factory::stroke_input_type;
using Mutex = Factory::mutex_type;

using ProcessingJob = jobs::MorseProcessingJob<Factory>;
using CursorJob = jobs::CursorBlinkJob<Factory>;
using RenderJob = jobs::DisplayRenderJob<Factory>;

// xTaskCreate-compatible trampoline (FreeRTOS calling convention is a
// Composition/External-Dependencies concern, not a Job's). Shared by all
// three Job types below since they all expose the same run() signature.
// `param` must point to a Job instance that outlives the task (a
// function-local static below).
template <typename Job>
void job_task_entry(void* param) {
    static_cast<Job*>(param)->run();
}

} // namespace

extern "C" void app_main(void) {
    static const char* TAG = "morse";

    // GPIO config, debounce, LED, and the button queue are all owned by
    // the stroke-input adapter now; composition just starts it.
    StrokeInput::init();

    i2c_master_bus_config_t bus_cfg{};
    bus_cfg.i2c_port = -1;
    bus_cfg.sda_io_num = kSdaPin;
    bus_cfg.scl_io_num = kSclPin;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.flags.enable_internal_pullup = true;
    i2c_master_bus_handle_t bus_handle;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_handle));

    i2c_device_config_t dev_cfg{};
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = kLcdI2cAddress;
    dev_cfg.scl_speed_hz = 100'000;
    i2c_master_dev_handle_t lcd_dev;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg, &lcd_dev));

    static concretion::Hd44780Pcf8574DisplayAdapter display(lcd_dev);

    display.display_string("Morse Ready");
    vTaskDelay(pdMS_TO_TICKS(1500));
    display.display_string("");

    // Shared by all three Jobs below; the mutex guards every access to the
    // buffer once the Jobs start (nothing else touches it concurrently
    // before that point, so the startup writes above bypass it safely).
    static domain::MorseDisplayBuffer display_buffer;
    static Mutex mutex;

    static ProcessingJob processing_job(display_buffer, mutex);
    static CursorJob cursor_job(display_buffer, mutex);
    static RenderJob render_job(display, display_buffer, mutex);

    xTaskCreate(&job_task_entry<ProcessingJob>, "morse_processing", kJobTaskStackBytes, &processing_job, kJobTaskPriority, nullptr);
    xTaskCreate(&job_task_entry<CursorJob>, "morse_cursor", kJobTaskStackBytes, &cursor_job, kJobTaskPriority, nullptr);
    xTaskCreate(&job_task_entry<RenderJob>, "morse_render", kJobTaskStackBytes, &render_job, kJobTaskPriority, nullptr);

    ESP_LOGI(TAG, "morse jobs started");
}
