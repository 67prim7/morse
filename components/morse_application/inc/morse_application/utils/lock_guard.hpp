#pragma once

#include "morse_application/ports/ports.hpp"

namespace utils {

    // RAII wrapper built on top of ports::MutexPort's plain lock()/unlock()
    // pair. Jobs use this on the application side instead of calling
    // lock()/unlock() directly, so a critical section can't be left locked
    // by a missed unlock call. Not a Routine (it's a type, not a plain
    // function), hence its home under utils/ rather than routines/.
    template <ports::MutexPort Mutex>
    class LockGuard {
    public:
        explicit LockGuard(Mutex& mutex) : mutex_(mutex) { mutex_.lock(); }
        ~LockGuard() { mutex_.unlock(); }

        LockGuard(const LockGuard&) = delete;
        LockGuard& operator=(const LockGuard&) = delete;

    private:
        Mutex& mutex_;
    };

} // namespace utils
