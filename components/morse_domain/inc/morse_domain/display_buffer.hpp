#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include "morse_domain/symbol_sequence.hpp"

namespace domain {

    class MorseDisplayBuffer {
    public:
        // Raw screen sizes

        static constexpr std::size_t kRows = 2;
        static constexpr std::size_t kCols = 16;
        static constexpr std::size_t kSize = kRows * kCols;

        // Buffer sizes

        static constexpr std::size_t kTextBufferSize = kCols;

        MorseDisplayBuffer();

        void clear();

        void push(MorseElement s);

        bool has_pending_sequence() const;

        void commit_sequence();

        void append(char c);

        void backspace();

        // Shows/hides the blinking cursor glyph at the next-write position
        // in the text line. Purely a display aid, independent of the
        // dot/dash sequence and text state.
        void set_cursor_visible(bool visible);

        // Returns whether any mutator (push/append/backspace/
        // commit_sequence/set_cursor_visible/clear) has run since the last
        // call, and clears that flag. Lets the render Job skip redrawing an
        // unchanged display.
        bool consume_dirty();

        std::array<char, kSize + 1> get_display_string() const;

    private:

        MorseElementSequence sequence_;
        std::array<char, kTextBufferSize> text_buffer_ = {};
        std::size_t cursor_ = 0; // Points to the next position to write in the text buffer
        bool cursor_visible_ = false;
        bool dirty_ = false;

    };


} // namespace domain
