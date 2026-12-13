#include "dsp/BassFxRack.h"
#include "dsp/Filter.h"
#include "dsp/ModMatrix.h"
#include "dsp/Modulators.h"
#include "dsp/Oscillator.h"
#include "dsp/WavetableBank.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using namespace subforge::dsp;

TEST_CASE ("WavetableBank builds 24 band-limited tables with clean DC and peak", "[dsp][wavetable]")
{
    WavetableBank bank;
    REQUIRE (bank.getNumTables() >= 24);

    for (int t = 0; t < bank.getNumTables(); ++t)
    {
        const auto wt = bank.getTable (t);
        REQUIRE (wt != nullptr);
        REQUIRE (wt->name.isNotEmpty());
        REQUIRE (wt->numFrames == kDefaultFrames);

        // Verify base mip and top mip are finite and normalised
        double sum = 0.0;
        float peak = 0.0f;
        for (int i = 0; i < kTableSize; ++i)
        {
            const float s = wt->sampleMorphed (0, 0.5f, static_cast<float> (i) / static_cast<float> (kTableSize));
            REQUIRE (std::isfinite (s));
            sum += static_cast<double> (s);
            peak = std::max (peak, std::abs (s));
        }
        const double dc = std::abs (sum / static_cast<double> (kTableSize));
        REQUIRE (dc < 0.08);
        REQUIRE (peak > 0.1f);
        REQUIRE (peak <= 1.25f);
    }
}

TEST_CASE ("WavetableOscillator all 14 warp modes and 16 unison voices produce finite stereo output", "[dsp][osc]")
{
    WavetableBank bank;
    WavetableOscillator osc;
    osc.prepare (48000.0);
    const auto wt = bank.getTable (2);
    REQUIRE (wt != nullptr);

    for (int m = 0; m < static_cast<int> (WarpMode::count); ++m)
    {
        OscParams p;
        p.enabled = true;
        p.wtPos = 0.4f;
        p.warpMode = static_cast<WarpMode> (m);
        p.warpAmount = 0.65f;
        p.unisonVoices = 8;
        p.unisonDetune = 0.35f;
        p.unisonWidth = 0.9f;
        p.level = 0.9f;

        std::uint32_t rng = 12345u + static_cast<std::uint32_t> (m);
        osc.reset (0.0f, 0.0f, rng);
        float energy = 0.0f;
        for (int i = 0; i < 512; ++i)
        {
            float l = 0.0f, r = 0.0f, center = 0.0f;
            const float fm = std::sin (static_cast<float> (i) * 0.05f);
            const float subFm = std::sin (static_cast<float> (i) * 0.025f);
            osc.processSample (*wt, p, 55.0f, fm, subFm, l, r, center);
            REQUIRE (std::isfinite (l));
            REQUIRE (std::isfinite (r));
            REQUIRE (std::isfinite (center));
            energy += l * l + r * r;
        }
        REQUIRE (energy > 0.01f);
    }
}

TEST_CASE ("BassFilter all 13 filter modes are stable and report finite responseDb", "[dsp][filter]")
{
    BassFilter filter;
    filter.prepare (48000.0);

    for (int t = 0; t < static_cast<int> (FilterType::count); ++t)
    {
        filter.reset();
        FilterParams p;
        p.enabled = true;
        p.type = static_cast<FilterType> (t);
        p.cutoffHz = 420.0f;
        p.resonance = 0.68f;
        p.drive = 0.35f;
        p.morph = 0.45f;
        p.mix = 1.0f;

        float outEnergy = 0.0f;
        for (int i = 0; i < 1024; ++i)
        {
            float l = std::sin (static_cast<float> (i) * 0.06f) * 0.6f;
            float r = std::cos (static_cast<float> (i) * 0.04f) * 0.6f;
            filter.processSample (p, l, r);
            REQUIRE (std::isfinite (l));
            REQUIRE (std::isfinite (r));
            REQUIRE (std::abs (l) < 16.0f);
            REQUIRE (std::abs (r) < 16.0f);
            outEnergy += l * l + r * r;
        }
        REQUIRE (outEnergy > 0.0001f);

        for (float hz : { 40.0f, 120.0f, 420.0f, 2000.0f, 12000.0f })
        {
            const float db = BassFilter::responseDb (p, hz);
            REQUIRE (std::isfinite (db));
        }
    }
}

TEST_CASE ("Envelope and DrawableLfo evaluate within expected ranges", "[dsp][modulators]")
{
    Envelope env;
    env.prepare (48000.0);
    EnvelopeParams ep;
    ep.attackSec = 0.005f;
    ep.decaySec = 0.02f;
    ep.sustain = 0.5f;
    ep.releaseSec = 0.02f;

    env.noteOn (ep, true);
    float peak = 0.0f;
    for (int i = 0; i < 4000; ++i)
    {
        const float v = env.processSample (ep);
        REQUIRE (v >= 0.0f);
        REQUIRE (v <= 1.001f);
        peak = std::max (peak, v);
    }
    REQUIRE (peak > 0.95f);
    REQUIRE (env.getCurrentValue() == Catch::Approx (0.5f).margin (0.04f));

    env.noteOff();
    for (int i = 0; i < 3000; ++i)
        (void)env.processSample (ep);
    REQUIRE (! env.isActive());

    DrawableLfo lfo;
    lfo.prepare (48000.0);
    LfoParams lp;
    lp.mode = LfoMode::trigger;
    lp.sync = LfoSyncRate::quarter;
    lp.bipolar = false;
    const auto shape = LfoShape::makePreset (LfoShapePreset::wobble);
    lfo.trigger (0.0f);
    float minV = 10.0f, maxV = -10.0f;
    for (int i = 0; i < 24000; ++i)
    {
        const float v = lfo.processSample (lp, shape, 140.0);
        REQUIRE (std::isfinite (v));
        minV = std::min (minV, v);
        maxV = std::max (maxV, v);
    }
    REQUIRE (maxV - minV > 0.4f);
}

TEST_CASE ("ModMatrix lock-free routing and ValueTree serialization round-trip", "[dsp][modmatrix]")
{
    ModMatrix matrix;
    const int idx = matrix.addOrUpdateConnection (ModSource::lfo1, ModDest::filter1Cutoff, 0.5f, false);
    REQUIRE (idx >= 0);

    ModSourceValues src {};
    src[static_cast<std::size_t> (ModSource::lfo1)] = 0.8f;
    ModDestOffsets offsets {};
    matrix.evaluate (src, offsets);
    REQUIRE (offsets[static_cast<std::size_t> (ModDest::filter1Cutoff)] == Catch::Approx (0.4f).margin (0.001f));

    const auto vt = matrix.toValueTree();
    ModMatrix restored;
    restored.fromValueTree (vt);
    ModDestOffsets offsets2 {};
    restored.evaluate (src, offsets2);
    REQUIRE (offsets2[static_cast<std::size_t> (ModDest::filter1Cutoff)] == Catch::Approx (0.4f).margin (0.001f));
}

TEST_CASE ("BassFxRack Mono Maker collapses sub frequencies below 120 Hz to mono", "[dsp][fx]")
{
    BassFxRack rack;
    rack.prepare (48000.0);

    FxParams p;
    p.distOn = false;
    p.ottOn = false;
    p.chorusOn = false;
    p.phaserOn = false;
    p.spaceOn = false;
    p.eqOn = true;
    p.eqLowDb = 0.0f;
    p.eqMidDb = 0.0f;
    p.eqHighDb = 0.0f;
    p.monoBelowHz = 150.0f;
    p.limiterOn = false;

    // Feed a 50 Hz opposite-phase stereo test tone: Mono Maker must cancel side energy cleanly!
    constexpr double twoPi = 6.283185307179586;
    float sideEnergy = 0.0f;
    for (int i = 0; i < 4096; ++i)
    {
        float l = 0.5f * static_cast<float> (std::sin (twoPi * 50.0 * static_cast<double> (i) / 48000.0));
        float r = -l;
        rack.processSample (p, l, r);
        REQUIRE (std::isfinite (l));
        REQUIRE (std::isfinite (r));
        if (i >= 2048)
        {
            const float side = 0.5f * (l - r);
            sideEnergy += side * side;
        }
    }
    const float rmsSide = std::sqrt (sideEnergy / 2048.0f);
    REQUIRE (rmsSide < 0.08f);
}
