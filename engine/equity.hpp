// Exact all-in odds for every starting hand against every other one.
//
// There are 1.39 trillion ways to deal two hands and a board. This gets the exact answer
// without visiting them one by one:
//   1. Swapping suits changes nothing, so only 134,459 of the 2.6 million boards are needed.
//   2. On each board all 1,081 possible hands are sorted from worst to best. Walking up the
//      list and counting what has been passed gives every hand's wins against all 169 kinds
//      at once. Hands that share a card with the current one are taken out of the count.
#pragma once

#include <algorithm>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

#include "cards.hpp"

namespace poker {

constexpr int width = 176;  // 169 rounded up, so the inner loops fill whole vector registers
using Row = std::array<std::uint8_t, width>;

struct Matrix {
    // [i][j]: ways that kind i beats kind j, or ties with it, over all suits and boards.
    std::vector<std::uint64_t> wins = std::vector<std::uint64_t>(kinds * kinds);
    std::vector<std::uint64_t> ties = std::vector<std::uint64_t>(kinds * kinds);
    std::uint64_t boards = 0;     // boards covered, counting every suit
    std::uint64_t looked_at = 0;  // boards actually worked through
};

class BoardWorker {
public:
    // `weight` is how many real boards this one stands for.
    void add(const std::array<int, 5>& board, std::uint32_t weight) {
        Hand base;
        std::uint64_t used = 0;
        for (int card : board) { base.add(card); used |= 1ULL << card; }
        list_.clear();
        for (int a = 0; a < cards; ++a) {
            if (used >> a & 1) continue;
            Hand one = base;
            one.add(a);
            for (int b = a + 1; b < cards; ++b) {
                if (used >> b & 1) continue;
                Hand two = one;
                two.add(b);
                list_.push_back(static_cast<std::uint64_t>(strength(two)) << 16 | static_cast<std::uint64_t>(a) << 8 | b);
            }
        }
        std::sort(list_.begin(), list_.end());

        passed_ = {};
        for (auto& row : passed_with_) row = {};
        for (auto& row : won_) row = {};
        for (auto& row : reached_) row = {};
        for (std::size_t i = 0; i < list_.size();) {
            std::size_t end = i;
            while (end < list_.size() && list_[end] >> 16 == list_[i] >> 16) ++end;
            // Everybody in this group beats what came before.
            for (std::size_t k = i; k < end; ++k) {
                const int a = list_[k] >> 8 & 255, b = list_[k] & 255;
                gather(won_[kind_of(a, b)], passed_, passed_with_[a], passed_with_[b]);
            }
            for (std::size_t k = i; k < end; ++k) {
                const int a = list_[k] >> 8 & 255, b = list_[k] & 255, kind = kind_of(a, b);
                ++passed_[kind];
                ++passed_with_[a][kind];
                ++passed_with_[b][kind];
            }
            // Counting again with the group included gives wins plus ties. A hand is taken out
            // of the count twice because it holds both of its own cards, so add it back once.
            for (std::size_t k = i; k < end; ++k) {
                const int a = list_[k] >> 8 & 255, b = list_[k] & 255, kind = kind_of(a, b);
                gather(reached_[kind], passed_, passed_with_[a], passed_with_[b]);
                ++reached_[kind][kind];
            }
            i = end;
        }
        for (int i = 0; i < kinds; ++i)
            for (int j = 0; j < kinds; ++j) {
                wins[i * kinds + j] += weight * won_[i][j];
                at_least[i * kinds + j] += weight * reached_[i][j];
            }
    }

    std::vector<std::uint32_t> wins = std::vector<std::uint32_t>(kinds * kinds);
    std::vector<std::uint32_t> at_least = std::vector<std::uint32_t>(kinds * kinds);

private:
    static void gather(Row& into, const Row& all, const Row& with_a, const Row& with_b) {
        for (int j = 0; j < width; ++j)
            into[j] = static_cast<std::uint8_t>(into[j] + all[j] - with_a[j] - with_b[j]);
    }

    std::vector<std::uint64_t> list_;
    Row passed_{};
    std::array<Row, cards> passed_with_{};
    std::array<Row, kinds> won_{}, reached_{};
};

// Boards whose suits are in a fixed order, with the number of real boards each stands for.
template <class Visit>
void for_each_board(int first, Visit&& visit) {
    static constexpr int factorial[] = {1, 1, 2, 6, 24};
    std::array<int, 5> board{first, 0, 0, 0, 0};
    for (board[1] = first + 1; board[1] < cards; ++board[1])
        for (board[2] = board[1] + 1; board[2] < cards; ++board[2])
            for (board[3] = board[2] + 1; board[3] < cards; ++board[3])
                for (board[4] = board[3] + 1; board[4] < cards; ++board[4]) {
                    Hand hand;
                    for (int card : board) hand.add(card);
                    const auto& s = hand.suits;
                    if (s[0] < s[1] || s[1] < s[2] || s[2] < s[3]) continue;
                    int same = 1, weight = 24;
                    for (int i = 1; i <= 4; ++i) {
                        if (i < 4 && s[i] == s[i - 1]) { ++same; continue; }
                        weight /= factorial[same];
                        same = 1;
                    }
                    visit(board, static_cast<std::uint32_t>(weight));
                }
}

inline unsigned crew_size(unsigned threads) {
    return threads ? threads : std::max(1u, std::thread::hardware_concurrency());
}

inline Matrix all_in_matrix(unsigned threads = 0) {
    threads = crew_size(threads);
    std::vector<std::unique_ptr<BoardWorker>> workers;
    std::vector<std::uint64_t> boards(threads), looked(threads);
    for (unsigned t = 0; t < threads; ++t) workers.push_back(std::make_unique<BoardWorker>());
    // Every thread walks the same list of boards and works on its own share of them.
    std::vector<std::thread> crew;
    auto work = [&](unsigned t) {
        std::uint64_t number = 0;
        for (int first = 0; first < cards - 4; ++first)
            for_each_board(first, [&](const std::array<int, 5>& board, std::uint32_t weight) {
                if (number++ % threads != t) return;
                workers[t]->add(board, weight);
                boards[t] += weight;
                ++looked[t];
            });
    };
    for (unsigned t = 1; t < threads; ++t) crew.emplace_back(work, t);
    work(0);
    for (auto& member : crew) member.join();

    Matrix out;
    for (unsigned t = 0; t < threads; ++t) {
        out.boards += boards[t];
        out.looked_at += looked[t];
        for (std::size_t i = 0; i < out.wins.size(); ++i) {
            out.wins[i] += workers[t]->wins[i];
            out.ties[i] += workers[t]->at_least[i] - workers[t]->wins[i];
        }
    }
    return out;
}

// How often each category comes up, over all 133,784,560 seven-card hands.
inline std::array<std::uint64_t, 9> count_categories(unsigned threads = 0) {
    std::array<std::uint64_t, 9> total{};
    threads = crew_size(threads);
    std::vector<std::array<std::uint64_t, 9>> parts(threads);
    std::atomic<int> next{0};
    auto work = [&](unsigned t) {
        std::array<std::uint64_t, 9> found{};
        for (int pick; (pick = next.fetch_add(1)) < cards * cards;) {
            const int a = pick / cards, b = pick % cards;
            if (b <= a) continue;
            Hand h2;
            h2.add(a);
            h2.add(b);
            for (int c = b + 1; c < cards; ++c) { Hand h3 = h2; h3.add(c);
            for (int d = c + 1; d < cards; ++d) { Hand h4 = h3; h4.add(d);
            for (int e = d + 1; e < cards; ++e) { Hand h5 = h4; h5.add(e);
            for (int f = e + 1; f < cards; ++f) { Hand h6 = h5; h6.add(f);
            for (int g = f + 1; g < cards; ++g) { Hand h7 = h6; h7.add(g); ++found[category(strength(h7))]; } } } } }
        }
        parts[t] = found;
    };
    std::vector<std::thread> crew;
    for (unsigned t = 1; t < threads; ++t) crew.emplace_back(work, t);
    work(0);
    for (auto& member : crew) member.join();
    for (const auto& part : parts)
        for (int i = 0; i < 9; ++i) total[i] += part[i];
    return total;
}

}  // namespace poker
