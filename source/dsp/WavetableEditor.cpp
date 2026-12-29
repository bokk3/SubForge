#include "dsp/WavetableEditor.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numbers>
#include <string>

namespace subforge::dsp
{
namespace
{
constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

// Lightweight, safe recursive-descent formula parser (Serum Formula Parser parity).
// Supports: +, -, *, /, ^, unary +/-, parentheses, variables (x, z, t, pi, e),
// functions: sin, cos, tan, tanh, abs, sign, sqrt, pow, min, max, clamp, saw, tri, sqr, exp, log.
class FormulaParser
{
public:
    FormulaParser (const std::string& expr, double xVal, double zVal, double inVal = 0.0, double qVal = 0.0)
        : src (expr)
        , x (xVal)
        , z (zVal)
        , inSample (inVal)
        , qHarm (qVal)
    {
    }

    double parse (std::string& errOut)
    {
        pos = 0;
        err.clear();
        const double v = parseExpr();
        skipWs();
        if (err.empty() && pos < src.size())
            err = "Unexpected token near '" + src.substr (pos, 8) + "'";
        errOut = err;
        return std::isfinite (v) ? v : 0.0;
    }

private:
    void skipWs()
    {
        while (pos < src.size() && std::isspace (static_cast<unsigned char> (src[pos])))
            ++pos;
    }

    bool match (char c)
    {
        skipWs();
        if (pos < src.size() && src[pos] == c)
        {
            ++pos;
            return true;
        }
        return false;
    }

    double parseExpr()
    {
        double lhs = parseTerm();
        while (err.empty())
        {
            if (match ('+'))
                lhs += parseTerm();
            else if (match ('-'))
                lhs -= parseTerm();
            else
                break;
        }
        return lhs;
    }

    double parseTerm()
    {
        double lhs = parsePower();
        while (err.empty())
        {
            if (match ('*'))
                lhs *= parsePower();
            else if (match ('/'))
            {
                const double rhs = parsePower();
                lhs = std::abs (rhs) > 1.0e-12 ? lhs / rhs : 0.0;
            }
            else
                break;
        }
        return lhs;
    }

    double parsePower()
    {
        double base = parseUnary();
        if (err.empty() && match ('^'))
        {
            const double expVal = parsePower();
            base = std::pow (base, expVal);
        }
        return base;
    }

    double parseUnary()
    {
        if (match ('+'))
            return parseUnary();
        if (match ('-'))
            return -parseUnary();
        return parsePrimary();
    }

    double parsePrimary()
    {
        skipWs();
        if (pos >= src.size())
        {
            err = "Unexpected end of formula";
            return 0.0;
        }

        if (match ('('))
        {
            const double v = parseExpr();
            if (! match (')') && err.empty())
                err = "Missing closing ')'";
            return v;
        }

        // Number literal
        if (std::isdigit (static_cast<unsigned char> (src[pos])) || src[pos] == '.')
        {
            const std::size_t start = pos;
            while (pos < src.size() && (std::isdigit (static_cast<unsigned char> (src[pos])) || src[pos] == '.'))
                ++pos;
            try
            {
                return std::stod (src.substr (start, pos - start));
            }
            catch (...)
            {
                err = "Invalid number";
                return 0.0;
            }
        }

        // Identifier / function call
        if (std::isalpha (static_cast<unsigned char> (src[pos])) || src[pos] == '_')
        {
            const std::size_t start = pos;
            while (pos < src.size() && (std::isalnum (static_cast<unsigned char> (src[pos])) || src[pos] == '_'))
                ++pos;
            std::string id = src.substr (start, pos - start);
            for (auto& ch : id)
                ch = static_cast<char> (std::tolower (static_cast<unsigned char> (ch)));

            if (match ('('))
            {
                std::vector<double> args;
                if (! match (')'))
                {
                    do
                    {
                        args.push_back (parseExpr());
                    } while (err.empty() && match (','));
                    if (! match (')') && err.empty())
                        err = "Missing ')' after function '" + id + "'";
                }
                return evalFunc (id, args);
            }

            if (id == "x")
                return x;
            if (id == "z" || id == "t" || id == "y")
                return z;
            if (id == "in")
                return inSample;
            if (id == "q")
                return qHarm;
            if (id == "pi")
                return std::numbers::pi;
            if (id == "e")
                return std::numbers::e;

            err = "Unknown variable '" + id + "'";
            return 0.0;
        }

        err = "Unexpected character";
        return 0.0;
    }

    double evalFunc (const std::string& fn, const std::vector<double>& a)
    {
        auto arg = [&a] (std::size_t i, double fb = 0.0) { return i < a.size() ? a[i] : fb; };
        const double v0 = arg (0);
        if (fn == "sin")
            return std::sin (v0);
        if (fn == "cos")
            return std::cos (v0);
        if (fn == "tan")
            return std::clamp (std::tan (v0), -8.0, 8.0);
        if (fn == "tanh")
            return std::tanh (v0);
        if (fn == "abs")
            return std::abs (v0);
        if (fn == "sign")
            return v0 >= 0.0 ? 1.0 : -1.0;
        if (fn == "sqrt")
            return std::sqrt (std::max (0.0, v0));
        if (fn == "exp")
            return std::exp (std::clamp (v0, -10.0, 10.0));
        if (fn == "log")
            return std::log (std::max (1.0e-6, v0));
        if (fn == "pow")
            return std::pow (v0, arg (1, 1.0));
        if (fn == "min")
            return std::min (v0, arg (1));
        if (fn == "max")
            return std::max (v0, arg (1));
        if (fn == "clamp")
            return std::clamp (v0, arg (1, -1.0), arg (2, 1.0));
        if (fn == "saw")
        {
            const double p = 0.5 * (v0 + 1.0);
            return 2.0 * (p - std::floor (p)) - 1.0;
        }
        if (fn == "sqr")
        {
            const double p = 0.5 * (v0 + 1.0);
            return (p - std::floor (p)) < 0.5 ? 1.0 : -1.0;
        }
        if (fn == "tri")
        {
            const double p = 0.5 * (v0 + 1.0);
            const double f = p - std::floor (p);
            return 1.0 - 4.0 * std::abs (f - 0.5);
        }
        if (fn == "floor")
            return std::floor (v0);
        if (fn == "ceil")
            return std::ceil (v0);
        if (fn == "rint" || fn == "round")
            return std::round (v0);
        if (fn == "fmod" || fn == "mod")
        {
            const double d = arg (1, 1.0);
            return std::abs (d) > 1.0e-12 ? std::fmod (v0, d) : 0.0;
        }
        if (fn == "rand")
        {
            const double s = std::sin (v0 * 12.9898 + x * 78.233 + z * 37.719) * 43758.5453;
            return 2.0 * (s - std::floor (s)) - 1.0;
        }
        err = "Unknown function '" + fn + "'";
        return 0.0;
    }

    const std::string& src;
    double x = 0.0;
    double z = 0.0;
    double inSample = 0.0;
    double qHarm = 0.0;
    std::size_t pos = 0;
    std::string err;
};
} // namespace

WavetableEditorEngine::WavetableEditorEngine()
    : frames (static_cast<std::size_t> (kDefaultFrames))
{
    // Cheap default (pure sine in every frame); the editor view loads the selected oscillator's table on demand.
    for (auto& f : frames)
        for (int i = 0; i < kTableSize; ++i)
            f[static_cast<std::size_t> (i)] =
                std::sin (kTwoPi * static_cast<float> (i) / static_cast<float> (kTableSize));
}

void WavetableEditorEngine::loadFromWavetable (const Wavetable& wt)
{
    const int n = juce::jlimit (1, kMaxFrames, wt.numFrames);
    frames.resize (static_cast<std::size_t> (n));
    for (int f = 0; f < n; ++f)
    {
        const float pos = n > 1 ? static_cast<float> (f) / static_cast<float> (n - 1) : 0.0f;
        auto& dst = frames[static_cast<std::size_t> (f)];
        for (int i = 0; i < kTableSize; ++i)
            dst[static_cast<std::size_t> (i)] =
                wt.sampleMorphed (0, pos, static_cast<float> (i) / static_cast<float> (kTableSize));
    }
}

void WavetableEditorEngine::setNumFrames (int count)
{
    const int nextN = juce::jlimit (1, kMaxFrames, count);
    const int oldN = static_cast<int> (frames.size());
    if (nextN == oldN)
        return;

    std::vector<std::array<float, kTableSize>> resized (static_cast<std::size_t> (nextN));
    for (int f = 0; f < nextN; ++f)
    {
        const float pos = nextN > 1 ? static_cast<float> (f) / static_cast<float> (nextN - 1) : 0.0f;
        const float oldPos = pos * static_cast<float> (std::max (0, oldN - 1));
        const int i0 = juce::jlimit (0, oldN - 1, static_cast<int> (oldPos));
        const int i1 = std::min (oldN - 1, i0 + 1);
        const float frac = oldPos - static_cast<float> (i0);
        auto& dst = resized[static_cast<std::size_t> (f)];
        const auto& a = frames[static_cast<std::size_t> (i0)];
        const auto& b = frames[static_cast<std::size_t> (i1)];
        for (int i = 0; i < kTableSize; ++i)
            dst[static_cast<std::size_t> (i)] =
                a[static_cast<std::size_t> (i)] * (1.0f - frac) + b[static_cast<std::size_t> (i)] * frac;
    }
    frames = std::move (resized);
}

std::array<float, kTableSize>& WavetableEditorEngine::frame (int index) noexcept
{
    return frames[static_cast<std::size_t> (juce::jlimit (0, static_cast<int> (frames.size()) - 1, index))];
}

const std::array<float, kTableSize>& WavetableEditorEngine::frame (int index) const noexcept
{
    return frames[static_cast<std::size_t> (juce::jlimit (0, static_cast<int> (frames.size()) - 1, index))];
}

void WavetableEditorEngine::extractHarmonics (int frameIdx, std::array<float, kNumHarmonics>& outMags,
                                              std::array<float, kNumHarmonics>& outPhases) const noexcept
{
    const auto& src = frame (frameIdx);
    constexpr int stride = 4; // 512-point DFT accurately resolves all 64 harmonics in <0.1 ms!
    constexpr int nPts = kTableSize / stride;
    const float invN = 2.0f / static_cast<float> (nPts);

    for (int h = 1; h <= kNumHarmonics; ++h)
    {
        float re = 0.0f, im = 0.0f;
        const float step = kTwoPi * static_cast<float> (h) / static_cast<float> (nPts);
        for (int i = 0; i < nPts; ++i)
        {
            const float s = src[static_cast<std::size_t> (i * stride)];
            const float a = step * static_cast<float> (i);
            re += s * std::cos (a);
            im -= s * std::sin (a);
        }
        re *= invN;
        im *= invN;
        outMags[static_cast<std::size_t> (h - 1)] = std::clamp (std::hypot (re, im), 0.0f, 1.0f);
        outPhases[static_cast<std::size_t> (h - 1)] = std::atan2 (im, re);
    }
}

void WavetableEditorEngine::applyHarmonics (int frameIdx, const std::array<float, kNumHarmonics>& mags,
                                            const std::array<float, kNumHarmonics>& phases) noexcept
{
    auto& dst = frame (frameIdx);
    dst.fill (0.0f);
    for (int h = 1; h <= kNumHarmonics; ++h)
    {
        const float m = mags[static_cast<std::size_t> (h - 1)];
        if (m < 1.0e-4f)
            continue;
        const float ph = phases[static_cast<std::size_t> (h - 1)];
        const float step = kTwoPi * static_cast<float> (h) / static_cast<float> (kTableSize);
        for (int i = 0; i < kTableSize; ++i)
            dst[static_cast<std::size_t> (i)] += m * std::cos (step * static_cast<float> (i) + ph);
    }
    normalizeFrame (frameIdx);
}

juce::String WavetableEditorEngine::applyFormula (const juce::String& expression, bool allFrames, int singleFrame)
{
    const auto exprStd = expression.toStdString();
    std::string err;
    {
        FormulaParser probe (exprStd, 0.25, 0.5);
        (void)probe.parse (err);
        if (! err.empty())
            return juce::String (err);
    }

    const int fStart = allFrames ? 0 : juce::jlimit (0, static_cast<int> (frames.size()) - 1, singleFrame);
    const int fEnd = allFrames ? static_cast<int> (frames.size()) - 1 : fStart;

    for (int f = fStart; f <= fEnd; ++f)
    {
        const double z =
            static_cast<double> (f) / static_cast<double> (std::max (1, static_cast<int> (frames.size()) - 1));
        auto& dst = frames[static_cast<std::size_t> (f)];
        const auto prev = dst;
        for (int i = 0; i < kTableSize; ++i)
        {
            const double x = 2.0 * static_cast<double> (i) / static_cast<double> (kTableSize) - 1.0;
            const double q = static_cast<double> (i + 1) / static_cast<double> (kTableSize);
            FormulaParser p (exprStd, x, z, static_cast<double> (prev[static_cast<std::size_t> (i)]), q);
            dst[static_cast<std::size_t> (i)] = static_cast<float> (std::clamp (p.parse (err), -4.0, 4.0));
        }
        removeDcFrame (f);
        normalizeFrame (f);
    }
    return {};
}

void WavetableEditorEngine::normalizeFrame (int frameIdx) noexcept
{
    auto& dst = frame (frameIdx);
    float peak = 0.0f;
    for (float s : dst)
        peak = std::max (peak, std::abs (s));
    if (peak > 1.0e-5f)
    {
        const float inv = 0.96f / peak;
        for (float& s : dst)
            s *= inv;
    }
}

void WavetableEditorEngine::normalizeAllFrames() noexcept
{
    for (int f = 0; f < static_cast<int> (frames.size()); ++f)
        normalizeFrame (f);
}

void WavetableEditorEngine::removeDcFrame (int frameIdx) noexcept
{
    auto& dst = frame (frameIdx);
    double sum = 0.0;
    for (float s : dst)
        sum += static_cast<double> (s);
    const float dc = static_cast<float> (sum / static_cast<double> (kTableSize));
    for (float& s : dst)
        s -= dc;
}

void WavetableEditorEngine::removeDcAllFrames() noexcept
{
    for (int f = 0; f < static_cast<int> (frames.size()); ++f)
        removeDcFrame (f);
}

void WavetableEditorEngine::mirrorFrame (int frameIdx) noexcept
{
    auto& dst = frame (frameIdx);
    for (int i = 0; i < kTableSize / 2; ++i)
        dst[static_cast<std::size_t> (kTableSize - 1 - i)] = -dst[static_cast<std::size_t> (i)];
}

void WavetableEditorEngine::reverseFrame (int frameIdx) noexcept
{
    auto& dst = frame (frameIdx);
    std::reverse (dst.begin(), dst.end());
}

void WavetableEditorEngine::crossfadeEdges (int frameIdx, int edgeSamples) noexcept
{
    auto& dst = frame (frameIdx);
    const int n = juce::jlimit (4, kTableSize / 4, edgeSamples);
    const float endAvg = 0.5f * (dst[0] + dst[static_cast<std::size_t> (kTableSize - 1)]);
    for (int i = 0; i < n; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (n);
        const float w = 0.5f - 0.5f * std::cos (kPi * t);
        dst[static_cast<std::size_t> (i)] = endAvg * (1.0f - w) + dst[static_cast<std::size_t> (i)] * w;
        const auto ri = static_cast<std::size_t> (kTableSize - 1 - i);
        dst[ri] = endAvg * (1.0f - w) + dst[ri] * w;
    }
}

void WavetableEditorEngine::crossfadeFrames (int fadeFrames) noexcept
{
    const int total = static_cast<int> (frames.size());
    const int span = juce::jlimit (1, std::max (1, total / 4), fadeFrames);
    if (total < 4)
        return;

    const auto orig = frames;
    for (int f = 0; f < total; ++f)
    {
        auto& dst = frames[static_cast<std::size_t> (f)];
        dst.fill (0.0f);
        float wSum = 0.0f;
        for (int d = -span; d <= span; ++d)
        {
            const int srcIdx = juce::jlimit (0, total - 1, f + d);
            const float w = 1.0f - static_cast<float> (std::abs (d)) / static_cast<float> (span + 1);
            const auto& s = orig[static_cast<std::size_t> (srcIdx)];
            for (int i = 0; i < kTableSize; ++i)
                dst[static_cast<std::size_t> (i)] += s[static_cast<std::size_t> (i)] * w;
            wSum += w;
        }
        const float inv = 1.0f / std::max (1.0e-5f, wSum);
        for (float& v : dst)
            v *= inv;
        normalizeFrame (f);
    }
}

void WavetableEditorEngine::zeroPhaseFrame (int frameIdx) noexcept
{
    std::array<float, kNumHarmonics> mags {}, phases {};
    extractHarmonics (frameIdx, mags, phases);
    phases.fill (-kPi * 0.5f); // sine-aligned zero phase (Serum "Phase -> Zero")
    applyHarmonics (frameIdx, mags, phases);
}

void WavetableEditorEngine::morphFrames (int startFrame, int endFrame, bool spectral) noexcept
{
    const int a = juce::jlimit (0, static_cast<int> (frames.size()) - 1, startFrame);
    const int b = juce::jlimit (0, static_cast<int> (frames.size()) - 1, endFrame);
    if (b <= a + 1)
        return;

    if (! spectral)
    {
        const auto srcA = frames[static_cast<std::size_t> (a)];
        const auto srcB = frames[static_cast<std::size_t> (b)];
        for (int f = a + 1; f < b; ++f)
        {
            const float t = static_cast<float> (f - a) / static_cast<float> (b - a);
            auto& dst = frames[static_cast<std::size_t> (f)];
            for (int i = 0; i < kTableSize; ++i)
                dst[static_cast<std::size_t> (i)] =
                    srcA[static_cast<std::size_t> (i)] * (1.0f - t) + srcB[static_cast<std::size_t> (i)] * t;
        }
        return;
    }

    std::array<float, kNumHarmonics> magA {}, phA {}, magB {}, phB {};
    extractHarmonics (a, magA, phA);
    extractHarmonics (b, magB, phB);
    for (int f = a + 1; f < b; ++f)
    {
        const float t = static_cast<float> (f - a) / static_cast<float> (b - a);
        std::array<float, kNumHarmonics> mag {}, ph {};
        for (int h = 0; h < kNumHarmonics; ++h)
        {
            const auto u = static_cast<std::size_t> (h);
            mag[u] = magA[u] * (1.0f - t) + magB[u] * t;
            float dPh = phB[u] - phA[u];
            if (dPh > kPi)
                dPh -= kTwoPi;
            if (dPh < -kPi)
                dPh += kTwoPi;
            ph[u] = phA[u] + dPh * t;
        }
        applyHarmonics (f, mag, ph);
    }
}

WavetablePtr WavetableEditorEngine::buildWavetable (const juce::String& name) const
{
    return WavetableBank::buildFromFrames (name.isNotEmpty() ? name : "Custom WT", "User", frames);
}

juce::StringArray WavetableEditorEngine::presetFormulas()
{
    return { "tanh((1 + 4*z) * sin(pi*x + 2*z*sin(3*pi*x)))",    "sin(pi*x * (1 + 6*z)) * (1 - abs(x))",
             "saw(x) * (1 - z) + sqr(x * (1 + 2*z)) * z",        "sin(pi*x) + 0.5*z*sin(3*pi*x) + 0.3*z*sin(7*pi*x)",
             "tanh(3*sin(pi*x + 3*z*cos(2*pi*x))) - 0.3*tri(x)", "sin(pi*x * (2 + 8*z)) * sin(pi*x)" };
}
} // namespace subforge::dsp
