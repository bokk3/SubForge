#include "dsp/SynthEngine.h"

#include <algorithm>
#include <cmath>

namespace subforge::dsp
{
namespace
{
inline float midiToHz12Tet (float midiNote) noexcept
{
    return 440.0f * std::pow (2.0f, (midiNote - 69.0f) / 12.0f);
}

inline float nextRand (std::uint32_t& s) noexcept
{
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    if (s == 0u)
        s = 0x13579bdfu;
    return static_cast<float> (s & 0x00ffffffu) * (1.0f / 16777216.0f);
}
} // namespace

// =====================================================================================================================
TuningTable TuningTable::make12Tet() noexcept
{
    TuningTable t;
    t.name = "12-TET";
    for (int n = 0; n < 128; ++n)
        t.noteHz[static_cast<std::size_t> (n)] = midiToHz12Tet (static_cast<float> (n));
    return t;
}

float TuningTable::midiNoteToHz (float midiNote) const noexcept
{
    if (midiNote <= 0.0f)
        return noteHz[0] * std::pow (2.0f, midiNote / 12.0f);
    if (midiNote >= 127.0f)
        return noteHz[127] * std::pow (2.0f, (midiNote - 127.0f) / 12.0f);
    const int n0 = static_cast<int> (midiNote);
    const int n1 = std::min (127, n0 + 1);
    const float frac = midiNote - static_cast<float> (n0);
    const float f0 = noteHz[static_cast<std::size_t> (n0)];
    const float f1 = noteHz[static_cast<std::size_t> (n1)];
    if (f0 <= 0.0f || f1 <= 0.0f)
        return midiToHz12Tet (midiNote);
    return f0 * std::pow (f1 / f0, frac);
}

bool TuningTable::parseScala (const juce::String& sclText, const juce::String& tuningName, TuningTable& out)
{
    juce::StringArray lines;
    lines.addLines (sclText);
    juce::StringArray nonComments;
    for (const auto& raw : lines)
    {
        const auto trimmed = raw.trim();
        if (trimmed.isEmpty() || trimmed.startsWithChar ('!'))
            continue;
        nonComments.add (trimmed);
    }
    if (nonComments.size() < 3)
        return false;

    const int count = nonComments[1].getIntValue();
    if (count <= 0 || count > 128 || nonComments.size() < 2 + count)
        return false;

    std::vector<double> cents;
    cents.reserve (static_cast<std::size_t> (count));
    for (int i = 0; i < count; ++i)
    {
        const auto tok = nonComments[2 + i]
                             .upToFirstOccurrenceOf (" ", false, false)
                             .upToFirstOccurrenceOf ("\t", false, false)
                             .trim();
        if (tok.isEmpty())
            return false;
        double c = 0.0;
        if (tok.containsChar ('.'))
        {
            c = tok.getDoubleValue();
        }
        else if (tok.containsChar ('/'))
        {
            const double num = tok.upToFirstOccurrenceOf ("/", false, false).getDoubleValue();
            const double den = tok.fromFirstOccurrenceOf ("/", false, false).getDoubleValue();
            if (num <= 0.0 || den <= 0.0)
                return false;
            c = 1200.0 * std::log2 (num / den);
        }
        else
        {
            const double ratio = tok.getDoubleValue();
            if (ratio <= 0.0)
                return false;
            c = 1200.0 * std::log2 (ratio);
        }
        cents.push_back (c);
    }

    const double periodCents = cents.back();
    if (periodCents <= 1.0)
        return false;

    TuningTable t;
    t.name = tuningName.isNotEmpty() ? tuningName : nonComments[0];
    constexpr int rootNote = 60; // Middle C4 = 261.625565 Hz
    const double rootHz = static_cast<double> (midiToHz12Tet (static_cast<float> (rootNote)));
    for (int n = 0; n < 128; ++n)
    {
        const int rel = n - rootNote;
        int oct = rel / count;
        int deg = rel % count;
        if (deg < 0)
        {
            deg += count;
            --oct;
        }
        const double degCents = deg == 0 ? 0.0 : cents[static_cast<std::size_t> (deg - 1)];
        const double totalCents = static_cast<double> (oct) * periodCents + degCents;
        t.noteHz[static_cast<std::size_t> (n)] =
            static_cast<float> (std::clamp (rootHz * std::pow (2.0, totalCents / 1200.0), 4.0, 24000.0));
    }
    out = t;
    return true;
}

bool TuningTable::parseTun (const juce::String& tunText, const juce::String& tuningName, TuningTable& out)
{
    TuningTable t = make12Tet();
    t.name = tuningName.isNotEmpty() ? tuningName : "Custom TUN";

    juce::StringArray lines;
    lines.addLines (tunText);
    bool inTuning = false;
    bool inExact = false;
    int parsedCount = 0;

    for (const auto& raw : lines)
    {
        const auto line = raw.trim();
        if (line.isEmpty() || line.startsWithChar (';'))
            continue;
        if (line.startsWithChar ('['))
        {
            const auto sec = line.toLowerCase();
            inTuning = sec.contains ("[tuning]");
            inExact = sec.contains ("[exact tuning]");
            continue;
        }
        if ((inTuning || inExact) && line.startsWithIgnoreCase ("note "))
        {
            const auto eq = line.indexOfChar ('=');
            if (eq > 5)
            {
                const int noteIdx = line.substring (5, eq).trim().getIntValue();
                const double centsVal = line.substring (eq + 1).trim().getDoubleValue();
                if (noteIdx >= 0 && noteIdx < 128)
                {
                    // AnaMark .tun note cents are relative to C-1 (8.1757989156 Hz)
                    const double hz = 8.175798915643707 * std::pow (2.0, centsVal / 1200.0);
                    t.noteHz[static_cast<std::size_t> (noteIdx)] = static_cast<float> (std::clamp (hz, 4.0, 24000.0));
                    ++parsedCount;
                }
            }
        }
    }

    if (parsedCount < 12)
        return false;
    out = t;
    return true;
}

SynthEngine::SynthEngine()
{
    const std::array<LfoShapePreset, kNumLfos> defaults { LfoShapePreset::wobble,   LfoShapePreset::sawDown,
                                                          LfoShapePreset::pluck,    LfoShapePreset::neuroGate,
                                                          LfoShapePreset::sine,     LfoShapePreset::stepBass,
                                                          LfoShapePreset::triangle, LfoShapePreset::sawUp };
    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto shape = LfoShape::makePreset (defaults[static_cast<std::size_t> (i)]);
        lfoShapes[0][static_cast<std::size_t> (i)] = shape;
        lfoShapes[1][static_cast<std::size_t> (i)] = shape;
        lfoPhases[static_cast<std::size_t> (i)].store (0.0f, std::memory_order_relaxed);
    }

    const auto defOrder = FxParams {}.order;
    fxOrders[0] = defOrder;
    fxOrders[1] = defOrder;

    tuningTables[0] = TuningTable::make12Tet();
    tuningTables[1] = TuningTable::make12Tet();

    for (auto& s : scopeRing)
        s.store (0.0f, std::memory_order_relaxed);
}

void SynthEngine::prepareAtRate (double rate)
{
    renderSampleRate = std::max (8000.0, rate);
    for (auto& v : voices)
    {
        v.oscA.prepare (renderSampleRate);
        v.oscB.prepare (renderSampleRate);
        v.oscC.prepare (renderSampleRate);
        v.sub.prepare (renderSampleRate);
        v.noise.prepare (renderSampleRate);
        v.filter1.prepare (renderSampleRate);
        v.filter2.prepare (renderSampleRate);
        for (auto& e : v.envs)
            e.prepare (renderSampleRate);
        for (auto& l : v.lfos)
            l.prepare (renderSampleRate);
        for (auto& r : v.randoms)
            r.prepare (renderSampleRate);
    }
    fxRack.prepare (renderSampleRate);
}

void SynthEngine::prepare (double newSampleRate, int maxBlockSize)
{
    hostSampleRate = std::max (8000.0, newSampleRate);
    currentOsOrder = 0;

    oversampler2x = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler4x = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    const auto prepBlock = static_cast<std::size_t> (std::max (64, maxBlockSize));
    oversampler2x->initProcessing (prepBlock);
    oversampler4x->initProcessing (prepBlock);

    prepareAtRate (hostSampleRate);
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
        for (auto& r : v.randoms)
            r.reset (++rng);
    }
    heldNoteCount = 0;
    pitchBendNorm = 0.0f;
    aftertouch = 0.0f;
    fxRack.reset();
    if (oversampler2x != nullptr)
        oversampler2x->reset();
    if (oversampler4x != nullptr)
        oversampler4x->reset();
    activeVoices.store (0, std::memory_order_relaxed);
    meterPeakL.store (0.0f, std::memory_order_relaxed);
    meterPeakR.store (0.0f, std::memory_order_relaxed);
    meterCorr.store (1.0f, std::memory_order_relaxed);
}

void SynthEngine::setNoiseSample (NoiseSamplePtr sample)
{
    const auto cur = activeNoiseSampleBuf.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    noiseSamples[static_cast<std::size_t> (next)] = std::move (sample);
    activeNoiseSampleBuf.store (next, std::memory_order_release);
}

NoiseSamplePtr SynthEngine::getNoiseSample() const
{
    return noiseSamples[static_cast<std::size_t> (activeNoiseSampleBuf.load (std::memory_order_acquire))];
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

void SynthEngine::setFxOrder (const std::array<FxSlotId, kNumFxSlots>& order)
{
    const auto cur = activeFxOrderBuf.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    fxOrders[static_cast<std::size_t> (next)] = order;
    activeFxOrderBuf.store (next, std::memory_order_release);
}

std::array<FxSlotId, kNumFxSlots> SynthEngine::getFxOrder() const
{
    return fxOrders[static_cast<std::size_t> (activeFxOrderBuf.load (std::memory_order_acquire))];
}

bool SynthEngine::loadScalaText (const juce::String& sclText, const juce::String& name)
{
    TuningTable parsed;
    if (! TuningTable::parseScala (sclText, name, parsed))
        return false;
    const auto cur = activeTuningBuf.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    tuningTables[static_cast<std::size_t> (next)] = std::move (parsed);
    activeTuningBuf.store (next, std::memory_order_release);
    return true;
}

bool SynthEngine::loadScalaFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;
    return loadScalaText (file.loadFileAsString(), file.getFileNameWithoutExtension());
}

bool SynthEngine::loadTunText (const juce::String& tunText, const juce::String& name)
{
    TuningTable parsed;
    if (! TuningTable::parseTun (tunText, name, parsed))
        return false;
    const auto cur = activeTuningBuf.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    tuningTables[static_cast<std::size_t> (next)] = std::move (parsed);
    activeTuningBuf.store (next, std::memory_order_release);
    return true;
}

bool SynthEngine::loadTunFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;
    return loadTunText (file.loadFileAsString(), file.getFileNameWithoutExtension());
}

void SynthEngine::resetTuningTo12Tet()
{
    const auto cur = activeTuningBuf.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    tuningTables[static_cast<std::size_t> (next)] = TuningTable::make12Tet();
    activeTuningBuf.store (next, std::memory_order_release);
}

juce::String SynthEngine::getTuningName() const
{
    return tuningTables[static_cast<std::size_t> (activeTuningBuf.load (std::memory_order_acquire))].name;
}

float SynthEngine::noteToHz (float midiNote) const noexcept
{
    return tuningTables[static_cast<std::size_t> (activeTuningBuf.load (std::memory_order_acquire))].midiNoteToHz (
        midiNote);
}

WavetablePtr SynthEngine::resampleToWavetable (const SynthParams& params, double bpm, const juce::String& name,
                                               int midiNote, int numFrames) const
{
    const int nFrames = juce::jlimit (4, kMaxFrames, numFrames);
    const int note = juce::jlimit (24, 72, midiNote);
    const float targetHz = noteToHz (static_cast<float> (note));
    // Choose a clean sample rate so 1 cycle = exact integer samples, then resample each cycle to 2048!
    constexpr double sr = 48000.0;
    const double cycleSamples = std::max (32.0, sr / static_cast<double> (std::max (20.0f, targetHz)));

    auto offline = std::make_unique<SynthEngine>();
    for (int l = 0; l < kNumLfos; ++l)
        offline->setLfoShape (l, getLfoShape (l));
    offline->setFxOrder (getFxOrder());
    offline->setNoiseSample (getNoiseSample());
    offline->getModMatrix().fromValueTree (modMatrix.toValueTree());
    offline->tuningTables[0] =
        tuningTables[static_cast<std::size_t> (activeTuningBuf.load (std::memory_order_acquire))];
    offline->tuningTables[1] = offline->tuningTables[0];
    offline->activeTuningBuf.store (0, std::memory_order_release);
    // Copy custom user wavetables beyond factory bank
    for (int t = 24; t < bank.getNumTables(); ++t)
        offline->getWavetableBank().addOrReplaceCustomTable (bank.getTable (t));

    SynthParams renderP = params;
    renderP.oversampling = 0; // fast deterministic offline capture
    renderP.monoMode = true;

    constexpr int blockSize = 512;
    offline->prepare (sr, blockSize);

    // Render ~1.5 seconds of audio (72000 samples) to capture envelopes/LFO movement cleanly across frames
    const int totalSamples =
        std::max (static_cast<int> (std::ceil (cycleSamples * static_cast<double> (nFrames))) + 2048,
                  static_cast<int> (sr * 1.5));
    std::vector<float> monoCapture;
    monoCapture.reserve (static_cast<std::size_t> (totalSamples));

    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < totalSamples; pos += blockSize)
    {
        buf.clear();
        midi.clear();
        if (pos == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.95f), 0);
        offline->renderBlock (buf, midi, renderP, bpm);
        const auto* l = buf.getReadPointer (0);
        const auto* r = buf.getReadPointer (1);
        for (int i = 0; i < blockSize; ++i)
            monoCapture.push_back (0.5f * (l[i] + r[i]));
    }

    const int capLen = static_cast<int> (monoCapture.size());
    const int skipLead = std::min (256, capLen / 8);
    const int usableSpan =
        std::max (static_cast<int> (cycleSamples) + 2, capLen - skipLead - static_cast<int> (cycleSamples) - 2);

    std::vector<std::array<float, kTableSize>> frames (static_cast<std::size_t> (nFrames));
    for (int f = 0; f < nFrames; ++f)
    {
        const double startPos = static_cast<double> (skipLead) +
                                (nFrames > 1 ? (static_cast<double> (f) / static_cast<double> (nFrames - 1)) *
                                                   static_cast<double> (usableSpan)
                                             : 0.0);
        auto& dst = frames[static_cast<std::size_t> (f)];
        double mean = 0.0;
        for (int i = 0; i < kTableSize; ++i)
        {
            const double sp = startPos + (static_cast<double> (i) / static_cast<double> (kTableSize)) * cycleSamples;
            const int i0 = std::clamp (static_cast<int> (sp), 0, capLen - 1);
            const int i1 = std::min (capLen - 1, i0 + 1);
            const float frac = static_cast<float> (sp - std::floor (sp));
            const float v = monoCapture[static_cast<std::size_t> (i0)] * (1.0f - frac) +
                            monoCapture[static_cast<std::size_t> (i1)] * frac;
            dst[static_cast<std::size_t> (i)] = v;
            mean += static_cast<double> (v);
        }
        mean /= static_cast<double> (kTableSize);
        float peak = 0.0f;
        for (float& v : dst)
        {
            v -= static_cast<float> (mean);
            peak = std::max (peak, std::abs (v));
        }
        if (peak > 1.0e-5f)
        {
            const float sc = 0.96f / peak;
            for (float& v : dst)
                v *= sc;
        }
    }

    return WavetableBank::buildFromFrames (name.isNotEmpty() ? name : "Resampled", "User", frames);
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

    const int limit = juce::jlimit (1, kMaxVoices, params.maxVoices);
    for (int i = 0; i < limit; ++i)
        if (! voices[static_cast<std::size_t> (i)].active)
            return voices[static_cast<std::size_t> (i)];
    for (int i = 0; i < limit; ++i)
        if (voices[static_cast<std::size_t> (i)].midiNote == note)
            return voices[static_cast<std::size_t> (i)];
    Voice* oldest = &voices[0];
    for (int i = 1; i < limit; ++i)
        if (voices[static_cast<std::size_t> (i)].age < oldest->age)
            oldest = &voices[static_cast<std::size_t> (i)];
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
    noteAltToggle = ! noteAltToggle;
    v.altVal = noteAltToggle ? 1.0f : 0.0f;

    const bool shouldGlide = params.glideSec > 0.001f && (params.alwaysGlide || (wasActive && params.monoMode));
    if (! shouldGlide)
        v.currentNote = v.targetNote;

    if (! legatoRetrigger || ! wasActive)
    {
        v.oscA.reset (params.oscA.phaseOffset, params.oscA.phaseRandom, rng);
        v.oscB.reset (params.oscB.phaseOffset, params.oscB.phaseRandom, rng);
        v.oscC.reset (params.oscC.phaseOffset, params.oscC.phaseRandom, rng);
        v.sub.reset (params.subPhase);
        v.noise.trigger (params.noisePhase, getNoiseSample().get());
        if (! wasActive)
        {
            v.filter1.reset();
            v.filter2.reset();
            for (auto& r : v.randoms)
                r.reset (++rng);
        }
        for (int e = 0; e < kNumEnvs; ++e)
            v.envs[static_cast<std::size_t> (e)].noteOn (params.envs[static_cast<std::size_t> (e)], ! wasActive);
        for (int l = 0; l < kNumLfos; ++l)
        {
            const auto& lp = params.lfos[static_cast<std::size_t> (l)];
            if (lp.mode == LfoMode::trigger || lp.mode == LfoMode::envelope || lp.mode == LfoMode::loopHold)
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
            if (heldNoteCount < static_cast<int> (heldNoteStack.size()))
                heldNoteStack[static_cast<std::size_t> (heldNoteCount++)] = note;
            else
                heldNoteStack[heldNoteStack.size() - 1] = note;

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
    else if (msg.isController() && msg.getControllerNumber() == 74)
    {
        mpeSlide = static_cast<float> (msg.getControllerValue()) / 127.0f;
    }
    else if (msg.isChannelPressure())
    {
        aftertouch = static_cast<float> (msg.getChannelPressureValue()) / 127.0f;
    }
    else if (msg.isAftertouch())
    {
        aftertouch = static_cast<float> (msg.getAfterTouchValue()) / 127.0f;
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

void SynthEngine::renderCore (float* outL, float* outR, int numSamples, const juce::MidiBuffer& midi,
                              const SynthParams& params, double bpm, int osFactor)
{
    const auto wtA = bank.getTable (params.oscATable);
    const auto wtB = bank.getTable (params.oscBTable);
    const auto wtC = bank.getTable (params.oscCTable);
    const auto noiseSample = getNoiseSample();
    const auto& shapes = lfoShapes[static_cast<std::size_t> (activeShapeBuf.load (std::memory_order_acquire))];
    const auto& tuning = tuningTables[static_cast<std::size_t> (activeTuningBuf.load (std::memory_order_acquire))];
    const auto fxOrder = getFxOrder();

    const auto glideCoeff =
        params.glideSec > 0.0005f
            ? (1.0f - std::exp (-1.0f / (static_cast<float> (renderSampleRate) * params.glideSec * 0.25f)))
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
    const int voiceLimit = params.monoMode ? 1 : juce::jlimit (1, kMaxVoices, params.maxVoices);

    for (int s = 0; s < numSamples; ++s)
    {
        while (midiIt != midiEnd && (*midiIt).samplePosition <= s)
        {
            handleMidiEvent ((*midiIt).getMessage(), params);
            ++midiIt;
        }

        float mixL = 0.0f, mixR = 0.0f;
        float directSubSum = 0.0f;

        for (int vi = 0; vi < voiceLimit; ++vi)
        {
            auto& v = voices[static_cast<std::size_t> (vi)];
            if (! v.active)
                continue;

            v.currentNote += glideCoeff * (v.targetNote - v.currentNote);

            ModSourceValues src {};
            const std::array<std::array<ModDest, 3>, kNumEnvs> envTimeDests {
                { { ModDest::env1Attack, ModDest::env1Decay, ModDest::env1Release },
                  { ModDest::env2Attack, ModDest::env2Decay, ModDest::env2Release },
                  { ModDest::env3Attack, ModDest::env3Decay, ModDest::env3Release } }
            };
            for (int e = 0; e < kNumEnvs; ++e)
            {
                const auto eu = static_cast<std::size_t> (e);
                auto ep = params.envs[eu];
                ep.attackSec = std::clamp (
                    ep.attackSec * std::pow (4.0f, lastOffsets[static_cast<std::size_t> (envTimeDests[eu][0])]),
                    0.0005f, 8.0f);
                ep.decaySec = std::clamp (
                    ep.decaySec * std::pow (4.0f, lastOffsets[static_cast<std::size_t> (envTimeDests[eu][1])]), 0.0005f,
                    8.0f);
                ep.releaseSec = std::clamp (
                    ep.releaseSec * std::pow (4.0f, lastOffsets[static_cast<std::size_t> (envTimeDests[eu][2])]),
                    0.0005f, 8.0f);
                src[static_cast<std::size_t> (ModSource::env1) + eu] = v.envs[eu].processSample (ep);
            }

            if (! v.envs[0].isActive())
            {
                v.active = false;
                continue;
            }

            // Modulated LFO 1..8 rates from previous offset snapshot
            const std::array<ModDest, kNumLfos> lfoRateDests { ModDest::lfo1Rate, ModDest::lfo2Rate, ModDest::lfo3Rate,
                                                               ModDest::lfo4Rate, ModDest::lfo5Rate, ModDest::lfo6Rate,
                                                               ModDest::lfo7Rate, ModDest::lfo8Rate };
            const std::array<ModSource, kNumLfos> lfoSrcs { ModSource::lfo1, ModSource::lfo2, ModSource::lfo3,
                                                            ModSource::lfo4, ModSource::lfo5, ModSource::lfo6,
                                                            ModSource::lfo7, ModSource::lfo8 };
            for (int l = 0; l < kNumLfos; ++l)
            {
                const auto lu = static_cast<std::size_t> (l);
                const float rMul = std::pow (2.0f, lastOffsets[static_cast<std::size_t> (lfoRateDests[lu])] * 4.0f);
                src[static_cast<std::size_t> (lfoSrcs[lu])] =
                    v.lfos[lu].processSample (params.lfos[lu], shapes[lu], bpm, rMul);
            }

            for (int r = 0; r < kNumRandoms; ++r)
                src[static_cast<std::size_t> (ModSource::random1) + static_cast<std::size_t> (r)] =
                    v.randoms[static_cast<std::size_t> (r)].processSample (params.randoms[static_cast<std::size_t> (r)],
                                                                           bpm);

            src[static_cast<std::size_t> (ModSource::macro1)] = params.macros[0];
            src[static_cast<std::size_t> (ModSource::macro2)] = params.macros[1];
            src[static_cast<std::size_t> (ModSource::macro3)] = params.macros[2];
            src[static_cast<std::size_t> (ModSource::macro4)] = params.macros[3];
            src[static_cast<std::size_t> (ModSource::velocity)] = v.velocity;
            src[static_cast<std::size_t> (ModSource::modWheel)] = modWheel;
            src[static_cast<std::size_t> (ModSource::aftertouch)] = aftertouch;
            src[static_cast<std::size_t> (ModSource::pitchBend)] = 0.5f + 0.5f * pitchBendNorm;
            src[static_cast<std::size_t> (ModSource::keytrack)] =
                std::clamp ((v.currentNote - 24.0f) / 60.0f, 0.0f, 1.0f);
            src[static_cast<std::size_t> (ModSource::chaos)] = v.chaosVal;
            src[static_cast<std::size_t> (ModSource::noteOnAlt)] = v.altVal;
            src[static_cast<std::size_t> (ModSource::mpeSlide)] = mpeSlide;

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

            const auto globalSemi = mod[static_cast<std::size_t> (ModDest::globalPitch)] * 24.0f;
            const auto pitchNote =
                v.currentNote + pitchBendNorm * static_cast<float> (params.pitchBendRange) + globalSemi;
            const auto baseHz = tuning.midiNoteToHz (pitchNote);

            // Sub Oscillator first (for audio-rate FM from phase-locked Sub!)
            float subSample = 0.0f;
            if (params.subEnabled)
            {
                const auto subHz = tuning.midiNoteToHz (pitchNote + static_cast<float> (params.subOctave * 12));
                const auto subDrive =
                    std::clamp (params.subDrive + mod[static_cast<std::size_t> (ModDest::subDrive)], 0.0f, 1.0f);
                const auto subLvl =
                    std::clamp (params.subLevel + mod[static_cast<std::size_t> (ModDest::subLevel)], 0.0f, 1.0f);
                subSample = v.sub.processSample (subHz, params.subShape, subDrive) * subLvl;
            }

            auto modOsc = [&mod] (OscParams p, ModDest posD, ModDest warpD, ModDest specD, ModDest detD, ModDest lvlD,
                                  ModDest pitchD, ModDest panD, ModDest phD, ModDest widD, ModDest bldD)
            {
                p.wtPos = std::clamp (p.wtPos + mod[static_cast<std::size_t> (posD)], 0.0f, 1.0f);
                p.warpAmount = std::clamp (p.warpAmount + mod[static_cast<std::size_t> (warpD)], 0.0f, 1.0f);
                p.spectralAmount = std::clamp (p.spectralAmount + mod[static_cast<std::size_t> (specD)], 0.0f, 1.0f);
                p.unisonDetune = std::clamp (p.unisonDetune + mod[static_cast<std::size_t> (detD)], 0.0f, 1.0f);
                p.unisonWidth = std::clamp (p.unisonWidth + mod[static_cast<std::size_t> (widD)], 0.0f, 1.0f);
                p.unisonBlend = std::clamp (p.unisonBlend + mod[static_cast<std::size_t> (bldD)], 0.0f, 1.0f);
                p.phaseOffset = std::clamp (p.phaseOffset + mod[static_cast<std::size_t> (phD)], 0.0f, 1.0f);
                p.level = std::clamp (p.level + mod[static_cast<std::size_t> (lvlD)], 0.0f, 1.0f);
                p.pitchSemi += mod[static_cast<std::size_t> (pitchD)] * 24.0f;
                p.pan = std::clamp (p.pan + mod[static_cast<std::size_t> (panD)], -1.0f, 1.0f);
                return p;
            };

            const auto pA = modOsc (params.oscA, ModDest::oscAWtPos, ModDest::oscAWarp, ModDest::oscASpectral,
                                    ModDest::oscADetune, ModDest::oscALevel, ModDest::oscAPitch, ModDest::oscAPan,
                                    ModDest::oscAPhase, ModDest::oscAWidth, ModDest::oscABlend);
            const auto pB = modOsc (params.oscB, ModDest::oscBWtPos, ModDest::oscBWarp, ModDest::oscBSpectral,
                                    ModDest::oscBDetune, ModDest::oscBLevel, ModDest::oscBPitch, ModDest::oscBPan,
                                    ModDest::oscBPhase, ModDest::oscBWidth, ModDest::oscBBlend);
            const auto pC = modOsc (params.oscC, ModDest::oscCWtPos, ModDest::oscCWarp, ModDest::oscCSpectral,
                                    ModDest::oscCDetune, ModDest::oscCLevel, ModDest::oscCPitch, ModDest::oscCPan,
                                    ModDest::oscCPhase, ModDest::oscCWidth, ModDest::oscCBlend);

            float aL = 0.0f, aR = 0.0f, aCenter = 0.0f;
            float bL = 0.0f, bR = 0.0f, bCenter = 0.0f;
            float cL = 0.0f, cR = 0.0f, cCenter = 0.0f;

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
            if (wtC != nullptr)
                v.oscC.processSample (*wtC, pC, baseHz, aCenter, subSample, cL, cR, cCenter);

            float nL = 0.0f, nR = 0.0f;
            if (params.noiseEnabled)
            {
                const auto nLvl =
                    std::clamp (params.noiseLevel + mod[static_cast<std::size_t> (ModDest::noiseLevel)], 0.0f, 1.0f);
                const auto nCol =
                    std::clamp (params.noiseColor + mod[static_cast<std::size_t> (ModDest::noiseColor)], 0.0f, 1.0f);
                const auto nPitch = params.noisePitch + mod[static_cast<std::size_t> (ModDest::noisePitch)] * 24.0f;
                const auto nPan =
                    std::clamp (params.noisePan + mod[static_cast<std::size_t> (ModDest::noisePan)], -1.0f, 1.0f);
                v.noise.processSample (params.noiseType, nCol, nPitch, params.noiseKeytrack, params.noiseOneShot,
                                       pitchNote, noiseSample.get(), nL, nR, nPan);
                nL *= nLvl;
                nR *= nLvl;
            }

            float f1L = 0.0f, f1R = 0.0f;
            float dryL = 0.0f, dryR = 0.0f;
            auto routeOsc = [&] (bool toFilter, float inL, float inR)
            {
                if (toFilter)
                {
                    f1L += inL;
                    f1R += inR;
                }
                else
                {
                    dryL += inL;
                    dryR += inR;
                }
            };
            routeOsc (params.oscAToF1, aL, aR);
            routeOsc (params.oscBToF1, bL, bR);
            routeOsc (params.oscCToF1, cL, cR);
            routeOsc (params.noiseToF1, nL, nR);
            if (! params.subDirectOut)
                routeOsc (params.subToF1, subSample, subSample);

            // Dual Filter evaluation with Keytrack + Pan + Octave-exponential cutoff modulation!
            const float ktOct = (pitchNote - 60.0f) / 12.0f;
            auto modFilter = [&] (FilterParams fp, ModDest cutD, ModDest resD, ModDest drvD, ModDest mphD, ModDest panD)
            {
                const float octShift = mod[static_cast<std::size_t> (cutD)] * 7.0f + fp.keytrack * ktOct;
                fp.cutoffHz = std::clamp (fp.cutoffHz * std::pow (2.0f, octShift), 20.0f, 20000.0f);
                fp.resonance = std::clamp (fp.resonance + mod[static_cast<std::size_t> (resD)], 0.0f, 0.98f);
                fp.drive = std::clamp (fp.drive + mod[static_cast<std::size_t> (drvD)], 0.0f, 1.0f);
                fp.morph = std::clamp (fp.morph + mod[static_cast<std::size_t> (mphD)], 0.0f, 1.0f);
                fp.pan = std::clamp (fp.pan + mod[static_cast<std::size_t> (panD)], -1.0f, 1.0f);
                return fp;
            };

            const auto fp1 = modFilter (params.filter1, ModDest::filter1Cutoff, ModDest::filter1Res,
                                        ModDest::filter1Drive, ModDest::filter1Morph, ModDest::filter1Pan);
            const auto fp2 = modFilter (params.filter2, ModDest::filter2Cutoff, ModDest::filter2Res,
                                        ModDest::filter2Drive, ModDest::filter2Morph, ModDest::filter2Pan);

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

        // Reorderable 10-slot Serum 1 + Vital FX Rack with full ModMatrix parameter routing!
        auto fxP = params.fx;
        fxP.order = fxOrder;
        fxP.distDrive =
            std::clamp (fxP.distDrive + lastOffsets[static_cast<std::size_t> (ModDest::distDrive)], 0.0f, 1.0f);
        fxP.distTone =
            std::clamp (fxP.distTone + lastOffsets[static_cast<std::size_t> (ModDest::distTone)], 0.0f, 1.0f);
        fxP.distMix = std::clamp (fxP.distMix + lastOffsets[static_cast<std::size_t> (ModDest::distMix)], 0.0f, 1.0f);
        fxP.ottDepth =
            std::clamp (fxP.ottDepth + lastOffsets[static_cast<std::size_t> (ModDest::ottDepth)], 0.0f, 1.0f);
        fxP.ottTime = std::clamp (fxP.ottTime + lastOffsets[static_cast<std::size_t> (ModDest::ottTime)], 0.0f, 1.0f);
        fxP.chorusRate = std::clamp (
            fxP.chorusRate + lastOffsets[static_cast<std::size_t> (ModDest::chorusRate)] * 4.0f, 0.05f, 8.0f);
        fxP.chorusDepth =
            std::clamp (fxP.chorusDepth + lastOffsets[static_cast<std::size_t> (ModDest::chorusDepth)], 0.0f, 1.0f);
        fxP.chorusMix =
            std::clamp (fxP.chorusMix + lastOffsets[static_cast<std::size_t> (ModDest::chorusMix)], 0.0f, 1.0f);
        fxP.dimSize = std::clamp (fxP.dimSize + lastOffsets[static_cast<std::size_t> (ModDest::dimSize)], 0.0f, 1.0f);
        fxP.dimMix = std::clamp (fxP.dimMix + lastOffsets[static_cast<std::size_t> (ModDest::dimMix)], 0.0f, 1.0f);
        fxP.trueChorusMix =
            std::clamp (fxP.trueChorusMix + lastOffsets[static_cast<std::size_t> (ModDest::trueChorusMix)], 0.0f, 1.0f);
        fxP.flangerRate = std::clamp (
            fxP.flangerRate + lastOffsets[static_cast<std::size_t> (ModDest::flangerRate)] * 4.0f, 0.05f, 8.0f);
        fxP.flangerFeedback =
            std::clamp (fxP.flangerFeedback + lastOffsets[static_cast<std::size_t> (ModDest::flangerFb)], 0.0f, 0.95f);
        fxP.flangerMix =
            std::clamp (fxP.flangerMix + lastOffsets[static_cast<std::size_t> (ModDest::flangerMix)], 0.0f, 1.0f);
        fxP.phaserRate = std::clamp (
            fxP.phaserRate + lastOffsets[static_cast<std::size_t> (ModDest::phaserRate)] * 4.0f, 0.05f, 8.0f);
        fxP.phaserFeedback =
            std::clamp (fxP.phaserFeedback + lastOffsets[static_cast<std::size_t> (ModDest::phaserFb)], 0.0f, 0.95f);
        fxP.phaserMix =
            std::clamp (fxP.phaserMix + lastOffsets[static_cast<std::size_t> (ModDest::phaserMix)], 0.0f, 1.0f);
        fxP.delayFeedback =
            std::clamp (fxP.delayFeedback + lastOffsets[static_cast<std::size_t> (ModDest::delayFb)], 0.0f, 0.92f);
        fxP.delayFilter =
            std::clamp (fxP.delayFilter + lastOffsets[static_cast<std::size_t> (ModDest::delayFilter)], 0.0f, 1.0f);
        fxP.delayMix =
            std::clamp (fxP.delayMix + lastOffsets[static_cast<std::size_t> (ModDest::delayMix)], 0.0f, 1.0f);
        fxP.reverbSize =
            std::clamp (fxP.reverbSize + lastOffsets[static_cast<std::size_t> (ModDest::reverbSize)], 0.0f, 1.0f);
        fxP.reverbDecay =
            std::clamp (fxP.reverbDecay + lastOffsets[static_cast<std::size_t> (ModDest::reverbDecay)], 0.0f, 1.0f);
        fxP.reverbDamp =
            std::clamp (fxP.reverbDamp + lastOffsets[static_cast<std::size_t> (ModDest::reverbDamp)], 0.0f, 1.0f);
        fxP.reverbMix =
            std::clamp (fxP.reverbMix + lastOffsets[static_cast<std::size_t> (ModDest::reverbMix)], 0.0f, 1.0f);
        fxP.eqLowDb =
            std::clamp (fxP.eqLowDb + lastOffsets[static_cast<std::size_t> (ModDest::eqLow)] * 12.0f, -12.0f, 12.0f);
        fxP.eqMidDb =
            std::clamp (fxP.eqMidDb + lastOffsets[static_cast<std::size_t> (ModDest::eqMid)] * 12.0f, -12.0f, 12.0f);
        fxP.eqHighDb =
            std::clamp (fxP.eqHighDb + lastOffsets[static_cast<std::size_t> (ModDest::eqHigh)] * 12.0f, -12.0f, 12.0f);
        fxP.fxFilter.cutoffHz =
            std::clamp (fxP.fxFilter.cutoffHz *
                            std::pow (2.0f, lastOffsets[static_cast<std::size_t> (ModDest::fxFilterCutoff)] * 7.0f),
                        20.0f, 20000.0f);
        fxP.fxFilter.resonance = std::clamp (
            fxP.fxFilter.resonance + lastOffsets[static_cast<std::size_t> (ModDest::fxFilterRes)], 0.0f, 0.98f);
        fxP.fxFilter.drive = std::clamp (
            fxP.fxFilter.drive + lastOffsets[static_cast<std::size_t> (ModDest::fxFilterDrive)], 0.0f, 1.0f);
        fxP.fxFilter.morph = std::clamp (
            fxP.fxFilter.morph + lastOffsets[static_cast<std::size_t> (ModDest::fxFilterMorph)], 0.0f, 1.0f);

        fxRack.processSample (fxP, bpm, mixL, mixR);

        const auto mMod = 1.0f + lastOffsets[static_cast<std::size_t> (ModDest::masterGain)] * 0.5f;
        const auto finalL = std::tanh ((mixL + directSubSum) * masterGain * std::max (0.0f, mMod));
        const auto finalR = std::tanh ((mixR + directSubSum) * masterGain * std::max (0.0f, mMod));

        outL[s] = finalL;
        if (outR != nullptr)
            outR[s] = finalR;

        if ((s % osFactor) == 0)
        {
            blockPeakL = std::max (blockPeakL, std::abs (finalL));
            blockPeakR = std::max (blockPeakR, std::abs (finalR));
            sumLL += static_cast<double> (finalL) * static_cast<double> (finalL);
            sumRR += static_cast<double> (finalR) * static_cast<double> (finalR);
            sumLR += static_cast<double> (finalL) * static_cast<double> (finalR);

            scopeRing[static_cast<std::size_t> (wScope)].store (0.5f * (finalL + finalR), std::memory_order_relaxed);
            wScope = (wScope + 1) & (kScopeSize - 1);
        }
    }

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
        idleSrc[static_cast<std::size_t> (ModSource::aftertouch)] = aftertouch;
        idleSrc[static_cast<std::size_t> (ModSource::pitchBend)] = 0.5f + 0.5f * pitchBendNorm;
        modMatrix.evaluate (idleSrc, lastOffsets);
        lastSources = idleSrc;
    }

    modMatrix.publishTelemetry (lastOffsets, lastSources);
    scopeWrite.store (wScope, std::memory_order_release);
    activeVoices.store (count, std::memory_order_relaxed);

    const auto prevL = meterPeakL.load (std::memory_order_relaxed) * 0.88f;
    const auto prevR = meterPeakR.load (std::memory_order_relaxed) * 0.88f;
    meterPeakL.store (std::max (blockPeakL, prevL), std::memory_order_relaxed);
    meterPeakR.store (std::max (blockPeakR, prevR), std::memory_order_relaxed);
    const auto denom = std::sqrt (sumLL * sumRR);
    if (denom > 1.0e-8)
        meterCorr.store (static_cast<float> (std::clamp (sumLR / denom, -1.0, 1.0)), std::memory_order_relaxed);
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

    const int desiredOs = juce::jlimit (0, 2, params.oversampling);
    if (desiredOs != currentOsOrder)
    {
        currentOsOrder = desiredOs;
        const int factor = 1 << currentOsOrder;
        prepareAtRate (hostSampleRate * static_cast<double> (factor));
        if (oversampler2x != nullptr)
            oversampler2x->reset();
        if (oversampler4x != nullptr)
            oversampler4x->reset();
    }

    if (currentOsOrder == 0 || numChannels < 2 || oversampler2x == nullptr || oversampler4x == nullptr)
    {
        renderCore (buffer.getWritePointer (0), numChannels > 1 ? buffer.getWritePointer (1) : nullptr, numSamples,
                    midi, params, bpm, 1);
        return;
    }

    auto& os = currentOsOrder == 1 ? *oversampler2x : *oversampler4x;
    const int factor = 1 << currentOsOrder;

    // Scale MIDI event timestamps into oversampled sample domain (reusing pre-allocated MidiBuffer!).
    scaledMidi.clear();
    for (const auto meta : midi)
        scaledMidi.addEvent (meta.getMessage(), meta.samplePosition * factor);

    juce::dsp::AudioBlock<float> baseBlock (buffer);
    auto osBlock = os.processSamplesUp (baseBlock);
    const int osSamples = static_cast<int> (osBlock.getNumSamples());
    renderCore (osBlock.getChannelPointer (0), osBlock.getChannelPointer (1), osSamples, scaledMidi, params, bpm,
                factor);
    os.processSamplesDown (baseBlock);
}
} // namespace subforge::dsp
