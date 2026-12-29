#include "dsp/WavetableBank.h"

#include <juce_dsp/juce_dsp.h>
#include <juce_graphics/juce_graphics.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace subforge::dsp
{
namespace
{
constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

// Max harmonic count kept at each mip level (prevents aliasing at every pitch).
constexpr std::array<int, kNumMipLevels> kMipHarmonics { 512, 256, 128, 64, 32, 16, 8, 4 };

// Normalise a single frame to peak <= 0.98 and remove DC offset.
void normaliseFrame (std::array<float, kTableSize>& f) noexcept
{
    double mean = 0.0;
    for (const auto v : f)
        mean += static_cast<double> (v);
    mean /= static_cast<double> (kTableSize);
    float peak = 0.0f;
    for (auto& v : f)
    {
        v -= static_cast<float> (mean);
        peak = std::max (peak, std::abs (v));
    }
    if (peak > 1.0e-5f)
    {
        const auto scale = 0.98f / peak;
        for (auto& v : f)
            v *= scale;
    }
}

using FrameGenerator = std::function<float (float phase, float morph)>;

WavetablePtr makeSynthetic (const juce::String& name, const juce::String& category, const FrameGenerator& gen)
{
    std::vector<std::array<float, kTableSize>> frames (static_cast<std::size_t> (kDefaultFrames));
    for (int fi = 0; fi < kDefaultFrames; ++fi)
    {
        const auto morph = static_cast<float> (fi) / static_cast<float> (kDefaultFrames - 1);
        auto& frame = frames[static_cast<std::size_t> (fi)];
        for (int i = 0; i < kTableSize; ++i)
        {
            const auto phase = static_cast<float> (i) / static_cast<float> (kTableSize);
            frame[static_cast<std::size_t> (i)] = gen (phase, morph);
        }
        normaliseFrame (frame);
    }
    return WavetableBank::buildFromFrames (name, category, frames);
}

// Additive harmonic table generator (zero aliasing from construction).
using HarmonicGenerator =
    std::function<void (float morph, std::array<float, 128>& amps, std::array<float, 128>& phases)>;

WavetablePtr makeAdditive (const juce::String& name, const juce::String& category, const HarmonicGenerator& gen)
{
    std::vector<std::array<float, kTableSize>> frames (static_cast<std::size_t> (kDefaultFrames));
    std::array<float, 128> amps {};
    std::array<float, 128> phases {};
    for (int fi = 0; fi < kDefaultFrames; ++fi)
    {
        amps.fill (0.0f);
        phases.fill (0.0f);
        const auto morph = static_cast<float> (fi) / static_cast<float> (kDefaultFrames - 1);
        gen (morph, amps, phases);

        auto& frame = frames[static_cast<std::size_t> (fi)];
        frame.fill (0.0f);
        for (int h = 1; h < 128; ++h)
        {
            const auto a = amps[static_cast<std::size_t> (h)];
            if (std::abs (a) < 1.0e-5f)
                continue;
            const auto ph = phases[static_cast<std::size_t> (h)];
            const auto step = kTwoPi * static_cast<float> (h) / static_cast<float> (kTableSize);
            for (int i = 0; i < kTableSize; ++i)
                frame[static_cast<std::size_t> (i)] += a * std::sin (step * static_cast<float> (i) + ph);
        }
        normaliseFrame (frame);
    }
    return WavetableBank::buildFromFrames (name, category, frames);
}

float softSat (float x) noexcept
{
    return std::tanh (x);
}
} // namespace

WavetablePtr WavetableBank::buildFromFrames (const juce::String& name, const juce::String& category,
                                             const std::vector<std::array<float, kTableSize>>& frames)
{
    auto wt = std::make_shared<Wavetable>();
    wt->name = name;
    wt->category = category;
    wt->numFrames = std::max (1, static_cast<int> (frames.size()));

    juce::dsp::FFT fft (kTableOrder);
    std::vector<float> fftBuf (static_cast<std::size_t> (kTableSize * 2), 0.0f);
    std::vector<float> spectrum (static_cast<std::size_t> (kTableSize * 2), 0.0f);

    const auto stride = static_cast<std::size_t> (kTableSize + 1);
    for (int m = 0; m < kNumMipLevels; ++m)
        wt->mipFrames[static_cast<std::size_t> (m)].assign (static_cast<std::size_t> (wt->numFrames) * stride, 0.0f);

    for (int f = 0; f < wt->numFrames; ++f)
    {
        const auto& src = frames[static_cast<std::size_t> (f)];
        std::fill (fftBuf.begin(), fftBuf.end(), 0.0f);
        std::copy (src.begin(), src.end(), fftBuf.begin());
        fft.performRealOnlyForwardTransform (fftBuf.data(), true);

        // Zero DC bin.
        fftBuf[0] = 0.0f;
        fftBuf[1] = 0.0f;

        for (int m = 0; m < kNumMipLevels; ++m)
        {
            const auto maxBin = kMipHarmonics[static_cast<std::size_t> (m)];
            std::fill (spectrum.begin(), spectrum.end(), 0.0f);

            // Keep bins [1..maxBin] with gentle Gibbs taper over the top 15% of bins.
            const auto taperStart = std::max (1, maxBin * 85 / 100);
            for (int bin = 1; bin <= maxBin && bin < kTableSize / 2; ++bin)
            {
                float w = 1.0f;
                if (bin > taperStart && maxBin > taperStart)
                {
                    const auto t = static_cast<float> (bin - taperStart) / static_cast<float> (maxBin - taperStart);
                    w = 0.5f * (1.0f + std::cos (std::numbers::pi_v<float> * t));
                }
                const auto re = fftBuf[static_cast<std::size_t> (bin * 2)] * w;
                const auto im = fftBuf[static_cast<std::size_t> (bin * 2 + 1)] * w;
                spectrum[static_cast<std::size_t> (bin * 2)] = re;
                spectrum[static_cast<std::size_t> (bin * 2 + 1)] = im;
                const auto conjBin = kTableSize - bin;
                spectrum[static_cast<std::size_t> (conjBin * 2)] = re;
                spectrum[static_cast<std::size_t> (conjBin * 2 + 1)] = -im;
            }

            fft.performRealOnlyInverseTransform (spectrum.data());
            auto* dst = wt->mipFrames[static_cast<std::size_t> (m)].data() + static_cast<std::size_t> (f) * stride;
            float peak = 0.0f;
            for (int i = 0; i < kTableSize; ++i)
            {
                dst[i] = spectrum[static_cast<std::size_t> (i)];
                peak = std::max (peak, std::abs (dst[i]));
            }
            if (peak > 1.0f)
            {
                const auto inv = 0.98f / peak;
                for (int i = 0; i < kTableSize; ++i)
                    dst[i] *= inv;
            }
            dst[kTableSize] = dst[0]; // guard sample for wrap-free interpolation
        }
    }
    return wt;
}

WavetableBank::WavetableBank()
{
    tables.reserve (64); // never reallocates: audio thread reads tables concurrently with user imports/edits

    // 1. Basic Shapes: Sine -> Triangle -> Saw -> Square -> Narrow Pulse
    tables.push_back (makeSynthetic ("Basic Shapes", "Basic",
                                     [] (float p, float m)
                                     {
                                         const auto sine = std::sin (kTwoPi * p);
                                         const auto tri = 1.0f - 4.0f * std::abs (std::round (p - 0.25f) - (p - 0.25f));
                                         const auto saw = 2.0f * p - 1.0f;
                                         const auto sq = p < 0.5f ? 1.0f : -1.0f;
                                         const auto pulse = p < 0.18f ? 1.0f : -1.0f;
                                         const auto seg = m * 4.0f;
                                         if (seg < 1.0f)
                                             return sine + (tri - sine) * seg;
                                         if (seg < 2.0f)
                                             return tri + (saw - tri) * (seg - 1.0f);
                                         if (seg < 3.0f)
                                             return saw + (sq - saw) * (seg - 2.0f);
                                         return sq + (pulse - sq) * (seg - 3.0f);
                                     }));

    // 2. Analog Warm (Moog/Juno smooth harmonic rolloff + subtle even saturation)
    tables.push_back (makeAdditive ("Analog Warm", "Analog",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>& phases)
                                    {
                                        const auto bright = 0.2f + m * 0.8f;
                                        for (int h = 1; h <= 48; ++h)
                                        {
                                            const auto fh = static_cast<float> (h);
                                            const auto roll = std::pow (1.0f / fh, 1.35f - bright * 0.55f);
                                            const auto oddBoost = (h % 2 == 1) ? 1.0f : (0.35f + 0.65f * m);
                                            amps[static_cast<std::size_t> (h)] = roll * oddBoost;
                                            phases[static_cast<std::size_t> (h)] = 0.12f * fh * m;
                                        }
                                    }));

    // 3. Reese Dirt (Detuned multi-harmonic beating sawteeth)
    tables.push_back (makeSynthetic ("Reese Dirt", "Reese",
                                     [] (float p, float m)
                                     {
                                         const auto a = 2.0f * p - 1.0f;
                                         const auto p2 = std::fmod (p + 0.17f + m * 0.63f, 1.0f);
                                         const auto p3 = std::fmod (p * 2.0f + m * 0.41f, 1.0f);
                                         const auto b = 2.0f * p2 - 1.0f;
                                         const auto c = (2.0f * p3 - 1.0f) * 0.45f;
                                         return softSat ((a + b * (0.65f + 0.35f * m) + c) * (1.2f + 1.8f * m));
                                     }));

    // 4. Neuro Monster (Aggressive asymmetric phase-dispersed neuro teeth)
    tables.push_back (makeSynthetic (
        "Neuro Monster", "Neuro",
        [] (float p, float m)
        {
            const auto w = p + 0.22f * m * std::sin (kTwoPi * p * (2.0f + 4.0f * m));
            const auto core = std::sin (kTwoPi * w * (1.0f + 2.0f * m) + 3.2f * m * std::sin (kTwoPi * p));
            const auto grit = std::tanh (core * (1.5f + 4.5f * m)) - 0.3f * std::sin (kTwoPi * p * 3.0f);
            return grit;
        }));

    // 5. Acid 303 (TB-303 squelchy resonant saw-to-square morph)
    tables.push_back (makeSynthetic ("Acid 303", "Acid",
                                     [] (float p, float m)
                                     {
                                         const auto saw = 2.0f * p - 1.0f;
                                         const auto sq = std::tanh (std::sin (kTwoPi * p) * (3.0f + 10.0f * m));
                                         const auto res = std::sin (kTwoPi * p * (5.0f + 11.0f * m)) *
                                                          std::exp (-3.5f * p) * (0.35f + 0.65f * m);
                                         return softSat ((saw * (1.0f - m * 0.6f) + sq * m * 0.6f) * 1.4f + res);
                                     }));

    // 6. FM Growl (Classic dubstep/neuro carrier+modulator FM formant sweep)
    tables.push_back (makeSynthetic ("FM Growl", "Growl",
                                     [] (float p, float m)
                                     {
                                         const auto modRatio = 2.0f + std::floor (m * 5.0f) * 0.5f;
                                         const auto idx = 0.5f + m * 7.5f;
                                         const auto mod = std::sin (kTwoPi * p * modRatio) * idx;
                                         const auto car = std::sin (kTwoPi * p + mod);
                                         return softSat (car * (1.1f + 1.4f * m) + 0.35f * std::sin (kTwoPi * p));
                                     }));

    // 7. Vowel A-E-I-O-U (Vocal formant bass table)
    tables.push_back (makeAdditive ("Vowel A-E-I-O-U", "Formant",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>&)
                                    {
                                        // Formant harmonic centres across 5 vowels relative to ~65 Hz bass fundamental.
                                        constexpr float f1[] { 10.0f, 7.0f, 4.5f, 7.5f, 5.0f };
                                        constexpr float f2[] { 18.0f, 30.0f, 36.0f, 13.0f, 11.0f };
                                        constexpr float f3[] { 40.0f, 44.0f, 48.0f, 38.0f, 35.0f };
                                        const auto seg = m * 4.0f;
                                        const auto i0 = std::min (3, static_cast<int> (seg));
                                        const auto t = seg - static_cast<float> (i0);
                                        const auto c1 = f1[i0] + (f1[i0 + 1] - f1[i0]) * t;
                                        const auto c2 = f2[i0] + (f2[i0 + 1] - f2[i0]) * t;
                                        const auto c3 = f3[i0] + (f3[i0 + 1] - f3[i0]) * t;
                                        amps[1] = 1.0f;
                                        for (int h = 2; h < 64; ++h)
                                        {
                                            const auto fh = static_cast<float> (h);
                                            const auto g1 = std::exp (-0.5f * std::pow ((fh - c1) / 2.2f, 2.0f));
                                            const auto g2 =
                                                0.85f * std::exp (-0.5f * std::pow ((fh - c2) / 3.2f, 2.0f));
                                            const auto g3 =
                                                0.55f * std::exp (-0.5f * std::pow ((fh - c3) / 4.0f, 2.0f));
                                            amps[static_cast<std::size_t> (h)] = (0.08f / fh) + g1 + g2 + g3;
                                        }
                                    }));

    // 8. Monster Talk (Throaty robotic bass vowel morph)
    tables.push_back (makeSynthetic ("Monster Talk", "Growl",
                                     [] (float p, float m)
                                     {
                                         const auto fA = 4.0f + m * 10.0f;
                                         const auto fB = 15.0f - m * 8.0f;
                                         const auto env = 0.5f * (1.0f - std::cos (kTwoPi * p));
                                         const auto s =
                                             std::sin (kTwoPi * p) * 0.7f + env * (std::sin (kTwoPi * p * fA) * 0.8f +
                                                                                   std::sin (kTwoPi * p * fB) * 0.55f);
                                         return softSat (s * (1.5f + 2.5f * m));
                                     }));

    // 9. Sub Harmonics (Pure sub fundamental + musical 2nd/3rd/5th warmth)
    tables.push_back (makeAdditive ("Sub Harmonics", "Sub",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>&)
                                    {
                                        amps[1] = 1.0f;
                                        amps[2] = 0.05f + 0.42f * m;
                                        amps[3] = 0.02f + 0.30f * m * m;
                                        amps[4] = 0.14f * std::max (0.0f, m - 0.3f);
                                        amps[5] = 0.10f * std::max (0.0f, m - 0.5f);
                                        amps[6] = 0.06f * std::max (0.0f, m - 0.65f);
                                    }));

    // 10. Metallic Fold (West-coast Buchla/Serge wavefolder harmonic sweep)
    tables.push_back (makeSynthetic ("Metallic Fold", "Metallic",
                                     [] (float p, float m)
                                     {
                                         const auto drive = 1.0f + m * 7.0f;
                                         return std::sin (drive * std::sin (kTwoPi * p)) * 0.85f +
                                                0.25f * std::sin (kTwoPi * p);
                                     }));

    // 11. Wobble Grime (UK dubstep/grime hollow mid-bite)
    tables.push_back (makeAdditive ("Wobble Grime", "Dubstep",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>&)
                                    {
                                        amps[1] = 1.0f;
                                        for (int h = 3; h <= 45; h += 2)
                                        {
                                            const auto fh = static_cast<float> (h);
                                            const auto peak =
                                                std::exp (-0.5f * std::pow ((fh - (3.0f + m * 18.0f)) / 3.5f, 2.0f));
                                            amps[static_cast<std::size_t> (h)] = (0.4f / fh) + 0.9f * peak;
                                        }
                                    }));

    // 12. Hollow Square (Woody UK garage / donk odd harmonics)
    tables.push_back (makeAdditive (
        "Hollow Square", "Garage",
        [] (float m, std::array<float, 128>& amps, std::array<float, 128>&)
        {
            for (int h = 1; h <= 41; h += 2)
            {
                const auto fh = static_cast<float> (h);
                const auto notch = 1.0f - 0.85f * std::exp (-0.5f * std::pow ((fh - (5.0f + m * 12.0f)) / 2.0f, 2.0f));
                amps[static_cast<std::size_t> (h)] = (1.0f / std::pow (fh, 1.15f - 0.35f * m)) * notch;
            }
        }));

    // 13. Donk FM (Sharp percussive bell-to-bass FM)
    tables.push_back (makeSynthetic ("Donk FM", "Garage",
                                     [] (float p, float m)
                                     {
                                         const auto mod = std::sin (kTwoPi * p * 3.0f) * (0.2f + m * 4.2f) +
                                                          std::sin (kTwoPi * p * 5.0f) * (m * 1.4f);
                                         return std::sin (kTwoPi * p + mod);
                                     }));

    // 14. PWM Saw (Variable pulse-width sawtooth hybrid)
    tables.push_back (makeSynthetic ("PWM Saw", "Analog",
                                     [] (float p, float m)
                                     {
                                         const auto pw = 0.08f + 0.84f * m;
                                         const auto s1 = 2.0f * p - 1.0f;
                                         const auto s2 = 2.0f * std::fmod (p + pw, 1.0f) - 1.0f;
                                         return (s1 - s2) * 0.65f + s1 * 0.35f;
                                     }));

    // 15. Dirty Organ (Classic house/UKG drawbar bass)
    tables.push_back (makeAdditive ("Dirty Organ", "House",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>&)
                                    {
                                        amps[1] = 1.0f;
                                        amps[2] = 0.7f * (1.0f - 0.3f * m);
                                        amps[3] = 0.85f * (0.3f + 0.7f * m);
                                        amps[4] = 0.55f * m;
                                        amps[6] = 0.40f * m;
                                        amps[8] = 0.35f * m * m;
                                        amps[12] = 0.25f * m * m;
                                        amps[16] = 0.18f * m * m;
                                    }));

    // 16. Digital Crush (Quantized bit-depth stepped bass morph)
    tables.push_back (makeSynthetic ("Digital Crush", "Digital",
                                     [] (float p, float m)
                                     {
                                         const auto raw = std::sin (kTwoPi * p) * 0.6f + (2.0f * p - 1.0f) * 0.4f;
                                         const auto steps = 2.0f + (1.0f - m) * 28.0f;
                                         return std::round (raw * steps) / steps;
                                     }));

    // 17. Pluck Metallic (Tight neuro/DnB metallic pluck)
    tables.push_back (makeAdditive ("Pluck Metallic", "Neuro",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>& phases)
                                    {
                                        amps[1] = 1.0f;
                                        for (int h = 2; h < 64; ++h)
                                        {
                                            const auto fh = static_cast<float> (h);
                                            const auto mod = 0.5f + 0.5f * std::cos (fh * (0.6f + m * 2.1f));
                                            amps[static_cast<std::size_t> (h)] =
                                                (mod / std::pow (fh, 0.9f)) * (0.3f + 0.7f * m);
                                            phases[static_cast<std::size_t> (h)] = fh * fh * 0.05f * m;
                                        }
                                    }));

    // 18. Liquid Reese (Warm liquid DnB sub/mid movement)
    tables.push_back (makeAdditive ("Liquid Reese", "Reese",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>& phases)
                                    {
                                        for (int h = 1; h <= 32; ++h)
                                        {
                                            const auto fh = static_cast<float> (h);
                                            const auto comb = std::abs (std::cos (kTwoPi * (fh * 0.08f + m * 0.5f)));
                                            amps[static_cast<std::size_t> (h)] = comb / std::pow (fh, 1.15f);
                                            phases[static_cast<std::size_t> (h)] = kTwoPi * m * (fh * 0.25f);
                                        }
                                    }));

    // 19. Cyber Saw (Hyper-bright formant-combed supersaw)
    tables.push_back (makeAdditive ("Cyber Saw", "Digital",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>& phases)
                                    {
                                        for (int h = 1; h <= 96; ++h)
                                        {
                                            const auto fh = static_cast<float> (h);
                                            const auto ripple =
                                                0.35f + 0.65f * std::abs (std::sin (fh * (0.25f + m * 0.9f)));
                                            amps[static_cast<std::size_t> (h)] = ripple / std::pow (fh, 0.85f);
                                            phases[static_cast<std::size_t> (h)] = 0.37f * fh * (1.0f + m);
                                        }
                                    }));

    // 20. Phase Scrape (High-order allpass phase dispersal scrape)
    tables.push_back (makeAdditive ("Phase Scrape", "Neuro",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>& phases)
                                    {
                                        for (int h = 1; h <= 64; ++h)
                                        {
                                            const auto fh = static_cast<float> (h);
                                            amps[static_cast<std::size_t> (h)] = 1.0f / std::pow (fh, 0.95f);
                                            phases[static_cast<std::size_t> (h)] = m * 14.0f * std::log (fh + 1.0f);
                                        }
                                    }));

    // 21. 808 Drive (Pure 808 sine -> warm asymmetric clipped boom)
    tables.push_back (makeSynthetic ("808 Drive", "Sub",
                                     [] (float p, float m)
                                     {
                                         const auto s = std::sin (kTwoPi * p);
                                         const auto drive = 1.0f + m * 8.0f;
                                         return std::tanh (s * drive + 0.18f * m * s * s);
                                     }));

    // 22. Hoover Classic (Rave/jungle PWM-detuned hoover)
    tables.push_back (makeSynthetic ("Hoover Classic", "Rave",
                                     [] (float p, float m)
                                     {
                                         const auto p1 = std::fmod (p + 0.15f * std::sin (kTwoPi * p + m * 3.0f), 1.0f);
                                         const auto s1 = 2.0f * p1 - 1.0f;
                                         const auto s2 = 2.0f * std::fmod (p * 2.0f + m * 0.5f, 1.0f) - 1.0f;
                                         const auto sub = p < 0.5f ? 0.5f : -0.5f;
                                         return softSat ((s1 + s2 * 0.6f + sub) * (1.0f + 1.2f * m));
                                     }));

    // 23. Sync Tear (Hard-sync sweep captured across 64 frames)
    tables.push_back (makeSynthetic ("Sync Tear", "Neuro",
                                     [] (float p, float m)
                                     {
                                         const auto ratio = 1.0f + m * 7.5f;
                                         const auto sp = std::fmod (p * ratio, 1.0f);
                                         const auto win = std::sin (std::numbers::pi_v<float> * p);
                                         return (2.0f * sp - 1.0f) * (0.35f + 0.65f * win);
                                     }));

    // 24. Fractal Noise (Textural pitched noise-harmonic morph)
    tables.push_back (makeAdditive ("Fractal Noise", "Texture",
                                    [] (float m, std::array<float, 128>& amps, std::array<float, 128>& phases)
                                    {
                                        amps[1] = 1.0f;
                                        for (int h = 2; h <= 96; ++h)
                                        {
                                            const auto fh = static_cast<float> (h);
                                            const auto pseudo =
                                                std::fmod (std::sin (fh * 12.9898f + 78.233f) * 43758.5453f, 1.0f);
                                            const auto mag = std::abs (pseudo);
                                            amps[static_cast<std::size_t> (h)] = (mag * m) / std::pow (fh, 0.7f);
                                            phases[static_cast<std::size_t> (h)] = kTwoPi * pseudo;
                                        }
                                    }));
}

int WavetableBank::getNumTables() const noexcept
{
    const juce::SpinLock::ScopedLockType sl (tablesLock);
    return static_cast<int> (tables.size());
}

WavetablePtr WavetableBank::getTable (int index) const noexcept
{
    const juce::SpinLock::ScopedLockType sl (tablesLock);
    if (tables.empty())
        return {};
    return tables[static_cast<std::size_t> (juce::jlimit (0, static_cast<int> (tables.size()) - 1, index))];
}

juce::StringArray WavetableBank::getTableNames() const
{
    const juce::SpinLock::ScopedLockType sl (tablesLock);
    juce::StringArray names;
    for (const auto& t : tables)
        names.add (t->name);
    return names;
}

juce::Result WavetableBank::importWavFile (const juce::File& file, int& outIndex, WavetableImportMode mode,
                                           int fixedFrameSize)
{
    if (! file.existsAsFile())
        return juce::Result::fail ("File not found: " + file.getFullPathName());

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return juce::Result::fail ("Unsupported audio file: " + file.getFileName());

    const auto totalSamples = static_cast<int> (
        std::min<juce::int64> (reader->lengthInSamples, static_cast<juce::int64> (kMaxFrames) * kTableSize));
    if (totalSamples < 32)
        return juce::Result::fail ("Audio file is too short to build a wavetable.");

    juce::AudioBuffer<float> buf (static_cast<int> (reader->numChannels), totalSamples);
    if (! reader->read (&buf, 0, totalSamples, 0, true, true))
        return juce::Result::fail ("Could not read audio data.");

    const auto* ch = buf.getReadPointer (0);

    auto resampleSlice = [&] (int startIdx, int sliceLen, std::array<float, kTableSize>& dst, bool applyWindow)
    {
        const int safeLen = std::max (2, sliceLen);
        for (int i = 0; i < kTableSize; ++i)
        {
            const float pos =
                static_cast<float> (i) / static_cast<float> (kTableSize) * static_cast<float> (safeLen - 1);
            const int idx0 = std::clamp (startIdx + static_cast<int> (pos), 0, totalSamples - 1);
            const int idx1 = std::min (totalSamples - 1, idx0 + 1);
            const float frac = pos - std::floor (pos);
            float v = ch[idx0] + frac * (ch[idx1] - ch[idx0]);
            if (applyWindow)
            {
                const float fade = static_cast<float> (std::min (i, kTableSize - 1 - i)) / 32.0f;
                if (fade < 1.0f)
                    v *= 0.5f - 0.5f * std::cos (std::numbers::pi_v<float> * fade);
            }
            dst[static_cast<std::size_t> (i)] = v;
        }
        normaliseFrame (dst);
    };

    int cycleLen = kTableSize;
    if (mode == WavetableImportMode::fixedFrameSize)
    {
        cycleLen = juce::jlimit (32, kTableSize * 2, fixedFrameSize);
    }
    else if (mode == WavetableImportMode::fftPitchTracked)
    {
        // Estimate fundamental cycle length via normalized autocorrelation in [32..2048] samples
        const int searchLen = std::min (totalSamples, 4096);
        const int maxLag = std::min (kTableSize, searchLen / 2);
        int bestLag = std::min (512, maxLag);
        double bestCorr = -1.0e9;
        for (int lag = 32; lag <= maxLag; ++lag)
        {
            double corr = 0.0;
            const int n = searchLen - lag;
            for (int i = 0; i < n; i += 2)
                corr += static_cast<double> (ch[i]) * static_cast<double> (ch[i + lag]);
            corr /= static_cast<double> (std::max (1, n));
            if (corr > bestCorr)
            {
                bestCorr = corr;
                bestLag = lag;
            }
        }
        cycleLen = juce::jlimit (32, kTableSize, bestLag);
    }

    std::vector<std::array<float, kTableSize>> frames;
    if (mode == WavetableImportMode::crossfade256)
    {
        const int numFrames = juce::jlimit (1, kMaxFrames, std::max (1, totalSamples / 512));
        frames.resize (static_cast<std::size_t> (numFrames));
        const int sliceLen = std::min (kTableSize, std::max (64, totalSamples / std::max (1, numFrames)));
        for (int f = 0; f < numFrames; ++f)
        {
            const int maxStart = std::max (0, totalSamples - sliceLen);
            const int start = numFrames > 1 ? (f * maxStart) / (numFrames - 1) : 0;
            resampleSlice (start, sliceLen, frames[static_cast<std::size_t> (f)], true);
        }
    }
    else
    {
        const int numFrames = juce::jlimit (1, kMaxFrames, std::max (1, totalSamples / cycleLen));
        frames.resize (static_cast<std::size_t> (numFrames));
        for (int f = 0; f < numFrames; ++f)
        {
            const int start = std::min (std::max (0, totalSamples - 2), f * cycleLen);
            const int avail = std::min (cycleLen, totalSamples - start);
            if (avail == kTableSize)
            {
                auto& dst = frames[static_cast<std::size_t> (f)];
                for (int i = 0; i < kTableSize; ++i)
                    dst[static_cast<std::size_t> (i)] = ch[start + i];
                normaliseFrame (dst);
            }
            else
            {
                resampleSlice (start, avail, frames[static_cast<std::size_t> (f)],
                               mode == WavetableImportMode::fftPitchTracked);
            }
        }
    }

    auto wt = buildFromFrames (file.getFileNameWithoutExtension(), "User", frames);
    outIndex = addOrReplaceCustomTable (std::move (wt));
    return juce::Result::ok();
}

juce::Result WavetableBank::importImageFile (const juce::File& file, int& outIndex)
{
    if (! file.existsAsFile())
        return juce::Result::fail ("Image file not found: " + file.getFullPathName());

    const auto img = juce::ImageFileFormat::loadFrom (file);
    if (! img.isValid() || img.getWidth() < 4 || img.getHeight() < 1)
        return juce::Result::fail ("Unsupported or invalid image file: " + file.getFileName());

    const int numFrames = juce::jlimit (1, kMaxFrames, img.getHeight());
    const int imgW = img.getWidth();
    const int imgH = img.getHeight();
    std::vector<std::array<float, kTableSize>> frames (static_cast<std::size_t> (numFrames));

    // Serum PNG import: each row encodes harmonic amplitudes (left = low harmonics, right = high harmonics)
    constexpr int maxHarm = 64;
    for (int f = 0; f < numFrames; ++f)
    {
        const int y = std::clamp ((f * imgH) / std::max (1, numFrames), 0, imgH - 1);
        auto& dst = frames[static_cast<std::size_t> (f)];
        dst.fill (0.0f);
        for (int h = 1; h <= maxHarm; ++h)
        {
            const int x = std::clamp (((h - 1) * imgW) / maxHarm, 0, imgW - 1);
            const auto px = img.getPixelAt (x, y);
            const float mag = px.getPerceivedBrightness() / std::sqrt (static_cast<float> (h));
            if (mag < 0.01f)
                continue;
            const float phase = px.getHue() * kTwoPi;
            const float step = kTwoPi * static_cast<float> (h) / static_cast<float> (kTableSize);
            for (int i = 0; i < kTableSize; ++i)
                dst[static_cast<std::size_t> (i)] += mag * std::sin (step * static_cast<float> (i) + phase);
        }
        normaliseFrame (dst);
    }

    auto wt = buildFromFrames (file.getFileNameWithoutExtension() + " (IMG)", "User", frames);
    outIndex = addOrReplaceCustomTable (std::move (wt));
    return juce::Result::ok();
}

int WavetableBank::addOrReplaceCustomTable (WavetablePtr table)
{
    if (table == nullptr)
        return 0;
    const juce::SpinLock::ScopedLockType sl (tablesLock);
    for (std::size_t i = 24; i < tables.size(); ++i)
    {
        if (tables[i] != nullptr && tables[i]->name == table->name)
        {
            tables[i] = std::move (table);
            return static_cast<int> (i);
        }
    }
    if (tables.size() >= 64)
    {
        tables.back() = std::move (table);
        return static_cast<int> (tables.size()) - 1;
    }
    tables.push_back (std::move (table));
    return static_cast<int> (tables.size()) - 1;
}
} // namespace subforge::dsp
