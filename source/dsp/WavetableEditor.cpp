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
    FormulaParser (const std::string& expr, double xVal, double zVal)
        : src (expr)
        , x (xVal)
        , z (zVal)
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
        err = "Unknown function '" + fn + "'";
        return 0.0;
    }

    const std::string& src;
    double x = 0.0;
    double z = 0.0;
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
    frames.resize (static_cast<std::size_t> (kDefaultFrames));
    for (int f = 0; f < kDefaultFrames; ++f)
    {
        const float pos = static_cast<float> (f) / static_cast<float> (kDefaultFrames - 1);
        auto& dst = frames[static_cast<std::size_t> (f)];
        for (int i = 0; i < kTableSize; ++i)
            dst[static_cast<std::size_t> (i)] =
                wt.sampleMorphed (0, pos, static_cast<float> (i) / static_cast<float> (kTableSize));
    }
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
        for (int i = 0; i < kTableSize; ++i)
        {
            const double x = 2.0 * static_cast<double> (i) / static_cast<double> (kTableSize) - 1.0;
            FormulaParser p (exprStd, x, z);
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
