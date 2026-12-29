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
        const auto spread = (i == 0) ? 0.0f : (static_cast<float> (i) * 0.16180339f);
        const auto randOff = phaseRandom > 0.0001f ? nextRand01 (rngState) * phaseRandom : 0.0f;
        phases[static_cast<std::size_t> (i)] =
            wrap01 (phaseOffset + randOff + spread * (phaseRandom > 0.01f ? 1.0f : 0.25f));
        voiceRandDetune[static_cast<std::size_t> (i)] = nextRand01 (rngState) * 2.0f - 1.0f;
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
            return std::pow (phase01, 1.0f + a * 4.0f);

        case WarpMode::bendMinus:
            return std::pow (phase01, 1.0f / (1.0f + a * 4.0f));

        case WarpMode::bendPlusMinus:
        {
            const auto x = phase01 * 2.0f - 1.0f;
            const auto sign = x < 0.0f ? -1.0f : 1.0f;
            return 0.5f * (1.0f + sign * std::pow (std::abs (x), 1.0f + a * 3.5f));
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
            const auto steps = 64.0f - a * 58.0f;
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

float WavetableOscillator::sampleSpectral (const Wavetable& table, int mip, float wtPos, float phase01,
                                           SpectralMorph mode, float amount) noexcept
{
    const auto base = table.sampleMorphed (mip, wtPos, phase01);
    const auto a = juce::jlimit (0.0f, 1.0f, amount);
    if (mode == SpectralMorph::off || mode == SpectralMorph::count || a < 1.0e-4f)
        return base;

    switch (mode)
    {
        case SpectralMorph::formantShift:
        {
            // Windowed formant pitch shift (Vital Formant Scale): preserves fundamental envelope while shifting
            // spectrum!
            const auto ratio = 1.0f + a * 5.0f;
            const auto win = 0.5f * (1.0f - std::cos (kTwoPi * phase01));
            const auto shifted =
                table.sampleMorphed (std::min (kNumMipLevels - 1, mip + 1), wtPos, wrap01 (phase01 * ratio));
            return base * (1.0f - a * 0.75f) + shifted * win * (0.4f + a * 0.9f);
        }
        case SpectralMorph::harmStretch:
        {
            // Harmonic / inharmonic upper partial stretch via octaved + 5th spectral layering.
            const auto hiMip = std::min (kNumMipLevels - 1, mip + 1);
            const auto h2 = table.sampleMorphed (hiMip, wtPos, wrap01 (phase01 * (1.5f + a * 2.5f)));
            return base * (1.0f - 0.55f * a) + h2 * (0.75f * a);
        }
        case SpectralMorph::oddEven:
        {
            // Odd vs Even harmonic isolation: 0.5*(f(p) - f(p+0.5)) isolates odd harmonics!
            const auto opp = table.sampleMorphed (mip, wtPos, wrap01 (phase01 + 0.5f));
            const auto oddOnly = 0.5f * (base - opp);
            const auto evenOnly = 0.5f * (base + opp);
            const auto shaped = a < 0.5f ? (base + (oddOnly - base) * (a * 2.0f))
                                         : (oddOnly + (evenOnly - oddOnly) * ((a - 0.5f) * 2.0f));
            return shaped;
        }
        case SpectralMorph::spectralComb:
        {
            // Periodic phase-offset spectral comb notches across harmonics.
            const auto shift = 0.04f + a * 0.42f;
            const auto delayed = table.sampleMorphed (mip, wtPos, wrap01 (phase01 + shift));
            return (base - delayed * (0.85f * a)) / (1.0f + 0.35f * a);
        }
        case SpectralMorph::smear:
        {
            // Harmonic smear: blends adjacent wavetable frames + micro phase offsets.
            const auto p1 =
                table.sampleMorphed (mip, std::clamp (wtPos + a * 0.18f, 0.0f, 1.0f), wrap01 (phase01 + 0.03f * a));
            const auto p2 =
                table.sampleMorphed (mip, std::clamp (wtPos - a * 0.18f, 0.0f, 1.0f), wrap01 (phase01 - 0.03f * a));
            return (base + (p1 + p2) * 0.5f * a) / (1.0f + a);
        }
        case SpectralMorph::lowPass:
        {
            // Spectral mip low-pass (smoothly crossfades into higher band-limited mip levels!).
            const auto targetMipF = static_cast<float> (mip) + a * static_cast<float> (kNumMipLevels - 1 - mip);
            const auto m0 = juce::jlimit (0, kNumMipLevels - 1, static_cast<int> (targetMipF));
            const auto m1 = std::min (kNumMipLevels - 1, m0 + 1);
            const auto frac = targetMipF - static_cast<float> (m0);
            const auto s0 = table.sampleMorphed (m0, wtPos, phase01);
            const auto s1 = table.sampleMorphed (m1, wtPos, phase01);
            return s0 + frac * (s1 - s0);
        }
        case SpectralMorph::highPass:
        {
            // Spectral high-pass: subtracts low-harmonic mip from full bandwidth table!
            const auto lpMip = juce::jlimit (mip, kNumMipLevels - 1, mip + 1 + static_cast<int> (a * 5.0f));
            const auto low = table.sampleMorphed (lpMip, wtPos, phase01);
            return base - low * a * 0.92f;
        }
        case SpectralMorph::shepard:
        {
            // Shepard octave spectral illusion: crossfades fundamental -> +1 oct -> +2 oct continuously.
            const auto hiMip = std::min (kNumMipLevels - 1, mip + 1);
            const auto oct1 = table.sampleMorphed (hiMip, wtPos, wrap01 (phase01 * 2.0f));
            const auto oct2 =
                table.sampleMorphed (std::min (kNumMipLevels - 1, mip + 2), wtPos, wrap01 (phase01 * 4.0f));
            return base * (1.0f - a) + oct1 * std::sin (a * std::numbers::pi_v<float>) + oct2 * (a * a * 0.7f);
        }
        case SpectralMorph::phaseDisperse:
        {
            // Allpass-like spectral phase dispersion (classic Vital/Serum laser/neuro zap!).
            const auto disp = std::sin (kTwoPi * phase01 * (2.0f + a * 6.0f)) * (0.09f * a);
            return table.sampleMorphed (mip, wtPos, wrap01 (phase01 + disp));
        }
        case SpectralMorph::off:
        case SpectralMorph::count:
            break;
    }
    return base;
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
    const bool stereoSplit = params.stereoPhase > 1.0e-3f;
    const float detunePow = std::pow (2.5f, params.unisonPower);
    const float rangeScale = std::clamp (params.unisonRange, 0.25f, 48.0f) * 0.625f;

    float sumL = 0.0f;
    float sumR = 0.0f;
    for (int v = 0; v < nVoices; ++v)
    {
        float normPos = 0.0f;
        if (nVoices > 1)
            normPos = (2.0f * static_cast<float> (v) / static_cast<float> (nVoices - 1)) - 1.0f;

        float modePos = normPos;
        const float absPos = std::abs (normPos);
        const float signPos = normPos < 0.0f ? -1.0f : 1.0f;
        switch (params.unisonMode)
        {
            case UnisonMode::linear:
            case UnisonMode::count:
                modePos = normPos;
                break;
            case UnisonMode::super:
                modePos = signPos * (0.35f * absPos + 0.65f * absPos * absPos);
                break;
            case UnisonMode::exp:
                modePos = signPos * (absPos * absPos * absPos);
                break;
            case UnisonMode::inv:
                modePos = signPos * std::sqrt (absPos);
                break;
            case UnisonMode::random:
                modePos = voiceRandDetune[static_cast<std::size_t> (v)];
                break;
        }

        const float shapedPos = (modePos < 0.0f ? -1.0f : 1.0f) * std::pow (std::abs (modePos), detunePow);
        float detuneSemi = shapedPos * params.unisonDetune * rangeScale;
        if (params.stack == UnisonStack::octave && (v % 3 == 2))
            detuneSemi += 12.0f;
        else if (params.stack == UnisonStack::fifth && (v % 3 == 2))
            detuneSemi += 7.0f;
        else if (params.stack == UnisonStack::oct2 && (v % 3 == 2))
            detuneSemi += 24.0f;
        else if (params.stack == UnisonStack::centerOct && v != nVoices / 2 && (v % 2 == 1))
            detuneSemi += 12.0f;

        // Serum Global tab: per-unison-voice WT Pos & Warp spread!
        const float vWtPos = std::clamp (params.wtPos + normPos * params.unisonWtSpread * 0.5f, 0.0f, 1.0f);
        const float vWarpAmt = std::clamp (params.warpAmount + normPos * params.unisonWarpSpread * 0.5f, 0.0f, 1.0f);

        const auto voiceInc = baseInc * std::pow (2.0f, detuneSemi / 12.0f);
        auto& ph = phases[static_cast<std::size_t> (v)];
        const auto effectiveInc = params.warpMode == WarpMode::sync ? voiceInc * (1.0f + vWarpAmt * 7.0f) : voiceInc;
        const auto mip = Wavetable::mipForIncrement (effectiveInc);

        const auto readPhaseL = wrap01 (applyPhaseWarp (ph, params.warpMode, vWarpAmt) + fmMod);
        auto sL = sampleSpectral (table, mip, vWtPos, readPhaseL, params.spectralMode, params.spectralAmount);
        sL = applyAmpWarp (sL, ph, params.warpMode, vWarpAmt);
        if (rmActive)
            sL = sL * (1.0f - vWarpAmt) + (sL * fmCrossIn) * vWarpAmt;

        float sR = sL;
        if (stereoSplit)
        {
            const auto phR = wrap01 (ph + params.stereoPhase * 0.5f);
            const auto readPhaseR = wrap01 (applyPhaseWarp (phR, params.warpMode, vWarpAmt) + fmMod);
            sR = sampleSpectral (table, mip, vWtPos, readPhaseR, params.spectralMode, params.spectralAmount);
            sR = applyAmpWarp (sR, phR, params.warpMode, vWarpAmt);
            if (rmActive)
                sR = sR * (1.0f - vWarpAmt) + (sR * fmCrossIn) * vWarpAmt;
        }

        ph = wrap01 (ph + voiceInc);

        const auto isCenter =
            (nVoices == 1) ||
            ((params.stack == UnisonStack::center || params.stack == UnisonStack::centerOct) && v == nVoices / 2);
        const auto voiceGain = isCenter ? 1.0f : (0.25f + 0.75f * params.unisonBlend);
        const auto vPan = std::clamp (normPos * params.unisonWidth, -1.0f, 1.0f);
        const auto vl = std::sqrt (0.5f * (1.0f - vPan));
        const auto vr = std::sqrt (0.5f * (1.0f + vPan));

        sumL += sL * voiceGain * vl;
        sumR += sR * voiceGain * vr;
        if (v == 0)
            outCenter = sL;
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

void NoiseOscillator::trigger (float phaseOffset, const NoiseSampleData* userSample) noexcept
{
    clickEnv = 1.0f;
    clickPhase = wrap01 (phaseOffset);
    samplePos = (userSample != nullptr && ! userSample->left.empty())
                    ? static_cast<double> (juce::jlimit (0.0f, 0.999f, phaseOffset)) *
                          static_cast<double> (userSample->left.size())
                    : 0.0;
    sampleFinished = false;
}

float NoiseOscillator::nextWhite() noexcept
{
    return nextRand01 (rng) * 2.0f - 1.0f;
}

NoiseSamplePtr NoiseOscillator::loadSampleFile (const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return {};

    const int maxLen = static_cast<int> (std::min<juce::int64> (reader->lengthInSamples, 48000 * 12));
    juce::AudioBuffer<float> tmp (static_cast<int> (std::min<unsigned int> (reader->numChannels, 2u)), maxLen);
    if (! reader->read (&tmp, 0, maxLen, 0, true, reader->numChannels > 1))
        return {};

    auto data = std::make_shared<NoiseSampleData>();
    data->name = file.getFileNameWithoutExtension();
    data->sampleRate = reader->sampleRate > 8000.0 ? reader->sampleRate : 48000.0;
    data->left.assign (tmp.getReadPointer (0), tmp.getReadPointer (0) + maxLen);
    if (tmp.getNumChannels() > 1)
        data->right.assign (tmp.getReadPointer (1), tmp.getReadPointer (1) + maxLen);
    else
        data->right = data->left;
    return data;
}

void NoiseOscillator::processSample (NoiseType type, float color, float pitchSemi, bool keytrack, bool oneShot,
                                     float midiNote, const NoiseSampleData* userSample, float& outL, float& outR,
                                     float pan) noexcept
{
    const auto applyPan = [pan] (float& l, float& r) noexcept
    {
        if (std::abs (pan) > 0.001f)
        {
            const float angle = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f) * 0.25f * std::numbers::pi_v<float>;
            l *= std::cos (angle) * 1.41421356f;
            r *= std::sin (angle) * 1.41421356f;
        }
    };

    if (type == NoiseType::userSample)
    {
        if (userSample == nullptr || userSample->left.empty() || sampleFinished)
        {
            outL = 0.0f;
            outR = 0.0f;
            return;
        }
        const auto len = static_cast<int> (userSample->left.size());
        const double semi = static_cast<double> (pitchSemi) + (keytrack ? static_cast<double> (midiNote - 60.0f) : 0.0);
        const double inc = (userSample->sampleRate / sampleRate) * std::pow (2.0, semi / 12.0);
        const int i0 = static_cast<int> (samplePos);
        const int i1 = oneShot ? std::min (len - 1, i0 + 1) : ((i0 + 1) % len);
        const float frac = static_cast<float> (samplePos - static_cast<double> (i0));
        outL = userSample->left[static_cast<std::size_t> (i0)] * (1.0f - frac) +
               userSample->left[static_cast<std::size_t> (i1)] * frac;
        outR = userSample->right[static_cast<std::size_t> (i0)] * (1.0f - frac) +
               userSample->right[static_cast<std::size_t> (i1)] * frac;
        samplePos += inc;
        if (samplePos >= static_cast<double> (len))
        {
            if (oneShot)
                sampleFinished = true;
            else
                samplePos = std::fmod (samplePos, static_cast<double> (len));
        }
        applyPan (outL, outR);
        return;
    }

    const auto wL = nextWhite();
    const auto wR = nextWhite();
    const auto c = juce::jlimit (0.05f, 0.98f, color);
    const auto pitchMul = std::pow (2.0f, (pitchSemi + (keytrack ? (midiNote - 60.0f) : 0.0f)) / 12.0f);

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
            clickPhase = wrap01 (clickPhase + std::clamp ((400.0f + c * 3200.0f) * pitchMul, 60.0f, 16000.0f) /
                                                  static_cast<float> (sampleRate));
            const auto ring = std::sin (kTwoPi * clickPhase);
            outL = wL * ring * 1.2f;
            outR = wR * ring * 1.2f;
            break;
        }
        case NoiseType::subClick:
        {
            const auto decay = std::exp (-1.0f / (static_cast<float> (sampleRate) * (0.002f + c * 0.015f)));
            clickEnv *= decay;
            clickPhase =
                wrap01 (clickPhase + (1400.0f * clickEnv + 180.0f) * pitchMul / static_cast<float> (sampleRate));
            const auto click = (std::sin (kTwoPi * clickPhase) * 0.7f + wL * 0.3f) * clickEnv;
            outL = click;
            outR = click;
            applyPan (outL, outR);
            return;
        }
        case NoiseType::vinylCrackle:
        {
            const float pop = (std::abs (wL) > (0.996f - c * 0.015f)) ? (wL * 1.4f) : 0.0f;
            b0 = 0.992f * b0 + wL * 0.08f;
            outL = b0 * 0.25f + pop;
            outR = b0 * 0.25f + ((std::abs (wR) > (0.996f - c * 0.015f)) ? (wR * 1.4f) : 0.0f);
            break;
        }
        case NoiseType::tapeHiss:
        {
            const auto hp = wL - hpPrev;
            hpPrev = wL * 0.85f + hpPrev * 0.15f;
            b1 += 0.22f * (hp - b1);
            outL = b1 * 0.55f;
            outR = (b1 * 0.45f + (wR - hpPrev) * 0.15f);
            break;
        }
        case NoiseType::kickTransient:
        {
            const auto decay = std::exp (-1.0f / (static_cast<float> (sampleRate) * (0.004f + c * 0.028f)));
            clickEnv *= decay;
            const float freq = (3200.0f * clickEnv * clickEnv + 90.0f) * pitchMul;
            clickPhase = wrap01 (clickPhase + std::clamp (freq, 40.0f, 16000.0f) / static_cast<float> (sampleRate));
            const float sig = std::tanh ((std::sin (kTwoPi * clickPhase) * 1.3f + wL * 0.25f) * clickEnv);
            outL = sig;
            outR = sig;
            applyPan (outL, outR);
            return;
        }
        case NoiseType::glassAir:
        {
            clickPhase = wrap01 (clickPhase +
                                 std::clamp (1200.0f * pitchMul, 80.0f, 14000.0f) / static_cast<float> (sampleRate));
            const float shimmer =
                std::sin (kTwoPi * clickPhase) * 0.5f + std::sin (kTwoPi * clickPhase * 2.756f) * 0.5f;
            outL = (wL * 0.45f + shimmer * (0.5f + 0.5f * wR)) * 0.75f;
            outR = (wR * 0.45f + shimmer * (0.5f + 0.5f * wL)) * 0.75f;
            break;
        }
        case NoiseType::crowdBreath:
        {
            b0 = 0.96f * b0 + wL * 0.18f;
            b1 = 0.92f * b1 + (wL - b0) * 0.25f;
            outL = b1 * 0.75f;
            outR = (b1 * 0.6f + (wR - b0) * 0.22f);
            break;
        }
        case NoiseType::analogHum:
        {
            clickPhase =
                wrap01 (clickPhase + std::clamp (60.0f * pitchMul, 20.0f, 8000.0f) / static_cast<float> (sampleRate));
            const float hum = std::sin (kTwoPi * clickPhase) * 0.6f + std::sin (kTwoPi * clickPhase * 2.0f) * 0.25f +
                              std::sin (kTwoPi * clickPhase * 3.0f) * 0.12f;
            outL = hum * 0.7f + wL * 0.15f;
            outR = hum * 0.7f + wR * 0.15f;
            break;
        }
        case NoiseType::userSample:
        case NoiseType::count:
            outL = 0.0f;
            outR = 0.0f;
            return;
    }

    lp += c * ((outL + outR) * 0.5f - lp);
    outL = outL * c + lp * (1.0f - c);
    outR = outR * c + lp * (1.0f - c);
    applyPan (outL, outR);
}
} // namespace subforge::dsp
