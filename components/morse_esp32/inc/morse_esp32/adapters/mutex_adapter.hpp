#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "morse_application/ports/ports.hpp"

namespace concretion {

    // Guards the display buffer shared by the processing, cursor-blink, and
    // render Jobs. Only one instance exists in this firmware (constructed
    // once by composition and passed by reference to all three Jobs), so
    // it's an ordinary stateful adapter rather than a static/configured one.
    class FreeRtosMutexAdapter {
    public:
        FreeRtosMutexAdapter();

        void lock();
        void unlock();

        FreeRtosMutexAdapter(const FreeRtosMutexAdapter&) = delete;
        FreeRtosMutexAdapter& operator=(const FreeRtosMutexAdapter&) = delete;

    private:
        SemaphoreHandle_t handle_;
    };
    static_assert(ports::MutexPort<FreeRtosMutexAdapter>);

} // namespace concretion
