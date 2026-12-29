#include "dsp/Modulators.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace subforge::dsp
{
namespace
{
constexpr float kPi = std::numbers::pi_v<float>;
} // namespace

// =====================================================================================================================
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

void Envelope::noteOn (const EnvelopeParams& params, bool resetToZero) noexcept
{
    if (resetToZero)
        value = 0.0f;
    stageStartValue = value;
    stageProgress = 0.0f;
    stage = params.delaySec > 1.0e-4f ? Stage::delay : Stage::attack;
}

void Envelope::noteOff() noexcept
{
    if (stage != Stage::idle)
    {
        stageStartValue = value;
        stageProgress = 0.0f;
        stage = Stage::release;
    }
}

float Envelope::applyCurve (float t01, float curve) noexcept
{
    const auto t = juce::jlimit (0.0f, 1.0f, t01);
    if (std::abs (curve) < 0.001f)
        return t;
    const auto power = std::pow (3.5f, -curve);
    return std::pow (t, power);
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
                stageStartValue = value;
                stageProgress = 0.0f;
            }
            break;
        }
        case Stage::attack:
        {
            const auto inc = 1.0f / std::max (1.0f, params.attackSec * sr);
            stageProgress += inc;
            if (stageProgress >= 1.0f)
            {
                value = 1.0f;
                stageProgress = 0.0f;
                stage = params.holdSec > 1.0e-4f ? Stage::hold : Stage::decay;
                stageStartValue = 1.0f;
            }
            else
            {
                value = stageStartValue + (1.0f - stageStartValue) * applyCurve (stageProgress, -params.curve);
            }
            break;
        }
        case Stage::hold:
        {
            value = 1.0f;
            const auto inc = 1.0f / std::max (1.0f, params.holdSec * sr);
            stageProgress += inc;
            if (stageProgress >= 1.0f)
            {
                stage = Stage::decay;
                stageStartValue = 1.0f;
                stageProgress = 0.0f;
            }
            break;
        }
        case Stage::decay:
        {
            const auto inc = 1.0f / std::max (1.0f, params.decaySec * sr);
            stageProgress += inc;
            if (stageProgress >= 1.0f)
            {
                value = params.sustain;
                stage = Stage::sustain;
            }
            else
            {
                const auto shaped = applyCurve (stageProgress, params.curve);
                value = 1.0f + (params.sustain - 1.0f) * shaped;
            }
            break;
        }
        case Stage::sustain:
            value = params.sustain;
            break;

        case Stage::release:
        {
            const auto inc = 1.0f / std::max (1.0f, params.releaseSec * sr);
            stageProgress += inc;
            if (stageProgress >= 1.0f)
            {
                value = 0.0f;
                stage = Stage::idle;
            }
            else
            {
                const auto shaped = applyCurve (stageProgress, params.curve);
                value = stageStartValue * (1.0f - shaped);
            }
            break;
        }
    }
    return value;
}

// =====================================================================================================================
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
            set ({ { 0.0f, 1.0f, -0.25f }, { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::sawUp:
            set ({ { 0.0f, 0.0f, 0.25f }, { 1.0f, 1.0f, 0.0f } });
            break;
        case LfoShapePreset::wobble:
            set ({ { 0.0f, 0.0f, 0.5f }, { 0.38f, 1.0f, -0.45f }, { 0.85f, 0.05f, 0.0f }, { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::pluck:
            set ({ { 0.0f, 1.0f, -0.75f }, { 0.35f, 0.12f, -0.5f }, { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::neuroGate:
            set ({ { 0.0f, 0.95f, -0.4f },
                   { 0.25f, 0.15f, 0.3f },
                   { 0.5f, 0.85f, -0.4f },
                   { 0.72f, 0.35f, 0.4f },
                   { 0.88f, 1.0f, -0.5f },
                   { 1.0f, 0.0f, 0.0f } });
            break;
        case LfoShapePreset::stepBass:
            set ({ { 0.0f, 1.0f, 0.0f },
                   { 0.24f, 1.0f, 0.0f },
                   { 0.25f, 0.4f, 0.0f },
                   { 0.49f, 0.4f, 0.0f },
                   { 0.50f, 0.85f, 0.0f },
                   { 0.74f, 0.85f, 0.0f },
                   { 0.75f, 0.15f, 0.0f },
                   { 1.0f, 0.15f, 0.0f } });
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

    const auto x = juce::jlimit (0.0f, 1.0f, phase01);
    for (int i = 0; i < numNodes - 1; ++i)
    {
        const auto& a = nodes[static_cast<std::size_t> (i)];
        const auto& b = nodes[static_cast<std::size_t> (i + 1)];
        if (x <= b.x || i == numNodes - 2)
        {
            const auto span = std::max (1.0e-5f, b.x - a.x);
            const auto t = juce::jlimit (0.0f, 1.0f, (x - a.x) / span);
            const auto shaped = std::abs (a.curve) < 0.001f ? t : std::pow (t, std::pow (3.5f, -a.curve));
            return a.y + (b.y - a.y) * shaped;
        }
    }
    return nodes[static_cast<std::size_t> (numNodes - 1)].y;
}

juce::ValueTree LfoShape::toValueTree() const
{
    juce::ValueTree st ("LfoShape");
    st.setProperty ("loopNode", loopNode, nullptr);
    for (int n = 0; n < numNodes; ++n)
    {
        juce::ValueTree nt ("Node");
        const auto& nd = nodes[static_cast<std::size_t> (n)];
        nt.setProperty ("x", static_cast<double> (nd.x), nullptr);
        nt.setProperty ("y", static_cast<double> (nd.y), nullptr);
        nt.setProperty ("c", static_cast<double> (nd.curve), nullptr);
        st.appendChild (nt, nullptr);
    }
    return st;
}

LfoShape LfoShape::fromValueTree (const juce::ValueTree& tree)
{
    LfoShape shape;
    if (! tree.isValid())
        return makePreset (LfoShapePreset::wobble);

    shape.numNodes = std::min (kMaxLfoNodes, tree.getNumChildren());
    for (int n = 0; n < shape.numNodes; ++n)
    {
        const auto nt = tree.getChild (n);
        shape.nodes[static_cast<std::size_t> (n)] = {
            static_cast<float> (static_cast<double> (nt.getProperty ("x", 0.0))),
            static_cast<float> (static_cast<double> (nt.getProperty ("y", 0.0))),
            static_cast<float> (static_cast<double> (nt.getProperty ("c", 0.0)))
        };
    }
    const int lp = static_cast<int> (tree.getProperty ("loopNode", -1));
    shape.loopNode = (lp >= 0 && lp < shape.numNodes - 1) ? lp : -1;
    if (shape.numNodes < 2)
        return makePreset (LfoShapePreset::wobble);
    return shape;
}

bool LfoShape::saveToFile (const juce::File& file) const
{
    if (const auto xml = toValueTree().createXml())
        return xml->writeTo (file);
    return false;
}

bool LfoShape::loadFromFile (const juce::File& file, LfoShape& outShape)
{
    if (! file.existsAsFile())
        return false;
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return false;
    const auto vt = juce::ValueTree::fromXml (*xml);
    if (! vt.isValid() || vt.getNumChildren() < 2)
        return false;
    outShape = fromValueTree (vt);
    return true;
}

// =====================================================================================================================
void DrawableLfo::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
}

void DrawableLfo::trigger (float phaseOffset) noexcept
{
    phase = phaseOffset - std::floor (phaseOffset);
    elapsedSec = 0.0f;
    finished = false;
}

void DrawableLfo::reset() noexcept
{
    phase = 0.0f;
    smoothed = 0.0f;
    currentOut = 0.0f;
    elapsedSec = 0.0f;
    finished = false;
}

float DrawableLfo::hzForSync (LfoSyncRate sync, float freeHz, double bpm) noexcept
{
    const auto bps = static_cast<float> (std::clamp (bpm, 20.0, 300.0) / 60.0);
    switch (sync)
    {
        case LfoSyncRate::freeHz:
            return std::clamp (freeHz, 0.02f, 64.0f);
        case LfoSyncRate::bar4:
            return bps / 16.0f;
        case LfoSyncRate::bar2:
            return bps / 8.0f;
        case LfoSyncRate::bar1:
            return bps / 4.0f;
        case LfoSyncRate::halfDot:
            return bps / 3.0f;
        case LfoSyncRate::half:
            return bps / 2.0f;
        case LfoSyncRate::quarterDot:
            return bps / 1.5f;
        case LfoSyncRate::quarter:
            return bps;
        case LfoSyncRate::quarterTrip:
            return bps * 1.5f;
        case LfoSyncRate::eighthDot:
            return bps * (4.0f / 3.0f);
        case LfoSyncRate::eighth:
            return bps * 2.0f;
        case LfoSyncRate::eighthTrip:
            return bps * 3.0f;
        case LfoSyncRate::sixteenth:
            return bps * 4.0f;
        case LfoSyncRate::sixteenthTrip:
            return bps * 6.0f;
        case LfoSyncRate::thirtySecond:
            return bps * 8.0f;
        case LfoSyncRate::count:
            break;
    }
    return freeHz;
}

float DrawableLfo::processSample (const LfoParams& params, const LfoShape& shape, double bpm, float rateMul) noexcept
{
    if (params.mode == LfoMode::off)
    {
        currentOut = 0.0f;
        return 0.0f;
    }

    const float dt = 1.0f / static_cast<float> (sampleRate);
    elapsedSec += dt;

    // Serum/Vital Delay stage
    if (params.delaySec > 1.0e-4f && elapsedSec < params.delaySec)
    {
        currentOut = 0.0f;
        return 0.0f;
    }

    const auto hz = std::clamp (hzForSync (params.sync, params.rateHz, bpm) * rateMul, 0.01f, 80.0f);
    if (! finished)
    {
        phase += hz * dt;
        if (phase >= 1.0f)
        {
            if (params.mode == LfoMode::envelope)
            {
                phase = 1.0f;
                finished = true;
            }
            else if (params.mode == LfoMode::loopHold && shape.loopNode >= 0 && shape.loopNode < shape.numNodes - 1)
            {
                const float loopStart =
                    juce::jlimit (0.0f, 0.95f, shape.nodes[static_cast<std::size_t> (shape.loopNode)].x);
                const float loopLen = std::max (0.05f, 1.0f - loopStart);
                phase = loopStart + std::fmod (phase - loopStart, loopLen);
            }
            else
            {
                phase -= std::floor (phase);
            }
        }
    }

    const auto raw = shape.evaluate (phase);
    const auto smoothCoeff = params.smooth > 1.0e-4f
                                 ? (1.0f - std::exp (-1.0f / (static_cast<float> (sampleRate) * params.smooth * 0.05f)))
                                 : 1.0f;
    smoothed += smoothCoeff * (raw - smoothed);

    float out = params.bipolar ? (smoothed * 2.0f - 1.0f) : smoothed;

    // Serum/Vital Rise / Fade-in envelope
    if (params.riseSec > 1.0e-4f)
    {
        const float activeTime = std::max (0.0f, elapsedSec - params.delaySec);
        const float riseGain = juce::jlimit (0.0f, 1.0f, activeTime / params.riseSec);
        out *= riseGain;
    }

    currentOut = out;
    return out;
}

// =====================================================================================================================
void RandomGenerator::prepare (double newSampleRate) noexcept
{
    sampleRate = std::max (8000.0, newSampleRate);
}

void RandomGenerator::reset (std::uint32_t seed) noexcept
{
    rng = seed != 0u ? seed : 0x71c3a925u;
    phase = 0.0f;
    prevVal = nextRand01();
    targetVal = nextRand01();
    lx = 1.0f + 5.0f * prevVal;
    ly = 1.0f;
    lz = 20.0f;
    currentOut = 0.0f;
}

float RandomGenerator::nextRand01() noexcept
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    if (rng == 0u)
        rng = 0x9e3779b9u;
    return static_cast<float> (rng & 0x00ffffffu) * (1.0f / 16777216.0f);
}

float RandomGenerator::processSample (const RandomParams& params, double bpm) noexcept
{
    const auto hz = DrawableLfo::hzForSync (params.sync, params.rateHz, bpm);
    const float inc = hz / static_cast<float> (sampleRate);
    phase += inc;
    if (phase >= 1.0f)
    {
        phase -= std::floor (phase);
        prevVal = targetVal;
        targetVal = nextRand01();
    }

    float val01 = 0.5f;
    switch (params.style)
    {
        case RandomStyle::perlin:
        {
            // Quintic Perlin smoothstep between random lattice points!
            const float t = phase;
            const float s = t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
            val01 = prevVal + (targetVal - prevVal) * s;
            break;
        }
        case RandomStyle::sampleHold:
            val01 = prevVal;
            break;

        case RandomStyle::sineInterp:
        {
            const float s = 0.5f - 0.5f * std::cos (kPi * phase);
            val01 = prevVal + (targetVal - prevVal) * s;
            break;
        }
        case RandomStyle::lorenz:
        {
            // Classic Vital Lorenz Chaotic Attractor!
            const float dt = std::clamp (hz * 2.2f / static_cast<float> (sampleRate), 1.0e-5f, 0.012f);
            const float dx = 10.0f * (ly - lx);
            const float dy = lx * (28.0f - lz) - ly;
            const float dz = lx * ly - (8.0f / 3.0f) * lz;
            lx = std::clamp (lx + dx * dt, -30.0f, 30.0f);
            ly = std::clamp (ly + dy * dt, -30.0f, 30.0f);
            lz = std::clamp (lz + dz * dt, 0.0f, 60.0f);
            val01 = std::clamp ((lx + 22.0f) / 44.0f, 0.0f, 1.0f);
            break;
        }
        case RandomStyle::count:
            break;
    }

    currentOut = params.bipolar ? (val01 * 2.0f - 1.0f) : val01;
    return currentOut;
}
} // namespace subforge::dsp
