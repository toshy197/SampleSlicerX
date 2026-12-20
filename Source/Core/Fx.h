#pragma once

#include "Player.h"
#include "Types.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

namespace cs
{
constexpr int kFxTypes = 9;          // including None
constexpr int kMixParam = 7;         // every effect keeps dry / wet in the last knob
constexpr int kMaxShapePoints = 32;

enum class FxUnit { none, percent, bipolar, hz, ms, seconds, db, semis, division, ratio, toggle, bits,
                    msExpo,     // milliseconds, exponential between lo and hi
                    impulse,    // one of Convolve's impulse responses
                    rate,       // Hz, exponential between lo and hi, one decimal under 10 Hz
                    style };    // Dynamics' Style: Smooth, Punch, Natural

struct FxParamInfo
{
    const char* name = nullptr;      // nullptr: knob unused
    float def = 0.5f;
    FxUnit unit = FxUnit::percent;
    float lo = 0.0f, hi = 1.0f;      // displayed range; hz is exponential between them
};

struct FxModeInfo
{
    const char* name = "";
    std::array<FxParamInfo, kFxParams> params;
};

const char* fxName (FxType);
int fxModeCount (FxType);
const FxModeInfo& fxInfo (FxType, int mode);
juce::String fxValueText (FxType, int mode, int param, float value);

// Knob indices by name (1.8). Old indices keep their meaning; names ending in _ are no longer used.
namespace delayp { enum { time, feedback, highCut, lowCut, flutter, duck, sync, mix, noise, drop }; }
namespace reverbp { enum { decay, preDelay, damping, lowCut, width_, highCut, duck, mix, size, impulse }; }
namespace distp { enum { drive, tone, bias_, output, mix = 7, jitter = 8 }; }
namespace crushp { enum { bits, rate, tone, output }; }   // the Bitcrush mode; Mix and Jitter as distp
namespace shaperp { enum { rate, depth, smooth_, phase_, retrig = 6, mix = 7 }; }   // Mix stays at 100 %, hidden
namespace dynp { enum { style, compress, up, down, makeup, clip, autoGain, mix, limit }; }   // 1.9; Up and Down: OTT only
namespace ottp { enum { depth, time }; }   // OTT's first two knobs; the rest as dynp
namespace filterp { enum { cutoff, res, morph, env, decay, rate, lfo, mix, sync }; }  // 1.9: Mix stays at 100 %, hidden
namespace glitchp { enum { stutter, drop, reverse, octave, rate, mix = 7, sync = 8 }; }   // 1.10: one mode, Sync a button
namespace grainp { enum { rate, rateRnd, size, sizeRnd, pitch, octave, feedback, mix, sync, duck, time }; }   // 1.10

// The transfer curve of a Distortion mode at a Drive knob value, x in -1..1 (before the DC filter).
// Bitcrush (mode 5): the staircase of the Bits knob value.
float distortionCurve (int mode, float drive, float x) noexcept;

// The Filter's response in dB at `hz` (floored at -60), for a Morph and Res knob value and a cutoff in Hz:
// the state-variable filter the DSP runs, low-pass to band-pass to high-pass. Played by the DSP, drawn by the editor.
float filterResponseDb (float morphKnob, float resKnob, float cutoffHz, float hz) noexcept;

// The compressor's gain reduction in dB (>= 0) for a Compress knob value, a Style (0 Smooth, 1 Punch, 2 Natural)
// and a detector level in dBFS: threshold -36 c dB, ratio 1 + 7 c, the style's soft knee. Played by the DSP.
float compressorReductionDb (float compressKnob, int style, float inputDb) noexcept;
int dynamicsStyle (float knob) noexcept;

// The salt of a slot's random choices: its place in the rack. The editor draws Glitch's and Grains' schedules
// with it, so the graph shows what the audio plays.
int fxSeed (int chain, int slot) noexcept;

// Glitch's schedule: the song timeline cut into events of glitchPeriod samples (a note value with Sync on,
// 1-16 a second off; a note over 2 s is halved until it fits); event `index` stutters (1), drops (2), reverses (3), shifts an octave (4) or passes (0).
double glitchPeriod (const FxSlot&, double sampleRate, double bpm) noexcept;
int glitchAction (const FxSlot&, int64_t index, int64_t seed) noexcept;

// Grains' schedule: one grain in each grainInterval-long slot of the song timeline, placed in its slot by
// Rate's Rnd. `start` is the song position it starts at, `length` in samples, `semis` its pitch.
struct GrainEvent { int64_t start = 0; int length = 64; float semis = 0.f; };
double grainInterval (const FxSlot&, double sampleRate, double bpm) noexcept;
GrainEvent grainAt (const FxSlot&, int64_t gridSlot, int64_t seed, double interval, double sampleRate) noexcept;

// Convolve's impulse responses (synthesised; the names are ours). The knob stores index / 5.
const char* impulseName (int index);
int impulseIndex (float value) noexcept;
float impulseValue (int index) noexcept;

// A knob as the slot shows it now: some knobs change with another (Delay's Time follows Sync).
const FxParamInfo& fxParam (const FxSlot&, int index);
juce::String fxValueText (const FxSlot&, int param, float value);

// 1.13, typing into a box: the first number in the text ("130", "142,4", "-3 dB", "2.5k"); false if none.
bool readNumber (const juce::String& text, double& out);
// A typed value in the knob's unit ("250 ms", "2.5k" Hz, "40 %") to its 0..1 knob value, clamped;
// -1 if the text holds no number or the knob is not a number (division, toggle, impulse, style).
float fxValueFromText (const FxParamInfo&, const juce::String& text);

// A slot with the default knobs. On a send bus delay and reverb start fully wet.
FxSlot defaultSlot (FxType, int mode = 0, bool onSendBus = false);

// Shaper curve of a preset mode (the last mode is "Custom" and uses FxSlot::points).
const std::vector<ShapePoint>& shaperPreset (int mode);

// The shaper's curve at x in 0..1: between points a and b, a.y + (b.y - a.y) * bend (t, a.curve),
// bend (t, c) = t^(1 + 3c) for c >= 0, 1 - (1 - t)^(1 - 3c) below. Played by the DSP, drawn by the editor.
float shapeAt (const std::vector<ShapePoint>&, float x) noexcept;

// What an effect's display needs from the audio thread, written once per block.
struct FxDisplay
{
    std::atomic<float> phase { -1.f };   // the shaper's place in its shape, 0..1; -1: not playing
    std::atomic<float> cutoff { -1.f };  // the filter's cutoff now, Hz; -1: not playing
    std::atomic<float> reduction { 0.f };                // the compressor's largest gain reduction in the block, dB
    std::array<std::atomic<float>, 3> bands {};          // OTT's low, mid and high gain change, dB
    std::atomic<double> position { -1.0 };               // song position of the block start, samples; -1: not playing
    std::atomic<float> bpm { 120.f };                    // the block's tempo
    std::atomic<float> sampleRate { 44100.f };
};

struct FxContext
{
    double bpm = 120.0;
    int64_t position = 0;            // sample index of the block start on the song timeline
    const HitList* hits = nullptr;   // slice starts in this block
};

class ImpulseResponses;

// One effect slot. All memory is allocated by prepare(); process() neither allocates nor locks.
class FxProcessor
{
public:
    FxProcessor();
    ~FxProcessor();

    // `seed` salts the slot's random choices (Glitch, Grains, delay hiss); the rack passes the slot's place.
    void prepare (double sampleRate, const ImpulseResponses&, int seed = 0);
    void reset();
    // Leaves the buffer untouched when the slot is empty or off.
    void process (const FxSlot&, float* left, float* right, int numSamples, const FxContext&);
    // Not processing (the chain sleeps): the display shows nothing playing.
    void rest() noexcept;

    const FxDisplay& display() const noexcept    { return shown; }

private:
    struct State;
    std::unique_ptr<State> state;
    FxDisplay shown;
};

// Synthesised impulse responses for the convolution modes, shared by all slots.
class ImpulseResponses
{
public:
    static constexpr int kCount = 6, kBlock = 256, kBins = kBlock + 1;

    // Above 48 kHz the impulses are made, and convolved, at half or a quarter of `sampleRate` (1.11.2),
    // so the cost and the memory stay those of 44.1 or 48 kHz and the sound stays the same.
    void prepare (double sampleRate);

    int factor() const noexcept                  { return decimation; }   // 1, 2, 4 ...
    double rate() const noexcept                 { return innerRate; }    // the rate convolved at

    int partitions (int ir) const noexcept       { return counts[(size_t) ir]; }
    int maxPartitions() const noexcept           { return maxCount; }
    // interleaved re / im, kBins complex values
    const float* spectrum (int ir, int channel, int partition) const noexcept
    {
        return data[(size_t) ir][(size_t) channel].data() + (size_t) partition * kBins * 2;
    }

private:
    std::array<std::array<std::vector<float>, 2>, kCount> data;
    std::array<int, kCount> counts {};
    int maxCount = 0, decimation = 1;
    double innerRate = 44100.0;
};

// Three chains of four slots: send 1, send 2, master.
class FxRack
{
public:
    void prepare (double sampleRate);
    void reset();

    // Runs one chain in place. Returns false if it holds no active effect. A chain that has gone
    // quiet is skipped until sound arrives again.
    bool process (int chain, const FxChain&, float* left, float* right, int numSamples, const FxContext&);

    const FxDisplay& display (int chain, int slot) const noexcept
    {
        return slots[(size_t) juce::jlimit (0, kChains - 1, chain)][(size_t) juce::jlimit (0, kFxSlots - 1, slot)].display();
    }

private:
    ImpulseResponses irs;
    std::array<std::array<FxProcessor, kFxSlots>, kChains> slots;
    std::array<int64_t, kChains> quiet {};   // samples of silence going in and coming out
    int64_t sleepAfter = 0;
};
}
