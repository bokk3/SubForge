#include "theory/MelodyGenerator.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace subforge::theory
{
namespace
{
float contourTargetNorm (MelodicContour contour, float pos01) noexcept
{
    const float t = std::clamp (pos01, 0.0f, 1.0f);
    switch (contour)
    {
        case MelodicContour::ascending:
            return t;
        case MelodicContour::descending:
            return 1.0f - t;
        case MelodicContour::arch:
            return std::sin (t * std::numbers::pi_v<float>);
        case MelodicContour::wave:
            return 0.5f + 0.45f * std::sin (t * 2.0f * std::numbers::pi_v<float>);
        case MelodicContour::callAndResponse:
            // First half rises to a questioning dominant/mediant peak; second half resolves back toward tonic.
            return t < 0.5f ? (0.20f + 1.30f * t) : (0.85f - 1.35f * (t - 0.5f));
        case MelodicContour::count:
            break;
    }
    return 0.5f;
}

int pickScaleNoteNear (const std::array<int, 128>& scaleNotes, int count, int targetIdx, bool preferChordTone,
                       KeySignature key, DeterministicRng& rng) noexcept
{
    if (count <= 0)
        return 48;
    const int clamped = std::clamp (targetIdx, 0, count - 1);
    if (! preferChordTone)
        return scaleNotes[static_cast<std::size_t> (clamped)];

    // Search outward from targetIdx for nearest chord tone (Root / III / V / VII)
    int bestIdx = clamped;
    int bestDist = 999;
    for (int i = 0; i < count; ++i)
    {
        const int midi = scaleNotes[static_cast<std::size_t> (i)];
        if (MusicTheory::isChordTone (midi, key, true))
        {
            const int d = std::abs (i - clamped);
            if (d < bestDist || (d == bestDist && rng.nextChance (0.5f)))
            {
                bestDist = d;
                bestIdx = i;
            }
        }
    }
    return scaleNotes[static_cast<std::size_t> (bestIdx)];
}

int findNearestIndex (const std::array<int, 128>& scaleNotes, int count, int midiNote) noexcept
{
    int bestIdx = 0;
    int bestDist = 999;
    for (int i = 0; i < count; ++i)
    {
        const int d = std::abs (scaleNotes[static_cast<std::size_t> (i)] - midiNote);
        if (d < bestDist)
        {
            bestDist = d;
            bestIdx = i;
        }
    }
    return bestIdx;
}

int barsToSteps (int bars) noexcept
{
    if (bars >= 8)
        return 128;
    if (bars >= 4)
        return 64;
    if (bars >= 2)
        return 32;
    return 16;
}
} // namespace

void MelodyGenerator::buildEuclideanRhythm (int steps, int pulses, int rotation,
                                            std::array<bool, kMaxPatternSteps>& outMask) noexcept
{
    outMask.fill (false);
    const int n = std::clamp (steps, 1, kMaxPatternSteps);
    const int k = std::clamp (pulses, 0, n);
    if (k == 0)
        return;

    // Bresenham / Bjorklund-equivalent maximally even distribution
    std::array<bool, kMaxPatternSteps> raw {};
    int bucket = 0;
    for (int i = 0; i < n; ++i)
    {
        bucket += k;
        if (bucket >= n)
        {
            bucket -= n;
            raw[static_cast<std::size_t> (i)] = true;
        }
    }

    // Rotate so pulse 0 starts on step 0 when rotation == 0
    int firstHit = 0;
    for (int i = 0; i < n; ++i)
    {
        if (raw[static_cast<std::size_t> (i)])
        {
            firstHit = i;
            break;
        }
    }

    const int shift = ((rotation % n) + n) % n;
    for (int i = 0; i < n; ++i)
    {
        const int srcIdx = (i + firstHit - shift + n) % n;
        outMask[static_cast<std::size_t> (i)] = raw[static_cast<std::size_t> (srcIdx)];
    }
}

void MelodyGenerator::generate (PatternSnapshot& pattern, const MelodyGenConfig& cfg) noexcept
{
    const int totalSteps = barsToSteps (cfg.bars);
    const bool preservePolymetry = (pattern.pitchLength != pattern.patternLength) ||
                                   (pattern.rhythmLength != pattern.patternLength) ||
                                   (pattern.ratchetLength != pattern.patternLength);

    pattern.seed = cfg.seed;
    if (! preservePolymetry)
        pattern.setAllLaneLengths (totalSteps);
    else
        pattern.patternLength = totalSteps;

    DeterministicRng rng (cfg.seed);

    const int lowMidi =
        std::clamp ((std::clamp (cfg.baseOctave, 1, 5) + 1) * 12 + MusicTheory::pitchClass (cfg.key.root), 24, 96);
    const int highMidi = std::clamp (lowMidi + std::clamp (cfg.octaveSpan, 1, 3) * 12, lowMidi + 12, 115);

    std::array<int, 128> scaleNotes {};
    const int scaleCount = MusicTheory::collectScaleNotes (cfg.key, lowMidi, highMidi, scaleNotes);
    if (scaleCount <= 0)
        return;

    // 1. Build rhythmic hit mask (Euclidean + controlled syncopation)
    std::array<bool, kMaxPatternSteps> hitMask {};
    const int pulses = std::max (
        1, static_cast<int> (std::lround (static_cast<float> (totalSteps) * std::clamp (cfg.density, 0.1f, 1.0f))));
    if (cfg.useEuclidean)
    {
        buildEuclideanRhythm (totalSteps, pulses, cfg.euclideanRotation, hitMask);
        // Syncopation nudges selected non-downbeat hits onto offbeat 16ths
        for (int s = 1; s < totalSteps - 1; ++s)
        {
            if ((s % 4 == 0) && s % 16 != 0 && hitMask[static_cast<std::size_t> (s)] &&
                ! hitMask[static_cast<std::size_t> (s - 1)] && rng.nextChance (cfg.syncopation * 0.55f))
            {
                hitMask[static_cast<std::size_t> (s)] = false;
                hitMask[static_cast<std::size_t> (s - 1)] = true;
            }
        }
    }
    else
    {
        for (int s = 0; s < totalSteps; ++s)
        {
            const bool strongBeat = (s % 4 == 0);
            const bool offBeat = (s % 2 == 1);
            float p = std::clamp (cfg.density, 0.1f, 1.0f);
            if (strongBeat)
                p = std::clamp (p + (1.0f - cfg.syncopation) * 0.25f, 0.1f, 0.98f);
            else if (offBeat)
                p = std::clamp (p + cfg.syncopation * 0.22f - 0.10f, 0.05f, 0.95f);
            hitMask[static_cast<std::size_t> (s)] = (s == 0) || rng.nextChance (p);
        }
    }

    // 2. Generate pitched melodic phrase with contour, stepwise/leap balance & chord-tone bias
    int prevScaleIdx = 0;
    for (int s = 0; s < totalSteps; ++s)
    {
        auto& st = pattern.steps[static_cast<std::size_t> (s)];
        if (st.locked)
        {
            prevScaleIdx = findNearestIndex (scaleNotes, scaleCount, st.midiNote);
            continue;
        }

        const float pos01 = static_cast<float> (s) / static_cast<float> (std::max (1, totalSteps - 1));
        const float targetNorm = contourTargetNorm (cfg.contour, pos01);
        const int contourIdx = std::clamp (
            static_cast<int> (std::lround (targetNorm * static_cast<float> (scaleCount - 1))), 0, scaleCount - 1);

        const bool isBarStart = (s % 16 == 0);
        const bool isStrongBeat = (s % 4 == 0);
        const bool wantChordTone = isBarStart || (isStrongBeat && rng.nextChance (cfg.chordToneBias));

        int nextIdx = contourIdx;
        if (s == 0)
        {
            // Anchor step 0 strongly on root or tonic triad
            nextIdx = rng.nextChance (0.70f) ? 0 : std::min (scaleCount - 1, 2);
        }
        else
        {
            const int dir =
                (contourIdx > prevScaleIdx) ? 1 : ((contourIdx < prevScaleIdx) ? -1 : (rng.nextChance (0.5f) ? 1 : -1));
            if (rng.nextChance (cfg.leapProbability))
            {
                const int leap = rng.nextInt (2, 4) * dir;
                nextIdx = std::clamp (prevScaleIdx + leap, 0, scaleCount - 1);
            }
            else
            {
                const int step = rng.nextInt (0, 2) * dir;
                nextIdx = std::clamp (prevScaleIdx + step, 0, scaleCount - 1);
            }
            // Gently pull toward the contour curve
            nextIdx = std::clamp ((nextIdx * 2 + contourIdx) / 3, 0, scaleCount - 1);
        }

        const int chosenMidi = pickScaleNoteNear (scaleNotes, scaleCount, nextIdx, wantChordTone, cfg.key, rng);
        prevScaleIdx = findNearestIndex (scaleNotes, scaleCount, chosenMidi);

        st.midiNote = chosenMidi;
        st.octaveOffset = 0;
        st.probability = 100;
        st.ratchet = 1;

        if (! hitMask[static_cast<std::size_t> (s)])
        {
            // Occasionally convert a rest right after an active note into a musical tie
            if (s > 0 && pattern.steps[static_cast<std::size_t> (s - 1)].type == StepType::active &&
                rng.nextChance (cfg.tieSlideChance * 0.65f))
            {
                st.type = StepType::tie;
                st.gate = 0.90f;
            }
            else
            {
                st.type = StepType::rest;
            }
        }
        else
        {
            const bool makeSlide = (s > 0 && pattern.steps[static_cast<std::size_t> (s - 1)].type == StepType::active &&
                                    ! isStrongBeat && rng.nextChance (cfg.tieSlideChance * 0.55f));
            st.type = makeSlide ? StepType::slide : StepType::active;
            st.gate = isStrongBeat ? rng.nextRange (0.68f, 0.90f) : rng.nextRange (0.45f, 0.80f);

            // Ratchets sound most musical on turnaround / offbeat accent steps
            if (! makeSlide && (s % 4 == 3 || s == totalSteps - 1) && rng.nextChance (cfg.ratchetChance))
                st.ratchet = rng.nextChance (0.65f) ? 2 : (rng.nextChance (0.6f) ? 3 : 4);
        }

        const int baseVel = isBarStart ? 116 : (isStrongBeat ? 104 : 88);
        const int velJitter = static_cast<int> (std::lround (rng.nextRange (-14.0f, 14.0f) * cfg.humanizeAmount));
        st.velocity = std::clamp (baseVel + velJitter, 32, 127);
        st.microTimingNorm =
            isBarStart ? 0.0f : (rng.nextRange (-0.08f, 0.08f) * std::clamp (cfg.humanizeAmount, 0.0f, 1.0f));
    }

    // 3. Optional controlled chromatic passing tones leading by semitone into strong-beat target notes
    if (cfg.chromaticPassing > 0.001f)
    {
        for (int s = 1; s + 1 < totalSteps; ++s)
        {
            auto& st = pattern.steps[static_cast<std::size_t> (s)];
            const auto& nextSt = pattern.steps[static_cast<std::size_t> (s + 1)];
            if (st.locked || st.type != StepType::active || nextSt.type != StepType::active)
                continue;
            if ((s + 1) % 4 == 0 && rng.nextChance (std::clamp (cfg.chromaticPassing, 0.0f, 0.35f)))
            {
                const int approach = nextSt.midiNote + (st.midiNote < nextSt.midiNote ? -1 : 1);
                if (approach >= lowMidi && approach <= highMidi)
                    st.midiNote = approach;
            }
        }
    }

    // 4. For multi-bar Call & Response phrases, make bar 2 respond to bar 1 with melodic continuity
    if (cfg.contour == MelodicContour::callAndResponse && totalSteps >= 32)
        applyTransform (pattern, PatternTransform::abVariation, cfg, cfg.seed ^ 0x51a7u);

    pattern.clampAll();
    ++pattern.revision;
}

void MelodyGenerator::mutate (PatternSnapshot& pattern, const MelodyGenConfig& cfg, float amount01,
                              std::uint32_t mutateSeed) noexcept
{
    const float amt = std::clamp (amount01, 0.0f, 1.0f);
    if (amt <= 0.001f)
        return;

    DeterministicRng rng (mutateSeed);
    const int len = std::clamp (pattern.patternLength, 1, kMaxPatternSteps);

    for (int s = 0; s < len; ++s)
    {
        auto& st = pattern.steps[static_cast<std::size_t> (s)];
        if (st.locked)
            continue;

        if (! rng.nextChance (amt))
            continue;

        // Subtle mutations shift pitch by +-1..2 scale degrees; stronger mutations also alter rhythm/ratchet/octave
        const int maxDegShift = amt < 0.45f ? 1 : (amt < 0.75f ? 2 : 4);
        const int delta = rng.nextInt (-maxDegShift, maxDegShift);
        if (delta != 0)
            st.midiNote = MusicTheory::transposeDiatonic (st.midiNote, delta, cfg.key);

        if (rng.nextChance (amt * 0.40f))
        {
            if (st.type == StepType::rest)
                st.type = StepType::active;
            else if (s != 0 && rng.nextChance (0.35f))
                st.type = rng.nextChance (0.5f) ? StepType::rest : StepType::tie;
            else if (rng.nextChance (0.25f))
                st.type = StepType::slide;
        }

        if (amt > 0.35f && rng.nextChance (amt * 0.25f))
            st.ratchet = rng.nextChance (0.7f) ? 1 : rng.nextInt (2, 3);

        if (amt > 0.50f && rng.nextChance (amt * 0.22f))
            st.octaveOffset = rng.nextInt (-1, 1);

        st.velocity = std::clamp (st.velocity + rng.nextInt (-12, 12), 28, 127);
        st.gate = std::clamp (st.gate + rng.nextRange (-0.15f, 0.15f), 0.12f, 0.96f);
    }

    pattern.clampAll();
    ++pattern.revision;
}

void MelodyGenerator::applyTransform (PatternSnapshot& pattern, PatternTransform transform, const MelodyGenConfig& cfg,
                                      std::uint32_t transformSeed) noexcept
{
    const int len = std::clamp (pattern.patternLength, 1, kMaxPatternSteps);
    DeterministicRng rng (transformSeed);

    switch (transform)
    {
        case PatternTransform::abVariation:
        {
            const int half = len / 2;
            if (half < 2)
                break;
            for (int i = 0; i < half; ++i)
            {
                auto& dst = pattern.steps[static_cast<std::size_t> (half + i)];
                if (dst.locked)
                    continue;
                dst = pattern.steps[static_cast<std::size_t> (i)];
                dst.locked = false;
                // Keep first half of B recognizable, vary the tail into a cadence/turnaround
                if (i >= half / 2 && rng.nextChance (0.75f))
                {
                    const int shift = (i == half - 1) ? 0 : rng.nextInt (-2, 2);
                    dst.midiNote = MusicTheory::transposeDiatonic (dst.midiNote, shift, cfg.key);
                    if (i == half - 1 && dst.type == StepType::active)
                        dst.ratchet = rng.nextChance (0.45f) ? 2 : 1;
                }
            }
            break;
        }

        case PatternTransform::aaabVariation:
        {
            const int q = std::max (4, len / 4);
            for (int seg = 1; seg < 4 && seg * q < len; ++seg)
            {
                for (int i = 0; i < q && seg * q + i < len; ++i)
                {
                    auto& dst = pattern.steps[static_cast<std::size_t> (seg * q + i)];
                    if (dst.locked)
                        continue;
                    dst = pattern.steps[static_cast<std::size_t> (i)];
                    dst.locked = false;
                    if (seg == 3)
                    {
                        // Climactic B-bar variation in the final quarter
                        const int shift = rng.nextInt (-2, 3);
                        dst.midiNote = MusicTheory::transposeDiatonic (dst.midiNote, shift, cfg.key);
                        if (i >= q - 2 && dst.type == StepType::active && rng.nextChance (0.5f))
                            dst.ratchet = 2;
                    }
                }
            }
            break;
        }

        case PatternTransform::invert:
        {
            // Diatonic pitch inversion around the first active step's pitch
            int pivotMidi = pattern.steps[0].midiNote;
            for (int i = 0; i < len; ++i)
            {
                if (pattern.steps[static_cast<std::size_t> (i)].type == StepType::active)
                {
                    pivotMidi = pattern.steps[static_cast<std::size_t> (i)].midiNote;
                    break;
                }
            }
            std::array<int, 128> scaleNotes {};
            const int cnt = MusicTheory::collectScaleNotes (cfg.key, 0, 127, scaleNotes);
            if (cnt > 0)
            {
                const int pivotIdx = findNearestIndex (scaleNotes, cnt, pivotMidi);
                for (int i = 0; i < len; ++i)
                {
                    auto& st = pattern.steps[static_cast<std::size_t> (i)];
                    if (st.locked)
                        continue;
                    const int curIdx = findNearestIndex (scaleNotes, cnt, st.midiNote);
                    const int invIdx = std::clamp (pivotIdx - (curIdx - pivotIdx), 0, cnt - 1);
                    st.midiNote = scaleNotes[static_cast<std::size_t> (invIdx)];
                }
            }
            break;
        }

        case PatternTransform::retrograde:
        {
            // Reverse unlocked steps in place
            int lo = 0;
            int hi = len - 1;
            while (lo < hi)
            {
                while (lo < hi && pattern.steps[static_cast<std::size_t> (lo)].locked)
                    ++lo;
                while (lo < hi && pattern.steps[static_cast<std::size_t> (hi)].locked)
                    --hi;
                if (lo < hi)
                {
                    std::swap (pattern.steps[static_cast<std::size_t> (lo)],
                               pattern.steps[static_cast<std::size_t> (hi)]);
                    ++lo;
                    --hi;
                }
            }
            break;
        }

        case PatternTransform::rotateRight:
        case PatternTransform::rotateLeft:
        {
            // Rotate unlocked steps cleanly by 1 slot
            std::array<int, kMaxPatternSteps> unlockedIdx {};
            int uCount = 0;
            for (int i = 0; i < len; ++i)
                if (! pattern.steps[static_cast<std::size_t> (i)].locked)
                    unlockedIdx[static_cast<std::size_t> (uCount++)] = i;

            if (uCount >= 2)
            {
                if (transform == PatternTransform::rotateRight)
                {
                    const auto last =
                        pattern.steps[static_cast<std::size_t> (unlockedIdx[static_cast<std::size_t> (uCount - 1)])];
                    for (int k = uCount - 1; k > 0; --k)
                        pattern.steps[static_cast<std::size_t> (unlockedIdx[static_cast<std::size_t> (k)])] =
                            pattern.steps[static_cast<std::size_t> (unlockedIdx[static_cast<std::size_t> (k - 1)])];
                    pattern.steps[static_cast<std::size_t> (unlockedIdx[0])] = last;
                }
                else
                {
                    const auto first = pattern.steps[static_cast<std::size_t> (unlockedIdx[0])];
                    for (int k = 0; k + 1 < uCount; ++k)
                        pattern.steps[static_cast<std::size_t> (unlockedIdx[static_cast<std::size_t> (k)])] =
                            pattern.steps[static_cast<std::size_t> (unlockedIdx[static_cast<std::size_t> (k + 1)])];
                    pattern.steps[static_cast<std::size_t> (unlockedIdx[static_cast<std::size_t> (uCount - 1)])] =
                        first;
                }
            }
            break;
        }

        case PatternTransform::octaveJumps:
        {
            for (int i = 0; i < len; ++i)
            {
                auto& st = pattern.steps[static_cast<std::size_t> (i)];
                if (st.locked || st.type == StepType::rest)
                    continue;
                if (rng.nextChance (0.30f))
                    st.octaveOffset = (st.octaveOffset == 0) ? (rng.nextChance (0.65f) ? 1 : -1) : 0;
            }
            break;
        }

        case PatternTransform::humanize:
        {
            for (int i = 0; i < len; ++i)
            {
                auto& st = pattern.steps[static_cast<std::size_t> (i)];
                if (st.locked)
                    continue;
                const int accent = (i % 4 == 0) ? 8 : ((i % 2 == 0) ? 0 : -6);
                st.velocity = std::clamp (st.velocity + accent + rng.nextInt (-10, 10), 28, 127);
                st.microTimingNorm = (i % 16 == 0) ? 0.0f : rng.nextRange (-0.09f, 0.09f);
            }
            break;
        }

        case PatternTransform::count:
            break;
    }

    pattern.clampAll();
    ++pattern.revision;
}
} // namespace subforge::theory
