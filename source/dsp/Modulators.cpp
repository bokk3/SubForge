#include "dsp/Modulators.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace subforge::dsp
{
void Envelope::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
}

void Envelope::reset() noexcept
{
    stage = Stage::idle;
    value = 0.0f;
    stageStartValue = 0.0f;
    stageProgress = 0.0f;
}

float Envelope::applyCurve (float t01, float curve) noexcept
{
    const auto t = juce::jlimit (0.0f, 1.0f, t01);
    const auto e = std::pow (4.0f, -juce::jlimit (-1.0f, 1.0f, curve));
    return std::pow (t, e);
}

void Envelope::noteOn (const EnvelopeParams& params, bool resetToZero) noexcept
{
    if (resetToZero)
        value = 0.0f;
    stageStartValue = value;
    stageProgress = 0.0f;
    stage = params.delaySec > 0.0005f ? Stage::delay : Stage::attack;
}

void Envelope::noteOff() noexcept
{
    if (stage == Stage::idle)
        return;
    stageStartValue = value;
    stageProgress = 0.0f;
    stage = Stage::release;
}

float Envelope::processSample (const EnvelopeParams& params) noexcept
{
    const auto sr = static_cast<float> (sampleRate);

    switch (stage)
    {
        case Stage::idle:
            value = 0.0f;
            break;

        case Stage::delay:
        {
            const auto inc = 1.0f / std::max (1.0f, params.delaySec * sr);
            stageProgress += inc;
            if (stageProgress >= 1.0f)
            {
                stage = Stage::attack;
                stageProgress = 0.0f;
                stageStartValue = value;
            }
            break;
        }

        case Stage::attack:
        {
            const auto samples = std::max (1.0f, params.attackSec * sr);
            stageProgress += 1.0f / samples;
            if (stageProgress >= 1.0f)
            {
                value = 1.0f;
                stageProgress = 0.0f;
                stage = params.holdSec > 0.0005f ? Stage::hold : Stage::decay;
            }
            else
            {
                value = stageStartValue + (1.0f - stageStartValue) * applyCurve (stageProgress, -params.curve * 0.5f);
            }
            break;
        }

        case Stage::hold:
        {
            value = 1.0f;
            stageProgress += 1.0f / std::max (1.0f, params.holdSec * sr);
            if (stageProgress >= 1.0f)
            {
                stage = Stage::decay;
                stageProgress = 0.0f;
            }
            break;
        }

        case Stage::decay:
        {
            const auto samples = std::max (1.0f, params.decaySec * sr);
            stageProgress += 1.0f / samples;
            const auto sus = juce::jlimit (0.0f, 1.0f, params.sustain);
            if (stageProgress >= 1.0f)
            {
                value = sus;
                stage = Stage::sustain;
            }
            else
            {
                value = 1.0f + (sus - 1.0f) * applyCurve (stageProgress, params.curve);
            }
            break;
        }

        case Stage::sustain:
            value = juce::jlimit (0.0f, 1.0f, params.sustain);
            break;

        case Stage::release:
        {
            const auto samples = std::max (8.0f, params.releaseSec * sr);
            stageProgress += 1.0f / samples;
            if (stageProgress >= 1.0f)
            {
                value = 0.0f;
                stage = Stage::idle;
            }
            else
            {
                value = stageStartValue * (1.0f - applyCurve (stageProgress, params.curve));
            }
            break;
        }
    }

    return value;
}

// ---------------------------------------------------------------------------------------------------------------------
LfoShape LfoShape::makePreset (LfoShapePreset preset) noexcept
{
    LfoShape s;
    auto set = [&s] (std::initializer_list<LfoNode> list)
    {
        s.numNodes = std::min (kMaxLfoNodes, static_cast<int> (list.size()));
        int i = 0;
        for (const auto& n : list)
            if (i < kMaxLfoNodes)
                s.nodes[static_cast<std::size_t> (i++)] = n;
    };

    switch (preset)
    {
        case LfoShapePreset::sine:
            set ({ { 0.0f, 0.5f, 0.35f },
                   { 0.25f, 1.0f, -0.35f },
                   { 0.5f, 0.5f, 0.35f },
                   { 0.75f, 0.0f, -0.35f },
                   { 1.0f, 0.5f, 0.0f } });
            break;
        case LfoShapePreset::triangle:
            set ({ { 0.0f, 0.0f, 0.0f }, { 0.5f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::sawDown:
            set ({ { 0.0f, 1.0f, -0.3f }, { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::sawUp:
            set ({ { 0.0f, 0.0f, 0.3f }, { 0.98f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::wobble:
            set ({ { 0.0f, 0.0f, 0.5f }, { 0.35f, 1.0f, -0.45f }, { 0.78f, 0.08f, 0.0f }, { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::pluck:
            set ({ { 0.0f, 1.0f, -0.65f }, { 0.32f, 0.05f, -0.25f }, { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::neuroGate:
            set ({ { 0.0f, 0.0f, 0.4f },
                   { 0.14f, 1.0f, -0.4f },
                   { 0.36f, 0.15f, 0.5f },
                   { 0.58f, 0.85f, -0.5f },
                   { 0.82f, 0.0f, 0.0f },
                   { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::stepBass:
            set ({ { 0.0f, 1.0f, 0.0f },
                   { 0.24f, 1.0f, 0.0f },
                   { 0.25f, 0.35f, 0.0f },
                   { 0.49f, 0.35f, 0.0f },
                   { 0.50f, 0.78f, 0.0f },
                   { 0.74f, 0.78f, 0.0f },
                   { 0.75f, 0.12f, 0.0f },
                   { 1.0f, 0.12f, 0.0f } });
            break;
        case LfoShapePreset::count:
            break;
    }
    return s;
}

float LfoShape::evaluate (float phase01) const noexcept
{
    if (numNodes <= 0)
        return 0.0f;
    if (numNodes == 1)
        return nodes[0].y;

    const auto p = juce::jlimit (0.0f, 1.0f, phase01);
    for (int i = 0; i < numNodes - 1; ++i)
    {
        const auto& a = nodes[static_cast<std::size_t> (i)];
        const auto& b = nodes[static_cast<std::size_t> (i + 1)];
        if (p <= b.x || i == numNodes - 2)
        {
            const auto span = std::max (1.0e-5f, b.x - a.x);
            const auto t = juce::jlimit (0.0f, 1.0f, (p - a.x) / span);
            const auto exp = std::pow (4.0f, -juce::jlimit (-1.0f, 1.0f, a.curve));
            const auto shaped = std::pow (t, exp);
            return a.y + (b.y - a.y) * shaped;
        }
    }
    return nodes[static_cast<std::size_t> (numNodes - 1)].y;
}

void DrawableLfo::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
}

void DrawableLfo::trigger (float phaseOffset) noexcept
{
    phase = phaseOffset - std::floor (phaseOffset);
    finished = false;
}

void DrawableLfo::reset() noexcept
{
    phase = 0.0f;
    smoothed = 0.0f;
    currentOut = 0.0f;
    finished = false;
}

float DrawableLfo::hzForSync (LfoSyncRate sync, float freeHz, double bpm) noexcept
{
    const auto safeBpm = std::clamp (static_cast<float> (bpm), 30.0f, 300.0f);
    const auto quarterHz = safeBpm / 60.0f;
    switch (sync)
    {
        case LfoSyncRate::freeHz:
            return std::clamp (freeHz, 0.05f, 40.0f);
        case LfoSyncRate::bar4:
            return quarterHz / 16.0f;
        case LfoSyncRate::bar2:
            return quarterHz / 8.0f;
        case LfoSyncRate::bar1:
            return quarterHz / 4.0f;
        case LfoSyncRate::halfDot:
            return quarterHz / 3.0f;
        case LfoSyncRate::half:
            return quarterHz / 2.0f;
        case LfoSyncRate::quarterDot:
            return quarterHz / 1.5f;
        case LfoSyncRate::quarter:
            return quarterHz;
        case LfoSyncRate::quarterTrip:
            return quarterHz * 1.5f;
        case LfoSyncRate::eighthDot:
            return quarterHz * (4.0f / 3.0f);
        case LfoSyncRate::eighth:
            return quarterHz * 2.0f;
        case LfoSyncRate::eighthTrip:
            return quarterHz * 3.0f;
        case LfoSyncRate::sixteenth:
            return quarterHz * 4.0f;
        case LfoSyncRate::sixteenthTrip:
            return quarterHz * 6.0f;
        case LfoSyncRate::thirtySecond:
            return quarterHz * 8.0f;
        case LfoSyncRate::count:
            break;
    }
    return quarterHz * 2.0f;
}

float DrawableLfo::processSample (const LfoParams& params, const LfoShape& shape, double bpm) noexcept
{
    if (params.mode == LfoMode::off)
    {
        currentOut = 0.0f;
        return 0.0f;
    }

    const auto hz = hzForSync (params.sync, params.rateHz, bpm);
    const auto inc = hz / static_cast<float> (sampleRate);

    if (! finished)
    {
        phase += inc;
        if (phase >= 1.0f)
        {
            if (params.mode == LfoMode::envelope)
            {
                phase = 1.0f;
                finished = true;
            }
            else
            {
                phase -= std::floor (phase);
            }
        }
    }

    const auto raw = shape.evaluate (phase);
    const auto coeff = 1.0f - std::clamp (params.smooth * 0.992f, 0.0f, 0.992f);
    smoothed += coeff * (raw - smoothed);
    currentOut = params.bipolar ? (smoothed * 2.0f - 1.0f) : smoothed;
    return currentOut;
}
} // namespace subforge::dsp
