#pragma once

#include "dsp/Filter.h"
#include "dsp/Modulators.h"

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace subforge::dsp
{
inline constexpr int kNumFxSlots = 10;

// Reorderable 10-Module Serum 1 + Vital FX Rack! (Indices 0..8 preserved for backward compatibility.)
enum class FxSlotId : std::uint8_t
{
    distortion = 0,
    ott,
    hyperDimension,
    flanger,
    phaser,
    delay,
    reverb,
    eq,
    fxFilter,
    trueChorus,
    count
};

inline juce::String fxSlotName (FxSlotId id)
{
    switch (id)
    {
        case FxSlotId::distortion:
            return "DISTORTION";
        case FxSlotId::ott:
            return "COMPRESSOR";
        case FxSlotId::hyperDimension:
            return "HYPER / DIM";
        case FxSlotId::flanger:
            return "FLANGER";
        case FxSlotId::phaser:
            return "PHASER";
        case FxSlotId::delay:
            return "DELAY";
        case FxSlotId::reverb:
            return "REVERB";
        case FxSlotId::eq:
            return "EQ + MONO";
        case FxSlotId::fxFilter:
            return "FX FILTER";
        case FxSlotId::trueChorus:
            return "CHORUS";
        case FxSlotId::count:
            break;
    }
    return "FX";
}

enum class DistMode : std::uint8_t
{
    softTube = 0,
    hardClip,
    sineFold,
    asymFuzz,
    diodeRectify,
    bitCrush,
    downsample,
    zeroSquare,
    tapeSat,
    linearFold,
    stompBox,
    xShaper,
    count
};

inline juce::StringArray distModeNames()
{
    return { "Soft Tube",  "Hard Clip", "Sine Fold", "Asym Fuzz", "Diode",     "Bitcrush",
             "Downsample", "Zero Sqr",  "Tape Sat",  "Lin Fold",  "Stomp Box", "X-Shaper" };
}

enum class EqBandMode : std::uint8_t
{
    shelf = 0,
    cut,
    peak,
    count
};

inline juce::StringArray eqLowModeNames()
{
    return { "Low Shelf", "High Pass", "Peak" };
}

inline juce::StringArray eqHighModeNames()
{
    return { "High Shelf", "Low Pass", "Peak" };
}

enum class DelayMode : std::uint8_t
{
    normal = 0,
    pingPong,
    midSide,
    count
};

inline juce::StringArray delayModeNames()
{
    return { "Stereo", "Ping-Pong", "Mid-Side" };
}

struct FxParams
{
    // Dynamic signal-chain order (Serum / Vital drag-to-reorder!)
    std::array<FxSlotId, kNumFxSlots> order { FxSlotId::distortion, FxSlotId::ott,     FxSlotId::hyperDimension,
                                              FxSlotId::trueChorus, FxSlotId::flanger, FxSlotId::phaser,
                                              FxSlotId::delay,      FxSlotId::reverb,  FxSlotId::eq,
                                              FxSlotId::fxFilter };

    // 1. Distortion (12 modes + Pre/Post Resonant Filter)
    bool distOn = true;
    DistMode distMode = DistMode::softTube;
    float distDrive = 0.25f;
    float distTone = 0.72f;
    float distFilterQ = 0.25f; // Serum Distortion filter Q / resonance
    float distMix = 0.45f;
    bool distPreFilter = false; // false = Post-filter, true = Pre-filter (Serum!)

    // 2. Compressor / Multiband OTT (Serum Compressor parity!)
    bool ottOn = true;
    bool compMultiband = true; // true = Multiband OTT, false = Single-band Studio Compressor
    float compThresholdDb = -14.0f;
    float compRatio = 4.0f;
    float compGainDb = 0.0f;
    float ottDepth = 0.35f;
    float ottTime = 0.35f;
    float ottLowGain = 0.0f;
    float ottMidGain = 0.0f;
    float ottHighGain = 0.0f;

    // 3. Hyper / Dimension (Serum iconic unison detune + stereo dimension expander!)
    bool chorusOn = false;
    float chorusRate = 0.65f;
    float chorusDepth = 0.45f;
    float chorusMix = 0.30f;
    float dimSize = 0.35f; // Dimension expander size
    float dimMix = 0.25f;  // Dimension expander mix

    // 4. Dedicated Stereo Chorus (Serum 1 Chorus module, separate from Hyper/Dimension!)
    bool trueChorusOn = false;
    float trueChorusRate = 0.55f;
    float trueChorusDelay1Ms = 6.5f;
    float trueChorusDelay2Ms = 11.5f;
    float trueChorusDepth = 0.45f;
    float trueChorusFeedback = 0.20f;
    float trueChorusLpfHz = 9500.0f;
    float trueChorusMix = 0.40f;

    // 5. Stereo Flanger
    bool flangerOn = false;
    float flangerRate = 0.45f;
    float flangerDepth = 0.55f;
    float flangerFeedback = 0.55f;
    float flangerPhase = 0.25f;
    float flangerMix = 0.40f;

    // 6. 8-Stage Stereo Phaser
    bool phaserOn = false;
    float phaserRate = 0.40f;
    float phaserDepth = 0.60f;
    float phaserFeedback = 0.55f;
    float phaserMix = 0.40f;

    // 7. Tempo-Synced Stereo Delay (Normal / Ping-Pong / Mid-Side)
    bool delayOn = false;
    DelayMode delayMode = DelayMode::pingPong;
    LfoSyncRate delaySyncL = LfoSyncRate::eighthDot;
    LfoSyncRate delaySyncR = LfoSyncRate::quarter;
    float delayFeedback = 0.42f;
    float delayFilter = 0.65f;
    float delayMix = 0.25f;

    // 8. Studio 4-Line FDN Reverb (Plate / Hall + Spin Modulation!)
    bool reverbOn = false;
    bool reverbHall = false; // false = Plate, true = Hall (Serum Reverb mode)
    float reverbSize = 0.48f;
    float reverbDecay = 0.50f;
    float reverbPreDelay = 0.02f; // 0..0.15 s
    float reverbDamp = 0.45f;
    float reverbLowCut = 200.0f; // High-pass so reverb never muddies the sub!
    float reverbSpin = 0.35f;    // Chorus spin rate inside FDN
    float reverbSpinDepth = 0.25f;
    float reverbMix = 0.22f;

    // 9. 3-Band Parametric EQ (Selectable Band Shapes + Sub-Safe Mono Maker + Output Limiter)
    bool eqOn = true;
    EqBandMode eqLowMode = EqBandMode::shelf;
    float eqLowFreq = 90.0f;
    float eqLowDb = 1.5f;
    float eqMidFreq = 650.0f;
    float eqMidQ = 1.0f;
    float eqMidDb = 0.0f;
    EqBandMode eqHighMode = EqBandMode::shelf;
    float eqHighFreq = 4500.0f;
    float eqHighDb = 1.0f;
    float monoBelowHz = 120.0f;
    bool limiterOn = true;

    // 10. FX Filter (3rd multi-mode filter right in the FX rack!)
    FilterParams fxFilter {};
};

// Reorderable 9-slot Serum 1 + Vital mastering & sound-design FX rack (zero heap alloc in processSample).
class BassFxRack
{
public:
    BassFxRack();

    void prepare (double newSampleRate) noexcept;
    void reset() noexcept;

    void processSample (const FxParams& p, double bpm, float& left, float& right) noexcept;

    // Live 3-band OTT level telemetry (0..1) for the FX Rack UI meters.
    float getOttBandLevel (int band) const noexcept
    {
        return ottBandMeters[static_cast<std::size_t> (juce::jlimit (0, 2, band))].load (std::memory_order_relaxed);
    }

    // Approximate EQ curve response (dB) for interactive EQ curve visualization.
    static float eqResponseDb (const FxParams& p, float freqHz) noexcept;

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

    void runDistortion (const FxParams& p, float& left, float& right) noexcept;
    void runOtt (const FxParams& p, float& left, float& right) noexcept;
    void runHyperDimension (const FxParams& p, float& left, float& right) noexcept;
    void runTrueChorus (const FxParams& p, float& left, float& right) noexcept;
    void runFlanger (const FxParams& p, float& left, float& right) noexcept;
    void runPhaser (const FxParams& p, float& left, float& right) noexcept;
    void runDelay (const FxParams& p, double bpm, float& left, float& right) noexcept;
    void runReverb (const FxParams& p, float& left, float& right) noexcept;
    void runEq (const FxParams& p, float& left, float& right) noexcept;
    void runFxFilter (const FxParams& p, float& left, float& right) noexcept;

    static constexpr int kShortBufSize = 16384;
    static constexpr int kShortBufMask = kShortBufSize - 1;
    static constexpr int kDelayBufSize = 131072; // up to ~2.7 seconds stereo delay @ 48 kHz!
    static constexpr int kDelayBufMask = kDelayBufSize - 1;
    static constexpr int kFdnSize = 8192;
    static constexpr int kFdnMask = kFdnSize - 1;

    double sampleRate = 48000.0;

    // 1. Distortion (+ resonant SVF state for Pre/Post Q)
    std::array<OnePole, 2> distToneLp {};
    std::array<float, 2> distSvfIc1 { 0.0f, 0.0f };
    std::array<float, 2> distSvfIc2 { 0.0f, 0.0f };
    std::array<float, 2> crushHold { 0.0f, 0.0f };
    float crushPhase = 0.0f;

    // 2. Compressor / OTT 3-band
    std::array<OnePole, 2> ottLo1 {}, ottLo2 {}, ottHi1 {}, ottHi2 {};
    std::array<float, 3> ottEnv { 0.01f, 0.01f, 0.01f };
    float singleCompEnv = 0.01f;
    std::array<std::atomic<float>, 3> ottBandMeters {};

    // 3. Hyper / Dimension
    std::vector<float> chorusBuf;
    int chorusWrite = 0;
    float chorusLfo = 0.0f;
    std::array<OnePole, 2> chorusHp {};

    // 4. Dedicated Serum Chorus
    std::vector<float> trueChorusBuf;
    int trueChorusWrite = 0;
    float trueChorusLfo = 0.0f;
    std::array<float, 2> trueChorusFb { 0.0f, 0.0f };
    std::array<OnePole, 2> trueChorusLp {};

    // 5. Flanger
    std::vector<float> flangerBuf;
    int flangerWrite = 0;
    float flangerLfo = 0.0f;
    std::array<float, 2> flangerFb { 0.0f, 0.0f };

    // 6. 8-Stage Phaser
    std::array<std::array<Allpass1, 8>, 2> phaserAp {};
    std::array<float, 2> phaserFb { 0.0f, 0.0f };
    float phaserLfo = 0.0f;

    // 7. Tempo-Synced Stereo Delay
    std::vector<float> delayBuf;
    int delayWrite = 0;
    std::array<OnePole, 2> delayLp {}, delayHp {};

    // 8. 4-Line Hadamard FDN Studio Reverb (+ Spin LFO)
    std::vector<float> fdnBuf;      // 4 * kFdnSize
    std::vector<float> preDelayBuf; // 2 * kShortBufSize
    int fdnWrite = 0;
    int preDelayWrite = 0;
    float reverbSpinPhase = 0.0f;
    std::array<OnePole, 4> fdnDamp {};
    std::array<OnePole, 2> revHp {};

    // 9. Bass EQ + 2-Pole Side Mono Maker
    std::array<OnePole, 2> eqLoLp {}, eqLoLp2 {}, eqHiLp {}, eqHiLp2 {}, eqMidA {}, eqMidB {};
    OnePole monoSideHp1 {}, monoSideHp2 {};

    // 10. FX Filter
    BassFilter fxFilter;

    // Output limiter
    float limEnv = 1.0f;
};
} // namespace subforge::dsp
