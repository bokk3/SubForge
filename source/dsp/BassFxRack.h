#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace subforge::dsp
{
enum class DistMode : std::uint8_t
{
    softTube = 0,
    hardClip,
    sineFold,
    asymFuzz,
    diodeRectify,
    bitCrush,
    count
};

inline juce::StringArray distModeNames()
{
    return { "Soft Tube", "Hard Clip", "Sine Fold", "Asym Fuzz", "Diode", "Bitcrush" };
}

struct FxParams
{
    // 1. Distortion
    bool distOn = true;
    DistMode distMode = DistMode::softTube;
    float distDrive = 0.25f; // 0..1
    float distTone = 0.65f;  // 0..1
    float distMix = 0.45f;   // 0..1

    // 2. Multiband OTT Compressor
    bool ottOn = true;
    float ottDepth = 0.35f;  // 0..1
    float ottTime = 0.35f;   // 0..1
    float ottLowGain = 0.0f; // -12..+12 dB
    float ottMidGain = 0.0f;
    float ottHighGain = 0.0f;

    // 3. Bass-Safe Hyper / Dimension Chorus
    bool chorusOn = false;
    float chorusRate = 0.65f;  // Hz
    float chorusDepth = 0.45f; // 0..1
    float chorusMix = 0.30f;   // 0..1

    // 4. 6-Stage Phaser / Flanger
    bool phaserOn = false;
    float phaserRate = 0.4f;  // Hz
    float phaserDepth = 0.6f; // 0..1
    float phaserFeedback = 0.55f;
    float phaserMix = 0.4f;

    // 5. Bass EQ + Sub-Safe Mono Maker
    bool eqOn = true;
    float eqLowDb = 1.5f;       // -12..+12 dB @ 80 Hz
    float eqMidFreq = 650.0f;   // 150..4000 Hz
    float eqMidDb = 0.0f;       // -12..+12 dB
    float eqHighDb = 1.0f;      // -12..+12 dB @ 5 kHz
    float monoBelowHz = 120.0f; // 0 (off) or 40..300 Hz sub mono maker!

    // 6. High-Passed Space (Short Bass Room + Stereo Slap Delay)
    bool spaceOn = false;
    float spaceSize = 0.35f;  // 0..1
    float spaceDecay = 0.35f; // 0..1
    float spaceMix = 0.18f;   // 0..1

    // Output protection soft limiter
    bool limiterOn = true;
};

// 6-slot bassline mastering & sound-design FX rack (real-time safe, zero heap allocation in process).
class BassFxRack
{
public:
    BassFxRack();

    void prepare (double newSampleRate) noexcept;
    void reset() noexcept;

    void processSample (const FxParams& p, float& left, float& right) noexcept;

    // Live 3-band OTT level telemetry (0..1) for the FX Rack UI meters.
    float getOttBandLevel (int band) const noexcept
    {
        return ottBandMeters[static_cast<std::size_t> (juce::jlimit (0, 2, band))].load (std::memory_order_relaxed);
    }

private:
    struct OnePole
    {
        float z = 0.0f;
        float lp (float x, float a) noexcept
        {
            z += a * (x - z);
            return z;
        }
        void reset() noexcept { z = 0.0f; }
    };

    struct Allpass1
    {
        float z = 0.0f;
        float process (float x, float coeff) noexcept
        {
            const auto y = -x + z;
            z = x + coeff * y;
            return y;
        }
        void reset() noexcept { z = 0.0f; }
    };

    static constexpr int kDelaySize = 16384;
    static constexpr int kDelayMask = kDelaySize - 1;

    double sampleRate = 48000.0;

    // Distortion tone & bitcrush state
    std::array<OnePole, 2> distToneLp {};
    std::array<float, 2> crushHold { 0.0f, 0.0f };
    float crushPhase = 0.0f;

    // OTT 3-band crossover + envelopes (L/R)
    std::array<OnePole, 2> ottLo1 {}, ottLo2 {}, ottHi1 {}, ottHi2 {};
    std::array<float, 3> ottEnv { 0.01f, 0.01f, 0.01f };
    std::array<std::atomic<float>, 3> ottBandMeters {};

    // Chorus / Dimension (heap-backed in constructor so stack footprint stays small)
    std::vector<float> chorusBuf;
    int chorusWrite = 0;
    float chorusLfo = 0.0f;
    std::array<OnePole, 2> chorusHp {};

    // 6-stage Phaser
    std::array<std::array<Allpass1, 6>, 2> phaserAp {};
    std::array<float, 2> phaserFb { 0.0f, 0.0f };
    float phaserLfo = 0.0f;

    // Bass EQ + 2-pole Side Mono Maker
    std::array<OnePole, 2> eqLoLp {}, eqHiLp {}, eqMidA {}, eqMidB {};
    OnePole monoSideHp1 {}, monoSideHp2 {};

    // High-passed Space (2-tap stereo slap + FDN-style tank)
    std::vector<float> spaceBuf;
    int spaceWrite = 0;
    std::array<OnePole, 2> spaceHp {}, spaceDamp {};

    // Output limiter envelope
    float limEnv = 1.0f;
};
} // namespace subforge::dsp
