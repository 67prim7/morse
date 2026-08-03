#include "morse_domain/display_buffer.hpp"

#include <algorithm>

namespace domain {

    MorseDisplayBuffer::MorseDisplayBuffer() { clear(); }

    void MorseDisplayBuffer::clear() {
        sequence_.clear();
        text_buffer_.fill(' ');
        cursor_ = 0;
        cursor_visible_ = false;
        dirty_ = true;
    }

    void MorseDisplayBuffer::push(MorseElement s) {
        sequence_.push(s);
        dirty_ = true;
    }

    bool MorseDisplayBuffer::has_pending_sequence() const {
        return !sequence_.empty();
    }

    void MorseDisplayBuffer::commit_sequence() {
        // Always append: '#' is itself the documented placeholder for an
        // unrecognized sequence, not a "no-op" sentinel.
        append(sequence_.decode());
        sequence_.clear();
        dirty_ = true;
    }

    void MorseDisplayBuffer::append(char c) {
        // If the row is full, we shift everything left by half a row to make room for new text.
        if (cursor_ >= kTextBufferSize) {
            std::size_t half_row = kTextBufferSize / 2;
            std::copy(text_buffer_.begin() + half_row, text_buffer_.end(), text_buffer_.begin());
            std::fill(text_buffer_.end() - half_row, text_buffer_.end(), ' ');
            cursor_ -= half_row;
        }
        text_buffer_[cursor_++] = c;
        dirty_ = true;
    }

    void MorseDisplayBuffer::backspace() {
        if (cursor_ > 0) {
            text_buffer_[--cursor_] = ' ';
        }
        dirty_ = true;
    }

    void MorseDisplayBuffer::set_cursor_visible(bool visible) {
        cursor_visible_ = visible;
        dirty_ = true;
    }

    bool MorseDisplayBuffer::consume_dirty() {
        const bool was_dirty = dirty_;
        dirty_ = false;
        return was_dirty;
    }

    std::array<char, MorseDisplayBuffer::kSize + 1> MorseDisplayBuffer::get_display_string() const {
        // Write the sequence into row 0 and the text buffer into row 1, then null-terminate.
        std::array<char, kSize + 1> display{};
        display.fill(' ');
        const auto sequence_str = sequence_.to_string();
        std::copy(sequence_str.begin(), sequence_str.begin() + sequence_.size(), display.begin());
        std::copy(text_buffer_.begin(), text_buffer_.end(), display.begin() + kCols);
        if (cursor_visible_ && cursor_ < kTextBufferSize) {
            display[kCols + cursor_] = '_';
        }
        display[kSize] = '\0';
        return display;
    }

} // namespace domain
