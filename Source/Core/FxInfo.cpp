// Names, knobs and defaults of every effect, so the UI can be built generically.
#include "Fx.h"
#include <cmath>

namespace cs
{
namespace
{
using U = FxUnit;
const FxParamInfo off {};

std::vector<FxModeInfo> delayModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Time", 0.64f, U::division },
        { "Feedback", 0.45f, U::percent, 0.f, 95.f },
        { "High Cut", 0.8f, U::hz, 200.f, 20000.f },
        { "Low Cut", 0.15f, U::hz, 20.f, 4000.f },
        { "Flutter", 0.1f, U::percent },
        { "Duck", 0.0f, U::percent },
        { "Sync", 1.0f, U::toggle },
        { "Mix", 0.3f, U::percent } }};
    auto tape = p;
    tape[delayp::noise] = { "Noise", 0.3f, U::percent };   // 0.3: the hiss every tape delay had before 1.8
    tape[delayp::drop] = { "Drop", 0.0f, U::percent };
    return { { "Digital", p }, { "Tape", tape }, { "Ping Pong", p }, { "Ambient", p } };
}

std::vector<FxModeInfo> reverbModes()
{
    // A knob without a name is not shown in that mode; its default still applies when the mode changes.
    const std::array<FxParamInfo, kFxParams> p {{
        { "Decay", 0.6f, U::percent },
        { nullptr, 0.1f, U::ms, 0.f, 200.f },          // Pre-delay: Convolve only
        { "Damping", 0.4f, U::percent },
        { "Low Cut", 0.2f, U::hz, 20.f, 1000.f },
        { nullptr, 1.0f },                             // Width (1.0-1.7), gone
        { "High Cut", 1.0f, U::hz, 1000.f, 20000.f },
        { "Duck", 0.0f, U::percent },
        { "Mix", 0.3f, U::percent },
        { "Size", 0.5f, U::percent },
        { nullptr, 0.0f, U::impulse } }};
    auto conv = p;
    conv[reverbp::decay].name = conv[reverbp::damping].name = conv[reverbp::size].name = nullptr;
    conv[reverbp::preDelay].name = "Pre-delay";
    conv[reverbp::impulse].name = "Impulse";
    return { { "Hall", p }, { "Plate", p }, { "Shimmer", p }, { "Convolve", conv } };
}

std::vector<FxModeInfo> dynamicsModes()   // 1.9: the OTT button switches the two
{
    const std::array<FxParamInfo, kFxParams> comp {{
        { "Style", 0.0f, U::style },
        { "Compress", 0.4f, U::percent },
        { nullptr, 1.0f, U::percent },                 // Up: OTT only
        { nullptr, 1.0f, U::percent },                 // Down: OTT only
        { "Makeup", 0.5f, U::db, -18.f, 18.f },
        { "Clip", 0.0f, U::toggle },
        { "Auto", 1.0f, U::toggle },
        { "Amount", 1.0f, U::percent },
        { "Limit", 0.0f, U::percent } }};
    auto ott = comp;
    ott[ottp::depth] = { "Depth", 0.5f, U::percent };
    ott[ottp::time] = { "Time", 0.35f, U::percent };
    ott[dynp::up].name = "Up";
    ott[dynp::down].name = "Down";
    ott[dynp::autoGain].def = 0.f;                     // OTT is loud already
    return { { "Compressor", comp }, { "OTT", ott } };
}

std::vector<FxModeInfo> distortionModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Drive", 0.4f, U::percent },
        { "Tone", 1.0f, U::hz, 500.f, 20000.f },
        { nullptr, 0.5f, U::bipolar },                 // Bias (1.0-1.7), gone
        { "Output", 0.5f, U::db, -18.f, 18.f },
        off, off, off,
        { "Mix", 1.0f, U::percent } }};
    const std::array<FxParamInfo, kFxParams> crush {{
        { "Bits", 0.4f, U::bits, 16.f, 1.f },
        { "Rate", 0.3f, U::percent },
        { "Tone", 1.0f, U::hz, 500.f, 20000.f },
        { "Output", 0.5f, U::db, -18.f, 18.f },
        off, off, off,
        { "Mix", 1.0f, U::percent },
        { "Jitter", 0.0f, U::percent } }};
    return { { "Soft Clip", p }, { "Hard Clip", p }, { "Fuzz", p }, { "Fold", p }, { "Crunch", p }, { "Bit Crush", crush } };
}

std::vector<FxModeInfo> filterModes()   // the mode is the LFO shape
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Cutoff", 0.7f, U::hz, 30.f, 20000.f },
        { "Res", 0.2f, U::percent },
        { "Morph", 0.0f, U::percent },
        { "Env", 0.5f, U::bipolar },
        { "Decay", 0.3f, U::ms, 20.f, 800.f },
        { "Rate", 0.73f, U::division },
        { "LFO", 0.0f, U::percent },
        { nullptr, 1.0f, U::percent },                 // Mix: kept at 100 %, the original has none
        { "LFO sync", 1.0f, U::toggle } }};
    return { { "Sine LFO", p }, { "Triangle LFO", p }, { "Saw LFO", p }, { "Square LFO", p } };
}

std::vector<FxModeInfo> glitchModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Stutter", 0.3f, U::percent },
        { "Drop", 0.1f, U::percent },
        { "Reverse", 0.15f, U::percent },
        { "Octave", 0.1f, U::percent },
        { "Rate", 0.45f, U::division },                // Sync off: events a second, see fxParam
        off, off,
        { "Mix", 1.0f, U::percent },
        { "Sync", 1.0f, U::toggle } }};
    return { { "Glitch", p } };                        // 1.10: Free and Sync became the Sync button
}

std::vector<FxModeInfo> grainModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Rate", 0.2f, U::division },                 // Sync off: grains a second, see fxParam
        { "Rnd", 0.2f, U::percent },                   // where in its slot a grain starts
        { "Size", 0.35f, U::ms, 10.f, 400.f },
        { "Rnd", 0.2f, U::percent },                   // how much the size varies
        { "Pitch", 0.5f, U::semis, -12.f, 12.f },
        { "Oct", 0.2f, U::percent },                   // the chance of an octave up or down
        { "Feedback", 0.2f, U::percent, 0.f, 90.f },
        { "Mix", 0.5f, U::percent },
        { "Sync", 1.0f, U::toggle },
        { "Duck", 0.0f, U::percent },
        { "Time", 0.588f, U::msExpo, 10.f, 1000.f } }};   // 0.588: 150 ms, the reach before 1.10
    return { { "Grains", p } };                        // 1.10: Free and Sync became the Sync button
}

std::vector<FxModeInfo> shaperModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Rate", 0.73f, U::division },
        { "Depth", 1.0f, U::percent },
        { nullptr, 0.2f, U::ms, 0.f, 40.f },           // Smooth (1.0-1.7): a fixed 2 ms now
        { nullptr, 0.0f, U::percent },                 // Phase (1.0-1.7), gone
        off, off,
        { "Retrig", 0.0f, U::toggle },
        { nullptr, 1.0f, U::percent } }};              // Mix: kept at 100 %, Depth does the work
    return { { "Pump", p }, { "Gate", p }, { "Ramp Up", p }, { "Ramp Down", p },
             { "Triangle", p }, { "Trance", p }, { "Custom", p } };
}

const std::vector<FxModeInfo>& modesOf (FxType type)
{
    static const std::array<std::vector<FxModeInfo>, kFxTypes> all {
        std::vector<FxModeInfo> { FxModeInfo {} }, delayModes(), reverbModes(), dynamicsModes(), distortionModes(),
        filterModes(), glitchModes(), grainModes(), shaperModes() };
    return all[(size_t) juce::jlimit (0, kFxTypes - 1, (int) type)];
}

const std::vector<std::vector<ShapePoint>>& shapes()
{
    static const std::vector<std::vector<ShapePoint>> all = []
    {
        std::vector<std::vector<ShapePoint>> s {
            { { 0.f, 0.f }, { 0.08f, 0.05f }, { 0.35f, 0.7f }, { 0.65f, 1.f }, { 1.f, 1.f } },               // Pump
            { { 0.f, 1.f }, { 0.5f, 1.f }, { 0.5f, 0.f }, { 1.f, 0.f } },                                    // Gate
            { { 0.f, 0.f }, { 1.f, 1.f } },                                                                  // Ramp Up
            { { 0.f, 1.f }, { 1.f, 0.f } },                                                                  // Ramp Down
            { { 0.f, 0.f }, { 0.5f, 1.f }, { 1.f, 0.f } },                                                   // Triangle
            { { 0.f, 1.f }, { 0.2f, 1.f }, { 0.2f, 0.f }, { 0.25f, 0.f }, { 0.25f, 1.f }, { 0.45f, 1.f },
              { 0.45f, 0.f }, { 0.5f, 0.f }, { 0.5f, 1.f }, { 0.6f, 1.f }, { 0.6f, 0.f }, { 0.75f, 0.f },
              { 0.75f, 1.f }, { 0.95f, 1.f }, { 0.95f, 0.f }, { 1.f, 0.f } },                                // Trance
            { { 0.f, 1.f }, { 1.f, 1.f } },                                                                  // Custom start
        };
        return s;
    }();
    return all;
}

constexpr const char* divisionNames[] { "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
                                        "1/4", "1/4D", "1/2", "1 Bar" };
}

const char* fxName (FxType t)
{
    static const char* names[kFxTypes] { "Empty", "Delay", "Reverb", "Dynamics", "Distortion", "Filter",
                                         "Glitch", "Grains", "Shaper" };
    return names[juce::jlimit (0, kFxTypes - 1, (int) t)];
}

int fxModeCount (FxType t) { return (int) modesOf (t).size(); }

const FxModeInfo& fxInfo (FxType t, int mode)
{
    const auto& m = modesOf (t);
    return m[(size_t) juce::jlimit (0, (int) m.size() - 1, mode)];
}

static juce::String valueText (const FxParamInfo& i, float v)
{
    if (i.name == nullptr) return {};
    v = juce::jlimit (0.f, 1.f, v);
    const float lin = i.lo + (i.hi - i.lo) * v;
    switch (i.unit)
    {
        case FxUnit::percent:  return juce::String (juce::roundToInt (i.hi > 1.f ? lin : v * 100.f)) + " %";
        case FxUnit::bipolar:  return juce::String (juce::roundToInt (v * 200.f - 100.f)) + " %";
        case FxUnit::hz:
        {
            const float f = i.lo * std::pow (i.hi / i.lo, v);
            return f >= 1000.f ? juce::String (f / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz";
        }
        case FxUnit::ms:       return juce::String (lin, lin < 10.f ? 1 : 0) + " ms";
        case FxUnit::seconds:  return juce::String (lin, 2) + " s";
        case FxUnit::db:       return juce::String (lin, 1) + " dB";
        case FxUnit::semis:    return juce::String (juce::roundToInt (lin)) + " st";
        case FxUnit::division: return divisionNames[juce::roundToInt (v * 11.f)];
        case FxUnit::ratio:    return juce::String (lin, 1) + ":1";
        case FxUnit::toggle:   return v >= 0.5f ? "On" : "Off";
        case FxUnit::bits:     return juce::String (lin, 1) + " bit";
        case FxUnit::impulse:  return impulseName (impulseIndex (v));
        case FxUnit::msExpo:
        {
            const float ms = i.lo * std::pow (i.hi / i.lo, v);
            // juce::String (x, 0) prints every decimal: round to whole ms from 10 ms up
            return ms < 9.95f ? juce::String (ms, 1) + " ms" : juce::String (juce::roundToInt (ms)) + " ms";
        }
        case FxUnit::rate:
        {
            const float hz = i.lo * std::pow (i.hi / i.lo, v);
            return hz < 9.95f ? juce::String (hz, 1) + " Hz" : juce::String (juce::roundToInt (hz)) + " Hz";
        }
        case FxUnit::style:    return dynamicsStyle (v) == 0 ? "Smooth" : dynamicsStyle (v) == 1 ? "Punch" : "Natural";
        case FxUnit::none:     break;
    }
    return juce::String (v, 2);
}

juce::String fxValueText (FxType t, int mode, int param, float v)
{
    return valueText (fxInfo (t, mode).params[(size_t) juce::jlimit (0, kFxParams - 1, param)], v);
}

const char* impulseName (int index)
{
    static const char* names[] { "Room", "Chamber", "Spring", "Gated", "Reverse", "Cathedral" };
    return names[juce::jlimit (0, 5, index)];
}

int impulseIndex (float value) noexcept { return juce::jlimit (0, 5, juce::roundToInt (value * 5.f)); }
float impulseValue (int index) noexcept { return (float) juce::jlimit (0, 5, index) / 5.f; }

const FxParamInfo& fxParam (const FxSlot& s, int index)
{
    static const FxParamInfo freeTime { "Time", 0.64f, U::msExpo, 10.f, 2000.f };
    static const FxParamInfo freeRate { "Rate", 0.73f, U::rate, 0.1f, 20.f };
    if (s.type == FxType::Delay && index == delayp::time && s.p[delayp::sync] < 0.5f) return freeTime;
    if (s.type == FxType::Filter && index == filterp::rate && s.p[filterp::sync] < 0.5f) return freeRate;
    static const FxParamInfo glitchRate { "Rate", 0.45f, U::hz, 1.f, 16.f };
    if (s.type == FxType::Glitch && index == glitchp::rate && s.p[glitchp::sync] < 0.5f) return glitchRate;
    static const FxParamInfo grainRate { "Rate", 0.2f, U::hz, 60.f, 2.f };
    if (s.type == FxType::Grains && index == grainp::rate && s.p[grainp::sync] < 0.5f) return grainRate;
    return fxInfo (s.type, s.mode).params[(size_t) juce::jlimit (0, kFxParams - 1, index)];
}

juce::String fxValueText (const FxSlot& s, int param, float v)
{
    return valueText (fxParam (s, param), v);
}

bool readNumber (const juce::String& text, double& out)
{
    const auto t = text.trim().replaceCharacter (',', '.');
    const int at = t.indexOfAnyOf ("0123456789");
    if (at < 0) return false;
    int from = at;
    if (from > 0 && t[from - 1] == '.') --from;                      // ".5"
    if (from > 0 && (t[from - 1] == '-' || t[from - 1] == '+')) --from;
    out = t.substring (from).getDoubleValue();
    return std::isfinite (out);
}

float fxValueFromText (const FxParamInfo& i, const juce::String& text)
{
    double x = 0.0;
    if (i.name == nullptr || ! readNumber (text, x)) return -1.f;
    auto linear = [&] (double v) { return i.hi != i.lo ? (v - i.lo) / (i.hi - i.lo) : 0.0; };
    auto expo = [&] (double v) { return v <= 0.0 ? (i.hi > i.lo ? 0.0 : 1.0) : std::log (v / i.lo) / std::log ((double) i.hi / i.lo); };
    double v = -1.0;
    switch (i.unit)
    {
        case FxUnit::percent:  v = i.hi > 1.f ? linear (x) : x / 100.0; break;
        case FxUnit::bipolar:  v = (x + 100.0) / 200.0; break;
        case FxUnit::hz:       v = expo (text.containsIgnoreCase ("k") ? x * 1000.0 : x); break;
        case FxUnit::msExpo:
        case FxUnit::rate:     v = expo (x); break;
        case FxUnit::ms:
        case FxUnit::seconds:
        case FxUnit::db:
        case FxUnit::semis:
        case FxUnit::ratio:
        case FxUnit::bits:     v = linear (x); break;
        case FxUnit::division:
        case FxUnit::toggle:
        case FxUnit::impulse:
        case FxUnit::style:
        case FxUnit::none:     return -1.f;
    }
    return (float) juce::jlimit (0.0, 1.0, v);
}

FxSlot defaultSlot (FxType type, int mode, bool onSendBus)
{
    FxSlot s;
    s.type = type;
    s.mode = juce::jlimit (0, fxModeCount (type) - 1, mode);
    const auto& info = fxInfo (type, s.mode);
    for (int i = 0; i < kFxParams; ++i)
        s.p[(size_t) i] = info.params[(size_t) i].def;
    if (onSendBus && (type == FxType::Delay || type == FxType::Reverb))
        s.p[kMixParam] = 1.f;
    if (type == FxType::Shaper)
        s.points = { { 0.f, 1.f }, { 1.f, 1.f } };
    return s;
}

const std::vector<ShapePoint>& shaperPreset (int mode)
{
    return shapes()[(size_t) juce::jlimit (0, (int) shapes().size() - 1, mode)];
}
}
