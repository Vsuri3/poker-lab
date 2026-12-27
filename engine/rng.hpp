// Random numbers. Every block of work gets a private generator made from the seed and its own
// number, so the results never depend on how the work was split between threads.
#pragma once

#include <array>
#include <cstdint>

namespace poker {

// SplitMix64, used here to turn one number into a well mixed starting state.
class SplitMix64 {
public:
    explicit SplitMix64(std::uint64_t seed) : state_(seed) {}

    std::uint64_t operator()() {
        std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

private:
    std::uint64_t state_;
};

// xoshiro256++ by Blackman and Vigna: four words of state and a handful of shifts per flip.
class Xoshiro256 {
public:
    explicit Xoshiro256(const std::array<std::uint64_t, 4>& state) : s_(state) {}

    Xoshiro256(std::uint64_t seed, std::uint64_t stream) {
        SplitMix64 outer(seed);
        SplitMix64 mix(outer() ^ (stream * 0xD1342543DE82EF95ULL));
        for (auto& word : s_) word = mix();
    }

    std::uint64_t operator()() {
        const std::uint64_t result = rotl(s_[0] + s_[3], 23) + s_[0];
        const std::uint64_t t = s_[1] << 17;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = rotl(s_[3], 45);
        return result;
    }

private:
    static std::uint64_t rotl(std::uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
    std::array<std::uint64_t, 4> s_{};
};

// A whole number from 0 to n - 1, by multiplying instead of dividing.
template <class Rng>
std::uint32_t below(Rng& rng, std::uint32_t n) {
    return static_cast<std::uint32_t>(((rng() >> 32) * n) >> 32);
}

}  // namespace poker
