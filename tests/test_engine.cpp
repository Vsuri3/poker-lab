// Checks the hand evaluator and the exact odds. No test framework needed.
#include <cstdio>
#include <sstream>

#include "simulate.hpp"

using namespace poker;

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition);      \
            ++failures;                                                     \
        }                                                                   \
    } while (false)

static std::uint32_t rate(const std::string& text) {  // "As Kd ..."
    static const std::string ranks = "23456789TJQKA", suits = "cdhs";
    Hand hand;
    std::stringstream stream(text);
    for (std::string card; stream >> card;)
        hand.add(static_cast<int>(4 * ranks.find(card[0]) + suits.find(card[1])));
    return strength(hand);
}

static void every_category() {
    CHECK(category(rate("As Ks Qs Js Ts 2d 3c")) == straight_flush);
    CHECK(category(rate("9c 9d 9h 9s Kd 2c 3c")) == quads);
    CHECK(category(rate("9c 9d 9h Ks Kd 2c 3c")) == full_house);
    CHECK(category(rate("9c 9d 9h Ks Kd Kc 3c")) == full_house);  // two sets of three
    CHECK(category(rate("2h 9h Jh Kh 4h Kd 3c")) == flush);
    CHECK(category(rate("Ah 2c 3d 4s 5h Kd 9c")) == poker::straight);  // the ace plays low
    CHECK(category(rate("9c 9d 9h Ks Qd 2c 3c")) == trips);
    CHECK(category(rate("9c 9d 4h 4s Qd 2c 3c")) == two_pair);
    CHECK(category(rate("9c 9d 4h 7s Qd 2c 3c")) == pair);
    CHECK(category(rate("9c Td 4h 7s Qd 2c 3c")) == high_card);
}

static void better_hands_rate_higher() {
    CHECK(rate("Ah 2c 3d 4s 5h Kd Qc") < rate("2c 3d 4s 5h 6h Kd Qc"));     // six-high straight wins
    CHECK(rate("9c 9d 4h 4s Ad 2c 3c") > rate("9c 9d 4h 4s Kd 2c 3c"));     // better kicker
    CHECK(rate("9c 9d 4h 4s 2d 2c Kc") > rate("9c 9d 4h 4s 2d 2c Qc"));     // third pair is no help
    CHECK(rate("Ah Kh Qh Jh 9h 2c 3d") == rate("Ah Kh Qh Jh 9h 4c 5d"));    // only five cards count
    CHECK(rate("Kc Kd Kh 2s 2d 5c 7h") > rate("Qc Qd Qh As Ad 5c 7h"));     // threes decide a full house
    CHECK(rate("2h 3h 4h 5h 6h Ah Kc") > rate("Ah Ad Ac As Kc Qd Jd"));     // straight flush over quads
}

static void every_hand_is_counted() {
    const auto counts = count_categories();
    CHECK(counts[straight_flush] == 41584);
    CHECK(counts[quads] == 224848);
    CHECK(counts[full_house] == 3473184);
    CHECK(counts[flush] == 4047644);
    CHECK(counts[poker::straight] == 6180020);
    CHECK(counts[trips] == 6461620);
    CHECK(counts[two_pair] == 31433400);
    CHECK(counts[pair] == 58627800);
    CHECK(counts[high_card] == 23294460);
}

// The slow and obvious way, for one matchup.
static void one_matchup_by_brute_force(int a, int b, int c, int d, std::uint64_t& win, std::uint64_t& tie) {
    std::vector<int> deck;
    for (int card = 0; card < cards; ++card)
        if (card != a && card != b && card != c && card != d) deck.push_back(card);
    const int n = static_cast<int>(deck.size());
    for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) for (int k = j + 1; k < n; ++k)
        for (int l = k + 1; l < n; ++l) for (int m = l + 1; m < n; ++m) {
            Hand mine, theirs;
            for (int card : {deck[i], deck[j], deck[k], deck[l], deck[m]}) { mine.add(card); theirs.add(card); }
            mine.add(a); mine.add(b); theirs.add(c); theirs.add(d);
            const auto x = strength(mine), y = strength(theirs);
            win += x > y;
            tie += x == y;
        }
}

static void clever_matches_obvious() {
    const Matrix m = all_in_matrix();
    CHECK(m.boards == 2598960);
    CHECK(m.looked_at == 134459);
    // T9s against 22 needs every way of placing the suits, so add them all up.
    std::uint64_t win = 0, tie = 0;
    for (int x = 0; x < 4; ++x)
        for (int y = x + 1; y < 4; ++y) one_matchup_by_brute_force(4 * 8, 4 * 7, x, y, win, tie);
    const int first = parse_kind("T9s"), second = parse_kind("22");
    CHECK(m.wins[first * kinds + second] == 4 * win);  // four suits for T9s
    CHECK(m.ties[first * kinds + second] == 4 * tie);
    CHECK(m.ties[first * kinds + second] == m.ties[second * kinds + first]);
}

int main() {
    every_category();
    better_hands_rate_higher();
    every_hand_is_counted();
    clever_matches_obvious();
    std::printf(failures ? "engine: %d checks failed\n" : "engine: all checks passed\n", failures);
    return failures != 0;
}
