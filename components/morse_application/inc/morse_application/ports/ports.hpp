#pragma once

#include <concepts>
#include <cstdint>
#include <optional>

namespace ports {

    enum class Stroke : std::uint8_t { Dot, Dash, Backspace, WordSpace };

    // Sentinel for receive_stroke's max_wait_ms meaning "block indefinitely".
    // Kept as a plain application-language constant; concretion translates it
    // to whatever its underlying blocking primitive uses (e.g. portMAX_DELAY).
    inline constexpr std::uint32_t kNoTimeout = 0;

    // Driven port: a full 32-cell rewrite (padding/clearing any cells beyond
    // the given string's length). Used for every render, not just
    // backspace/scrolling/one-shot writes like the startup message, since
    // routines::render() always redraws the complete display.
    template <typename T>
    concept DisplayPort = requires(T & display, const char* s) {
        { display.display_string(s) } -> std::same_as<void>;
    };

    // Driven port, blocking: the Job calls receive_stroke() to wait for the
    // next classified stroke, analogous to a blocking queue receive. Returns
    // std::nullopt if max_wait_ms elapses with nothing available: this is
    // the only way a caller learns "nothing happened in time", since reusing
    // one of the 4 Stroke values for that would be ambiguous with a genuine
    // button press carrying the same value. All raw GPIO edges, debounce, and
    // key-press-duration (dot vs dash) classification happen below this port,
    // entirely inside concretion.
    template <typename T>
    concept StrokeInputPort = requires(std::uint32_t max_wait_ms) {
        { T::receive_stroke(max_wait_ms) } -> std::same_as<std::optional<Stroke>>;
    };

    // Driven port, blocking, stateless: waits for max_wait_ms before
    // returning. Used by the cursor-blink and render Jobs for their
    // periodic tick, in place of an application-visible timer object.
    template <typename T>
    concept WaitPort = requires(std::uint32_t max_wait_ms) {
        { T::wait_ms(max_wait_ms) } -> std::same_as<void>;
    };

    // Driven port, blocking: guards the display buffer shared by the
    // processing, cursor-blink, and render Jobs. Deliberately a plain
    // lock()/unlock() pair (mirroring receive_stroke()'s plain-call style)
    // rather than an RAII type at the port boundary; utils::LockGuard wraps
    // it with RAII on the application side (see
    // morse_application/utils/lock_guard.hpp).
    template <typename T>
    concept MutexPort = requires(T & mutex) {
        { mutex.lock() } -> std::same_as<void>;
        { mutex.unlock() } -> std::same_as<void>;
    };

    // Abstract-Factory port (CTP): names, in one type, every concrete
    // adapter role composition wires together for a given build, each
    // checked against its own port concept above. Jobs take a single
    // AdapterFactory-constrained template parameter instead of one
    // parameter per dependency, then pull out only the typedef(s) they
    // use via `typename Factory::x_type`.
    //
    // Deliberately bundles all four roles into one concept even though a
    // given Job only ever uses a subset of them (e.g. CursorBlinkJob
    // never touches display_type): a didactic trade-off favoring one
    // uniform Factory parameter per Job and a single factory struct in
    // composition over more precise, per-Job factory concepts.
    template <typename F>
    concept AdapterFactory =
        requires {
            typename F::display_type;
            typename F::stroke_input_type;
            typename F::wait_type;
            typename F::mutex_type;
        } &&
        DisplayPort<typename F::display_type> &&
        StrokeInputPort<typename F::stroke_input_type> &&
        WaitPort<typename F::wait_type> &&
        MutexPort<typename F::mutex_type>;

} // namespace ports
