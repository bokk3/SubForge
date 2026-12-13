#include "dsp/Filter.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace subforge::dsp
{
namespace
{
constexpr float kPi = std::numbers::pi_v<float>;
} // namespace

void BassFilter::SvfStage::process (float in, float g, float k, float& lp, float& bp, float& hp) noexcept
{
    const auto a1 = 1.0f / (1.0f + g * (g + k));
    const auto a2 = g * a1;
    const auto a3 = g * a2;
    const auto v3 = in - ic2;
    const auto v1 = a1 * ic1 + a2 * v3;
    const auto v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    lp = v2;
    bp = v1;
    hp = in - k * v1 - v2;
}

BassFilter::BassFilter()
    : combBuf (static_cast<std::size_t> (2 * kCombBufSize), 0.0f)
{
}

void BassFilter::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
    reset();
}

void BassFilter::reset() noexcept
{
    std::fill (combBuf.begin(), combBuf.end(), 0.0f);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto c = static_cast<std::size_t> (ch);
        stage1[c].reset();
        stage2[c].reset();
        stage3[c].reset();
        combWrite[c] = 0;
        combDamp[c] = 0.0f;
    }
}

float BassFilter::processChannel (int ch, const FilterParams& p, float x) noexcept
{
    const auto c = static_cast<std::size_t> (ch);
    const auto sr = static_cast<float> (sampleRate);
    const auto fc = std::clamp (p.cutoffHz, 20.0f, sr * 0.45f);
    const auto g = std::tan (kPi * fc / sr);
    const auto res = juce::jlimit (0.0f, 0.98f, p.resonance);
    const auto k = 2.0f - 1.94f * res;

    // Input saturation drive (musical bass warmth).
    const auto driveGain = 1.0f + p.drive * 6.5f;
    const auto driven = p.drive > 0.005f ? std::tanh (x * driveGain) : x;

    float lp1 = 0.0f, bp1 = 0.0f, hp1 = 0.0f;
    float lp2 = 0.0f, bp2 = 0.0f, hp2 = 0.0f;
    float out = driven;

    switch (p.type)
    {
        case FilterType::lp12:
            stage1[c].process (driven, g, k, lp1, bp1, hp1);
            out = lp1;
            break;

        case FilterType::lp24:
        {
            const auto kStage = 2.0f - 1.82f * res;
            stage1[c].process (driven, g, kStage, lp1, bp1, hp1);
            stage2[c].process (std::tanh (lp1 * (1.0f + p.drive * 1.5f)), g, kStage, lp2, bp2, hp2);
            out = lp2;
            break;
        }

        case FilterType::acid18:
        {
            // TB-303 squelchy asymmetric diode-ladder feel.
            const auto kAcid = 2.0f - 1.92f * res;
            stage1[c].process (driven + 0.15f * res * stage2[c].ic1, g, kAcid, lp1, bp1, hp1);
            const auto mid = std::tanh (lp1 * (1.4f + p.drive * 2.5f));
            stage2[c].process (mid, g * 1.15f, kAcid * 0.85f, lp2, bp2, hp2);
            out = lp2 + 0.35f * bp2 * res;
            break;
        }

        case FilterType::hp12:
            stage1[c].process (driven, g, k, lp1, bp1, hp1);
            out = hp1;
            break;

        case FilterType::hp24:
        {
            const auto kStage = 2.0f - 1.82f * res;
            stage1[c].process (driven, g, kStage, lp1, bp1, hp1);
            stage2[c].process (hp1, g, kStage, lp2, bp2, hp2);
            out = hp2;
            break;
        }

        case FilterType::bp12:
            stage1[c].process (driven, g, k, lp1, bp1, hp1);
            out = bp1;
            break;

        case FilterType::bp24:
        {
            const auto kStage = 2.0f - 1.75f * res;
            stage1[c].process (driven, g, kStage, lp1, bp1, hp1);
            stage2[c].process (bp1, g, kStage, lp2, bp2, hp2);
            out = bp2 * 1.25f;
            break;
        }

        case FilterType::notch:
            stage1[c].process (driven, g, k, lp1, bp1, hp1);
            out = lp1 + hp1;
            break;

        case FilterType::dualNotch:
        {
            // Classic neuro bass dual spaced moving notches.
            const auto spread = 1.25f + p.morph * 2.2f;
            const auto fLo = std::clamp (fc / spread, 25.0f, sr * 0.44f);
            const auto fHi = std::clamp (fc * spread, 25.0f, sr * 0.44f);
            const auto gLo = std::tan (kPi * fLo / sr);
            const auto gHi = std::tan (kPi * fHi / sr);
            const auto kNotch = 2.0f - 1.78f * res;
            stage1[c].process (driven, gLo, kNotch, lp1, bp1, hp1);
            stage2[c].process (lp1 + hp1, gHi, kNotch, lp2, bp2, hp2);
            out = lp2 + hp2;
            break;
        }

        case FilterType::combPlus:
        case FilterType::combMinus:
        {
            const auto delaySamples =
                std::clamp (sr / std::max (25.0f, fc), 2.0f, static_cast<float> (kCombBufSize - 4));
            const auto readPos = static_cast<float> (combWrite[c]) - delaySamples;
            const auto i0 = static_cast<int> (std::floor (readPos));
            const auto frac = readPos - static_cast<float> (i0);
            const auto* chBuf = combBuf.data() + c * static_cast<std::size_t> (kCombBufSize);
            auto* chBufMut = combBuf.data() + c * static_cast<std::size_t> (kCombBufSize);
            const auto s0 = chBuf[static_cast<std::size_t> (i0 & kCombMask)];
            const auto s1 = chBuf[static_cast<std::size_t> ((i0 + 1) & kCombMask)];
            const auto delayed = s0 + frac * (s1 - s0);
            const auto dampCoeff = 0.25f + (1.0f - p.morph) * 0.7f;
            combDamp[c] += dampCoeff * (delayed - combDamp[c]);

            const auto sign = p.type == FilterType::combPlus ? 1.0f : -1.0f;
            const auto fb = sign * (0.15f + res * 0.80f);
            const auto writeVal = std::tanh (driven + combDamp[c] * fb);
            chBufMut[static_cast<std::size_t> (combWrite[c])] = writeVal;
            combWrite[c] = (combWrite[c] + 1) & kCombMask;
            out = writeVal;
            break;
        }

        case FilterType::formantVowel:
        {
            // 3-band parallel vocal formant filter morphing A -> E -> I -> O -> U, scaled by cutoff.
            constexpr float f1[] { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
            constexpr float f2[] { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
            constexpr float f3[] { 2440.0f, 2480.0f, 3010.0f, 2410.0f, 2240.0f };
            const auto seg = juce::jlimit (0.0f, 0.999f, p.morph) * 4.0f;
            const auto idx = static_cast<int> (seg);
            const auto t = seg - static_cast<float> (idx);
            const auto shift = std::clamp (fc / 1000.0f, 0.35f, 2.8f);
            const auto c1 = std::clamp ((f1[idx] + (f1[idx + 1] - f1[idx]) * t) * shift, 80.0f, sr * 0.42f);
            const auto c2 = std::clamp ((f2[idx] + (f2[idx + 1] - f2[idx]) * t) * shift, 120.0f, sr * 0.43f);
            const auto c3 = std::clamp ((f3[idx] + (f3[idx + 1] - f3[idx]) * t) * shift, 200.0f, sr * 0.44f);
            const auto kForm = 0.55f - 0.40f * res;

            float aLp = 0.0f, aBp = 0.0f, aHp = 0.0f;
            float bLp = 0.0f, bBp = 0.0f, bHp = 0.0f;
            float cLp = 0.0f, cBp = 0.0f, cHp = 0.0f;
            stage1[c].process (driven, std::tan (kPi * c1 / sr), kForm, aLp, aBp, aHp);
            stage2[c].process (driven, std::tan (kPi * c2 / sr), kForm, bLp, bBp, bHp);
            stage3[c].process (driven, std::tan (kPi * c3 / sr), kForm * 1.2f, cLp, cBp, cHp);
            out = (aBp * 1.15f + bBp * 0.95f + cBp * 0.65f + driven * 0.15f);
            break;
        }

        case FilterType::allpassPhaser:
        {
            const auto kAp = 1.6f - 1.35f * res;
            stage1[c].process (driven, g, kAp, lp1, bp1, hp1);
            const auto ap1 = lp1 - kAp * bp1 + hp1;
            stage2[c].process (ap1, std::tan (kPi * std::clamp (fc * 1.6f, 25.0f, sr * 0.44f) / sr), kAp, lp2, bp2,
                               hp2);
            const auto ap2 = lp2 - kAp * bp2 + hp2;
            out = 0.5f * (driven + ap2);
            break;
        }

        case FilterType::count:
            break;
    }

    return x + (out - x) * juce::jlimit (0.0f, 1.0f, p.mix);
}

void BassFilter::processSample (const FilterParams& params, float& left, float& right) noexcept
{
    if (! params.enabled || params.mix <= 1.0e-5f)
        return;
    left = processChannel (0, params, left);
    right = processChannel (1, params, right);
}

float BassFilter::responseDb (const FilterParams& p, float freqHz) noexcept
{
    if (! p.enabled)
        return 0.0f;

    const auto f = std::max (15.0f, freqHz);
    const auto fc = std::max (20.0f, p.cutoffHz);
    const auto res = juce::jlimit (0.0f, 0.98f, p.resonance);
    const auto q = 0.5f + res * 9.5f;

    auto svfMag = [] (float ratio, float qVal, int mode) -> float
    {
        const auto r2 = ratio * ratio;
        const auto den = std::sqrt (std::pow (1.0f - r2, 2.0f) + std::pow (ratio / qVal, 2.0f));
        if (mode == 0) // LP
            return 1.0f / std::max (1.0e-4f, den);
        if (mode == 1) // HP
            return r2 / std::max (1.0e-4f, den);
        if (mode == 2) // BP
            return (ratio / qVal) / std::max (1.0e-4f, den);
        return std::abs (1.0f - r2) / std::max (1.0e-4f, den); // Notch
    };

    float mag = 1.0f;
    const auto r = f / fc;
    switch (p.type)
    {
        case FilterType::lp12:
            mag = svfMag (r, q, 0);
            break;
        case FilterType::lp24:
            mag = svfMag (r, q * 0.75f, 0) * svfMag (r, q * 0.75f, 0);
            break;
        case FilterType::acid18:
            mag = svfMag (r, q * 0.9f, 0) * std::sqrt (svfMag (r * 0.87f, q * 0.9f, 0));
            break;
        case FilterType::hp12:
            mag = svfMag (r, q, 1);
            break;
        case FilterType::hp24:
            mag = svfMag (r, q * 0.75f, 1) * svfMag (r, q * 0.75f, 1);
            break;
        case FilterType::bp12:
            mag = svfMag (r, q, 2);
            break;
        case FilterType::bp24:
            mag = svfMag (r, q * 0.75f, 2) * svfMag (r, q * 0.75f, 2) * 1.25f;
            break;
        case FilterType::notch:
            mag = svfMag (r, q, 3);
            break;
        case FilterType::dualNotch:
        {
            const auto spread = 1.25f + p.morph * 2.2f;
            mag = svfMag (f / (fc / spread), q * 0.75f, 3) * svfMag (f / (fc * spread), q * 0.75f, 3);
            break;
        }
        case FilterType::combPlus:
        case FilterType::combMinus:
        {
            const auto fb = (p.type == FilterType::combPlus ? 1.0f : -1.0f) * (0.15f + res * 0.75f);
            const auto angle = 2.0f * kPi * (f / fc);
            const auto den = std::sqrt (1.0f + fb * fb - 2.0f * fb * std::cos (angle));
            mag = 1.0f / std::max (0.12f, den);
            break;
        }
        case FilterType::formantVowel:
        {
            constexpr float f1[] { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
            constexpr float f2[] { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
            constexpr float f3[] { 2440.0f, 2480.0f, 3010.0f, 2410.0f, 2240.0f };
            const auto seg = juce::jlimit (0.0f, 0.999f, p.morph) * 4.0f;
            const auto idx = static_cast<int> (seg);
            const auto t = seg - static_cast<float> (idx);
            const auto shift = std::clamp (fc / 1000.0f, 0.35f, 2.8f);
            const auto c1 = (f1[idx] + (f1[idx + 1] - f1[idx]) * t) * shift;
            const auto c2 = (f2[idx] + (f2[idx + 1] - f2[idx]) * t) * shift;
            const auto c3 = (f3[idx] + (f3[idx + 1] - f3[idx]) * t) * shift;
            const auto qf = 2.5f + res * 7.0f;
            mag = 0.15f + 1.1f * svfMag (f / c1, qf, 2) + 0.9f * svfMag (f / c2, qf, 2) + 0.6f * svfMag (f / c3, qf, 2);
            break;
        }
        case FilterType::allpassPhaser:
        {
            const auto notch1 = svfMag (r, 1.5f + res * 4.0f, 3);
            const auto notch2 = svfMag (f / (fc * 1.6f), 1.5f + res * 4.0f, 3);
            mag = 0.35f + 0.65f * notch1 * notch2;
            break;
        }
        case FilterType::count:
            break;
    }

    const auto mixed = 1.0f + (mag - 1.0f) * p.mix;
    return std::clamp (20.0f * std::log10 (std::max (1.0e-3f, mixed)), -24.0f, 18.0f);
}
} // namespace subforge::dsp
