#include "morse_esp32/adapters/wait_adapter.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace concretion {

    void WaitAdapter::wait_ms(std::uint32_t ms) {
        vTaskDelay(pdMS_TO_TICKS(ms));
    }

} // namespace concretion
