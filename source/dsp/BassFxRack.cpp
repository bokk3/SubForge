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
    : chorusBuf (static_cast<std::size_t> (2 * kShortBufSize), 0.0f)
    , trueChorusBuf (static_cast<std::size_t> (2 * kShortBufSize), 0.0f)
    , flangerBuf (static_cast<std::size_t> (2 * kShortBufSize), 0.0f)
    , delayBuf (static_cast<std::size_t> (2 * kDelayBufSize), 0.0f)
    , fdnBuf (static_cast<std::size_t> (4 * kFdnSize), 0.0f)
    , preDelayBuf (static_cast<std::size_t> (2 * kShortBufSize), 0.0f)
{
}

void BassFxRack::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
    fxFilter.prepare (sampleRate);
    reset();
}

void BassFxRack::reset() noexcept
{
    std::fill (chorusBuf.begin(), chorusBuf.end(), 0.0f);
    std::fill (trueChorusBuf.begin(), trueChorusBuf.end(), 0.0f);
    std::fill (flangerBuf.begin(), flangerBuf.end(), 0.0f);
    std::fill (delayBuf.begin(), delayBuf.end(), 0.0f);
    std::fill (fdnBuf.begin(), fdnBuf.end(), 0.0f);
    std::fill (preDelayBuf.begin(), preDelayBuf.end(), 0.0f);

    for (int ch = 0; ch < 2; ++ch)
    {
        const auto c = static_cast<std::size_t> (ch);
        distToneLp[c].reset();
        distSvfIc1[c] = 0.0f;
        distSvfIc2[c] = 0.0f;
        crushHold[c] = 0.0f;
        ottLo1[c].reset();
        ottLo2[c].reset();
        ottHi1[c].reset();
        ottHi2[c].reset();
        chorusHp[c].reset();
        trueChorusFb[c] = 0.0f;
        trueChorusLp[c].reset();
        flangerFb[c] = 0.0f;
        for (auto& ap : phaserAp[c])
            ap.reset();
        phaserFb[c] = 0.0f;
        delayLp[c].reset();
        delayHp[c].reset();
        revHp[c].reset();
        eqLoLp[c].reset();
        eqLoLp2[c].reset();
        eqHiLp[c].reset();
        eqHiLp2[c].reset();
        eqMidA[c].reset();
        eqMidB[c].reset();
    }
    for (auto& d : fdnDamp)
        d.reset();
    monoSideHp1.reset();
    monoSideHp2.reset();
    fxFilter.reset();

    crushPhase = 0.0f;
    chorusWrite = 0;
    chorusLfo = 0.0f;
    trueChorusWrite = 0;
    trueChorusLfo = 0.0f;
    flangerWrite = 0;
    flangerLfo = 0.0f;
    phaserLfo = 0.0f;
    delayWrite = 0;
    fdnWrite = 0;
    preDelayWrite = 0;
    reverbSpinPhase = 0.0f;
    ottEnv = { 0.01f, 0.01f, 0.01f };
    singleCompEnv = 0.01f;
    for (auto& m : ottBandMeters)
        m.store (0.0f, std::memory_order_relaxed);
    limEnv = 1.0f;
}

void BassFxRack::runDistortion (const FxParams& p, float& left, float& right) noexcept
{
    if (! p.distOn || p.distMix <= 1.0e-4f)
        return;

    const auto drive = 1.0f + p.distDrive * 16.0f;
    const auto toneFreq = std::clamp (350.0f + p.distTone * 13000.0f, 80.0f, static_cast<float> (sampleRate * 0.44));
    const auto toneCoeff = onePoleCoeff (toneFreq, sampleRate);
    const auto svfG = std::tan (std::numbers::pi_v<float> * toneFreq / static_cast<float> (sampleRate));
    const auto svfK = 2.0f - 1.75f * juce::jlimit (0.0f, 0.95f, p.distFilterQ);
    const auto crushStep = 1.0f / (1.0f + p.distDrive * 28.0f);
    crushPhase += crushStep;
    const bool updateHold = crushPhase >= 1.0f;
    if (updateHold)
        crushPhase -= 1.0f;

    auto filterTone = [&] (float val, int ch) -> float
    {
        const auto c = static_cast<std::size_t> (ch);
        if (p.distFilterQ <= 0.05f)
            return distToneLp[c].lp (val, toneCoeff);
        const float a1 = 1.0f / (1.0f + svfG * (svfG + svfK));
        const float a2 = svfG * a1;
        const float a3 = svfG * a2;
        const float v3 = val - distSvfIc2[c];
        const float v1 = a1 * distSvfIc1[c] + a2 * v3;
        const float v2 = distSvfIc2[c] + a2 * distSvfIc1[c] + a3 * v3;
        distSvfIc1[c] = 2.0f * v1 - distSvfIc1[c];
        distSvfIc2[c] = 2.0f * v2 - distSvfIc2[c];
        return v2;
    };

    auto shape = [&] (float x, int ch) -> float
    {
        const auto c = static_cast<std::size_t> (ch);
        const auto in = p.distPreFilter ? filterTone (x, ch) : x;
        const auto d = in * drive;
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
                w = std::tanh (std::abs (d) * 1.2f - 0.35f) * (in >= 0.0f ? 1.0f : -0.65f);
                break;
            case DistMode::bitCrush:
            {
                if (updateHold)
                {
                    const auto bits = 2.0f + (1.0f - p.distDrive) * 14.0f;
                    crushHold[c] = std::round (in * bits) / bits;
                }
                w = crushHold[c];
                break;
            }
            case DistMode::downsample:
            {
                if (updateHold)
                    crushHold[c] = std::tanh (in * (1.0f + p.distDrive * 2.5f));
                w = crushHold[c];
                break;
            }
            case DistMode::zeroSquare:
                w = std::tanh (d * 3.0f) * (std::abs (in) > 0.02f ? 1.0f : 0.0f);
                break;
            case DistMode::tapeSat:
                w = (d / (1.0f + std::abs (d))) * 1.25f;
                break;
            case DistMode::linearFold:
            {
                const float f = std::fmod (std::abs (d) + 1.0f, 4.0f);
                const float tri = f < 2.0f ? (f - 1.0f) : (3.0f - f);
                w = d >= 0.0f ? tri : -tri;
                break;
            }
            case DistMode::stompBox:
                // Serum Stomp Box: asymmetric hard/soft guitar pedal clipping
                w = std::tanh (std::clamp (d * 1.4f, -1.2f, 0.95f) * 1.35f);
                break;
            case DistMode::xShaper:
                // Serum X-Shaper: waveshaper cubic-harmonic crossover fold
                w = std::tanh (d - 0.38f * std::sin (d * 2.5f) + 0.18f * std::cos (d * 4.0f));
                break;
            case DistMode::count:
                break;
        }
        return p.distPreFilter ? w : filterTone (w, ch);
    };

    const auto wl = shape (left, 0);
    const auto wr = shape (right, 1);
    left += (wl - left) * p.distMix;
    right += (wr - right) * p.distMix;
}

void BassFxRack::runOtt (const FxParams& p, float& left, float& right) noexcept
{
    if (! p.ottOn || p.ottDepth <= 1.0e-4f)
        return;

    const auto sr = static_cast<float> (sampleRate);
    const auto att = 1.0f - std::exp (-1.0f / (sr * (0.002f + p.ottTime * 0.025f)));
    const auto rel = 1.0f - std::exp (-1.0f / (sr * (0.035f + p.ottTime * 0.25f)));
    const float makeup = dbToGain (p.compGainDb);

    // Serum 1 Compressor Single-Band Mode!
    if (! p.compMultiband)
    {
        const float peak = std::max (std::abs (left), std::abs (right));
        const float coeff = peak > singleCompEnv ? att : rel;
        singleCompEnv += coeff * (peak - singleCompEnv);

        const float envDb = 20.0f * std::log10 (std::max (1.0e-5f, singleCompEnv));
        float grDb = 0.0f;
        const float ratio = std::max (1.0f, p.compRatio);
        if (envDb > p.compThresholdDb)
            grDb = (p.compThresholdDb - envDb) * (1.0f - 1.0f / ratio);

        const float gComp = dbToGain (grDb) * makeup;
        const float gFinal = 1.0f + (gComp - 1.0f) * p.ottDepth;
        left *= gFinal;
        right *= gFinal;
        const float meterVal = std::clamp (singleCompEnv * gFinal * 1.3f, 0.0f, 1.0f);
        for (auto& m : ottBandMeters)
            m.store (meterVal, std::memory_order_relaxed);
        return;
    }

    const auto cLo = onePoleCoeff (165.0f, sampleRate);
    const auto cHi = onePoleCoeff (2400.0f, sampleRate);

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

        float gain = 1.0f;
        if (ottEnv[bi] > 0.002f)
        {
            const auto ratio = targets[b] / std::max (0.008f, ottEnv[bi]);
            gain = std::clamp (std::pow (ratio, 0.58f), 0.22f, 3.8f);
        }
        const auto gFinal = (1.0f + (gain - 1.0f) * p.ottDepth) * bandGains[b] * makeup;
        sumL += bandsL[b] * gFinal;
        sumR += bandsR[b] * gFinal;
        ottBandMeters[bi].store (std::clamp (ottEnv[bi] * gFinal * 1.4f, 0.0f, 1.0f), std::memory_order_relaxed);
    }
    left = sumL;
    right = sumR;
}

void BassFxRack::runHyperDimension (const FxParams& p, float& left, float& right) noexcept
{
    if (! p.chorusOn || (p.chorusMix <= 1.0e-4f && p.dimMix <= 1.0e-4f))
        return;

    const auto sr = static_cast<float> (sampleRate);
    const auto hpC = onePoleCoeff (150.0f, sampleRate);
    const auto hpL = left - chorusHp[0].lp (left, hpC);
    const auto hpR = right - chorusHp[1].lp (right, hpC);

    chorusBuf[static_cast<std::size_t> (chorusWrite)] = hpL;
    chorusBuf[static_cast<std::size_t> (kShortBufSize + chorusWrite)] = hpR;

    chorusLfo += p.chorusRate / sr;
    if (chorusLfo >= 1.0f)
        chorusLfo -= 1.0f;

    auto readDelay = [&] (int ch, float delayMs) -> float
    {
        const auto dSamp = std::clamp (delayMs * 0.001f * sr, 1.0f, static_cast<float> (kShortBufSize - 4));
        const auto pos = static_cast<float> (chorusWrite) - dSamp;
        const auto i0 = static_cast<int> (std::floor (pos));
        const auto frac = pos - static_cast<float> (i0);
        const auto* buf = chorusBuf.data() + static_cast<std::size_t> (ch * kShortBufSize);
        return buf[static_cast<std::size_t> (i0 & kShortBufMask)] * (1.0f - frac) +
               buf[static_cast<std::size_t> ((i0 + 1) & kShortBufMask)] * frac;
    };

    // Hyper: 4-voice micro-unison chorus detune
    const auto mod1 = std::sin (kTwoPi * chorusLfo) * (1.5f + p.chorusDepth * 6.5f);
    const auto mod2 = std::cos (kTwoPi * chorusLfo) * (1.5f + p.chorusDepth * 6.5f);
    const auto hypL = 0.5f * (readDelay (0, 8.5f + mod1) + readDelay (1, 15.5f - mod2));
    const auto hypR = 0.5f * (readDelay (1, 10.5f + mod2) + readDelay (0, 17.5f - mod1));

    // Dimension: Serum-style opposite-polarity short stereo Haas taps!
    const float dimMs = 3.0f + p.dimSize * 28.0f;
    const auto dimTap = 0.5f * (readDelay (0, dimMs) + readDelay (1, dimMs * 1.21f));

    chorusWrite = (chorusWrite + 1) & kShortBufMask;

    left += hypL * p.chorusMix * 0.85f + dimTap * p.dimMix * 0.65f;
    right += hypR * p.chorusMix * 0.85f - dimTap * p.dimMix * 0.65f;
}

void BassFxRack::runTrueChorus (const FxParams& p, float& left, float& right) noexcept
{
    if (! p.trueChorusOn || p.trueChorusMix <= 1.0e-4f)
        return;

    const auto sr = static_cast<float> (sampleRate);
    trueChorusLfo += std::clamp (p.trueChorusRate, 0.02f, 12.0f) / sr;
    if (trueChorusLfo >= 1.0f)
        trueChorusLfo -= 1.0f;

    const float lfoL = std::sin (kTwoPi * trueChorusLfo);
    const float lfoR = std::cos (kTwoPi * trueChorusLfo);
    const float depthMs = p.trueChorusDepth * 4.8f;
    const float d1L = std::max (0.8f, p.trueChorusDelay1Ms + lfoL * depthMs);
    const float d2L = std::max (0.8f, p.trueChorusDelay2Ms - lfoR * depthMs * 0.85f);
    const float d1R = std::max (0.8f, p.trueChorusDelay1Ms + lfoR * depthMs);
    const float d2R = std::max (0.8f, p.trueChorusDelay2Ms - lfoL * depthMs * 0.85f);

    const float fb = std::clamp (p.trueChorusFeedback, 0.0f, 0.85f);
    trueChorusBuf[static_cast<std::size_t> (trueChorusWrite)] = std::tanh (left + trueChorusFb[0] * fb);
    trueChorusBuf[static_cast<std::size_t> (kShortBufSize + trueChorusWrite)] =
        std::tanh (right + trueChorusFb[1] * fb);

    auto readTap = [&] (int ch, float delayMs) -> float
    {
        const float dSamp = std::clamp (delayMs * 0.001f * sr, 1.0f, static_cast<float> (kShortBufSize - 4));
        const float pos = static_cast<float> (trueChorusWrite) - dSamp;
        const int i0 = static_cast<int> (std::floor (pos));
        const float frac = pos - static_cast<float> (i0);
        const auto* buf = trueChorusBuf.data() + static_cast<std::size_t> (ch * kShortBufSize);
        return buf[static_cast<std::size_t> (i0 & kShortBufMask)] * (1.0f - frac) +
               buf[static_cast<std::size_t> ((i0 + 1) & kShortBufMask)] * frac;
    };

    const float lpC = onePoleCoeff (std::clamp (p.trueChorusLpfHz, 400.0f, 18000.0f), sampleRate);
    const float wetL = trueChorusLp[0].lp (0.5f * (readTap (0, d1L) + readTap (0, d2L)), lpC);
    const float wetR = trueChorusLp[1].lp (0.5f * (readTap (1, d1R) + readTap (1, d2R)), lpC);
    trueChorusFb[0] = wetL;
    trueChorusFb[1] = wetR;
    trueChorusWrite = (trueChorusWrite + 1) & kShortBufMask;

    left += (wetL - left) * p.trueChorusMix * 0.7f;
    right += (wetR - right) * p.trueChorusMix * 0.7f;
}

void BassFxRack::runFlanger (const FxParams& p, float& left, float& right) noexcept
{
    if (! p.flangerOn || p.flangerMix <= 1.0e-4f)
        return;

    const auto sr = static_cast<float> (sampleRate);
    flangerLfo += p.flangerRate / sr;
    if (flangerLfo >= 1.0f)
        flangerLfo -= 1.0f;

    const float sweepL = 0.5f + 0.5f * std::sin (kTwoPi * flangerLfo);
    const float sweepR = 0.5f + 0.5f * std::sin (kTwoPi * (flangerLfo + p.flangerPhase));
    const float delayMsL = 0.35f + sweepL * (0.6f + p.flangerDepth * 7.5f);
    const float delayMsR = 0.35f + sweepR * (0.6f + p.flangerDepth * 7.5f);

    auto runCh = [&] (int ch, float in, float delayMs) -> float
    {
        const auto c = static_cast<std::size_t> (ch);
        auto* buf = flangerBuf.data() + static_cast<std::size_t> (ch * kShortBufSize);
        const float dSamp = std::clamp (delayMs * 0.001f * sr, 1.0f, static_cast<float> (kShortBufSize - 4));
        const float pos = static_cast<float> (flangerWrite) - dSamp;
        const int i0 = static_cast<int> (std::floor (pos));
        const float frac = pos - static_cast<float> (i0);
        const float delayed = buf[static_cast<std::size_t> (i0 & kShortBufMask)] * (1.0f - frac) +
                              buf[static_cast<std::size_t> ((i0 + 1) & kShortBufMask)] * frac;
        const float fbVal = std::tanh (in + delayed * p.flangerFeedback * 0.82f);
        buf[static_cast<std::size_t> (flangerWrite)] = fbVal;
        flangerFb[c] = delayed;
        return in + delayed * p.flangerMix * 0.85f;
    };

    left = runCh (0, left, delayMsL);
    right = runCh (1, right, delayMsR);
    flangerWrite = (flangerWrite + 1) & kShortBufMask;
}

void BassFxRack::runPhaser (const FxParams& p, float& left, float& right) noexcept
{
    if (! p.phaserOn || p.phaserMix <= 1.0e-4f)
        return;

    const auto sr = static_cast<float> (sampleRate);
    phaserLfo += p.phaserRate / sr;
    if (phaserLfo >= 1.0f)
        phaserLfo -= 1.0f;
    const auto sweepL = 0.5f + 0.5f * std::sin (kTwoPi * phaserLfo);
    const auto sweepR = 0.5f + 0.5f * std::sin (kTwoPi * (phaserLfo + 0.25f));

    auto runCh = [&] (int ch, float in, float sweep) -> float
    {
        const auto c = static_cast<std::size_t> (ch);
        const auto freq = 160.0f * std::pow (28.0f, sweep * p.phaserDepth);
        const auto w = kTwoPi * std::clamp (freq, 80.0f, sr * 0.42f) / sr;
        const auto coeff = (1.0f - w) / (1.0f + w);
        auto y = std::tanh (in + phaserFb[c] * p.phaserFeedback * 0.78f);
        for (auto& ap : phaserAp[c])
            y = ap.process (y, coeff);
        phaserFb[c] = y;
        return in + (y - in) * 0.5f * p.phaserMix;
    };

    left = runCh (0, left, sweepL);
    right = runCh (1, right, sweepR);
}

void BassFxRack::runDelay (const FxParams& p, double bpm, float& left, float& right) noexcept
{
    if (! p.delayOn || p.delayMix <= 1.0e-4f)
        return;

    const auto sr = static_cast<float> (sampleRate);
    const float hzL = DrawableLfo::hzForSync (p.delaySyncL, 3.0f, bpm);
    const float hzR = DrawableLfo::hzForSync (p.delaySyncR, 2.0f, bpm);
    const int tapL =
        static_cast<int> (std::clamp (sr / std::max (0.4f, hzL), 8.0f, static_cast<float> (kDelayBufSize - 8)));
    const int tapR =
        static_cast<int> (std::clamp (sr / std::max (0.4f, hzR), 8.0f, static_cast<float> (kDelayBufSize - 8)));

    const auto* bufL = delayBuf.data();
    const auto* bufR = delayBuf.data() + kDelayBufSize;
    const float dl = bufL[static_cast<std::size_t> ((delayWrite - tapL) & kDelayBufMask)];
    const float dr = bufR[static_cast<std::size_t> ((delayWrite - tapR) & kDelayBufMask)];

    const float lpC = onePoleCoeff (500.0f + p.delayFilter * 12000.0f, sampleRate);
    const float hpC = onePoleCoeff (180.0f, sampleRate);
    const float fl = delayLp[0].lp (dl - delayHp[0].lp (dl, hpC), lpC);
    const float fr = delayLp[1].lp (dr - delayHp[1].lp (dr, hpC), lpC);

    const float fb = std::clamp (p.delayFeedback, 0.0f, 0.92f);
    float writeL = 0.0f, writeR = 0.0f;
    if (p.delayMode == DelayMode::pingPong)
    {
        const float monoIn = 0.5f * (left + right);
        writeL = std::tanh (monoIn + fr * fb);
        writeR = std::tanh (fl * fb);
    }
    else if (p.delayMode == DelayMode::midSide)
    {
        const float mid = 0.5f * (left + right);
        const float side = 0.5f * (left - right);
        writeL = std::tanh (mid + fl * fb);
        writeR = std::tanh (side + fr * fb);
    }
    else
    {
        writeL = std::tanh (left + fl * fb);
        writeR = std::tanh (right + fr * fb);
    }

    delayBuf[static_cast<std::size_t> (delayWrite)] = writeL;
    delayBuf[static_cast<std::size_t> (kDelayBufSize + delayWrite)] = writeR;
    delayWrite = (delayWrite + 1) & kDelayBufMask;

    if (p.delayMode == DelayMode::midSide)
    {
        left += (fl + fr) * p.delayMix;
        right += (fl - fr) * p.delayMix;
    }
    else
    {
        left += fl * p.delayMix;
        right += fr * p.delayMix;
    }
}

void BassFxRack::runReverb (const FxParams& p, float& left, float& right) noexcept
{
    if (! p.reverbOn || p.reverbMix <= 1.0e-4f)
        return;

    const auto sr = static_cast<float> (sampleRate);
    const float hpC = onePoleCoeff (std::clamp (p.reverbLowCut, 40.0f, 1200.0f), sampleRate);
    const float inL = left - revHp[0].lp (left, hpC);
    const float inR = right - revHp[1].lp (right, hpC);

    // Pre-delay
    preDelayBuf[static_cast<std::size_t> (preDelayWrite)] = inL;
    preDelayBuf[static_cast<std::size_t> (kShortBufSize + preDelayWrite)] = inR;
    const int preSamp =
        static_cast<int> (std::clamp (p.reverbPreDelay * sr, 1.0f, static_cast<float> (kShortBufSize - 8)));
    const float pdL = preDelayBuf[static_cast<std::size_t> ((preDelayWrite - preSamp) & kShortBufMask)];
    const float pdR =
        preDelayBuf[static_cast<std::size_t> (kShortBufSize + ((preDelayWrite - preSamp) & kShortBufMask))];
    preDelayWrite = (preDelayWrite + 1) & kShortBufMask;

    // 4-Line Hadamard FDN Plate/Hall Reverb with Chorus Spin Modulation!
    const float sizeScale = (p.reverbHall ? 0.65f : 0.45f) + p.reverbSize * (p.reverbHall ? 1.45f : 1.15f);
    constexpr float plateMs[4] { 29.7f, 37.1f, 43.3f, 53.9f };
    constexpr float hallMs[4] { 41.3f, 52.7f, 67.1f, 83.9f };
    const auto* baseMs = p.reverbHall ? hallMs : plateMs;
    const float dampC = onePoleCoeff (1200.0f + (1.0f - p.reverbDamp) * 9500.0f, sampleRate);
    const float fb = 0.25f + p.reverbDecay * (p.reverbHall ? 0.70f : 0.67f);

    reverbSpinPhase += (0.15f + p.reverbSpin * 4.5f) / sr;
    if (reverbSpinPhase >= 1.0f)
        reverbSpinPhase -= 1.0f;

    float d[4];
    for (int i = 0; i < 4; ++i)
    {
        const float spinOffset =
            std::sin (kTwoPi * (reverbSpinPhase + 0.25f * static_cast<float> (i))) * (p.reverbSpinDepth * 1.8f);
        const float tapF =
            std::clamp ((baseMs[i] * sizeScale + spinOffset) * 0.001f * sr, 8.0f, static_cast<float> (kFdnSize - 8));
        const float readPos = static_cast<float> (fdnWrite) - tapF;
        const int i0 = static_cast<int> (std::floor (readPos));
        const float frac = readPos - static_cast<float> (i0);
        const auto* line = fdnBuf.data() + static_cast<std::size_t> (i * kFdnSize);
        const float raw = line[static_cast<std::size_t> (i0 & kFdnMask)] * (1.0f - frac) +
                          line[static_cast<std::size_t> ((i0 + 1) & kFdnMask)] * frac;
        d[i] = fdnDamp[static_cast<std::size_t> (i)].lp (raw, dampC);
    }

    // Orthogonal 4x4 Hadamard feedback mixing matrix (unitary: preserves lush dense tail!)
    const float h0 = 0.5f * (d[0] + d[1] + d[2] + d[3]);
    const float h1 = 0.5f * (d[0] - d[1] + d[2] - d[3]);
    const float h2 = 0.5f * (d[0] + d[1] - d[2] - d[3]);
    const float h3 = 0.5f * (d[0] - d[1] - d[2] + d[3]);

    fdnBuf[static_cast<std::size_t> (0 * kFdnSize + fdnWrite)] = pdL + h0 * fb;
    fdnBuf[static_cast<std::size_t> (1 * kFdnSize + fdnWrite)] = pdR + h1 * fb;
    fdnBuf[static_cast<std::size_t> (2 * kFdnSize + fdnWrite)] = pdL * 0.7f + pdR * 0.3f + h2 * fb;
    fdnBuf[static_cast<std::size_t> (3 * kFdnSize + fdnWrite)] = pdR * 0.7f + pdL * 0.3f + h3 * fb;
    fdnWrite = (fdnWrite + 1) & kFdnMask;

    const float wetL = 0.5f * (d[0] + d[2]);
    const float wetR = 0.5f * (d[1] + d[3]);
    left += wetL * p.reverbMix;
    right += wetR * p.reverbMix;
}

void BassFxRack::runEq (const FxParams& p, float& left, float& right) noexcept
{
    if (! p.eqOn)
        return;

    const float loHz = std::clamp (p.eqLowFreq, 30.0f, 800.0f);
    const float hiHz = std::clamp (p.eqHighFreq, 1200.0f, 16000.0f);
    const float qSpan = 1.0f / std::clamp (p.eqMidQ, 0.35f, 4.0f);
    const auto cLo = onePoleCoeff (loHz, sampleRate);
    const auto cLo2 = onePoleCoeff (loHz * 1.6f, sampleRate);
    const auto cHi = onePoleCoeff (hiHz, sampleRate);
    const auto cHi2 = onePoleCoeff (hiHz * 0.6f, sampleRate);
    const auto cMidLo = onePoleCoeff (std::max (60.0f, p.eqMidFreq * std::pow (0.65f, qSpan)), sampleRate);
    const auto cMidHi = onePoleCoeff (std::min (14000.0f, p.eqMidFreq * std::pow (1.55f, qSpan)), sampleRate);
    const auto gLo = dbToGain (p.eqLowDb) - 1.0f;
    const auto gMid = dbToGain (p.eqMidDb) - 1.0f;
    const auto gHi = dbToGain (p.eqHighDb) - 1.0f;

    auto eqCh = [&] (int ch, float x) -> float
    {
        const auto c = static_cast<std::size_t> (ch);
        float y = x;
        const auto lo1 = eqLoLp[c].lp (y, cLo);
        const auto lo2 = eqLoLp2[c].lp (y, cLo2);
        if (p.eqLowMode == EqBandMode::cut)
            y = y - lo1; // High-pass cut
        else if (p.eqLowMode == EqBandMode::peak)
            y += (lo2 - lo1) * gLo;
        else
            y += lo1 * gLo; // Low shelf

        const auto mid = eqMidB[c].lp (y, cMidHi) - eqMidA[c].lp (y, cMidLo);
        y += mid * gMid;

        const auto hi1 = eqHiLp[c].lp (y, cHi);
        const auto hi2 = eqHiLp2[c].lp (y, cHi2);
        if (p.eqHighMode == EqBandMode::cut)
            y = hi1; // Low-pass cut
        else if (p.eqHighMode == EqBandMode::peak)
            y += (hi1 - hi2) * gHi;
        else
            y += (y - hi1) * gHi; // High shelf

        return y;
    };
    left = eqCh (0, left);
    right = eqCh (1, right);

    // 2-pole M/S Side high-pass collapses sub frequencies below monoBelowHz to pure mono!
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

void BassFxRack::runFxFilter (const FxParams& p, float& left, float& right) noexcept
{
    fxFilter.processSample (p.fxFilter, left, right);
}

void BassFxRack::processSample (const FxParams& p, double bpm, float& left, float& right) noexcept
{
    for (const auto slot : p.order)
    {
        switch (slot)
        {
            case FxSlotId::distortion:
                runDistortion (p, left, right);
                break;
            case FxSlotId::ott:
                runOtt (p, left, right);
                break;
            case FxSlotId::hyperDimension:
                runHyperDimension (p, left, right);
                break;
            case FxSlotId::trueChorus:
                runTrueChorus (p, left, right);
                break;
            case FxSlotId::flanger:
                runFlanger (p, left, right);
                break;
            case FxSlotId::phaser:
                runPhaser (p, left, right);
                break;
            case FxSlotId::delay:
                runDelay (p, bpm, left, right);
                break;
            case FxSlotId::reverb:
                runReverb (p, left, right);
                break;
            case FxSlotId::eq:
                runEq (p, left, right);
                break;
            case FxSlotId::fxFilter:
                runFxFilter (p, left, right);
                break;
            case FxSlotId::count:
                break;
        }
    }

    // Output protection soft limiter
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

float BassFxRack::eqResponseDb (const FxParams& p, float freqHz) noexcept
{
    if (! p.eqOn)
        return 0.0f;
    const float f = std::max (20.0f, freqHz);
    const float loHz = std::clamp (p.eqLowFreq, 30.0f, 800.0f);
    const float hiHz = std::clamp (p.eqHighFreq, 1200.0f, 16000.0f);
    float db = 0.0f;
    if (p.eqLowMode == EqBandMode::cut)
        db += 20.0f * std::log10 (std::max (0.05f, (f / loHz) / std::sqrt (1.0f + (f / loHz) * (f / loHz))));
    else if (p.eqLowMode == EqBandMode::peak)
    {
        const float d = std::log2 (f / loHz);
        db += p.eqLowDb * std::exp (-0.5f * d * d * 2.2f);
    }
    else
        db += p.eqLowDb / std::sqrt (1.0f + std::pow (f / loHz, 2.0f));

    const float midDist = std::log2 (f / std::max (80.0f, p.eqMidFreq));
    db += p.eqMidDb * std::exp (-0.5f * midDist * midDist * (1.8f * std::clamp (p.eqMidQ, 0.35f, 4.0f)));

    if (p.eqHighMode == EqBandMode::cut)
        db += 20.0f * std::log10 (std::max (0.05f, 1.0f / std::sqrt (1.0f + (f / hiHz) * (f / hiHz))));
    else if (p.eqHighMode == EqBandMode::peak)
    {
        const float d = std::log2 (f / hiHz);
        db += p.eqHighDb * std::exp (-0.5f * d * d * 2.2f);
    }
    else
        db += p.eqHighDb * ((f / hiHz) / std::sqrt (1.0f + std::pow (f / hiHz, 2.0f)));

    return std::clamp (db, -18.0f, 18.0f);
}
} // namespace subforge::dsp
