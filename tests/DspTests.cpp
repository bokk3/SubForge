#include "dsp/BassFxRack.h"
#include "dsp/Filter.h"
#include "dsp/ModMatrix.h"
#include "dsp/Modulators.h"
#include "dsp/Oscillator.h"
#include "dsp/WavetableBank.h"
#include "dsp/WavetableEditor.h"

#include <juce_graphics/juce_graphics.h>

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

TEST_CASE ("WavetableOscillator all 14 warp modes and 10 spectral morph modes produce finite output", "[dsp][osc]")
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
        p.unisonPower = 0.35f;
        p.stereoPhase = 0.25f;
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

    for (int sm = 0; sm < static_cast<int> (SpectralMorph::count); ++sm)
    {
        OscParams p;
        p.enabled = true;
        p.wtPos = 0.5f;
        p.spectralMode = static_cast<SpectralMorph> (sm);
        p.spectralAmount = 0.6f;
        p.unisonVoices = 4;
        p.level = 0.85f;

        std::uint32_t rng = 54321u + static_cast<std::uint32_t> (sm);
        osc.reset (0.0f, 0.0f, rng);
        float energy = 0.0f;
        for (int i = 0; i < 256; ++i)
        {
            float l = 0.0f, r = 0.0f, center = 0.0f;
            osc.processSample (*wt, p, 82.4f, 0.0f, 0.0f, l, r, center);
            REQUIRE (std::isfinite (l));
            REQUIRE (std::isfinite (r));
            energy += l * l + r * r;
        }
        REQUIRE (energy > 0.005f);
    }
}

TEST_CASE ("WavetableEditorEngine formula parser, harmonic FFT, and morphing build valid wavetables", "[dsp][wtedit]")
{
    WavetableEditorEngine ed;
    REQUIRE (ed.applyFormula ("tanh((1 + 3*z) * sin(pi*x + 2*z*sin(3*pi*x)))", true).isEmpty());
    REQUIRE (ed.applyFormula ("invalid_fn(x)", false).isNotEmpty());

    std::array<float, kNumHarmonics> mags {}, phases {};
    ed.extractHarmonics (32, mags, phases);
    REQUIRE (mags[0] > 0.05f);
    mags[2] = 0.65f;
    ed.applyHarmonics (32, mags, phases);
    ed.morphFrames (0, 32, true);

    const auto built = ed.buildWavetable ("Formula Test");
    REQUIRE (built != nullptr);
    REQUIRE (built->numFrames == kDefaultFrames);
    for (int i = 0; i < 64; ++i)
        REQUIRE (std::isfinite (built->sampleMorphed (0, 0.5f, static_cast<float> (i) / 64.0f)));
}

TEST_CASE ("BassFilter all 50 filter modes are stable and report finite responseDb", "[dsp][filter]")
{
    BassFilter filter;
    filter.prepare (48000.0);
    REQUIRE (static_cast<int> (FilterType::count) == 50);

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
        p.pan = 0.15f;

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

TEST_CASE ("Envelope, DrawableLfo, and RandomGenerator evaluate cleanly", "[dsp][modulators]")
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
    lp.delaySec = 0.01f;
    lp.riseSec = 0.02f;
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

    // Vital-style RandomGenerator (all 4 styles)
    RandomGenerator rnd;
    rnd.prepare (48000.0);
    for (int st = 0; st < static_cast<int> (RandomStyle::count); ++st)
    {
        rnd.reset (999u + static_cast<std::uint32_t> (st));
        RandomParams rp;
        rp.style = static_cast<RandomStyle> (st);
        rp.sync = LfoSyncRate::freeHz;
        rp.rateHz = 8.0f;
        rp.bipolar = true;
        float rMin = 10.0f, rMax = -10.0f;
        for (int i = 0; i < 8000; ++i)
        {
            const float v = rnd.processSample (rp, 140.0);
            REQUIRE (std::isfinite (v));
            REQUIRE (v >= -1.05f);
            REQUIRE (v <= 1.05f);
            rMin = std::min (rMin, v);
            rMax = std::max (rMax, v);
        }
        REQUIRE (rMax - rMin > 0.05f);
    }
}

TEST_CASE ("ModMatrix 64-slot aux source, remap curve, and ValueTree round-trip", "[dsp][modmatrix]")
{
    ModMatrix matrix;
    ModSlot slot;
    slot.source = ModSource::lfo1;
    slot.auxSource = ModSource::modWheel;
    slot.dest = ModDest::filter1Cutoff;
    slot.amount = 0.5f;
    slot.curve = 0.0f;
    slot.bipolar = false;
    slot.enabled = true;
    matrix.setSlot (0, slot);

    ModSourceValues src {};
    src[static_cast<std::size_t> (ModSource::lfo1)] = 0.8f;
    src[static_cast<std::size_t> (ModSource::modWheel)] = 0.5f;
    ModDestOffsets offsets {};
    matrix.evaluate (src, offsets);
    REQUIRE (offsets[static_cast<std::size_t> (ModDest::filter1Cutoff)] == Catch::Approx (0.2f).margin (0.001f));

    const auto vt = matrix.toValueTree();
    ModMatrix restored;
    restored.fromValueTree (vt);
    ModDestOffsets offsets2 {};
    restored.evaluate (src, offsets2);
    REQUIRE (offsets2[static_cast<std::size_t> (ModDest::filter1Cutoff)] == Catch::Approx (0.2f).margin (0.001f));
}

TEST_CASE ("BassFxRack 10-slot reorderable chain and Mono Maker work cleanly", "[dsp][fx]")
{
    BassFxRack rack;
    rack.prepare (48000.0);

    // 1. Verify Mono Maker collapses 50 Hz opposite-phase stereo to mono
    FxParams p;
    p.distOn = false;
    p.ottOn = false;
    p.chorusOn = false;
    p.flangerOn = false;
    p.phaserOn = false;
    p.delayOn = false;
    p.reverbOn = false;
    p.fxFilter.enabled = false;
    p.eqOn = true;
    p.eqLowDb = 0.0f;
    p.eqMidDb = 0.0f;
    p.eqHighDb = 0.0f;
    p.monoBelowHz = 150.0f;
    p.limiterOn = false;

    constexpr double twoPi = 6.283185307179586;
    float sideEnergy = 0.0f;
    for (int i = 0; i < 4096; ++i)
    {
        float l = 0.5f * static_cast<float> (std::sin (twoPi * 50.0 * static_cast<double> (i) / 48000.0));
        float r = -l;
        rack.processSample (p, 140.0, l, r);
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

    // 2. Verify all 10 slots enabled in a custom reversed order produce finite audio
    rack.reset();
    p.distOn = true;
    p.distFilterQ = 0.6f;
    p.ottOn = true;
    p.compMultiband = false; // also exercise single-band studio compressor!
    p.compThresholdDb = -18.0f;
    p.compRatio = 6.0f;
    p.compGainDb = 4.0f;
    p.chorusOn = true;
    p.trueChorusOn = true;
    p.trueChorusMix = 0.55f;
    p.flangerOn = true;
    p.phaserOn = true;
    p.delayOn = true;
    p.reverbOn = true;
    p.reverbHall = true;
    p.reverbSpin = 0.6f;
    p.reverbSpinDepth = 0.5f;
    p.eqLowMode = EqBandMode::cut;
    p.eqHighMode = EqBandMode::peak;
    p.fxFilter.enabled = true;
    p.limiterOn = true;
    std::reverse (p.order.begin(), p.order.end());

    float fxEnergy = 0.0f;
    for (int i = 0; i < 2048; ++i)
    {
        float l = 0.4f * std::sin (static_cast<float> (i) * 0.05f);
        float r = 0.4f * std::cos (static_cast<float> (i) * 0.05f);
        rack.processSample (p, 140.0, l, r);
        REQUIRE (std::isfinite (l));
        REQUIRE (std::isfinite (r));
        fxEnergy += l * l + r * r;
    }
    REQUIRE (fxEnergy > 0.01f);
}

TEST_CASE ("Serum 1 parity: 256-frame wavetables, global unison modes, 13 noise types, and LFO loop/file",
           "[dsp][serum1]")
{
    // 256-frame wavetable editor + transforms
    WavetableEditorEngine ed;
    ed.setNumFrames (256);
    REQUIRE (ed.getNumFrames() == 256);
    REQUIRE (ed.applyFormula ("tanh((1 + 2*z) * sin(pi*x)) + 0.1*rand(q)", true).isEmpty());
    ed.crossfadeEdges (0);
    ed.crossfadeFrames (3);
    ed.zeroPhaseFrame (128);
    ed.normalizeAllFrames();
    ed.removeDcAllFrames();
    const auto wt256 = ed.buildWavetable ("Serum 256");
    REQUIRE (wt256 != nullptr);
    REQUIRE (wt256->numFrames == 256);

    // Serum PNG image-to-wavetable import
    {
        juce::Image img (juce::Image::RGB, 32, 16, true);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 32; ++x)
                img.setPixelAt (x, y,
                                juce::Colour::fromHSV (static_cast<float> (x) / 32.0f, 0.8f,
                                                       1.0f - static_cast<float> (y) / 20.0f, 1.0f));
        const auto tmpPng =
            juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("subforge_test_wt.png");
        {
            juce::FileOutputStream os (tmpPng);
            juce::PNGImageFormat fmt;
            REQUIRE (fmt.writeImageToStream (img, os));
        }
        WavetableBank bank;
        int imgIdx = -1;
        REQUIRE (bank.importImageFile (tmpPng, imgIdx).wasOk());
        REQUIRE (imgIdx >= 24);
        const auto imgWt = bank.getTable (imgIdx);
        REQUIRE (imgWt != nullptr);
        REQUIRE (imgWt->numFrames == 16);
        tmpPng.deleteFile();
    }

    // Global Unison modes + WT/Warp spread
    WavetableOscillator osc;
    osc.prepare (48000.0);
    for (int um = 0; um < static_cast<int> (UnisonMode::count); ++um)
    {
        OscParams op;
        op.enabled = true;
        op.unisonVoices = 7;
        op.unisonDetune = 0.4f;
        op.unisonRange = 7.0f;
        op.unisonMode = static_cast<UnisonMode> (um);
        op.unisonWtSpread = 0.6f;
        op.unisonWarpSpread = 0.4f;
        op.warpMode = WarpMode::bendPlusMinus;
        op.warpAmount = 0.35f;
        op.wtPos = 0.5f;
        std::uint32_t rng = 42u + static_cast<std::uint32_t> (um);
        osc.reset (0.0f, 0.25f, rng);
        float energy = 0.0f;
        for (int i = 0; i < 256; ++i)
        {
            float l = 0.0f, r = 0.0f, c = 0.0f;
            osc.processSample (*wt256, op, 110.0f, 0.0f, 0.0f, l, r, c);
            REQUIRE (std::isfinite (l));
            REQUIRE (std::isfinite (r));
            energy += l * l + r * r;
        }
        REQUIRE (energy > 0.005f);
    }

    // All 13 Noise types including extended Serum-style bank
    NoiseOscillator noise;
    noise.prepare (48000.0);
    for (int nt = 0; nt < static_cast<int> (NoiseType::count); ++nt)
    {
        if (static_cast<NoiseType> (nt) == NoiseType::userSample)
            continue;
        noise.trigger (0.1f, nullptr);
        float e = 0.0f;
        for (int i = 0; i < 256; ++i)
        {
            float l = 0.0f, r = 0.0f;
            noise.processSample (static_cast<NoiseType> (nt), 0.6f, 0.0f, true, false, 60.0f, nullptr, l, r, 0.25f);
            REQUIRE (std::isfinite (l));
            REQUIRE (std::isfinite (r));
            e += l * l + r * r;
        }
        REQUIRE (e > 1.0e-5f);
    }

    // LFO Loop Hold mode + .sflfo save/load
    LfoShape sh = LfoShape::makePreset (LfoShapePreset::neuroGate);
    sh.loopNode = 2;
    const auto tmpLfo = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("subforge_test.sflfo");
    REQUIRE (sh.saveToFile (tmpLfo));
    LfoShape loaded;
    REQUIRE (LfoShape::loadFromFile (tmpLfo, loaded));
    REQUIRE (loaded.numNodes == sh.numNodes);
    REQUIRE (loaded.loopNode == 2);
    tmpLfo.deleteFile();

    DrawableLfo lfo;
    lfo.prepare (48000.0);
    LfoParams lp;
    lp.mode = LfoMode::loopHold;
    lp.sync = LfoSyncRate::freeHz;
    lp.rateHz = 8.0f;
    lfo.trigger (0.0f);
    for (int i = 0; i < 12000; ++i)
    {
        const float v = lfo.processSample (lp, loaded, 140.0);
        REQUIRE (std::isfinite (v));
    }
    REQUIRE (lfo.getPhase() >= loaded.nodes[2].x - 0.01f);
}
