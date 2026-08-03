#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace domain {

    enum class MorseElement : std::uint8_t { Dot, Dash };

    class MorseElementSequence {
    public:
        static constexpr std::size_t kCapacity = 8;

        // Symbols beyond capacity are silently dropped: an over-length
        // sequence simply fails to match the table and decodes to '#'.
        void push(MorseElement s);

        void clear();
        bool empty() const;
        std::size_t size() const;
        const MorseElement* data() const;

        std::array<char, kCapacity + 1> to_string() const; // +1 for null terminator

        // Morse table lookup: returns the decoded character, or '#' if
        // the sequence doesn't match any known character.
        char decode() const;


    private:
        std::array<MorseElement, kCapacity> symbols_{};
        std::size_t count_ = 0;
    };

} // namespace domain
