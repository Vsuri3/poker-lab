// Command line front end. Prints JSON for Python to read.
#include <chrono>
#include <cstdio>
#include <exception>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

#include "simulate.hpp"

using namespace poker;

namespace {

const char* const usage =
    "usage: poker matrix                 exact odds for all 169 x 169 matchups\n"
    "       poker categories             count every seven-card hand\n"
    "       poker field HAND [options]   HAND against --players N random hands\n"
    "       poker duel [options]         play all-in-or-fold, reading 169 shove and 169 call\n"
    "                                    chances from standard input\n\n"
    "options: --players N (1)  --stack BB (10)  --hands N (1000000)  --seed N  --threads N\n";

template <class T>
T whole(const std::string& text) {
    std::size_t used = 0;
    const long long value = std::stoll(text, &used);
    if (used != text.size() || value < 0) throw std::invalid_argument(text);
    return static_cast<T>(value);
}

void print_list(const char* key, const std::vector<std::uint64_t>& values) {
    std::printf("\"%s\":[", key);
    for (std::size_t i = 0; i < values.size(); ++i)
        std::printf("%s%llu", i ? "," : "", static_cast<unsigned long long>(values[i]));
    std::printf("]");
}

void print_average(const Average& a, double seconds) {
    const double mean = a.sum / a.n;
    std::printf("{\"n\":%llu,\"mean\":%.9f,\"error\":%.9f,\"seconds\":%.6f}\n",
                static_cast<unsigned long long>(a.n), mean,
                std::sqrt(std::max(0.0, a.squares / a.n - mean * mean) / a.n), seconds);
}

}  // namespace

int main(int argc, char** argv) try {
    const std::string command = argc > 1 ? argv[1] : "--help";
    if (command == "--help" || command == "-h") { std::cout << usage; return 0; }
    int players = 1, kind = -1;
    double stack = 10;
    std::uint64_t hands = 1'000'000, seed = 2026;
    unsigned threads = 0;
    const std::map<std::string, std::function<void(const std::string&)>> options = {
        {"--players", [&](const std::string& v) { players = whole<int>(v); }},
        {"--stack", [&](const std::string& v) { stack = std::stod(v); }},
        {"--hands", [&](const std::string& v) { hands = whole<std::uint64_t>(v); }},
        {"--seed", [&](const std::string& v) { seed = whole<std::uint64_t>(v); }},
        {"--threads", [&](const std::string& v) { threads = whole<unsigned>(v); }},
    };
    for (int i = 2; i < argc; ++i) {
        const std::string word = argv[i];
        const auto option = options.find(word);
        if (option == options.end()) {
            if (word[0] == '-' || kind >= 0) throw std::invalid_argument("unknown option " + word);
            kind = parse_kind(word);
            continue;
        }
        if (++i == argc) throw std::invalid_argument(word + " needs a value");
        try {
            option->second(argv[i]);
        } catch (const std::exception&) {
            throw std::invalid_argument(word + " cannot be '" + argv[i] + "'");
        }
    }
    if (hands < 1) throw std::invalid_argument("--hands must be at least 1");
    if (players < 1 || players > 9) throw std::invalid_argument("--players must be 1 to 9");
    if (!(stack >= 1 && stack <= 1000)) throw std::invalid_argument("--stack must be 1 to 1000");

    const auto began = std::chrono::steady_clock::now();
    const auto seconds = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(); };
    if (command == "matrix") {
        const Matrix m = all_in_matrix(threads);
        std::printf("{\"boards\":%llu,\"looked_at\":%llu,", static_cast<unsigned long long>(m.boards),
                    static_cast<unsigned long long>(m.looked_at));
        print_list("wins", m.wins);
        std::printf(",");
        print_list("ties", m.ties);
        std::printf(",\"seconds\":%.6f}\n", seconds());
    } else if (command == "categories") {
        const auto found = count_categories(threads);
        std::printf("{");
        print_list("counts", {found.begin(), found.end()});
        std::printf(",\"seconds\":%.6f}\n", seconds());
    } else if (command == "field") {
        if (kind < 0) throw std::invalid_argument("name a hand, like AKs");
        const Average a = repeat(hands, seed, threads, [&](Deck& deck) { return against_field(deck, kind, players); });
        print_average(a, seconds());
    } else if (command == "duel") {
        Ranges ranges;
        for (double& x : ranges.shove) if (!(std::cin >> x)) throw std::invalid_argument("expected 338 chances");
        for (double& x : ranges.call) if (!(std::cin >> x)) throw std::invalid_argument("expected 338 chances");
        const Average a = repeat(hands, seed, threads, [&](Deck& deck) { return duel(deck, ranges, stack); });
        print_average(a, seconds());
    } else {
        throw std::invalid_argument("unknown command " + command);
    }
    return 0;
} catch (const std::exception& error) {
    std::cerr << "poker: " << error.what() << "\n";
    return 2;
}
