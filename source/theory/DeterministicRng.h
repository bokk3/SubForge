#pragma once

#include <cstdint>

namespace subforge::theory
{
// Deterministic, real-time safe, zero-allocation PRNG (SplitMix64-seeded xoshiro128**).
// Guarantees identical musical patterns for identical seeds across platforms and compilers.
class DeterministicRng
{
public:
    explicit DeterministicRng (std::uint32_t seedValue = 0x5f01b455u) noexcept { seed (seedValue); }

    void seed (std::uint32_t seedValue) noexcept
    {
        std::uint64_t x = static_cast<std::uint64_t> (seedValue) ^ 0x9e3779b97f4a7c15ull;
        auto nextSplit = [&x]() noexcept -> std::uint64_t
        {
            x += 0x9e3779b97f4a7c15ull;
            std::uint64_t z = x;
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
            return z ^ (z >> 31);
        };
        const auto a = nextSplit();
        const auto b = nextSplit();
        s[0] = static_cast<std::uint32_t> (a & 0xffffffffu);
        s[1] = static_cast<std::uint32_t> (a >> 32);
        s[2] = static_cast<std::uint32_t> (b & 0xffffffffu);
        s[3] = static_cast<std::uint32_t> (b >> 32);
        if ((s[0] | s[1] | s[2] | s[3]) == 0u)
            s[0] = 0x6d2b79f5u;
    }

    std::uint32_t nextU32() noexcept
    {
        const std::uint32_t result = rotl (s[1] * 5u, 7) * 9u;
        const std::uint32_t t = s[1] << 9;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl (s[3], 11);
        return result;
    }

    // Uniform float in [0, 1).
    float nextFloat() noexcept { return static_cast<float> (nextU32() >> 8) * (1.0f / 16777216.0f); }

    // Uniform float in [minVal, maxVal].
    float nextRange (float minVal, float maxVal) noexcept { return minVal + nextFloat() * (maxVal - minVal); }

    // Uniform integer in [minInclusive, maxInclusive].
    int nextInt (int minInclusive, int maxInclusive) noexcept
    {
        if (maxInclusive <= minInclusive)
            return minInclusive;
        const auto span = static_cast<std::uint32_t> (maxInclusive - minInclusive + 1);
        return minInclusive + static_cast<int> (nextU32() % span);
    }

    bool nextChance (float probability01) noexcept
    {
        if (probability01 <= 0.0f)
            return false;
        if (probability01 >= 1.0f)
            return true;
        return nextFloat() < probability01;
    }

    // Stateless deterministic hash for per-step probability checks on the audio thread.
    static float hashToFloat (std::uint32_t seedValue, std::uint32_t stepIndex, std::uint32_t cycleIndex) noexcept
    {
        std::uint32_t h = seedValue ^ (stepIndex * 0x9e3779b1u) ^ (cycleIndex * 0x85ebca77u);
        h ^= h >> 16;
        h *= 0x7feb352du;
        h ^= h >> 15;
        h *= 0x846ca68bu;
        h ^= h >> 16;
        return static_cast<float> (h >> 8) * (1.0f / 16777216.0f);
    }

private:
    static constexpr std::uint32_t rotl (std::uint32_t x, int k) noexcept { return (x << k) | (x >> (32 - k)); }

    std::uint32_t s[4] { 0x12345678u, 0x9abcdef0u, 0x0fedcba9u, 0x87654321u };
};
} // namespace subforge::theory
