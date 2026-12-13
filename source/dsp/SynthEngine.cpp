#include "dsp/SynthEngine.h"

#include <algorithm>
#include <cmath>

namespace subforge::dsp
{
namespace
{
inline float midiToHz (float midiNote) noexcept
{
    return 440.0f * std::pow (2.0f, (midiNote - 69.0f) / 12.0f);
}

inline float nextRand (std::uint32_t& s) noexcept
{
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    if (s == 0)
        s = 0x13579bdfu;
    return static_cast<float> (s & 0x00ffffffu) * (1.0f / 16777216.0f);
}
} // namespace

SynthEngine::SynthEngine()
{
    // Initialize musical default LFO shapes (Wobble, Saw Down, Pluck, Neuro Gate).
    const std::array<LfoShapePreset, kNumLfos> defaults { LfoShapePreset::wobble, LfoShapePreset::sawDown,
                                                          LfoShapePreset::pluck, LfoShapePreset::neuroGate };
    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto shape = LfoShape::makePreset (defaults[static_cast<std::size_t> (i)]);
        lfoShapes[0][static_cast<std::size_t> (i)] = shape;
        lfoShapes[1][static_cast<std::size_t> (i)] = shape;
        lfoPhases[static_cast<std::size_t> (i)].store (0.0f, std::memory_order_relaxed);
    }
    for (auto& s : scopeRing)
        s.store (0.0f, std::memory_order_relaxed);
}

void SynthEngine::prepare (double newSampleRate, int)
{
    sampleRate = std::max (8000.0, newSampleRate);
    for (auto& v : voices)
    {
        v.oscA.prepare (sampleRate);
        v.oscB.prepare (sampleRate);
        v.sub.prepare (sampleRate);
        v.noise.prepare (sampleRate);
        v.filter1.prepare (sampleRate);
        v.filter2.prepare (sampleRate);
        for (auto& e : v.envs)
            e.prepare (sampleRate);
        for (auto& l : v.lfos)
            l.prepare (sampleRate);
    }
    fxRack.prepare (sampleRate);
    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices)
    {
        v.active = false;
        v.held = false;
        v.filter1.reset();
        v.filter2.reset();
        for (auto& e : v.envs)
            e.reset();
        for (auto& l : v.lfos)
            l.reset();
    }
    heldNoteCount = 0;
    pitchBendNorm = 0.0f;
    fxRack.reset();
    activeVoices.store (0, std::memory_order_relaxed);
    meterPeakL.store (0.0f, std::memory_order_relaxed);
    meterPeakR.store (0.0f, std::memory_order_relaxed);
    meterCorr.store (1.0f, std::memory_order_relaxed);
}

void SynthEngine::setLfoShape (int lfoIndex, const LfoShape& shape)
{
    if (! juce::isPositiveAndBelow (lfoIndex, kNumLfos))
        return;
    const auto cur = activeShapeBuf.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    lfoShapes[static_cast<std::size_t> (next)] = lfoShapes[static_cast<std::size_t> (cur)];
    lfoShapes[static_cast<std::size_t> (next)][static_cast<std::size_t> (lfoIndex)] = shape;
    activeShapeBuf.store (next, std::memory_order_release);
}

LfoShape SynthEngine::getLfoShape (int lfoIndex) const
{
    if (! juce::isPositiveAndBelow (lfoIndex, kNumLfos))
        return LfoShape::makePreset (LfoShapePreset::wobble);
    return lfoShapes[static_cast<std::size_t> (activeShapeBuf.load (std::memory_order_acquire))]
                    [static_cast<std::size_t> (lfoIndex)];
}

void SynthEngine::copyScopeSamples (std::array<float, kScopeSize>& dest) const noexcept
{
    const auto w = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < kScopeSize; ++i)
    {
        const auto idx = (w + i) & (kScopeSize - 1);
        dest[static_cast<std::size_t> (i)] = scopeRing[static_cast<std::size_t> (idx)].load (std::memory_order_relaxed);
    }
}

SynthEngine::Voice& SynthEngine::allocateVoice (int note, const SynthParams& params)
{
    if (params.monoMode)
        return voices[0];

    // Prefer re-using an idle voice, or same MIDI note, otherwise steal oldest.
    for (auto& v : voices)
        if (! v.active)
            return v;
    for (auto& v : voices)
        if (v.midiNote == note)
            return v;
    Voice* oldest = &voices[0];
    for (auto& v : voices)
        if (v.age < oldest->age)
            oldest = &v;
    return *oldest;
}

void SynthEngine::startVoice (Voice& v, int note, float vel, bool legatoRetrigger, const SynthParams& params)
{
    const bool wasActive = v.active;
    v.active = true;
    v.held = true;
    v.midiNote = note;
    v.velocity = vel;
    v.targetNote = static_cast<float> (note);
    v.age = ++voiceCounter;
    v.chaosVal = nextRand (rng);

    if (! wasActive || params.glideSec <= 0.001f || (! params.monoMode && ! legatoRetrigger))
        v.currentNote = v.targetNote;

    if (! legatoRetrigger || ! wasActive)
    {
        v.oscA.reset (params.oscA.phaseOffset, params.oscA.phaseRandom, rng);
        v.oscB.reset (params.oscB.phaseOffset, params.oscB.phaseRandom, rng);
        v.sub.reset (params.subPhase);
        v.noise.trigger();
        if (! wasActive)
        {
            v.filter1.reset();
            v.filter2.reset();
        }
        for (int e = 0; e < kNumEnvs; ++e)
            v.envs[static_cast<std::size_t> (e)].noteOn (params.envs[static_cast<std::size_t> (e)], ! wasActive);
        for (int l = 0; l < kNumLfos; ++l)
        {
            const auto& lp = params.lfos[static_cast<std::size_t> (l)];
            if (lp.mode == LfoMode::trigger || lp.mode == LfoMode::envelope)
                v.lfos[static_cast<std::size_t> (l)].trigger (lp.phaseOffset);
        }
    }
}

void SynthEngine::handleMidiEvent (const juce::MidiMessage& msg, const SynthParams& params)
{
    if (msg.isNoteOn())
    {
        const auto note = msg.getNoteNumber();
        const auto vel = msg.getFloatVelocity();
        if (params.monoMode)
        {
            const bool hadHeld = heldNoteCount > 0;
            // Push onto mono legato stack.
            if (heldNoteCount < static_cast<int> (heldNoteStack.size()))
                heldNoteStack[static_cast<std::size_t> (heldNoteCount++)] = note;
            else
                heldNoteStack[heldNoteStack.size() - 1] = note;

            // Silence any poly voices > 0 when switching into mono mode.
            for (int i = 1; i < kMaxVoices; ++i)
                voices[static_cast<std::size_t> (i)].active = false;

            startVoice (voices[0], note, vel, hadHeld && params.legatoMode, params);
        }
        else
        {
            auto& v = allocateVoice (note, params);
            startVoice (v, note, vel, false, params);
        }
    }
    else if (msg.isNoteOff())
    {
        const auto note = msg.getNoteNumber();
        if (params.monoMode)
        {
            // Remove released note from stack; if another note is still held, glide back to it!
            for (int i = 0; i < heldNoteCount; ++i)
            {
                if (heldNoteStack[static_cast<std::size_t> (i)] == note)
                {
                    for (int j = i; j + 1 < heldNoteCount; ++j)
                        heldNoteStack[static_cast<std::size_t> (j)] = heldNoteStack[static_cast<std::size_t> (j + 1)];
                    --heldNoteCount;
                    break;
                }
            }
            if (heldNoteCount > 0)
            {
                const auto prevNote = heldNoteStack[static_cast<std::size_t> (heldNoteCount - 1)];
                voices[0].midiNote = prevNote;
                voices[0].targetNote = static_cast<float> (prevNote);
                if (! params.legatoMode)
                    startVoice (voices[0], prevNote, voices[0].velocity, false, params);
            }
            else
            {
                voices[0].held = false;
                for (auto& e : voices[0].envs)
                    e.noteOff();
            }
        }
        else
        {
            for (auto& v : voices)
                if (v.active && v.held && v.midiNote == note)
                {
                    v.held = false;
                    for (auto& e : v.envs)
                        e.noteOff();
                }
        }
    }
    else if (msg.isPitchWheel())
    {
        pitchBendNorm = static_cast<float> (msg.getPitchWheelValue() - 8192) / 8192.0f;
    }
    else if (msg.isController() && msg.getControllerNumber() == 1)
    {
        modWheel = static_cast<float> (msg.getControllerValue()) / 127.0f;
    }
    else if (msg.isAllNotesOff() || msg.isAllSoundOff())
    {
        heldNoteCount = 0;
        for (auto& v : voices)
        {
            v.held = false;
            if (msg.isAllSoundOff())
                v.active = false;
            else
                for (auto& e : v.envs)
                    e.noteOff();
        }
    }
}

void SynthEngine::renderBlock (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                               const SynthParams& params, double bpm)
{
    juce::ScopedNoDenormals noDenormals;
    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = buffer.getNumChannels();
    buffer.clear();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const auto wtA = bank.getTable (params.oscATable);
    const auto wtB = bank.getTable (params.oscBTable);
    const auto& shapes = lfoShapes[static_cast<std::size_t> (activeShapeBuf.load (std::memory_order_acquire))];
    const auto glideCoeff =
        params.glideSec > 0.0005f
            ? (1.0f - std::exp (-1.0f / (static_cast<float> (sampleRate) * params.glideSec * 0.25f)))
            : 1.0f;
    const auto masterGain = std::pow (10.0f, params.masterGainDb * 0.05f);

    auto midiIt = midi.cbegin();
    const auto midiEnd = midi.cend();

    float blockPeakL = 0.0f, blockPeakR = 0.0f;
    double sumLL = 0.0, sumRR = 0.0, sumLR = 0.0;
    ModDestOffsets lastOffsets {};
    ModSourceValues lastSources {};
    bool publishedVoiceTelemetry = false;
    int wScope = scopeWrite.load (std::memory_order_relaxed);

    auto* outL = buffer.getWritePointer (0);
    auto* outR = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int s = 0; s < numSamples; ++s)
    {
        // Sample-accurate MIDI dispatch.
        while (midiIt != midiEnd && (*midiIt).samplePosition <= s)
        {
            handleMidiEvent ((*midiIt).getMessage(), params);
            ++midiIt;
        }

        float mixL = 0.0f, mixR = 0.0f;
        float directSubSum = 0.0f;

        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& v = voices[static_cast<std::size_t> (vi)];
            if (! v.active)
                continue;

            // Glide pitch smoothly.
            v.currentNote += glideCoeff * (v.targetNote - v.currentNote);

            // Advance modulators.
            ModSourceValues src {};
            for (int e = 0; e < kNumEnvs; ++e)
                src[static_cast<std::size_t> (ModSource::env1) + static_cast<std::size_t> (e)] =
                    v.envs[static_cast<std::size_t> (e)].processSample (params.envs[static_cast<std::size_t> (e)]);

            if (! v.envs[0].isActive())
            {
                v.active = false;
                continue;
            }

            for (int l = 0; l < kNumLfos; ++l)
                src[static_cast<std::size_t> (ModSource::lfo1) + static_cast<std::size_t> (l)] =
                    v.lfos[static_cast<std::size_t> (l)].processSample (params.lfos[static_cast<std::size_t> (l)],
                                                                        shapes[static_cast<std::size_t> (l)], bpm);

            src[static_cast<std::size_t> (ModSource::macro1)] = params.macros[0];
            src[static_cast<std::size_t> (ModSource::macro2)] = params.macros[1];
            src[static_cast<std::size_t> (ModSource::macro3)] = params.macros[2];
            src[static_cast<std::size_t> (ModSource::macro4)] = params.macros[3];
            src[static_cast<std::size_t> (ModSource::velocity)] = v.velocity;
            src[static_cast<std::size_t> (ModSource::modWheel)] = modWheel;
            src[static_cast<std::size_t> (ModSource::keytrack)] =
                std::clamp ((v.currentNote - 24.0f) / 60.0f, 0.0f, 1.0f);
            src[static_cast<std::size_t> (ModSource::chaos)] = v.chaosVal;

            ModDestOffsets mod {};
            modMatrix.evaluate (src, mod);

            if (s == numSamples - 1 && (! publishedVoiceTelemetry || vi == 0))
            {
                lastOffsets = mod;
                lastSources = src;
                publishedVoiceTelemetry = true;
                for (int l = 0; l < kNumLfos; ++l)
                    lfoPhases[static_cast<std::size_t> (l)].store (v.lfos[static_cast<std::size_t> (l)].getPhase(),
                                                                   std::memory_order_relaxed);
            }

            const auto pitchNote = v.currentNote + pitchBendNorm * static_cast<float> (params.pitchBendRange);
            const auto baseHz = midiToHz (pitchNote);

            // Sub Oscillator first (so OSC A/B can audio-rate FM from phase-locked Sub!).
            float subSample = 0.0f;
            if (params.subEnabled)
            {
                const auto subHz = midiToHz (pitchNote + static_cast<float> (params.subOctave * 12));
                const auto subDrive =
                    std::clamp (params.subDrive + mod[static_cast<std::size_t> (ModDest::subDrive)], 0.0f, 1.0f);
                const auto subLvl =
                    std::clamp (params.subLevel + mod[static_cast<std::size_t> (ModDest::subLevel)], 0.0f, 1.0f);
                subSample = v.sub.processSample (subHz, params.subShape, subDrive) * subLvl;
            }

            // Build modulated OSC A & B params.
            auto pA = params.oscA;
            pA.wtPos = std::clamp (pA.wtPos + mod[static_cast<std::size_t> (ModDest::oscAWtPos)], 0.0f, 1.0f);
            pA.warpAmount = std::clamp (pA.warpAmount + mod[static_cast<std::size_t> (ModDest::oscAWarp)], 0.0f, 1.0f);
            pA.unisonDetune =
                std::clamp (pA.unisonDetune + mod[static_cast<std::size_t> (ModDest::oscADetune)], 0.0f, 1.0f);
            pA.level = std::clamp (pA.level + mod[static_cast<std::size_t> (ModDest::oscALevel)], 0.0f, 1.0f);
            pA.pitchSemi += mod[static_cast<std::size_t> (ModDest::oscAPitch)] * 24.0f;
            pA.pan = std::clamp (pA.pan + mod[static_cast<std::size_t> (ModDest::oscAPan)], -1.0f, 1.0f);

            auto pB = params.oscB;
            pB.wtPos = std::clamp (pB.wtPos + mod[static_cast<std::size_t> (ModDest::oscBWtPos)], 0.0f, 1.0f);
            pB.warpAmount = std::clamp (pB.warpAmount + mod[static_cast<std::size_t> (ModDest::oscBWarp)], 0.0f, 1.0f);
            pB.unisonDetune =
                std::clamp (pB.unisonDetune + mod[static_cast<std::size_t> (ModDest::oscBDetune)], 0.0f, 1.0f);
            pB.level = std::clamp (pB.level + mod[static_cast<std::size_t> (ModDest::oscBLevel)], 0.0f, 1.0f);
            pB.pitchSemi += mod[static_cast<std::size_t> (ModDest::oscBPitch)] * 24.0f;
            pB.pan = std::clamp (pB.pan + mod[static_cast<std::size_t> (ModDest::oscBPan)], -1.0f, 1.0f);

            float aL = 0.0f, aR = 0.0f, aCenter = 0.0f;
            float bL = 0.0f, bR = 0.0f, bCenter = 0.0f;

            // Evaluate modulator osc first if cross-FM/RM is active so OSC A can be FM'd by OSC B (classic Serum!).
            const bool aModsFromB = pA.warpMode == WarpMode::fmCross || pA.warpMode == WarpMode::rmCross;
            if (aModsFromB)
            {
                if (wtB != nullptr)
                    v.oscB.processSample (*wtB, pB, baseHz, 0.0f, subSample, bL, bR, bCenter);
                if (wtA != nullptr)
                    v.oscA.processSample (*wtA, pA, baseHz, bCenter, subSample, aL, aR, aCenter);
            }
            else
            {
                if (wtA != nullptr)
                    v.oscA.processSample (*wtA, pA, baseHz, 0.0f, subSample, aL, aR, aCenter);
                if (wtB != nullptr)
                    v.oscB.processSample (*wtB, pB, baseHz, aCenter, subSample, bL, bR, bCenter);
            }

            float nL = 0.0f, nR = 0.0f;
            if (params.noiseEnabled)
            {
                const auto nLvl =
                    std::clamp (params.noiseLevel + mod[static_cast<std::size_t> (ModDest::noiseLevel)], 0.0f, 1.0f);
                v.noise.processSample (params.noiseType, params.noiseColor, nL, nR);
                nL *= nLvl;
                nR *= nLvl;
            }

            // Route oscillators to Filter 1 (or dry bypass).
            float f1L = 0.0f, f1R = 0.0f;
            float dryL = 0.0f, dryR = 0.0f;
            if (params.oscAToF1)
            {
                f1L += aL;
                f1R += aR;
            }
            else
            {
                dryL += aL;
                dryR += aR;
            }
            if (params.oscBToF1)
            {
                f1L += bL;
                f1R += bR;
            }
            else
            {
                dryL += bL;
                dryR += bR;
            }
            if (params.noiseToF1)
            {
                f1L += nL;
                f1R += nR;
            }
            else
            {
                dryL += nL;
                dryR += nR;
            }
            if (! params.subDirectOut)
            {
                if (params.subToF1)
                {
                    f1L += subSample;
                    f1R += subSample;
                }
                else
                {
                    dryL += subSample;
                    dryR += subSample;
                }
            }

            // Dual Filter evaluation (octave-exponential cutoff modulation!).
            auto fp1 = params.filter1;
            fp1.cutoffHz = std::clamp (
                fp1.cutoffHz * std::pow (2.0f, mod[static_cast<std::size_t> (ModDest::filter1Cutoff)] * 7.0f), 20.0f,
                20000.0f);
            fp1.resonance =
                std::clamp (fp1.resonance + mod[static_cast<std::size_t> (ModDest::filter1Res)], 0.0f, 0.98f);
            fp1.drive = std::clamp (fp1.drive + mod[static_cast<std::size_t> (ModDest::filter1Drive)], 0.0f, 1.0f);
            fp1.morph = std::clamp (fp1.morph + mod[static_cast<std::size_t> (ModDest::filter1Morph)], 0.0f, 1.0f);

            auto fp2 = params.filter2;
            fp2.cutoffHz = std::clamp (
                fp2.cutoffHz * std::pow (2.0f, mod[static_cast<std::size_t> (ModDest::filter2Cutoff)] * 7.0f), 20.0f,
                20000.0f);
            fp2.resonance =
                std::clamp (fp2.resonance + mod[static_cast<std::size_t> (ModDest::filter2Res)], 0.0f, 0.98f);
            fp2.drive = std::clamp (fp2.drive + mod[static_cast<std::size_t> (ModDest::filter2Drive)], 0.0f, 1.0f);
            fp2.morph = std::clamp (fp2.morph + mod[static_cast<std::size_t> (ModDest::filter2Morph)], 0.0f, 1.0f);

            float voiceL = 0.0f, voiceR = 0.0f;
            if (params.filterParallel)
            {
                float p1L = f1L, p1R = f1R;
                float p2L = f1L, p2R = f1R;
                v.filter1.processSample (fp1, p1L, p1R);
                v.filter2.processSample (fp2, p2L, p2R);
                voiceL = 0.5f * (p1L + p2L) + dryL;
                voiceR = 0.5f * (p1R + p2R) + dryR;
            }
            else
            {
                v.filter1.processSample (fp1, f1L, f1R);
                v.filter2.processSample (fp2, f1L, f1R);
                voiceL = f1L + dryL;
                voiceR = f1R + dryR;
            }

            const auto amp = src[static_cast<std::size_t> (ModSource::env1)] * (0.45f + 0.55f * v.velocity);
            mixL += voiceL * amp;
            mixR += voiceR * amp;
            if (params.subDirectOut)
                directSubSum += subSample * amp;
        }

        // Apply modulated global Bass FX Rack to the main voice bus (keeping directSubSum pure & phase-locked!).
        auto fxP = params.fx;
        fxP.distDrive =
            std::clamp (fxP.distDrive + lastOffsets[static_cast<std::size_t> (ModDest::distDrive)], 0.0f, 1.0f);
        fxP.ottDepth =
            std::clamp (fxP.ottDepth + lastOffsets[static_cast<std::size_t> (ModDest::ottDepth)], 0.0f, 1.0f);
        fxP.chorusMix =
            std::clamp (fxP.chorusMix + lastOffsets[static_cast<std::size_t> (ModDest::chorusMix)], 0.0f, 1.0f);
        fxP.phaserMix =
            std::clamp (fxP.phaserMix + lastOffsets[static_cast<std::size_t> (ModDest::phaserMix)], 0.0f, 1.0f);
        fxP.spaceMix =
            std::clamp (fxP.spaceMix + lastOffsets[static_cast<std::size_t> (ModDest::spaceMix)], 0.0f, 1.0f);

        fxRack.processSample (fxP, mixL, mixR);

        // Sum direct clean mono sub AFTER FX, then apply master gain + safety tanh ceiling.
        const auto mMod = 1.0f + lastOffsets[static_cast<std::size_t> (ModDest::masterGain)] * 0.5f;
        const auto finalL = std::tanh ((mixL + directSubSum) * masterGain * std::max (0.0f, mMod));
        const auto finalR = std::tanh ((mixR + directSubSum) * masterGain * std::max (0.0f, mMod));

        outL[s] = finalL;
        if (outR != nullptr)
            outR[s] = finalR;

        blockPeakL = std::max (blockPeakL, std::abs (finalL));
        blockPeakR = std::max (blockPeakR, std::abs (finalR));
        sumLL += static_cast<double> (finalL) * static_cast<double> (finalL);
        sumRR += static_cast<double> (finalR) * static_cast<double> (finalR);
        sumLR += static_cast<double> (finalL) * static_cast<double> (finalR);

        scopeRing[static_cast<std::size_t> (wScope)].store (0.5f * (finalL + finalR), std::memory_order_relaxed);
        wScope = (wScope + 1) & (kScopeSize - 1);
    }

    // Drain any MIDI events beyond numSamples.
    while (midiIt != midiEnd)
    {
        handleMidiEvent ((*midiIt).getMessage(), params);
        ++midiIt;
    }

    int count = 0;
    for (const auto& v : voices)
        if (v.active)
            ++count;

    if (! publishedVoiceTelemetry)
    {
        ModSourceValues idleSrc {};
        idleSrc[static_cast<std::size_t> (ModSource::macro1)] = params.macros[0];
        idleSrc[static_cast<std::size_t> (ModSource::macro2)] = params.macros[1];
        idleSrc[static_cast<std::size_t> (ModSource::macro3)] = params.macros[2];
        idleSrc[static_cast<std::size_t> (ModSource::macro4)] = params.macros[3];
        idleSrc[static_cast<std::size_t> (ModSource::modWheel)] = modWheel;
        modMatrix.evaluate (idleSrc, lastOffsets);
        lastSources = idleSrc;
    }

    modMatrix.publishTelemetry (lastOffsets, lastSources);
    scopeWrite.store (wScope, std::memory_order_release);
    activeVoices.store (count, std::memory_order_relaxed);

    // Smooth decay on peak meters.
    const auto prevL = meterPeakL.load (std::memory_order_relaxed) * 0.88f;
    const auto prevR = meterPeakR.load (std::memory_order_relaxed) * 0.88f;
    meterPeakL.store (std::max (blockPeakL, prevL), std::memory_order_relaxed);
    meterPeakR.store (std::max (blockPeakR, prevR), std::memory_order_relaxed);
    const auto denom = std::sqrt (sumLL * sumRR);
    if (denom > 1.0e-8)
        meterCorr.store (static_cast<float> (std::clamp (sumLR / denom, -1.0, 1.0)), std::memory_order_relaxed);
}
} // namespace subforge::dsp
