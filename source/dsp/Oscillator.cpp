#include "dsp/Oscillator.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace subforge::dsp
{
namespace
{
constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

inline float nextRand01 (std::uint32_t& state) noexcept
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    if (state == 0)
        state = 0x9e3779b9u;
    return static_cast<float> (state & 0x00ffffffu) * (1.0f / 16777216.0f);
}

inline float wrap01 (float p) noexcept
{
    return p - std::floor (p);
}
} // namespace

void WavetableOscillator::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
}

void WavetableOscillator::reset (float phaseOffset, float phaseRandom, std::uint32_t& rngState) noexcept
{
    for (int i = 0; i < kMaxUnisonVoices; ++i)
    {
        // Voice 0 stays strictly phase-locked when phaseRandom == 0 for rock-solid bass transients.
        const auto spread = (i == 0) ? 0.0f : (static_cast<float> (i) * 0.16180339f);
        const auto randOff = phaseRandom > 0.0001f ? nextRand01 (rngState) * phaseRandom : 0.0f;
        phases[static_cast<std::size_t> (i)] =
            wrap01 (phaseOffset + randOff + spread * (phaseRandom > 0.01f ? 1.0f : 0.25f));
    }
}

float WavetableOscillator::applyPhaseWarp (float phase01, WarpMode mode, float amount) noexcept
{
    const auto a = juce::jlimit (0.0f, 1.0f, amount);
    if (a < 1.0e-4f)
        return phase01;

    switch (mode)
    {
        case WarpMode::off:
        case WarpMode::flip:
        case WarpMode::wavefold:
        case WarpMode::fmCross:
        case WarpMode::rmCross:
        case WarpMode::fmSub:
        case WarpMode::count:
            return phase01;

        case WarpMode::sync:
            return wrap01 (phase01 * (1.0f + a * 7.0f));

        case WarpMode::bendPlus:
        {
            const auto exp = 1.0f + a * 4.0f;
            return std::pow (phase01, exp);
        }
        case WarpMode::bendMinus:
        {
            const auto exp = 1.0f / (1.0f + a * 4.0f);
            return std::pow (phase01, exp);
        }
        case WarpMode::bendPlusMinus:
        {
            const auto x = phase01 * 2.0f - 1.0f;
            const auto sign = x < 0.0f ? -1.0f : 1.0f;
            const auto exp = 1.0f + a * 3.5f;
            return 0.5f * (1.0f + sign * std::pow (std::abs (x), exp));
        }
        case WarpMode::pwm:
        {
            const auto split = std::max (0.05f, 1.0f - a * 0.90f);
            return phase01 < split ? (phase01 / split) : 0.0f;
        }
        case WarpMode::asym:
        {
            const auto mid = 0.5f + a * 0.44f;
            if (phase01 < mid)
                return 0.5f * (phase01 / mid);
            return 0.5f + 0.5f * ((phase01 - mid) / std::max (0.02f, 1.0f - mid));
        }
        case WarpMode::mirror:
        {
            const auto p = wrap01 (phase01 * (1.0f + a * 3.0f));
            return p < 0.5f ? (p * 2.0f) : (2.0f - p * 2.0f);
        }
        case WarpMode::quantize:
        {
            const auto steps = 64.0f - a * 58.0f; // 64 down to 6 steps
            return std::floor (phase01 * steps) / steps;
        }
    }
    return phase01;
}

float WavetableOscillator::applyAmpWarp (float sample, float phase01, WarpMode mode, float amount) noexcept
{
    const auto a = juce::jlimit (0.0f, 1.0f, amount);
    if (a < 1.0e-4f)
        return sample;

    if (mode == WarpMode::flip)
        return phase01 < (a * 0.95f) ? -sample : sample;

    if (mode == WarpMode::wavefold)
        return std::sin (sample * (1.0f + a * 5.5f) * (std::numbers::pi_v<float> * 0.5f));

    return sample;
}

void WavetableOscillator::processSample (const Wavetable& table, const OscParams& params, float baseHz, float fmCrossIn,
                                         float fmSubIn, float& outL, float& outR, float& outCenter) noexcept
{
    outL = 0.0f;
    outR = 0.0f;
    outCenter = 0.0f;
    if (! params.enabled || params.level <= 1.0e-5f)
        return;

    const auto nVoices = juce::jlimit (1, kMaxUnisonVoices, params.unisonVoices);
    const auto pitchMul = std::pow (2.0f, params.pitchSemi / 12.0f);
    const auto oscHz = std::clamp (baseHz * pitchMul, 5.0f, static_cast<float> (sampleRate * 0.45));
    const auto baseInc = oscHz / static_cast<float> (sampleRate);

    // Subtle energy compensation for stacked unison voices.
    const auto gainNorm = params.level / std::sqrt (static_cast<float> (nVoices));
    const auto panAngle = (params.pan + 1.0f) * 0.25f * std::numbers::pi_v<float>;
    const auto panL = std::cos (panAngle);
    const auto panR = std::sin (panAngle);

    float fmMod = 0.0f;
    if (params.warpMode == WarpMode::fmCross)
        fmMod = fmCrossIn * params.warpAmount * 0.48f;
    else if (params.warpMode == WarpMode::fmSub)
        fmMod = fmSubIn * params.warpAmount * 0.48f;

    const bool rmActive = params.warpMode == WarpMode::rmCross && params.warpAmount > 1.0e-4f;

    float sumL = 0.0f;
    float sumR = 0.0f;
    for (int v = 0; v < nVoices; ++v)
    {
        float normPos = 0.0f; // -1..+1 across unison spread
        if (nVoices > 1)
            normPos = (2.0f * static_cast<float> (v) / static_cast<float> (nVoices - 1)) - 1.0f;

        float detuneSemi = normPos * params.unisonDetune * 1.15f;
        if (params.stack == UnisonStack::octave && (v % 3 == 2))
            detuneSemi += 12.0f;
        else if (params.stack == UnisonStack::fifth && (v % 3 == 2))
            detuneSemi += 7.0f;

        const auto voiceInc = baseInc * std::pow (2.0f, detuneSemi / 12.0f);
        auto& ph = phases[static_cast<std::size_t> (v)];
        const auto readPhase = wrap01 (applyPhaseWarp (ph, params.warpMode, params.warpAmount) + fmMod);

        const auto effectiveInc =
            params.warpMode == WarpMode::sync ? voiceInc * (1.0f + params.warpAmount * 7.0f) : voiceInc;
        const auto mip = Wavetable::mipForIncrement (effectiveInc);
        auto s = table.sampleMorphed (mip, params.wtPos, readPhase);
        s = applyAmpWarp (s, ph, params.warpMode, params.warpAmount);
        if (rmActive)
            s = s * (1.0f - params.warpAmount) + (s * fmCrossIn) * params.warpAmount;

        // Advance phase.
        ph = wrap01 (ph + voiceInc);

        const auto isCenter = (nVoices == 1) || (params.stack == UnisonStack::center && v == nVoices / 2);
        const auto voiceGain = isCenter ? 1.0f : (0.25f + 0.75f * params.unisonBlend);
        const auto vPan = std::clamp (normPos * params.unisonWidth, -1.0f, 1.0f);
        const auto vl = std::sqrt (0.5f * (1.0f - vPan));
        const auto vr = std::sqrt (0.5f * (1.0f + vPan));

        sumL += s * voiceGain * vl;
        sumR += s * voiceGain * vr;
        if (v == 0)
            outCenter = s;
    }

    outL = sumL * gainNorm * panL * 1.41421356f;
    outR = sumR * gainNorm * panR * 1.41421356f;
}

// ---------------------------------------------------------------------------------------------------------------------
void SubOscillator::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
}

void SubOscillator::reset (float phaseOffset) noexcept
{
    phase = wrap01 (phaseOffset);
}

float SubOscillator::processSample (float freqHz, SubShape shape, float drive) noexcept
{
    const auto inc =
        std::clamp (freqHz, 8.0f, static_cast<float> (sampleRate * 0.45)) / static_cast<float> (sampleRate);
    const auto p = phase;
    phase = wrap01 (phase + inc);

    float s = 0.0f;
    switch (shape)
    {
        case SubShape::sine:
            s = std::sin (kTwoPi * p);
            break;
        case SubShape::triangle:
            s = 1.0f - 4.0f * std::abs (std::round (p - 0.25f) - (p - 0.25f));
            break;
        case SubShape::saw:
            s = 2.0f * p - 1.0f;
            break;
        case SubShape::square:
            s = p < 0.5f ? 0.9f : -0.9f;
            break;
        case SubShape::warmHarmonic:
            s = 0.82f * std::sin (kTwoPi * p) + 0.28f * std::sin (2.0f * kTwoPi * p) +
                0.10f * std::sin (3.0f * kTwoPi * p);
            break;
        case SubShape::saturated808:
            s = std::tanh (std::sin (kTwoPi * p) * 2.4f + 0.22f * std::sin (2.0f * kTwoPi * p));
            break;
        case SubShape::count:
            break;
    }

    if (drive > 0.001f)
        s = std::tanh (s * (1.0f + drive * 4.5f));
    return s;
}

// ---------------------------------------------------------------------------------------------------------------------
void NoiseOscillator::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
}

void NoiseOscillator::trigger() noexcept
{
    clickEnv = 1.0f;
    clickPhase = 0.0f;
}

float NoiseOscillator::nextWhite() noexcept
{
    return nextRand01 (rng) * 2.0f - 1.0f;
}

void NoiseOscillator::processSample (NoiseType type, float color, float& outL, float& outR) noexcept
{
    const auto wL = nextWhite();
    const auto wR = nextWhite();
    const auto c = juce::jlimit (0.05f, 0.98f, color);

    switch (type)
    {
        case NoiseType::white:
            outL = wL;
            outR = wR;
            break;
        case NoiseType::pink:
            b0 = 0.99765f * b0 + wL * 0.0990460f;
            b1 = 0.96300f * b1 + wL * 0.2965164f;
            b2 = 0.57000f * b2 + wL * 1.0526913f;
            outL = (b0 + b1 + b2 + wL * 0.1848f) * 0.24f;
            outR = (b0 + b1 + b2 + wR * 0.1848f) * 0.24f;
            break;
        case NoiseType::brown:
            lp = std::clamp (lp + wL * 0.04f, -1.0f, 1.0f);
            outL = lp;
            outR = lp * 0.95f + wR * 0.05f;
            break;
        case NoiseType::airBright:
        {
            const auto hp = wL - hpPrev;
            hpPrev = wL;
            outL = hp * 0.6f;
            outR = (wR - hpPrev) * 0.6f;
            break;
        }
        case NoiseType::metallicGrit:
        {
            clickPhase = wrap01 (clickPhase + (400.0f + c * 3200.0f) / static_cast<float> (sampleRate));
            const auto ring = std::sin (kTwoPi * clickPhase);
            outL = wL * ring * 1.2f;
            outR = wR * ring * 1.2f;
            break;
        }
        case NoiseType::subClick:
        {
            const auto decay = std::exp (-1.0f / (static_cast<float> (sampleRate) * (0.002f + c * 0.015f)));
            clickEnv *= decay;
            clickPhase = wrap01 (clickPhase + (1400.0f * clickEnv + 180.0f) / static_cast<float> (sampleRate));
            const auto click = (std::sin (kTwoPi * clickPhase) * 0.7f + wL * 0.3f) * clickEnv;
            outL = click;
            outR = click;
            return;
        }
        case NoiseType::count:
            outL = 0.0f;
            outR = 0.0f;
            return;
    }

    // Simple 1-pole colour tilt.
    lp += c * ((outL + outR) * 0.5f - lp);
    outL = outL * c + lp * (1.0f - c);
    outR = outR * c + lp * (1.0f - c);
}
} // namespace subforge::dsp
