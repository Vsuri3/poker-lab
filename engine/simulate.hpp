// Deals real hands, to check the exact odds and to answer questions with too many players
// to work out exactly.
#pragma once

#include <cmath>

#include "equity.hpp"
#include "rng.hpp"

namespace poker {

struct Average {
    std::uint64_t n = 0;
    double sum = 0, squares = 0;
    void add(double x) { ++n; sum += x; squares += x * x; }
    void add(const Average& o) { n += o.n; sum += o.sum; squares += o.squares; }
};

class Deck {
public:
    explicit Deck(Xoshiro256 rng) : rng_(rng) { for (int i = 0; i < cards; ++i) deck_[i] = i; }
    void reset() { at_ = 0; }
    int draw() {
        std::swap(deck_[at_], deck_[at_ + below(rng_, cards - at_)]);
        return deck_[at_++];
    }
    double chance() { return (rng_() >> 11) * 0x1p-53; }

private:
    Xoshiro256 rng_;
    std::array<int, cards> deck_{};
    int at_ = 0;
};

// Runs `play` many times on every core. Each block has its own generator and the blocks are
// added up in order, so the answer does not depend on the number of threads.
template <class Play>
Average repeat(std::uint64_t times, std::uint64_t seed, unsigned threads, Play&& play) {
    constexpr std::uint64_t block = 20'000;
    const std::uint64_t blocks = (times + block - 1) / block;
    std::vector<Average> parts(blocks);
    std::atomic<std::uint64_t> next{0};
    auto work = [&] {
        for (std::uint64_t b; (b = next.fetch_add(1)) < blocks;) {
            Deck deck(Xoshiro256(seed, b));
            const std::uint64_t n = std::min(block, times - b * block);
            for (std::uint64_t i = 0; i < n; ++i) parts[b].add(play(deck));
        }
    };
    std::vector<std::thread> crew;
    for (unsigned t = 1; t < crew_size(threads); ++t) crew.emplace_back(work);
    work();
    for (auto& member : crew) member.join();
    Average total;
    for (const Average& part : parts) total.add(part);
    return total;
}

// The share of the pot one kind of hand wins against several random hands.
inline double against_field(Deck& deck, int kind, int opponents) {
    int a, b;
    do { deck.reset(); a = deck.draw(); b = deck.draw(); } while (kind_of(a, b) != kind);
    Hand board;
    for (int i = 0; i < 5; ++i) board.add(deck.draw());
    Hand mine = board;
    mine.add(a);
    mine.add(b);
    const std::uint32_t me = strength(mine);
    int sharing = 1;
    for (int i = 0; i < opponents; ++i) {
        Hand theirs = board;
        theirs.add(deck.draw());
        theirs.add(deck.draw());
        const std::uint32_t they = strength(theirs);
        if (they > me) return 0;
        sharing += they == me;
    }
    return 1.0 / sharing;
}

// One hand of all-in-or-fold. The small blind posts 0.5 and moves first, the big blind posts 1.
struct Ranges { std::array<double, kinds> shove{}, call{}; };
inline double duel(Deck& deck, const Ranges& ranges, double stack) {
    deck.reset();
    const int a = deck.draw(), b = deck.draw(), c = deck.draw(), d = deck.draw();
    if (deck.chance() >= ranges.shove[kind_of(a, b)]) return -0.5;
    if (deck.chance() >= ranges.call[kind_of(c, d)]) return 1;
    Hand mine, theirs;
    for (int i = 0; i < 5; ++i) { const int card = deck.draw(); mine.add(card); theirs.add(card); }
    mine.add(a); mine.add(b); theirs.add(c); theirs.add(d);
    const std::uint32_t me = strength(mine), they = strength(theirs);
    return me > they ? stack : me < they ? -stack : 0;
}

}  // namespace poker
