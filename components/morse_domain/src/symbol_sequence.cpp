#include "morse_domain/symbol_sequence.hpp"

#include <array>

namespace domain {

    void MorseElementSequence::push(MorseElement s) {
        if (count_ < kCapacity) {
            symbols_[count_++] = s;
        }
    }

    void MorseElementSequence::clear() { count_ = 0; }

    bool MorseElementSequence::empty() const { return count_ == 0; }

    std::size_t MorseElementSequence::size() const { return count_; }

    const MorseElement* MorseElementSequence::data() const { return symbols_.data(); }

    std::array<char, MorseElementSequence::kCapacity + 1> MorseElementSequence::to_string() const {
        std::array<char, kCapacity + 1> str{};
        for (std::size_t i = 0; i < count_; ++i) {
            str[i] = symbols_[i] == MorseElement::Dot ? '.' : '-';
        }
        str[count_] = '\0'; // Null terminator
        return str;
    }

    namespace {

        constexpr std::size_t kMaxMorseSymbolLength = 7;
        constexpr std::size_t kMorseTreeSize = std::size_t{ 1 } << (kMaxMorseSymbolLength + 1);

        template <std::size_t N>
        constexpr std::size_t morse_node(const char(&pattern)[N]) {
            std::size_t node = 1;
            for (std::size_t i = 0; i < N - 1; ++i) {
                node = (node << 1) | (pattern[i] == '-' ? 1 : 0);
            }
            return node;
        }

        constexpr std::array<char, kMorseTreeSize> kMorseTree = [] {
            std::array<char, kMorseTreeSize> tree{};

            tree[morse_node(".-")] = 'A';
            tree[morse_node("-...")] = 'B';
            tree[morse_node("-.-.")] = 'C';
            tree[morse_node("-..")] = 'D';
            tree[morse_node(".")] = 'E';
            tree[morse_node("..-.")] = 'F';
            tree[morse_node("--.")] = 'G';
            tree[morse_node("....")] = 'H';
            tree[morse_node("..")] = 'I';
            tree[morse_node(".---")] = 'J';
            tree[morse_node("-.-")] = 'K';
            tree[morse_node(".-..")] = 'L';
            tree[morse_node("--")] = 'M';
            tree[morse_node("-.")] = 'N';
            tree[morse_node("---")] = 'O';
            tree[morse_node(".--.")] = 'P';
            tree[morse_node("--.-")] = 'Q';
            tree[morse_node(".-.")] = 'R';
            tree[morse_node("...")] = 'S';
            tree[morse_node("-")] = 'T';
            tree[morse_node("..-")] = 'U';
            tree[morse_node("...-")] = 'V';
            tree[morse_node(".--")] = 'W';
            tree[morse_node("-..-")] = 'X';
            tree[morse_node("-.--")] = 'Y';
            tree[morse_node("--..")] = 'Z';

            tree[morse_node("-----")] = '0';
            tree[morse_node(".----")] = '1';
            tree[morse_node("..---")] = '2';
            tree[morse_node("...--")] = '3';
            tree[morse_node("....-")] = '4';
            tree[morse_node(".....")] = '5';
            tree[morse_node("-....")] = '6';
            tree[morse_node("--...")] = '7';
            tree[morse_node("---..")] = '8';
            tree[morse_node("----.")] = '9';

            tree[morse_node(".-.-.-")] = '.';
            tree[morse_node("--..--")] = ',';
            tree[morse_node("..--..")] = '?';
            tree[morse_node(".----.")] = '\'';
            tree[morse_node("-.-.--")] = '!';
            tree[morse_node("-..-.")] = '/';
            tree[morse_node("-.--.")] = '(';
            tree[morse_node("-.--.-")] = ')';
            tree[morse_node(".-...")] = '&';
            tree[morse_node("---...")] = ':';
            tree[morse_node("-.-.-.")] = ';';
            tree[morse_node("-...-")] = '=';
            tree[morse_node(".-.-.")] = '+';
            tree[morse_node("-....-")] = '-';
            tree[morse_node("..--.-")] = '_';
            tree[morse_node(".-..-.")] = '"';
            tree[morse_node("...-..-")] = '$';
            tree[morse_node(".--.-.")] = '@';

            return tree;
            }();

    } // namespace

    char MorseElementSequence::decode() const {
        std::size_t node = 1;
        for (std::size_t i = 0; i < count_; ++i) {
            node = (node << 1) | (symbols_[i] == MorseElement::Dash ? 1 : 0);
            if (node >= kMorseTree.size()) {
                return '#';
            }
        }

        const char decoded = kMorseTree[node];
        return decoded == '\0' ? '#' : decoded;
    }

} // namespace domain
