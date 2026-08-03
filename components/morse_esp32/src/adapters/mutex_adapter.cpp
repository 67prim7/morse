#include "morse_esp32/adapters/mutex_adapter.hpp"

#include "esp_err.h"

namespace concretion {

    FreeRtosMutexAdapter::FreeRtosMutexAdapter() {
        handle_ = xSemaphoreCreateMutex();
        ESP_ERROR_CHECK(handle_ != nullptr ? ESP_OK : ESP_ERR_NO_MEM);
    }

    void FreeRtosMutexAdapter::lock() {
        xSemaphoreTake(handle_, portMAX_DELAY);
    }

    void FreeRtosMutexAdapter::unlock() {
        xSemaphoreGive(handle_);
    }

} // namespace concretion
