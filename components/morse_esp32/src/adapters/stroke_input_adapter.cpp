#include "morse_esp32/adapters/stroke_input_adapter.hpp"

#include <array>
#include <cstdint>

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "morse_application/utils/classify.hpp"

namespace concretion::detail {

    namespace {

        // Debounce approach: rather than filtering GPIO interrupts by elapsed time
        // since the last accepted edge (the old, "very off" scheme: a fast bounce
        // train could still slip through, and a genuine fast dot could still get
        // swallowed), a periodic poll samples every button's raw level and only
        // accepts a level change once it has been stable for kDebounceUs. This is
        // the same idea as an "integrator" debounce and is a standard, more robust
        // alternative to edge-rate-limiting. It also sidesteps ISR-context
        // statefulness entirely (the AJA paper's guidance against stateful ISR
        // adapters): the poll callback runs in the esp_timer task, not in ISR
        // context, so it can use ordinary (non-ISR) FreeRTOS calls throughout.
        constexpr std::uint32_t kPollIntervalUs = 2'000;
        constexpr std::uint32_t kDebounceUs = 10'000;

        enum class ButtonIndex : std::size_t { Key = 0, Backspace = 1, WordSpace = 2 };
        constexpr std::size_t kButtonCount = 3;

        struct ButtonState {
            gpio_num_t pin = GPIO_NUM_NC;
            int stable_level = 1;  // idle = pulled up = high; a press reads low.
            int candidate_level = 1;
            std::int64_t candidate_since_us = 0;
        };

        std::array<ButtonState, kButtonCount> g_buttons{};
        gpio_num_t g_led_pin = GPIO_NUM_NC;
        QueueHandle_t g_queue = nullptr;
        esp_timer_handle_t g_poll_timer = nullptr;
        std::int64_t g_key_press_us = 0;

        void set_led(bool on) {
            gpio_set_level(g_led_pin, on ? 1 : 0);
        }

        void push_stroke(ports::Stroke stroke) {
            xQueueSend(g_queue, &stroke, 0);
        }

        void handle_confirmed_press(ButtonIndex idx) {
            switch (idx) {
            case ButtonIndex::Key:
                g_key_press_us = esp_timer_get_time();
                set_led(true);
                break;
            case ButtonIndex::Backspace:
                push_stroke(ports::Stroke::Backspace);
                break;
            case ButtonIndex::WordSpace:
                push_stroke(ports::Stroke::WordSpace);
                break;
            }
        }

        void handle_confirmed_release(ButtonIndex idx) {
            if (idx != ButtonIndex::Key) return; // only the key button's release matters
            set_led(false);
            const std::int64_t duration_us = esp_timer_get_time() - g_key_press_us;
            const auto duration_ms = static_cast<std::uint32_t>(duration_us / 1000);
            push_stroke(utils::is_dash(duration_ms) ? ports::Stroke::Dash : ports::Stroke::Dot);
        }

        void poll_tick(void*) {
            const std::int64_t now = esp_timer_get_time();
            for (std::size_t i = 0; i < g_buttons.size(); ++i) {
                ButtonState& button = g_buttons[i];
                const int level = gpio_get_level(button.pin);

                if (level == button.stable_level) {
                    button.candidate_level = level;
                    continue;
                }
                if (level != button.candidate_level) {
                    button.candidate_level = level;
                    button.candidate_since_us = now;
                    continue;
                }
                if (now - button.candidate_since_us < static_cast<std::int64_t>(kDebounceUs)) {
                    continue;
                }

                button.stable_level = level;
                const auto idx = static_cast<ButtonIndex>(i);
                if (level == 0) {
                    handle_confirmed_press(idx);
                }
                else {
                    handle_confirmed_release(idx);
                }
            }
        }

    } // namespace

    void init_stroke_input(gpio_num_t key_pin, gpio_num_t backspace_pin,
        gpio_num_t wordspace_pin, gpio_num_t led_pin) {
        g_buttons[static_cast<std::size_t>(ButtonIndex::Key)] = ButtonState{ key_pin, 1, 1, 0 };
        g_buttons[static_cast<std::size_t>(ButtonIndex::Backspace)] = ButtonState{ backspace_pin, 1, 1, 0 };
        g_buttons[static_cast<std::size_t>(ButtonIndex::WordSpace)] = ButtonState{ wordspace_pin, 1, 1, 0 };
        g_led_pin = led_pin;

        gpio_config_t button_cfg{};
        button_cfg.pin_bit_mask = (1ULL << key_pin) | (1ULL << backspace_pin) | (1ULL << wordspace_pin);
        button_cfg.mode = GPIO_MODE_INPUT;
        button_cfg.pull_up_en = GPIO_PULLUP_ENABLE;
        button_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
        button_cfg.intr_type = GPIO_INTR_DISABLE; // polled, no GPIO interrupts needed
        ESP_ERROR_CHECK(gpio_config(&button_cfg));

        gpio_config_t led_cfg{};
        led_cfg.pin_bit_mask = (1ULL << led_pin);
        led_cfg.mode = GPIO_MODE_OUTPUT;
        led_cfg.intr_type = GPIO_INTR_DISABLE;
        ESP_ERROR_CHECK(gpio_config(&led_cfg));

        g_queue = xQueueCreate(8, sizeof(ports::Stroke));
        ESP_ERROR_CHECK(g_queue != nullptr ? ESP_OK : ESP_ERR_NO_MEM);

        const esp_timer_create_args_t poll_args = {
            .callback = &poll_tick,
            .arg = nullptr,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "stroke_poll",
            .skip_unhandled_events = true,
        };
        ESP_ERROR_CHECK(esp_timer_create(&poll_args, &g_poll_timer));
        ESP_ERROR_CHECK(esp_timer_start_periodic(g_poll_timer, kPollIntervalUs));
    }

    std::optional<ports::Stroke> receive_stroke(std::uint32_t max_wait_ms) {
        const TickType_t ticks = (max_wait_ms == ports::kNoTimeout) ? portMAX_DELAY : pdMS_TO_TICKS(max_wait_ms);
        ports::Stroke stroke;
        if (xQueueReceive(g_queue, &stroke, ticks) == pdTRUE) {
            return stroke;
        }
        return std::nullopt;
    }

} // namespace concretion::detail
