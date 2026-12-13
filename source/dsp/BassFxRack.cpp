#include "dsp/BassFxRack.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace subforge::dsp
{
namespace
{
constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

inline float onePoleCoeff (float freqHz, double sr) noexcept
{
    const auto f = std::clamp (freqHz, 10.0f, static_cast<float> (sr * 0.45));
    return 1.0f - std::exp (-kTwoPi * f / static_cast<float> (sr));
}

inline float dbToGain (float db) noexcept
{
    return std::pow (10.0f, db * 0.05f);
}
} // namespace

BassFxRack::BassFxRack()
    : chorusBuf (static_cast<std::size_t> (2 * kDelaySize), 0.0f)
    , spaceBuf (static_cast<std::size_t> (2 * kDelaySize), 0.0f)
{
}

void BassFxRack::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
    reset();
}

void BassFxRack::reset() noexcept
{
    std::fill (chorusBuf.begin(), chorusBuf.end(), 0.0f);
    std::fill (spaceBuf.begin(), spaceBuf.end(), 0.0f);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto c = static_cast<std::size_t> (ch);
        distToneLp[c].reset();
        crushHold[c] = 0.0f;
        ottLo1[c].reset();
        ottLo2[c].reset();
        ottHi1[c].reset();
        ottHi2[c].reset();
        chorusHp[c].reset();
        for (auto& ap : phaserAp[c])
            ap.reset();
        phaserFb[c] = 0.0f;
        eqLoLp[c].reset();
        eqHiLp[c].reset();
        eqMidA[c].reset();
        eqMidB[c].reset();
        spaceHp[c].reset();
        spaceDamp[c].reset();
    }
    monoSideHp1.reset();
    monoSideHp2.reset();
    crushPhase = 0.0f;
    chorusWrite = 0;
    chorusLfo = 0.0f;
    phaserLfo = 0.0f;
    spaceWrite = 0;
    ottEnv = { 0.01f, 0.01f, 0.01f };
    for (auto& m : ottBandMeters)
        m.store (0.0f, std::memory_order_relaxed);
    limEnv = 1.0f;
}

void BassFxRack::processSample (const FxParams& p, float& left, float& right) noexcept
{
    const auto sr = static_cast<float> (sampleRate);

    // 1. MULTI-MODE DISTORTION / WAVEFOLDER
    if (p.distOn && p.distMix > 1.0e-4f)
    {
        const auto drive = 1.0f + p.distDrive * 16.0f;
        const auto toneCoeff = onePoleCoeff (400.0f + p.distTone * 11600.0f, sampleRate);
        const auto crushStep = 1.0f / (1.0f + p.distDrive * 24.0f);
        crushPhase += crushStep;
        const bool updateHold = crushPhase >= 1.0f;
        if (updateHold)
            crushPhase -= 1.0f;

        auto shape = [&] (float x, int ch) -> float
        {
            const auto d = x * drive;
            float w = d;
            switch (p.distMode)
            {
                case DistMode::softTube:
                    w = std::tanh (d);
                    break;
                case DistMode::hardClip:
                    w = std::clamp (d, -0.85f, 0.85f) * 1.15f;
                    break;
                case DistMode::sineFold:
                    w = std::sin (d * 1.35f);
                    break;
                case DistMode::asymFuzz:
                    w = d >= 0.0f ? std::tanh (d * 1.4f) : std::tanh (d * 0.7f - 0.15f * d * d);
                    break;
                case DistMode::diodeRectify:
                    w = std::tanh (std::abs (d) * 1.2f - 0.35f) * (x >= 0.0f ? 1.0f : -0.65f);
                    break;
                case DistMode::bitCrush:
                {
                    const auto c = static_cast<std::size_t> (ch);
                    if (updateHold)
                    {
                        const auto bits = 2.0f + (1.0f - p.distDrive) * 14.0f;
                        crushHold[c] = std::round (x * bits) / bits;
                    }
                    w = crushHold[c];
                    break;
                }
                case DistMode::count:
                    break;
            }
            return distToneLp[static_cast<std::size_t> (ch)].lp (w, toneCoeff);
        };

        const auto wl = shape (left, 0);
        const auto wr = shape (right, 1);
        left += (wl - left) * p.distMix;
        right += (wr - right) * p.distMix;
    }

    // 2. 3-BAND MULTIBAND OTT COMPRESSOR (upward + downward squash for flagship Serum/Vital bass punch!)
    if (p.ottOn && p.ottDepth > 1.0e-4f)
    {
        const auto cLo = onePoleCoeff (165.0f, sampleRate);
        const auto cHi = onePoleCoeff (2400.0f, sampleRate);
        const auto att = 1.0f - std::exp (-1.0f / (sr * (0.002f + p.ottTime * 0.025f)));
        const auto rel = 1.0f - std::exp (-1.0f / (sr * (0.035f + p.ottTime * 0.25f)));

        float bandsL[3], bandsR[3];
        bandsL[0] = ottLo2[0].lp (ottLo1[0].lp (left, cLo), cLo);
        bandsR[0] = ottLo2[1].lp (ottLo1[1].lp (right, cLo), cLo);
        const auto hiPassL = left - bandsL[0];
        const auto hiPassR = right - bandsR[0];
        const auto midLoL = ottHi2[0].lp (ottHi1[0].lp (hiPassL, cHi), cHi);
        const auto midLoR = ottHi2[1].lp (ottHi1[1].lp (hiPassR, cHi), cHi);
        bandsL[1] = midLoL;
        bandsR[1] = midLoR;
        bandsL[2] = hiPassL - midLoL;
        bandsR[2] = hiPassR - midLoR;

        const float bandGains[3] { dbToGain (p.ottLowGain), dbToGain (p.ottMidGain), dbToGain (p.ottHighGain) };
        const float targets[3] { 0.34f, 0.26f, 0.22f };

        float sumL = 0.0f, sumR = 0.0f;
        for (int b = 0; b < 3; ++b)
        {
            const auto bi = static_cast<std::size_t> (b);
            const auto level = std::max (std::abs (bandsL[b]), std::abs (bandsR[b]));
            const auto coeff = level > ottEnv[bi] ? att : rel;
            ottEnv[bi] += coeff * (level - ottEnv[bi]);

            // Upward + downward OTT gain curve around target level, safely capped at +12 dB upward.
            float gain = 1.0f;
            if (ottEnv[bi] > 0.002f)
            {
                const auto ratio = targets[b] / std::max (0.008f, ottEnv[bi]);
                gain = std::clamp (std::pow (ratio, 0.58f), 0.22f, 3.8f);
            }
            const auto gFinal = (1.0f + (gain - 1.0f) * p.ottDepth) * bandGains[b];
            sumL += bandsL[b] * gFinal;
            sumR += bandsR[b] * gFinal;
            ottBandMeters[bi].store (std::clamp (ottEnv[bi] * gFinal * 1.4f, 0.0f, 1.0f), std::memory_order_relaxed);
        }
        left = sumL;
        right = sumR;
    }

    // 3. BASS-SAFE HYPER / DIMENSION CHORUS (high-passed wet signal so sub frequencies never phase-cancel!)
    if (p.chorusOn && p.chorusMix > 1.0e-4f)
    {
        const auto hpC = onePoleCoeff (150.0f, sampleRate);
        const auto hpL = left - chorusHp[0].lp (left, hpC);
        const auto hpR = right - chorusHp[1].lp (right, hpC);

        chorusBuf[static_cast<std::size_t> (chorusWrite)] = hpL;
        chorusBuf[static_cast<std::size_t> (kDelaySize + chorusWrite)] = hpR;

        chorusLfo += p.chorusRate / sr;
        if (chorusLfo >= 1.0f)
            chorusLfo -= 1.0f;

        const auto readDelay = [&] (int ch, float delayMs) -> float
        {
            const auto dSamp = std::clamp (delayMs * 0.001f * sr, 1.0f, static_cast<float> (kDelaySize - 4));
            const auto pos = static_cast<float> (chorusWrite) - dSamp;
            const auto i0 = static_cast<int> (std::floor (pos));
            const auto frac = pos - static_cast<float> (i0);
            const auto* buf = chorusBuf.data() + static_cast<std::size_t> (ch * kDelaySize);
            return buf[static_cast<std::size_t> (i0 & kDelayMask)] * (1.0f - frac) +
                   buf[static_cast<std::size_t> ((i0 + 1) & kDelayMask)] * frac;
        };

        const auto mod1 = std::sin (kTwoPi * chorusLfo) * (1.5f + p.chorusDepth * 6.0f);
        const auto mod2 = std::cos (kTwoPi * chorusLfo) * (1.5f + p.chorusDepth * 6.0f);
        const auto wetL = 0.5f * (readDelay (0, 9.0f + mod1) + readDelay (1, 16.0f - mod2));
        const auto wetR = 0.5f * (readDelay (1, 11.0f + mod2) + readDelay (0, 18.0f - mod1));
        chorusWrite = (chorusWrite + 1) & kDelayMask;

        left += wetL * p.chorusMix * 0.85f;
        right += wetR * p.chorusMix * 0.85f;
    }

    // 4. 6-STAGE STEREO PHASER
    if (p.phaserOn && p.phaserMix > 1.0e-4f)
    {
        phaserLfo += p.phaserRate / sr;
        if (phaserLfo >= 1.0f)
            phaserLfo -= 1.0f;
        const auto sweepL = 0.5f + 0.5f * std::sin (kTwoPi * phaserLfo);
        const auto sweepR = 0.5f + 0.5f * std::sin (kTwoPi * (phaserLfo + 0.25f));

        auto runPhaser = [&] (int ch, float in, float sweep) -> float
        {
            const auto c = static_cast<std::size_t> (ch);
            const auto freq = 180.0f * std::pow (24.0f, sweep * p.phaserDepth);
            const auto w = kTwoPi * std::clamp (freq, 80.0f, sr * 0.42f) / sr;
            const auto coeff = (1.0f - w) / (1.0f + w);
            auto y = std::tanh (in + phaserFb[c] * p.phaserFeedback * 0.75f);
            for (auto& ap : phaserAp[c])
                y = ap.process (y, coeff);
            phaserFb[c] = y;
            return in + (y - in) * 0.5f * p.phaserMix;
        };

        left = runPhaser (0, left, sweepL);
        right = runPhaser (1, right, sweepR);
    }

    // 5. 3-BAND BASS EQ + SUB-SAFE MONO MAKER
    if (p.eqOn)
    {
        const auto cLo = onePoleCoeff (90.0f, sampleRate);
        const auto cHi = onePoleCoeff (4500.0f, sampleRate);
        const auto cMidLo = onePoleCoeff (std::max (80.0f, p.eqMidFreq * 0.65f), sampleRate);
        const auto cMidHi = onePoleCoeff (std::min (12000.0f, p.eqMidFreq * 1.55f), sampleRate);
        const auto gLo = dbToGain (p.eqLowDb) - 1.0f;
        const auto gMid = dbToGain (p.eqMidDb) - 1.0f;
        const auto gHi = dbToGain (p.eqHighDb) - 1.0f;

        auto eqCh = [&] (int ch, float x) -> float
        {
            const auto c = static_cast<std::size_t> (ch);
            const auto lo = eqLoLp[c].lp (x, cLo);
            const auto hi = x - eqHiLp[c].lp (x, cHi);
            const auto mid = eqMidB[c].lp (x, cMidHi) - eqMidA[c].lp (x, cMidLo);
            return x + lo * gLo + mid * gMid + hi * gHi;
        };
        left = eqCh (0, left);
        right = eqCh (1, right);

        // Bass-Safe Mono Maker: 2-pole M/S Side high-pass collapses sub frequencies below monoBelowHz to pure center
        // mono!
        if (p.monoBelowHz >= 35.0f)
        {
            const auto cMono = onePoleCoeff (p.monoBelowHz, sampleRate);
            const auto mid = 0.5f * (left + right);
            const auto side = 0.5f * (left - right);
            const auto hp1 = side - monoSideHp1.lp (side, cMono);
            const auto sideHp = hp1 - monoSideHp2.lp (hp1, cMono);
            left = mid + sideHp;
            right = mid - sideHp;
        }
    }

    // 6. HIGH-PASSED SPACE (Short tight studio room + slap stereo width, zero mud on sub!)
    if (p.spaceOn && p.spaceMix > 1.0e-4f)
    {
        const auto hpC = onePoleCoeff (220.0f, sampleRate);
        const auto dampC = onePoleCoeff (1800.0f + (1.0f - p.spaceDecay) * 5000.0f, sampleRate);
        const auto inL = left - spaceHp[0].lp (left, hpC);
        const auto inR = right - spaceHp[1].lp (right, hpC);

        const auto tapL = static_cast<int> ((0.029f + p.spaceSize * 0.085f) * sr);
        const auto tapR = static_cast<int> ((0.037f + p.spaceSize * 0.097f) * sr);
        const auto dl = spaceBuf[static_cast<std::size_t> ((spaceWrite - tapL) & kDelayMask)];
        const auto dr = spaceBuf[static_cast<std::size_t> (kDelaySize + ((spaceWrite - tapR) & kDelayMask))];

        const auto fb = 0.15f + p.spaceDecay * 0.62f;
        const auto fL = spaceDamp[0].lp (dl, dampC);
        const auto fR = spaceDamp[1].lp (dr, dampC);

        // Cross-coupled feedback for lush stereo diffusion.
        spaceBuf[static_cast<std::size_t> (spaceWrite)] = inL + (fL * 0.7f - fR * 0.3f) * fb;
        spaceBuf[static_cast<std::size_t> (kDelaySize + spaceWrite)] = inR + (fR * 0.7f + fL * 0.3f) * fb;
        spaceWrite = (spaceWrite + 1) & kDelayMask;

        left += fL * p.spaceMix;
        right += fR * p.spaceMix;
    }

    // OUTPUT SOFT LIMITER (-0.3 dBFS ceiling so heavy OTT + distortion never clips studio monitors)
    if (p.limiterOn)
    {
        const auto peak = std::max (std::abs (left), std::abs (right));
        const auto targetGain = peak > 0.94f ? (0.94f / peak) : 1.0f;
        const auto coeff = targetGain < limEnv ? 0.35f : 0.002f;
        limEnv += coeff * (targetGain - limEnv);
        left = std::tanh (left * limEnv);
        right = std::tanh (right * limEnv);
    }
}
} // namespace subforge::dsp
