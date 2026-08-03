#pragma once

#include <optional>

#include "morse_application/defs/timing.hpp"
#include "morse_application/ports/ports.hpp"
#include "morse_application/routines/render.hpp"
#include "morse_application/utils/lock_guard.hpp"
#include "morse_domain/display_buffer.hpp"
#include "morse_domain/symbol_sequence.hpp"

namespace jobs {

    // The stroke-decoding pipeline: waits for the next stroke, applying the
    // letter-gap/word-gap timing rules from the external spec entirely via
    // receive_stroke()'s blocking timeout, and mutates the shared display
    // buffer accordingly. Does not render: that's DisplayRenderJob's
    // sole responsibility now that a separate cursor-blink Job also writes
    // to the same buffer.
    //
    // - No pending sequence: block indefinitely for the next stroke.
    // - Pending sequence: wait up to kLetterGapMs. A timeout there means the
    //   letter gap elapsed with nothing pressed, so the pending sequence is
    //   committed to a decoded character (no space yet), then a second wait
    //   of the remaining word-gap budget starts. If that also times out, a
    //   word space is inserted; if a real stroke arrives first, it's
    //   dispatched normally (a new dot/dash here correctly starts the next
    //   letter with no space, matching "the letter was already committed...
    //   the new press simply starts the next letter").
    template <ports::AdapterFactory Factory>
    class MorseProcessingJob {
        using StrokeInput = typename Factory::stroke_input_type;
        using Mutex = typename Factory::mutex_type;

    public:
        MorseProcessingJob(domain::MorseDisplayBuffer& display_buffer, Mutex& mutex)
            : display_buffer_(display_buffer), mutex_(mutex) {
        }

        [[noreturn]] void run() {
            for (;;) {
                bool has_pending;
                {
                    utils::LockGuard guard(mutex_);
                    has_pending = display_buffer_.has_pending_sequence();
                }

                std::optional<ports::Stroke> maybe_stroke;
                if (!has_pending) {
                    maybe_stroke = StrokeInput::receive_stroke(ports::kNoTimeout);
                }
                else {
                    maybe_stroke = StrokeInput::receive_stroke(defs::kLetterGapMs);
                    if (!maybe_stroke) {
                        {
                            utils::LockGuard guard(mutex_);
                            display_buffer_.commit_sequence();
                        }
                        maybe_stroke = StrokeInput::receive_stroke(defs::kWordGapMs - defs::kLetterGapMs);
                        if (!maybe_stroke) {
                            utils::LockGuard guard(mutex_);
                            display_buffer_.append(' ');
                            continue;
                        }
                    }
                }

                utils::LockGuard guard(mutex_);
                switch (*maybe_stroke) {
                case ports::Stroke::Dot:
                    display_buffer_.push(domain::MorseElement::Dot);
                    break;
                case ports::Stroke::Dash:
                    display_buffer_.push(domain::MorseElement::Dash);
                    break;
                case ports::Stroke::Backspace:
                    if (display_buffer_.has_pending_sequence()) {
                        display_buffer_.commit_sequence();
                    }
                    display_buffer_.backspace();
                    break;
                case ports::Stroke::WordSpace:
                    if (display_buffer_.has_pending_sequence()) {
                        display_buffer_.commit_sequence();
                    }
                    display_buffer_.append(' ');
                    break;
                }
            }
        }

    private:
        domain::MorseDisplayBuffer& display_buffer_;
        Mutex& mutex_;
    };

    // Toggles the display buffer's blinking-cursor flag on a fixed
    // schedule. A driven WaitPort stands in for what would otherwise be a
    // one-shot timer object; the mutex guards the buffer write against the
    // other two Jobs.
    template <ports::AdapterFactory Factory>
    class CursorBlinkJob {
        using Wait = typename Factory::wait_type;
        using Mutex = typename Factory::mutex_type;

    public:
        CursorBlinkJob(domain::MorseDisplayBuffer& display_buffer, Mutex& mutex)
            : display_buffer_(display_buffer), mutex_(mutex) {
        }

        [[noreturn]] void run() {
            for (;;) {
                {
                    utils::LockGuard guard(mutex_);
                    display_buffer_.set_cursor_visible(true);
                }
                Wait::wait_ms(defs::kCursorBlinkOnMs);

                {
                    utils::LockGuard guard(mutex_);
                    display_buffer_.set_cursor_visible(false);
                }
                Wait::wait_ms(defs::kCursorBlinkOffMs);
            }
        }

    private:
        domain::MorseDisplayBuffer& display_buffer_;
        Mutex& mutex_;
    };

    // Periodically redraws the display from the shared buffer, but only
    // when something actually changed since the last tick. The lock is
    // held across the render call itself (not just the dirty check), so
    // the redraw is atomic with respect to the other two Jobs' writes; this
    // trades a short stall of those Jobs during the I2C rewrite for a
    // simple, easy-to-reason-about critical section, which fits this
    // project's didactic goals better than a lock-minimized version would.
    template <ports::AdapterFactory Factory>
    class DisplayRenderJob {
        using Display = typename Factory::display_type;
        using Wait = typename Factory::wait_type;
        using Mutex = typename Factory::mutex_type;

    public:
        DisplayRenderJob(Display& display, domain::MorseDisplayBuffer& display_buffer, Mutex& mutex)
            : display_(display), display_buffer_(display_buffer), mutex_(mutex) {
        }

        [[noreturn]] void run() {
            for (;;) {
                Wait::wait_ms(defs::kRenderIntervalMs);

                utils::LockGuard guard(mutex_);
                if (display_buffer_.consume_dirty()) {
                    routines::render<Display>(display_, display_buffer_);
                }
            }
        }

    private:
        Display& display_;
        domain::MorseDisplayBuffer& display_buffer_;
        Mutex& mutex_;
    };

} // namespace jobs
