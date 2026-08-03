# External Specification

## Purpose

A standalone device that lets a user key in International Morse Code on a push-button and see the decoded text appear on a 16x2 character LCD in real time.

## Controls

Three physical buttons:

- **Key button**: primary Morse input. Press-and-release duration determines whether a dot or a dash was entered.
- **Backspace button**: removes the most recently entered character from the display.
- **Word-space button**: inserts a space between words on demand, without waiting for a pause.

An LED lights up for the duration of each key-button press, giving the user visual feedback on how long they are holding it (useful for judging dot vs dash timing).

## Morse Input Timing

- **Dot**: key press shorter than 300ms.
- **Dash**: key press 300ms or longer.
- **Letter gap**: once the key is released, a pause of 1000-4000ms commits the accumulated dot/dash sequence as a single decoded character, appended to the display.
- **Word gap**: a pause longer than 4000ms also commits the current character (as above) and additionally inserts a word space, equivalent to pressing the word-space button.

## Decoding

- Supports the full set of International Morse Code letters (A-Z), digits (0-9), and common punctuation (period, comma, question mark, slash, and similar).
- If the entered dot/dash sequence doesn't match any known character, the placeholder `#` is appended instead (chosen because `#` is not itself a valid Morse character, unlike `?`, so it can't be confused with a real decoded symbol). Decoding then continues normally with the next character.
- If the backspace or word-space button is pressed while a dot/dash sequence is still in progress (before a letter gap has occurred), the in-progress sequence is committed first (decoded or placeholder, per the rules above), then the button's action is applied.

## Display Behavior

- 16x2 character LCD, driven over I2C through a PCF8574 I2C-to-LCD adapter.
- On power-up, the display shows a short startup message (e.g. "Morse Ready"), then clears in preparation for input.
- Line 1 (the top row) shows the dot/dash sequence entered so far for the character currently being keyed in (e.g. `.-` mid-press), giving the user live feedback on their in-progress input. It clears once that sequence commits to a decoded character (or `#`) or is discarded by backspace.
- Line 2 (the bottom row) shows the decoded text, written left-to-right. Once the line is full (16 characters) and another character needs to be appended, it scrolls by discarding its oldest half (the first 8 characters): the remaining half shifts to the start of the line, and the new character is appended after it.
- A blinking underline cursor appears on line 2 at the position where the next character will be written, turning on and off every 500ms, independent of key input and unaffected by whatever is happening on line 1. It's only visible when there's a free cell for it (i.e., line 2 isn't completely full); it reappears once the next scroll frees a cell. This is a display aid only, not part of Morse code itself.
- The backspace button removes the most recently entered character from the currently visible text on line 2. Pressing it with nothing on screen has no effect.

## Out of Scope

- No text-to-Morse (encode) direction and no audio output; the LED is used only as press-duration feedback, not as a Morse "sounder."

# Internal Specification

## Architecture

The firmware follows the Abstract Job Architecture (AJA): an **Application** layer (Jobs, Routines, driven ports as C++20 concepts), a **Concretion** layer (adapters using Compile-Time Polymorphism instead of virtual dispatch), **External Dependencies** (ESP-IDF, FreeRTOS), and a **Composition** entry point (`main`). No Controllers: three Jobs are simple enough for composition to wrap directly into RTOS tasks. Written in C++.

Folder layout uses the paper's own terms, packaged as three ESP-IDF components (each with its own `inc/`/`src/`, directly under `components/` so ESP-IDF's default component auto-discovery finds them, no `EXTRA_COMPONENT_DIRS` needed):

- `components/morse_domain/`: the fully abstract domain model used by routines (`MorseElementSequence` (+ `MorseElement`) and `MorseDisplayBuffer`), one class per file pair (`symbol_sequence.*`, `display_buffer.*`).
- `components/morse_application/ports/`: driven port concepts (`DisplayPort`, `StrokeInputPort`, `WaitPort`, `MutexPort`), plus the `AdapterFactory` concept bundling all four adapter roles into one Job-facing template parameter.
- `components/morse_application/routines/`: the one remaining Routine, `render.hpp` (header-only, templated on `ports::DisplayPort`).
- `components/morse_application/utils/`: non-Routine application code that doesn't belong in `routines/` because it isn't called by a Job as "the" logic being executed: `classify.*` (`is_dash`, called only by the concretion stroke-input adapter) and `lock_guard.hpp` (an RAII wrapper built on top of `MutexPort`, header-only since it's a template).
- `components/morse_application/defs/`: plain constant definitions, `timing.hpp` (dash threshold, letter/word gap, cursor-blink, and render-interval timings, each with a doc comment explaining what it is).
- `components/morse_application/jobs/`: `MorseProcessingJob`, `CursorBlinkJob`, `DisplayRenderJob`.
- `components/morse_esp32/adapters/`: one adapter per file (`display_adapter.*`, `stroke_input_adapter.*`, `wait_adapter.*`, `mutex_adapter.*`).
- `components/morse_esp32/`: `adapter_factory.hpp` (`Esp32AdapterFactory<config>`, the `AdapterFactory` mapping every role to its ESP32 adapter type) (see Driven Ports and Adapters, below). Lives here rather than in `main/` since it's a fixed, board-independent mapping; only the `StrokeInputConfig` pin values it's templated on are composition's to choose.
- `main/`: composition.

Every definition that doesn't have to live in a header (i.e. isn't a template, concept, or otherwise required at the point of use) has its body in the matching `.cpp`; only templates (`jobs.hpp`, `render.hpp`, `lock_guard.hpp`), concepts (`ports.hpp`), and plain constants (`defs/timing.hpp`) stay header-only.

## Driven Ports (concepts) and Adapters

- **`DisplayPort`**: `display_string(const char* s)`, a full 32-cell rewrite (padding/clearing any cells beyond the given string's length). Used for every render: there's no cheaper single-character path anymore, since `routines::render()` always redraws the complete display. Implemented by `Hd44780Pcf8574DisplayAdapter`, which holds an `i2c_master_dev_handle_t` and speaks the standard HD44780 4-bit-over-PCF8574 protocol via `esp_driver_i2c`'s `i2c_master` API.
- **`StrokeInputPort`** (blocking, compile-time configured): `static std::optional<Stroke> receive_stroke(uint32_t max_wait_ms)`, where `Stroke` is `enum class { Dot, Dash, Backspace, WordSpace }`. Blocks (like a queue receive) for up to `max_wait_ms` for the next classified stroke; `ports::kNoTimeout` means block indefinitely; returns `std::nullopt` if the wait times out with nothing arriving (the only way a caller learns "nothing happened in time", since reusing one of the 4 `Stroke` values for that would be ambiguous with a genuine press). Implemented by `GpioStrokeInputAdapter<StrokeInputConfig>`, a template configured with the key/backspace/word-space/LED GPIO numbers per the paper's "configured adapter" pattern. All raw GPIO edge sensing, debounce, and key-press-duration (dot vs dash) classification happen entirely inside this adapter (see Button Sensing, below); none of it is visible above the port. Internal state (GPIO levels, debounce timers, the stroke queue) lives as plain static storage in a `concretion::detail` translation unit rather than per-instance, since only one stroke-input adapter exists in this firmware.
- **`WaitPort`** (blocking, stateless): `static void wait_ms(uint32_t ms)`, a plain blocking delay, same static-call shape as `StrokeInputPort`. Stands in for what would otherwise be a dedicated timer object: used by `CursorBlinkJob` and `DisplayRenderJob` for their periodic tick. Implemented by `concretion::WaitAdapter` via `vTaskDelay`.
- **`MutexPort`**: instance methods `void lock()` / `void unlock()` on a `T&`, guarding the `MorseDisplayBuffer` now shared by all three Jobs. Deliberately a plain lock/unlock pair at the port boundary (mirroring `receive_stroke()`'s plain-call style) rather than an RAII type; `utils::LockGuard<Mutex>` wraps it with RAII on the application side, so a Job's critical sections can't be left locked by a missed unlock call. Implemented by `concretion::FreeRtosMutexAdapter` (`xSemaphoreCreateMutex`/`xSemaphoreTake`/`xSemaphoreGive`); only one instance exists in this firmware, constructed once by composition and passed by reference to all three Jobs.

- **`AdapterFactory`**: a compile-time Abstract Factory, a type bundling one typedef per adapter role (`display_type`, `stroke_input_type`, `wait_type`, `mutex_type`), each checked against its corresponding port concept above. Each Job takes a single `AdapterFactory`-constrained `Factory` template parameter instead of one per dependency, pulling out only the typedef(s) it actually uses (e.g. `CursorBlinkJob` only touches `wait_type`/`mutex_type`): a deliberate didactic trade-off, not an oversight: it favors one uniform Factory parameter per Job over more precise, per-Job factory concepts. Implemented by `concretion::Esp32AdapterFactory<config>` (`components/morse_esp32/adapter_factory.hpp`), templated on `StrokeInputConfig` the same way `GpioStrokeInputAdapter` is, since it maps `stroke_input_type` to that adapter. Lives in concretion, not composition: it's a fixed mapping of roles to ESP32 adapter types, the same for any build of this firmware regardless of which pins a given board wiring uses.

Every adapter is `static_assert`-guarded against the port concept it implements, per the paper's recommendation. `Esp32AdapterFactory` is likewise `static_assert`-guarded against `AdapterFactory`, right where it's defined.

## Domain

- `domain::MorseElement`: `Dot`/`Dash`, the element type of a decoded stroke.
- `domain::MorseElementSequence`: the pending dot/dash buffer for the in-progress letter (see Buffering, below). `decode()`: Morse table lookup over its own buffered symbols, returns the decoded character or `#` if unmatched.
- `domain::MorseDisplayBuffer`: the 2x16 on-screen character buffer, cursor logic, and blinking-cursor/dirty-tracking state (see Buffering, Display Updates, and Synchronization, below).

These are the fully abstract domain classes routines operate on, with no ports dependency and no ESP-IDF dependency.

## Routines

- `render<DisplayPort>(display, display_buffer)`: reads `display_buffer.get_display_string()` (the complete, fixed-size two-row picture, including the pending dot/dash sequence on line 1 and the blinking cursor glyph on line 2 if visible) and writes it via `display.display_string()`. This is the only Routine left: the previous `append_and_render`/`force_commit_if_pending`/`backspace_and_render` split no longer exists, since committing, appending, and backspacing are now plain mutators directly on `MorseDisplayBuffer` (called by `MorseProcessingJob`), and rendering itself is decoupled onto its own polling Job rather than being invoked synchronously after every mutation.

## Utils

- `is_dash(duration_ms)`: pure timing classification against `defs::kDashThresholdMs`. Not a Routine, since it's only ever called by the concretion stroke-input adapter, never a Job.
- `LockGuard<Mutex>`: RAII wrapper around a `ports::MutexPort`'s `lock()`/`unlock()`. All three Jobs use this instead of calling `lock()`/`unlock()` directly around every access to the shared `MorseDisplayBuffer`.

## Definitions

`defs::timing.hpp` holds the application's timing policy as plain, commented `constexpr` values:

- `kDashThresholdMs` (300ms), `kLetterGapMs` (1000ms), `kWordGapMs` (4000ms): the external spec's Morse Input Timing thresholds.
- `kCursorBlinkOnMs` / `kCursorBlinkOffMs` (500ms each): the blinking cursor's on/off duration.
- `kRenderIntervalMs` (17ms, ~1/60s, rounded up so the render Job never redraws faster than 60Hz).

## Jobs

Three Jobs now run as separate RTOS tasks, each taking a single `ports::AdapterFactory`-constrained `Factory` template parameter (see Driven Ports and Adapters, above) instead of one parameter per port, and all sharing one `domain::MorseDisplayBuffer` instance and one `MutexPort` instance constructed by composition:

- `MorseProcessingJob<Factory>` (pulls `stroke_input_type`/`mutex_type` from `Factory`): the stroke-decode pipeline (see Letter/Word Gap Detection, below, for its timing logic). Every access to the shared buffer is wrapped in a `utils::LockGuard`. It no longer renders: that's `DisplayRenderJob`'s sole responsibility now that a second Job (`CursorBlinkJob`) also writes to the same buffer.
- `CursorBlinkJob<Factory>` (pulls `wait_type`/`mutex_type`): loops forever, turning the buffer's cursor-visible flag on, blocking on `Wait::wait_ms(kCursorBlinkOnMs)`, turning it off, blocking on `Wait::wait_ms(kCursorBlinkOffMs)`, and repeating, each toggle wrapped in its own `LockGuard`. This Job is purely display bookkeeping; Morse code decoding has nothing to do with it.
- `DisplayRenderJob<Factory>` (pulls `display_type`/`wait_type`/`mutex_type`): loops forever, blocking on `Wait::wait_ms(kRenderIntervalMs)`, then locking the buffer, checking (and clearing) its dirty flag via `consume_dirty()`, and calling `routines::render()` only if it was dirty, before unlocking. The lock is held across the render call itself (not just the dirty check), trading a short stall of the other two Jobs during the display's I2C rewrite for a simple, uniformly-locked critical section: a deliberate didactic choice, not an oversight.

## Button Sensing

- No GPIO interrupts are used for the 3 buttons (key, backspace, word-space): they're configured `GPIO_INTR_DISABLE` and sensed by a periodic poll instead, an `esp_timer` callback (`ESP_TIMER_TASK` dispatch, so it runs in the esp_timer task, not ISR context) firing every ~2ms.
- Each poll tick reads every button's raw level. A level change is only accepted once it has been the candidate level continuously for ~10ms (an "integrator" debounce): a fast bounce train keeps resetting the candidate's stability clock, while a genuine press or release simply waits out the window before being confirmed.
- A confirmed key-button press starts timing (via `esp_timer_get_time()`) and turns the LED on; a confirmed key-button release stops timing, turns the LED off, and classifies the elapsed duration via `is_dash()` into a `Stroke::Dot` or `Stroke::Dash`, pushed onto the internal stroke queue. Confirmed presses of the backspace/word-space buttons push `Stroke::Backspace`/`Stroke::WordSpace` directly (their releases are ignored); the key button's release is the only release that matters.

## Letter/Word Gap Detection

Because `MorseProcessingJob` never sees raw edges, only fully classified `Stroke`s pulled from a blocking port, "the user paused for N ms" is detected without any timer object at all: `MorseProcessingJob::run()` simply chains up to two `receive_stroke()` calls with different timeout budgets.

- With no pending symbol sequence, it blocks indefinitely (`kNoTimeout`) for the next stroke; there's nothing to time out yet.
- With a pending sequence (at least one dot/dash already entered since the last commit), it waits up to `kLetterGapMs` (1000ms) for the next stroke.
  - If a stroke arrives within that window, it's dispatched immediately (under a `LockGuard`): a new dot/dash extends the same letter (this is the "cancel the letter-gap watch, the new press adds another symbol" behavior, now just the natural result of `receive_stroke` returning a value instead of timing out); backspace/word-space force-commit the pending sequence first, then apply their own effect.
  - If the wait times out, the pending sequence is committed now (decoded via `symbol_sequence.decode()`, or `#`) and appended to the display, under a `LockGuard`. A second `receive_stroke()` then waits for the *remaining* word-gap budget (`kWordGapMs - kLetterGapMs` = 3000ms, i.e. 4000ms total since the key was released).
    - If that also times out, a word space is inserted (same effect as the word-space button), under a `LockGuard`.
    - If a stroke arrives instead, it's dispatched normally; since the letter was already committed at the 1000ms mark, a new dot/dash here correctly starts the next letter with no space in between.

## Display Updates

`DisplayPort::display_character()` (the old cheap single-character-append path) is gone entirely: `routines::render()` always redraws via the full `display_string()` rewrite. This happens at most every `kRenderIntervalMs` (~60Hz), decoupled from how often the buffer actually changes via `DisplayRenderJob`'s dirty-flag check, rather than firing synchronously after every keystroke as before. Given the display only needs to reflect changes at human keying speed, this bounded latency (well under 20ms) is imperceptible.

## LED Control

- LED control is not an Application-layer concern: it's driven directly inside the concretion stroke-input adapter's `set_led()`, at the moment a raw key-button press/release is confirmed (debounced), not when a `Stroke` reaches a Job. This is necessary rather than incidental: a `Stroke` value (`Dot`/`Dash`) only exists *after* the key is released and its duration has been classified, so it's already too late to have driven the LED for the press itself from application code: the LED must reflect real, in-progress press duration for the user's dot/dash timing feedback to be useful.

## Buffering

- `MorseElementSequence`: fixed 8-symbol buffer, more than enough for the longest standard Morse code entries (max 6 symbols); presses beyond the buffer are dropped and will simply fail to match any table entry, becoming `#` as normal. Rendered directly onto display line 1; it has no separate on-screen storage of its own.
- `MorseDisplayBuffer`: line 2 (the decoded-text line) is a fixed 16-byte scrolling buffer, matching the external spec's single-line scroll behavior; no history beyond what's visible.

## Synchronization

- All three Jobs share one `domain::MorseDisplayBuffer` instance and one `MutexPort` instance, both owned by composition and passed to each Job by reference. Every access to the buffer, from any of the three Jobs, is wrapped in a `utils::LockGuard`, so no bare `lock()`/`unlock()` call appears in Job code.
- `MorseDisplayBuffer` tracks a `dirty` flag internally, set by every mutator (`push`, `append`, `backspace`, `commit_sequence`, `set_cursor_visible`, `clear`) and consumed (read-and-cleared) only by `DisplayRenderJob`'s `consume_dirty()` call, letting it skip a redraw when nothing has changed since its last tick.

## Composition

`main.cpp` (the composition entry point):

- Initializes the I2C master bus and device for the LCD.
- Calls `GpioStrokeInputAdapter<config>::init()` (a `StrokeInputConfig` naming the key/backspace/word-space/LED pins), which internally performs all button and LED GPIO configuration, creates the internal stroke queue, and starts the debounce poll timer. No `gpio_install_isr_service` call and no ISR trampolines are needed, since the buttons are polled rather than interrupt-driven.
- Constructs `Hd44780Pcf8574DisplayAdapter` and renders the startup message via `display_string()`, delays, then clears the display (also via `display_string()`) before starting the Jobs: a direct write that bypasses the shared buffer/mutex machinery entirely, safe because nothing else is running yet.
- Picks `Factory = concretion::Esp32AdapterFactory<config>` (defined in concretion, see Driven Ports and Adapters, above) with the same `StrokeInputConfig` used for `init()` above: the one place this whole build's four adapter roles are tied together.
- Constructs one shared `domain::MorseDisplayBuffer` and one shared `concretion::FreeRtosMutexAdapter`, both function-local statics.
- Instantiates all three Jobs (`MorseProcessingJob<Factory>`, `CursorBlinkJob<Factory>`, and `DisplayRenderJob<Factory>`), each taking exactly one template argument, and each still taking references to the shared buffer/mutex (and the display, for the render Job).
- Starts all three as separate RTOS tasks via `xTaskCreate`, using one shared template trampoline (`job_task_entry<Job>`) since all three Jobs expose the same `run()` signature. No Controller is used, since wrapping three Jobs this way is simple enough for composition itself per the paper's guidance.
