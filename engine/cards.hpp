// Cards, the 169 kinds of starting hand, and a seven-card hand evaluator made of bit tricks.
#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace poker {

// A card is 4 * rank + suit, with rank 0 for a two up to 12 for an ace.
constexpr int cards = 52, kinds = 169;
constexpr int rank_of(int card) { return card >> 2; }
constexpr int suit_of(int card) { return card & 3; }

// Starting hands sit in a 13 by 13 grid with aces first: pairs on the diagonal, suited hands
// above it and offsuit hands below.
constexpr int kind_of(int a, int b) {
    const int x = 12 - rank_of(a), y = 12 - rank_of(b);
    const int high = x < y ? x : y, low = x < y ? y : x;
    return suit_of(a) == suit_of(b) ? 13 * high + low : 13 * low + high;
}

inline int parse_kind(const std::string& text) {  // "AA", "AKs", "T9o"
    static const std::string names = "AKQJT98765432";
    const auto bad = [&] { return std::invalid_argument("unknown hand '" + text + "', try AA, AKs or T9o"); };
    if (text.size() < 2 || text.size() > 3) throw bad();
    const auto a = names.find(text[0]), b = names.find(text[1]);
    if (a == std::string::npos || b == std::string::npos || a > b) throw bad();
    if (a == b) { if (text.size() != 2) throw bad(); return static_cast<int>(14 * a); }
    if (text.size() != 3 || (text[2] != 's' && text[2] != 'o')) throw bad();
    return static_cast<int>(text[2] == 's' ? 13 * a + b : 13 * b + a);
}

// The ranks held in each suit, one bit per rank.
struct Hand {
    std::array<std::uint32_t, 4> suits{};
    void add(int card) { suits[suit_of(card)] |= 1u << rank_of(card); }
};

namespace detail {
inline std::uint32_t top(std::uint32_t mask) { return 1u << (31 - __builtin_clz(mask)); }
inline std::uint32_t best(std::uint32_t mask, int n) {  // keeps the n highest ranks
    for (int extra = __builtin_popcount(mask) - n; extra > 0; --extra) mask &= mask - 1;
    return mask;
}
inline std::uint32_t straight(std::uint32_t mask) {  // the top card, or 0. Aces are also low.
    const std::uint32_t m = mask << 1 | mask >> 12;
    const std::uint32_t run = m & m >> 1 & m >> 2 & m >> 3 & m >> 4;
    return run ? top(run) << 3 : 0;
}
}  // namespace detail

enum Category { high_card, pair, two_pair, trips, straight, flush, full_house, quads, straight_flush };

// A number that is larger for better hands and equal for ties. The category is in the top
// bits, then the cards that make the hand, then the kickers.
inline std::uint32_t strength(const Hand& hand) {
    using namespace detail;
    const std::uint32_t a = hand.suits[0], b = hand.suits[1], c = hand.suits[2], d = hand.suits[3];
    const auto pack = [](Category category, std::uint32_t made, std::uint32_t kickers) {
        return static_cast<std::uint32_t>(category) << 26 | made << 13 | kickers;
    };
    const std::uint32_t any = a | b | c | d;
    std::uint32_t flushed = 0;
    for (std::uint32_t suit : hand.suits)
        if (__builtin_popcount(suit) >= 5) flushed = suit;
    if (flushed)
        if (const std::uint32_t high = detail::straight(flushed)) return pack(straight_flush, high, 0);

    const std::uint32_t two = (a & b) | (c & d) | ((a | b) & (c | d));       // ranks held twice or more
    const std::uint32_t three = (a & b & (c | d)) | (c & d & (a | b));
    if (const std::uint32_t four = a & b & c & d) return pack(quads, four, top(any & ~four));
    if (three) {
        const std::uint32_t set = top(three), others = two & ~set;
        if (others) return pack(full_house, set, top(others));
    }
    if (flushed) return pack(flush, 0, best(flushed, 5));
    if (const std::uint32_t high = detail::straight(any)) return pack(poker::straight, high, 0);
    if (three) return pack(trips, three, best(any & ~three, 2));
    if (two) {
        const std::uint32_t pairs = best(two, 2);
        if (pairs & (pairs - 1)) return pack(two_pair, pairs, top(any & ~pairs));
        return pack(pair, pairs, best(any & ~pairs, 3));
    }
    return pack(high_card, 0, best(any, 5));
}

inline Category category(std::uint32_t strength) { return static_cast<Category>(strength >> 26); }

}  // namespace poker
