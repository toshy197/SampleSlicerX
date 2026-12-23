#include "Fx.h"
#include "Hash.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace cs
{
namespace
{
constexpr double kBufferSeconds = 4.0;
constexpr float kTwoPiF = 6.2831853f;
constexpr double kTwoPi = 6.283185307179586;
constexpr double kDivisionBeats[] { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75,
                                    1.0, 1.5, 2.0, 4.0 };

double divisionBeats (float v) noexcept { return kDivisionBeats[juce::jlimit (0, 11, juce::roundToInt (v * 11.f))]; }
// A synced length that does not fit the buffer is halved until it does, so it stays on the beat.
double fitNote (double samples, double most) noexcept
{
    while (samples > most) samples *= 0.5;
    return samples;
}
float lin (float v, float lo, float hi) noexcept { return lo + (hi - lo) * v; }
float expo (float v, float lo, float hi) noexcept { return lo * std::pow (hi / lo, v); }
float dbGain (float db) noexcept { return std::pow (10.f, db / 20.f); }

bool isSilent (const float* l, const float* r, int n) noexcept
{
    constexpr float kSilence = 1.0e-6f;   // -120 dB
    for (int i = 0; i < n; ++i)
        if (std::abs (l[i]) > kSilence || std::abs (r[i]) > kSilence) return false;
    return true;
}

// one-pole coefficient for a time constant in seconds
float smoothCoef (double seconds, double sr) noexcept
{
    return seconds <= 0.0 ? 1.f : (float) (1.0 - std::exp (-1.0 / (seconds * sr)));
}

float lowpassCoef (float hz, double sr) noexcept
{
    return 1.f - std::exp (-kTwoPiF * juce::jmin (hz, (float) (sr * 0.45)) / (float) sr);
}

// Stereo ring buffer addressed by an ever-increasing write position. clear() only forgets: samples
// older than the last clear() read as silence, so a switch of effect costs nothing on the audio
// thread however long the ring is (1.11.2; it zeroed several MB before).
struct Ring
{
    std::vector<float> data[2];
    int size = 0, write = 0, filled = 0;   // filled: samples pushed since the last clear, at most size

    void prepare (int samples)
    {
        size = samples;
        for (auto& d : data) d.assign ((size_t) samples, 0.f);
        write = filled = 0;
    }
    void clear() noexcept { write = filled = 0; }
    void push (float l, float r) noexcept
    {
        data[0][(size_t) write] = l;
        data[1][(size_t) write] = r;
        if (++write >= size) write = 0;
        if (filled < size) ++filled;
    }
    // `delay` samples behind the write position, linearly interpolated
    float read (int channel, double delay) const noexcept
    {
        const double d = juce::jlimit (1.0, (double) size - 2.0, delay);
        double p = (double) write - d;
        if (p < 0.0) p += size;
        if (p >= size) p = 0.0;   // a hair under 0 plus size rounds to size
        const int i = (int) p;
        const float f = (float) (p - i);
        const int age = write - i <= 0 ? write - i + size : write - i;   // samples ago tap i was pushed
        const auto& v = data[channel];
        const float a = age <= filled ? v[(size_t) i] : 0.f;
        // at age 1, f is 0 and the next sample is not written yet: it may hold an old NaN
        const float b = age > 1 && age - 1 <= filled ? v[(size_t) (i + 1 >= size ? 0 : i + 1)] : 0.f;
        return a * (1.f - f) + b * f;
    }
};

// An 8th-order Butterworth low-pass in four biquads, stereo: the Convolve reverb's filters around its
// change of rate (1.11.2).
struct Lowpass8
{
    float b0[4] {}, b1[4] {}, b2[4] {}, a1[4] {}, a2[4] {};
    float z1[2][4] {}, z2[2][4] {};

    void design (double cutoff, double sr)
    {
        static constexpr double kQ[4] { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };
        const double w = kTwoPi * cutoff / sr, cw = std::cos (w), sw = std::sin (w);
        for (int k = 0; k < 4; ++k)
        {
            const double alpha = sw / (2.0 * kQ[k]), a0 = 1.0 + alpha;
            b0[k] = b2[k] = (float) ((1.0 - cw) * 0.5 / a0);
            b1[k] = (float) ((1.0 - cw) / a0);
            a1[k] = (float) (-2.0 * cw / a0);
            a2[k] = (float) ((1.0 - alpha) / a0);
        }
        clear();
    }
    void clear() noexcept
    {
        std::fill (&z1[0][0], &z1[0][0] + 8, 0.f);
        std::fill (&z2[0][0], &z2[0][0] + 8, 0.f);
    }
    float process (int ch, float x) noexcept
    {
        for (int k = 0; k < 4; ++k)   // transposed direct form II
        {
            const float y = b0[k] * x + z1[ch][k];
            z1[ch][k] = b1[k] * x - a1[k] * y + z2[ch][k];
            z2[ch][k] = b2[k] * x - a2[k] * y;
            x = y;
        }
        return x;
    }
};

// Delay-line pitch shifter: two crossfading read taps.
struct Shifter
{
    Ring ring;
    double phase = 0.0;
    int window = 2048;

    void prepare (double sr)
    {
        window = (int) (0.06 * sr);
        ring.prepare (window * 2);
        phase = 0.0;
    }
    void clear() { ring.clear(); phase = 0.0; }

    void process (float& l, float& r, double ratio) noexcept
    {
        ring.push (l, r);
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        double p2 = phase + 0.5;
        p2 -= std::floor (p2);
        const float w1 = 1.f - std::abs (2.f * (float) phase - 1.f), w2 = 1.f - w1;
        l = ring.read (0, 2.0 + phase * window) * w1 + ring.read (0, 2.0 + p2 * window) * w2;
        r = ring.read (1, 2.0 + phase * window) * w1 + ring.read (1, 2.0 + p2 * window) * w2;
    }
};

struct Svf
{
    float ic1[2] {}, ic2[2] {};
    void clear() { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.f; }
};

// Feed-forward dynamics detector for one band.
struct Detector
{
    float env = 0.f;
    float run (float level, float attack, float release) noexcept
    {
        env += (level > env ? attack : release) * (level - env);
        return env;
    }
};

// The Hall, Plate and Shimmer reverb (1.8): all-pass input diffusion, then 8 delay lines with a
// Householder feedback matrix and a one-pole damping filter in each. Size scales the lines'
// lengths; the feedback is set from the decay time for every length, so Size alone does not set
// the decay. All memory is allocated in prepare().
struct Fdn
{
    static constexpr int kLines = 8, kDiffusers = 4;
    static constexpr double kPrimes[kLines] { 1031, 1327, 1523, 1801, 2053, 2381, 2713, 3089 };   // at 44.1 kHz
    static constexpr double kAllpass[kDiffusers] { 142, 107, 379, 277 };

    std::vector<float> line[kLines];
    std::vector<float> ap[2][kDiffusers];
    int pos[kLines] {}, apPos[2][kDiffusers] {};
    float len[kLines] {}, target[kLines] {}, gain[kLines] {}, damp[kLines] {};
    float glide = 0.f;
    double sr = 44100.0;
    bool started = false;

    void prepare (double rate)
    {
        sr = rate;
        const double scale = sr / 44100.0;
        for (int k = 0; k < kLines; ++k)
            line[k].assign ((size_t) (kPrimes[k] * scale) + 4, 0.f);
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kDiffusers; ++k)
                ap[c][k].assign ((size_t) juce::jmax (1.0, kAllpass[k] * scale * (1.0 + 0.04 * c)), 0.f);
        glide = (float) (1.0 - std::exp (-1.0 / (0.1 * sr)));
        clear();
    }

    void clear()
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.f);
        for (auto& ch : ap)
            for (auto& a : ch) std::fill (a.begin(), a.end(), 0.f);
        for (int k = 0; k < kLines; ++k) pos[k] = 0, damp[k] = 0.f;
        for (auto& ch : apPos)
            for (auto& p : ch) p = 0;
        started = false;
    }

    // Once a block. lengthScale: of the base lengths (at most 1); rt60 in seconds.
    void setBlock (float lengthScale, float rt60) noexcept
    {
        for (int k = 0; k < kLines; ++k)
        {
            target[k] = (float) (kPrimes[k] * sr / 44100.0) * juce::jlimit (0.05f, 1.f, lengthScale);
            gain[k] = std::pow (10.f, -3.f * target[k] / (rt60 * (float) sr));
            if (! started) len[k] = target[k];
        }
        started = true;
    }

    void process (float& l, float& r, float dampCo, int diffusers, float diffusion) noexcept
    {
        float in[2] { l, r };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < diffusers; ++k)
            {
                auto& a = ap[c][k];
                int& p = apPos[c][k];
                const float d = a[(size_t) p];
                const float w = in[c] + diffusion * d;
                in[c] = d - diffusion * w;
                a[(size_t) p] = w;
                if (++p >= (int) a.size()) p = 0;
            }

        float o[kLines], sum = 0.f;
        for (int k = 0; k < kLines; ++k)
        {
            len[k] += glide * (target[k] - len[k]);
            const int size = (int) line[k].size();
            float at = (float) pos[k] - len[k];
            if (at < 0.f) at += (float) size;
            const int i = (int) at;
            const float f = at - (float) i;
            const float v = line[k][(size_t) i] * (1.f - f) + line[k][(size_t) (i + 1 >= size ? 0 : i + 1)] * f;
            damp[k] += dampCo * (v - damp[k]);
            o[k] = damp[k] * gain[k];
            sum += o[k];
        }
        const float h = sum * (2.f / (float) kLines);
        for (int k = 0; k < kLines; ++k)
        {
            line[k][(size_t) pos[k]] = o[k] - h + in[k & 1] * 0.5f;
            if (++pos[k] >= (int) line[k].size()) pos[k] = 0;
        }
        l = (o[0] + o[2] + o[4] + o[6]) * 0.49f;   // about the wet level of 1.0-1.7
        r = (o[1] + o[3] + o[5] + o[7]) * 0.49f;
    }
};
}

//==============================================================================
// Mid-rise steps, so 1 bit gives two levels; digital silence (and the last of a tail) stays silent.
static float crushLevel (float x, float steps) noexcept
{
    return std::abs (x) < 1.0e-5f ? 0.f : (std::floor (x * steps) + 0.5f) / steps;
}

static float crushSteps (float bitsKnob) noexcept { return std::pow (2.f, lin (bitsKnob, 16.f, 1.f) - 1.f); }

float shapeAt (const std::vector<ShapePoint>& pts, float x) noexcept
{
    if (pts.empty()) return 1.f;
    if (x <= pts.front().x) return pts.front().y;
    for (size_t i = 1; i < pts.size(); ++i)
        if (x < pts[i].x)
        {
            const auto& a = pts[i - 1];
            const auto& b = pts[i];
            const float t = juce::jlimit (0.f, 1.f, (x - a.x) / juce::jmax (1.0e-6f, b.x - a.x));
            const float c = juce::jlimit (-1.f, 1.f, a.curve);
            const float bent = c >= 0.f ? std::pow (t, 1.f + 3.f * c) : 1.f - std::pow (1.f - t, 1.f - 3.f * c);
            return a.y + (b.y - a.y) * bent;
        }
    return pts.back().y;
}

// The analog prototype of the filter() SVF at s = j f / fc: LP 1/D, BP s/D, HP s^2/D, D = s^2 + k s + 1,
// mixed as filter() mixes them (Morph 0..1 is LP to BP, 1..2 BP to HP).
float filterResponseDb (float morphKnob, float resKnob, float cutoffHz, float hz) noexcept
{
    using C = std::complex<double>;
    const double w = (double) hz / juce::jmax (1.0, (double) cutoffHz);
    const double k = 2.0 - 1.92 * juce::jlimit (0.f, 1.f, resKnob);
    const C s (0.0, w);
    const C d = s * s + k * s + 1.0;
    const C lp = 1.0 / d, bp = s / d, hp = s * s / d;
    const double m = 2.0 * juce::jlimit (0.f, 1.f, morphKnob);
    const C y = m <= 1.0 ? lp + (bp - lp) * m : bp + (hp - bp) * (m - 1.0);
    return (float) juce::jmax (-60.0, 20.0 * std::log10 (std::abs (y) + 1.0e-12));
}

int dynamicsStyle (float knob) noexcept { return juce::jlimit (0, 2, juce::roundToInt (knob * 2.f)); }

// A soft-knee curve: the reduction in dB at `over` dB above the threshold.
static float kneeReduction (float over, float slope, float knee) noexcept
{
    if (over >= knee * 0.5f) return over * slope;
    if (over > -knee * 0.5f) return slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.f * knee);
    return 0.f;
}

static constexpr float kStyleKnee[3] { 12.f, 1.f, 6.f };              // Smooth, Punch, Natural (the 1.0-1.8 modes)
static constexpr double kStyleAttack[3] { 2.5, 1.0, 1.5 }, kStyleRelease[3] { 1.8, 0.7, 1.0 };

float compressorReductionDb (float compressKnob, int style, float inputDb) noexcept
{
    const float c = juce::jlimit (0.f, 1.f, compressKnob);
    return kneeReduction (inputDb + 36.f * c, 1.f - 1.f / (1.f + 7.f * c), kStyleKnee[juce::jlimit (0, 2, style)]);
}

float distortionCurve (int mode, float drive, float x) noexcept
{
    if (mode == 5) return crushLevel (x, crushSteps (drive));
    x *= dbGain (drive * 36.f);
    switch (mode)
    {
        case 0:  return std::tanh (x);
        case 1:  return juce::jlimit (-1.f, 1.f, x);
        case 2:  return x >= 0.f ? 1.f - std::exp (-3.f * x) : -(1.f - std::exp (6.f * x)) * 0.7f;
        case 3:  return std::sin (x * 1.5707963f);
        default: return std::tanh (x) * 0.7f + juce::jlimit (-0.3f, 0.3f, x * 2.f) + 0.1f * std::sin (x * 9.f) * juce::jmin (1.f, std::abs (x));
    }
}

//==============================================================================
void ImpulseResponses::prepare (double hostRate)
{
    static constexpr double seconds[kCount] { 0.4, 0.9, 1.2, 0.35, 0.8, 2.5 };
    // 88.2 and 96 kHz convolve at half the rate, 176.4 and 192 kHz at a quarter: 44.1 or 48 kHz
    decimation = 1;
    while (hostRate / (decimation * 2) >= 44100.0 * 0.99) decimation *= 2;
    innerRate = hostRate / decimation;
    const double sr = innerRate;
    juce::dsp::FFT fft (9);   // 2 * kBlock
    std::vector<float> work ((size_t) kBlock * 4, 0.f);
    maxCount = 0;

    for (int ir = 0; ir < kCount; ++ir)
    {
        const int len = (int) (seconds[ir] * sr);
        const int parts = (len + kBlock - 1) / kBlock;
        counts[(size_t) ir] = parts;
        maxCount = juce::jmax (maxCount, parts);

        for (int ch = 0; ch < 2; ++ch)
        {
            juce::Random rng (1000 + ir * 2 + ch);
            std::vector<float> h ((size_t) (parts * kBlock), 0.f);
            float lp = 0.f;
            const float bright = ir == 5 ? 0.25f : ir == 0 ? 0.7f : 0.45f;

            for (int i = 0; i < len; ++i)
            {
                const double t = (double) i / len;
                float v = rng.nextFloat() * 2.f - 1.f;
                float env = (float) std::exp (-6.9 * t);               // -60 dB at the end
                if (ir == 2)                                           // spring: decaying chirps
                {
                    const double cycle = std::fmod ((double) i / sr, 0.037 + 0.002 * ch);
                    v = (float) std::sin (kTwoPi * (900.0 * cycle + 40000.0 * cycle * cycle)) * (float) std::exp (-cycle / 0.012)
                        + 0.25f * v;
                }
                if (ir == 3) env = t < 0.85 ? 0.7f : (float) ((1.0 - t) / 0.15) * 0.7f;   // gated
                if (ir == 4) env = (float) (t * t * (t > 0.97 ? (1.0 - t) / 0.03 : 1.0));  // reverse
                lp += bright * (v - lp);
                h[(size_t) i] = lp * env;
            }

            double energy = 0.0;
            for (float v : h) energy += (double) v * v;
            const float norm = energy > 0.0 ? (float) (0.5 / std::sqrt (energy)) : 0.f;

            auto& out = data[(size_t) ir][(size_t) ch];
            out.assign ((size_t) parts * kBins * 2, 0.f);
            for (int p = 0; p < parts; ++p)
            {
                std::fill (work.begin(), work.end(), 0.f);
                for (int i = 0; i < kBlock; ++i)
                    work[(size_t) i] = h[(size_t) (p * kBlock + i)] * norm;
                fft.performRealOnlyForwardTransform (work.data(), true);
                std::copy_n (work.begin(), kBins * 2, out.begin() + p * kBins * 2);
            }
        }
    }
}

//==============================================================================
int fxSeed (int chain, int slot) noexcept { return chain * kFxSlots + slot; }

double glitchPeriod (const FxSlot& s, double sr, double bpm) noexcept
{
    const bool sync = s.p[glitchp::sync] >= 0.5f;
    // free: 1..16 events a second; sync: a note value
    const double seconds = sync ? divisionBeats (s.p[glitchp::rate]) * 60.0 / juce::jlimit (20.0, 400.0, bpm)
                                : 1.0 / expo (s.p[glitchp::rate], 1.f, 16.f);
    // a reversed event reads back twice its length
    return juce::jmax (64.0, fitNote (seconds * sr, kBufferSeconds * 0.5 * sr));
}

int glitchAction (const FxSlot& s, int64_t index, int64_t seed) noexcept
{
    const float roll = hashUnit (index, seed, 0, 21);
    float edge = s.p[glitchp::stutter];
    return roll < edge ? 1
         : roll < (edge += s.p[glitchp::drop]) ? 2
         : roll < (edge += s.p[glitchp::reverse]) ? 3
         : roll < (edge += s.p[glitchp::octave]) ? 4 : 0;
}
double grainInterval (const FxSlot& s, double sr, double bpm) noexcept
{
    const bool sync = s.p[grainp::sync] >= 0.5f;
    return juce::jmax (32.0, sync ? divisionBeats (s.p[grainp::rate]) * 60.0 / juce::jlimit (20.0, 400.0, bpm) * sr
                                  : sr / expo (1.f - s.p[grainp::rate], 2.f, 60.f));
}

GrainEvent grainAt (const FxSlot& s, int64_t gridSlot, int64_t seed, double interval, double sr) noexcept
{
    GrainEvent e;
    e.start = (int64_t) std::ceil ((double) gridSlot * interval
                                   + interval * 0.8 * s.p[grainp::rateRnd] * hashUnit (gridSlot, seed, 0, 31));
    double pitch = std::round (lin (s.p[grainp::pitch], -12.f, 12.f));
    if (hashUnit (gridSlot, seed, 0, 32) < s.p[grainp::octave]) pitch += hashUnit (gridSlot, seed, 0, 33) < 0.5f ? 12.0 : -12.0;
    e.semis = (float) pitch;
    const double size = lin (s.p[grainp::size], 10.f, 400.f) * 0.001 * sr;
    e.length = juce::jmax (64, (int) (size * (1.0 + s.p[grainp::sizeRnd] * (hashUnit (gridSlot, seed, 0, 34) * 1.6 - 0.8))));
    return e;
}


//==============================================================================
struct FxProcessor::State
{
    double sr = 44100.0;
    const ImpulseResponses* irs = nullptr;
    FxType type = FxType::None;
    int mode = 0;
    int64_t seed = 0;          // the slot's place in the rack: two slots never make the same random choices

    Ring ring;                 // delay line, glitch history, grain source, pre-delay
    Shifter shifter;
    Fdn fdn;
    juce::dsp::FFT fft { 9 };

    // delay
    double delaySamples = -1.0, lfo = 0.0;
    float lp[2] {}, hp[2] {}, duckEnv = 0.f, noiseEnv = 0.f;
    struct Dip { int64_t start = 0, end = 0; float floor = 1.f; };
    static constexpr int kDropLook = 5;                       // a dip lasts at most 4 grid steps past its own
    Dip dips[kDropLook];
    int64_t dropStep = -1;

    // reverb
    float shimmer[2] {};
    std::vector<float> fdl[2];
    float inBlock[2][ImpulseResponses::kBlock * 2] {};
    float outBlock[2][ImpulseResponses::kBlock] {};
    float work[ImpulseResponses::kBlock * 4] {};
    float sum[ImpulseResponses::kBlock * 4] {};
    int convFill = 0, fdlPos = 0;
    int fdlFilled = 0;            // partitions written since the last clear; older ones are silence
    int convFactor = 1, convPhase = 0;   // above 48 kHz: one convolved sample every convFactor samples
    Lowpass8 convDown, convUp;    // around that change of rate

    // dynamics
    Detector band[3], comp;
    juce::dsp::LinkwitzRileyFilter<float> xLow, xHigh;
    float autoIn = 0.f, autoOut = 0.f, autoDb = 0.f;    // Auto: the level before and after, as power
    float limitEnv = 0.f;
    float blockReduction = 0.f, bandDb[3] {};           // for the display

    // distortion
    float tone[2] {}, dcIn[2] {}, dcOut[2] {}, held[2] {};
    double holdPhase = 1.0;
    int64_t holdIndex = -1;

    // filter
    Svf svf;
    float env = 0.f, a1 = 0, a2 = 0, a3 = 0, k = 1.f;
    float filterHz = -1.f;     // the cutoff last set, for the display
    bool coefsValid = false;

    // glitch
    int64_t segment = -1;
    int action = 0;
    double readPos = 0.0, readRate = 1.0;
    float blend = 0.f;

    // grains
    struct Grain { bool on = false; double delay = 0, step = 0; int age = 0, length = 1; float panL = 1, panR = 1; };
    static constexpr int kGrains = 24;
    Grain grains[kGrains];
    int64_t spawnSlot = -1, spawnAt = -1;

    // shaper
    float shaperGain = 1.f;
    int64_t retrigAt = -1;     // song position of the last hit (Retrig); -1: none yet, run on the song grid
    float displayPhase = -1.f;

    void clear()
    {
        ring.clear();
        shifter.clear();
        fdn.clear();
        delaySamples = -1.0;
        lfo = 0.0;
        lp[0] = lp[1] = hp[0] = hp[1] = duckEnv = noiseEnv = 0.f;
        dropStep = -1;
        shimmer[0] = shimmer[1] = 0.f;
        std::fill (&inBlock[0][0], &inBlock[0][0] + sizeof (inBlock) / sizeof (float), 0.f);
        std::fill (&outBlock[0][0], &outBlock[0][0] + sizeof (outBlock) / sizeof (float), 0.f);
        convFill = fdlPos = fdlFilled = convPhase = 0;   // the history is forgotten, not zeroed
        convDown.clear();
        convUp.clear();
        for (auto& b : band) b.env = 0.f;
        comp.env = 0.f;
        autoIn = autoOut = autoDb = limitEnv = blockReduction = 0.f;
        bandDb[0] = bandDb[1] = bandDb[2] = 0.f;
        xLow.reset();
        xHigh.reset();
        for (int c = 0; c < 2; ++c) tone[c] = dcIn[c] = dcOut[c] = held[c] = 0.f;
        holdPhase = 1.0;
        holdIndex = -1;
        svf.clear();
        env = 0.f;
        coefsValid = false;
        filterHz = -1.f;
        segment = -1;
        action = 0;
        blend = 0.f;
        for (auto& g : grains) g.on = false;
        spawnSlot = spawnAt = -1;
        shaperGain = 1.f;
        retrigAt = -1;
        displayPhase = -1.f;
    }

    //==========================================================================
    // Delay and reverb keep the dry signal at unity up to half way, then fade it out.
    static void sendMix (float& out, float dry, float wet, float mix) noexcept
    {
        out = dry * juce::jmin (1.f, 2.f - 2.f * mix) + wet * juce::jmin (1.f, 2.f * mix);
    }

    // Tape Drop: on a 50 ms grid of the song position a dip may start (the amount sets how often);
    // it lasts 30-200 ms and goes 9-18 dB down, with 5 ms ramps. A function of the position only.
    float dropGain (int64_t pos, float amount) noexcept
    {
        const int64_t grid = juce::jmax ((int64_t) 1, (int64_t) (0.05 * sr));
        const int64_t step = pos / grid;
        if (step != dropStep)
        {
            dropStep = step;
            for (int k = 0; k < kDropLook; ++k)
            {
                const int64_t w = step - k;
                auto& d = dips[k];
                d.floor = 1.f;
                d.start = d.end = 0;
                if (w < 0 || hashUnit (w, seed, 0, 12) >= amount * 0.3f) continue;
                d.start = w * grid + (int64_t) (hashUnit (w, seed, 0, 13) * (float) grid);
                d.end = d.start + (int64_t) ((0.03 + 0.17 * hashUnit (w, seed, 0, 14)) * sr);
                d.floor = dbGain (-9.f - 9.f * hashUnit (w, seed, 0, 15));
            }
        }
        const double ramp = 0.005 * sr;
        float g = 1.f;
        for (const auto& d : dips)
            if (d.floor < 1.f && pos >= d.start && pos < d.end)
            {
                const float in = (float) juce::jmin (1.0, (double) juce::jmin (pos - d.start, d.end - pos) / ramp);
                g = juce::jmin (g, 1.f - (1.f - d.floor) * in);
            }
        return g;
    }

    void delay (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const bool tape = mode == 1, pingPong = mode == 2, ambient = mode == 3;
        const double time = s.p[delayp::sync] >= 0.5f ? divisionBeats (s.p[delayp::time]) * 60.0 / juce::jmax (1.0, ctx.bpm) * sr
                                                      : expo (s.p[delayp::time], 10.f, 2000.f) * 0.001 * sr;
        const double target = juce::jmax (16.0, fitNote (time, kBufferSeconds * sr));
        if (delaySamples < 0.0) delaySamples = target;
        const float glide = smoothCoef (tape ? 0.15 : 0.03, sr);
        const float fb = lin (s.p[1], 0.f, 0.95f);
        const float lpCo = lowpassCoef (expo (s.p[2], 200.f, 20000.f) * (tape ? 0.6f : 1.f), sr);
        const float hpCo = lowpassCoef (expo (s.p[3], 20.f, 4000.f), sr);
        const double depth = (s.p[4] * 0.004 + (tape ? 0.0004 : 0.0)) * sr;
        const float duck = s.p[delayp::duck], mix = s.p[kMixParam];
        const float hissLevel = tape ? 0.02f * s.p[delayp::noise] : 0.f;   // 0.3 is the 0.006 of 1.0-1.7
        const float drop = tape ? s.p[delayp::drop] : 0.f;
        const float envAtt = smoothCoef (0.002, sr), envRel = smoothCoef (0.25, sr);
        const double lfoRate = (tape ? 5.3 : 0.9) / sr;
        lfo = std::fmod ((double) ctx.position * lfoRate, 1.0);   // by song position, so a bounce matches

        for (int i = 0; i < n; ++i)
        {
            delaySamples += glide * (target - delaySamples);
            lfo += lfoRate;
            lfo -= std::floor (lfo);
            const double wobble = depth * (1.0 + std::sin (kTwoPi * lfo));

            float wet[2] { ring.read (0, delaySamples + wobble), ring.read (1, delaySamples + wobble) };
            float loop[2] { wet[0], wet[1] };
            if (ambient)
            {
                float sl = loop[0], sr2 = loop[1];
                shifter.process (sl, sr2, 2.0);
                loop[0] = 0.65f * loop[0] + 0.45f * sl;
                loop[1] = 0.65f * loop[1] + 0.45f * sr2;
            }
            for (int c = 0; c < 2; ++c)
            {
                lp[c] += lpCo * (loop[c] - lp[c]);
                hp[c] += hpCo * (lp[c] - hp[c]);
                loop[c] = lp[c] - hp[c];
                if (tape) loop[c] = std::tanh (loop[c]);
            }

            const float inL = l[i], inR = r[i];
            const float level = juce::jmax (std::abs (inL), std::abs (inR));
            if (pingPong)
                ring.push (0.5f * (inL + inR) + loop[1] * fb, loop[0] * fb);
            else
                ring.push (inL + loop[0] * fb, inR + loop[1] * fb);

            duckEnv += (level > duckEnv ? envAtt : envRel) * (level - duckEnv);
            const float duckGain = 1.f - duck * juce::jmin (1.f, duckEnv * 4.f);

            if (tape)   // hiss that follows the echoes, so silence stays silent
            {
                const float w = std::abs (wet[0]) + std::abs (wet[1]);
                noiseEnv += (w > noiseEnv ? envAtt : envRel) * (w - noiseEnv);
                if (noiseEnv > 1.0e-4f && hissLevel > 0.f)
                {
                    const float hiss = (hashUnit (ctx.position + i, seed, 0, 11) - 0.5f) * hissLevel * juce::jmin (1.f, noiseEnv * 5.f);
                    wet[0] += hiss;
                    wet[1] += hiss;
                }
                if (drop > 0.f)
                {
                    const float g = dropGain (ctx.position + i, drop);
                    wet[0] *= g;
                    wet[1] *= g;
                }
            }

            sendMix (l[i], inL, wet[0] * duckGain, mix);
            sendMix (r[i], inR, wet[1] * duckGain, mix);
        }
    }

    //==========================================================================
    void convolveBlock (int ir)
    {
        constexpr int B = ImpulseResponses::kBlock, bins = ImpulseResponses::kBins * 2;
        const int history = irs->maxPartitions();
        const int parts = irs->partitions (ir);

        for (int ch = 0; ch < 2; ++ch)
        {
            std::copy_n (inBlock[ch], B * 2, work);
            std::fill (work + B * 2, work + B * 4, 0.f);
            fft.performRealOnlyForwardTransform (work, true);
            std::copy_n (work, bins, fdl[ch].data() + (size_t) fdlPos * bins);

            std::fill (sum, sum + B * 4, 0.f);
            const int heard = juce::jmin (parts, juce::jmin (history, fdlFilled + 1));
            for (int p = 0; p < heard; ++p)
            {
                const float* x = fdl[ch].data() + (size_t) ((fdlPos - p + history) % history) * bins;
                const float* h = irs->spectrum (ir, ch, p);
                for (int b = 0; b < bins; b += 2)
                {
                    sum[b]     += x[b] * h[b]     - x[b + 1] * h[b + 1];
                    sum[b + 1] += x[b] * h[b + 1] + x[b + 1] * h[b];
                }
            }
            fft.performRealOnlyInverseTransform (sum);
            std::copy_n (sum + B, B, outBlock[ch]);           // overlap-save: keep the second half
            std::copy_n (inBlock[ch] + B, B, inBlock[ch]);
        }
        fdlPos = (fdlPos + 1) % history;
        fdlFilled = juce::jmin (history, fdlFilled + 1);
    }

    void reverbProcess (const FxSlot& s, float* l, float* r, int n)
    {
        const bool conv = mode >= 3, plate = mode == 1, shim = mode == 2;
        const double pre = conv ? juce::jmax (1.0, lin (s.p[reverbp::preDelay], 0.f, 0.2f) * sr) : 1.0;
        const float hpCo = lowpassCoef (expo (s.p[reverbp::lowCut], 20.f, 1000.f), sr);
        const bool highCut = s.p[reverbp::highCut] < 0.999f;   // at 20 kHz the input is left alone
        const float lpCo = lowpassCoef (expo (s.p[reverbp::highCut], 1000.f, 20000.f), sr);
        const float duck = s.p[reverbp::duck], mix = s.p[kMixParam];
        const float envAtt = smoothCoef (0.002, sr), envRel = smoothCoef (0.25, sr);
        const int ir = impulseIndex (s.p[reverbp::impulse]);
        const float dampCo = lowpassCoef (expo (1.f - s.p[reverbp::damping], 1500.f, 20000.f) * (plate ? 1.5f : 1.f), sr);
        if (! conv)   // Plate: shorter lines, denser diffusion. Decay: RT60 0.2-12 s.
            fdn.setBlock ((0.25f + 0.75f * s.p[reverbp::size]) * (plate ? 0.45f : 1.f),
                          0.2f * std::pow (60.f, s.p[reverbp::decay]));
        const float shimGain = juce::jmin (0.3f, 1.4f * (1.f - fdn.gain[3]));   // 0.1 at the default Decay

        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = r[i];
            ring.push (inL, inR);
            float wl = ring.read (0, pre + 1.0), wr = ring.read (1, pre + 1.0);
            if (highCut)
            {
                lp[0] += lpCo * (wl - lp[0]);
                lp[1] += lpCo * (wr - lp[1]);
                wl = lp[0];
                wr = lp[1];
            }
            hp[0] += hpCo * (wl - hp[0]);
            hp[1] += hpCo * (wr - hp[1]);
            wl -= hp[0];
            wr -= hp[1];

            if (conv && convFactor == 1)
            {
                constexpr int B = ImpulseResponses::kBlock;
                inBlock[0][B + convFill] = wl;
                inBlock[1][B + convFill] = wr;
                wl = outBlock[0][convFill];
                wr = outBlock[1][convFill];
                if (++convFill == B)
                {
                    convolveBlock (ir);
                    convFill = 0;
                }
            }
            else if (conv)   // above 48 kHz: filter, keep every convFactor-th sample, convolve, fill back in
            {
                constexpr int B = ImpulseResponses::kBlock;
                const float dl = convDown.process (0, wl), dr = convDown.process (1, wr);
                float ul = 0.f, ur = 0.f;
                if (++convPhase == convFactor)
                {
                    convPhase = 0;
                    inBlock[0][B + convFill] = dl;
                    inBlock[1][B + convFill] = dr;
                    ul = outBlock[0][convFill] * (float) convFactor;
                    ur = outBlock[1][convFill] * (float) convFactor;
                    if (++convFill == B)
                    {
                        convolveBlock (ir);
                        convFill = 0;
                    }
                }
                wl = convUp.process (0, ul);
                wr = convUp.process (1, ur);
            }
            else
            {
                if (shim)   // the octave-up feedback, kept under the loop's gain so long decays still fade
                {
                    wl += shimmer[0] * shimGain;
                    wr += shimmer[1] * shimGain;
                }
                fdn.process (wl, wr, dampCo, plate ? 4 : 2, plate ? 0.7f : 0.6f);
                if (shim)
                {
                    float a = wl, b = wr;
                    shifter.process (a, b, 2.0);
                    shimmer[0] = std::tanh (a);
                    shimmer[1] = std::tanh (b);
                }
            }

            const float level = juce::jmax (std::abs (inL), std::abs (inR));
            duckEnv += (level > duckEnv ? envAtt : envRel) * (level - duckEnv);
            const float duckGain = 1.f - duck * juce::jmin (1.f, duckEnv * 4.f);
            sendMix (l[i], inL, wl * duckGain, mix);
            sendMix (r[i], inR, wr * duckGain, mix);
        }
    }

    //==========================================================================
    void dynamics (const FxSlot& s, float* l, float* r, int n)
    {
        const bool ottMode = mode == 1;
        const int style = dynamicsStyle (s.p[dynp::style]);
        const float compress = s.p[dynp::compress];
        // the 1.0-1.8 Attack and Release knobs at their defaults, scaled by the style as the old modes were
        const float att = smoothCoef (15.085 * 0.001 * kStyleAttack[style], sr);
        const float rel = smoothCoef (157.5 * 0.001 * kStyleRelease[style], sr);
        const double time = 0.25 + 2.0 * s.p[ottp::time];
        const float ottAtt = smoothCoef (0.006 * time, sr), ottRel = smoothCoef (0.09 * time, sr);
        const float depth = s.p[ottp::depth], up = s.p[dynp::up], down = s.p[dynp::down];
        const float makeupDb = lin (s.p[dynp::makeup], -18.f, 18.f);
        const bool autoOn = s.p[dynp::autoGain] >= 0.5f, clip = s.p[dynp::clip] >= 0.5f;
        const float limit = s.p[dynp::limit], drive = dbGain (12.f * limit);
        const float mix = s.p[kMixParam];
        const float autoCo = smoothCoef (1.0, sr);
        const float limitRelease = std::exp (-1.f / (float) (0.05 * sr));
        blockReduction = 0.f;

        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = r[i];
            float wl, wr;
            if (ottMode)
            {
                float bands[3][2];
                const float in[2] { inL, inR };
                for (int c = 0; c < 2; ++c)
                {
                    float low, rest;
                    xLow.processSample (c, in[c], low, rest);
                    bands[0][c] = low;
                    xHigh.processSample (c, rest, bands[1][c], bands[2][c]);
                }
                wl = wr = 0.f;
                for (int b = 0; b < 3; ++b)
                {
                    const float level = juce::jmax (std::abs (bands[b][0]), std::abs (bands[b][1]));
                    // never boost on a stale envelope: a fresh transient counts at once
                    const float tracked = juce::jmax (band[b].run (level, ottAtt, ottRel), 0.7f * level);
                    const float db = 20.f * std::log10 (tracked + 1.0e-9f);
                    float gainDb = 0.f;
                    if (db > -18.f)      gainDb = (-18.f - db) * 0.75f * down;                                         // downward
                    else if (db < -30.f) gainDb = (-30.f - db) * 0.6f * up * juce::jlimit (0.f, 1.f, (db + 70.f) * 0.1f);  // upward, let go from -60 to -70 dB
                    bandDb[b] = gainDb * depth;
                    const float g = dbGain (bandDb[b]);
                    wl += bands[b][0] * g;
                    wr += bands[b][1] * g;
                }
            }
            else
            {
                const float level = juce::jmax (std::abs (inL), std::abs (inR));
                const float db = 20.f * std::log10 (comp.run (level, att, rel) + 1.0e-9f);
                const float reduction = compressorReductionDb (compress, style, db);
                blockReduction = juce::jmax (blockReduction, reduction);
                const float g = dbGain (-reduction);
                wl = inL * g;
                wr = inR * g;
            }

            // Auto: make up what the compression took, slowly, while there is something to measure
            autoIn += autoCo * (0.5f * (inL * inL + inR * inR) - autoIn);
            autoOut += autoCo * (0.5f * (wl * wl + wr * wr) - autoOut);
            if (autoIn > 1.0e-6f)
                autoDb = juce::jlimit (-12.f, 12.f, 10.f * std::log10 (autoIn / juce::jmax (autoOut, 1.0e-12f)));
            const float g = dbGain (makeupDb + (autoOn ? autoDb : 0.f)) * drive;
            wl *= g;
            wr *= g;

            if (clip)
            {
                wl = juce::jlimit (-1.f, 1.f, wl);
                wr = juce::jlimit (-1.f, 1.f, wr);
            }
            else if (limit > 0.f)
            {
                // instant attack: the envelope is never below this sample's peak, so nothing passes 1.0
                limitEnv = juce::jmax (juce::jmax (std::abs (wl), std::abs (wr)), limitEnv * limitRelease);
                if (limitEnv > 1.f)
                {
                    wl /= limitEnv;
                    wr /= limitEnv;
                }
            }
            l[i] = inL + mix * (wl - inL);
            r[i] = inR + mix * (wr - inR);
        }
        if (ottMode)
        {
            xLow.snapToZero();
            xHigh.snapToZero();
        }
    }

    //==========================================================================
    // Bitcrush holds: hold k starts at (k + shift) * length on the song timeline, the shift hashed
    // per hold and scaled by Jitter (each hold 50-150 % long at full Jitter). A function of the position.
    int64_t holdAt (int64_t pos, double length, float jitter) const noexcept
    {
        auto start = [&] (int64_t k) { return ((double) k + 0.25 * jitter * (hashUnit (k, seed, 0, 41) * 2.f - 1.f)) * length; };
        const int64_t k = (int64_t) std::floor ((double) pos / length);
        if ((double) pos < start (k)) return k - 1;
        if ((double) pos >= start (k + 1)) return k + 1;
        return k;
    }

    void distortion (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const float mix = s.p[kMixParam];
        const bool crush = mode == 5;
        const float toneKnob = crush ? s.p[crushp::tone] : s.p[distp::tone];
        const bool toneOn = toneKnob < 0.999f;   // fully open: no filter at all
        const float toneCo = lowpassCoef (expo (toneKnob, 500.f, 20000.f), sr);
        const float output = dbGain (lin (s.p[distp::output], -18.f, 18.f));
        const float steps = crushSteps (s.p[crushp::bits]);
        // 1-64 samples at 44.1 kHz, as long in time at any rate; Rate 0 holds nothing
        const double holdLength = 1.0 + (std::pow (2.0, (double) s.p[crushp::rate] * 6.0) - 1.0) * sr / 44100.0;
        const float dcPole = (float) std::pow (0.9985, 44100.0 / sr);   // about 10 Hz
        const float jitter = s.p[distp::jitter];

        for (int i = 0; i < n; ++i)
        {
            float* io[2] { l + i, r + i };
            bool take = false;
            if (crush)
            {
                const int64_t k = holdAt (ctx.position + i, holdLength, jitter);
                take = k != holdIndex;
                holdIndex = k;
            }
            for (int c = 0; c < 2; ++c)
            {
                const float dry = *io[c];
                float x;
                if (crush)
                {
                    if (take) held[c] = crushLevel (dry, steps);
                    x = held[c];
                }
                else
                {
                    x = distortionCurve (mode, s.p[distp::drive], dry);
                    // remove the DC the asymmetric curves add
                    const float y = x - dcIn[c] + dcPole * dcOut[c];
                    dcIn[c] = x;
                    dcOut[c] = y;
                    x = y;
                }
                if (toneOn)
                {
                    tone[c] += toneCo * (x - tone[c]);
                    x = tone[c];
                }
                *io[c] = dry + mix * (x * output - dry);
            }
        }
    }

    //==========================================================================
    void filter (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const float base = std::log2 (expo (s.p[0], 30.f, 20000.f));
        const float res = s.p[1], morph = s.p[2] * 2.f;
        const float envAmount = (s.p[3] - 0.5f) * 12.f;                                  // octaves
        const float envDecay = std::exp (-1.f / (float) (lin (s.p[4], 20.f, 800.f) * 0.001 * sr));
        const bool sync = s.p[filterp::sync] >= 0.5f;
        const double period = juce::jmax (16.0, sync ? divisionBeats (s.p[filterp::rate]) * 60.0 / ctx.bpm * sr
                                                     : sr / expo (s.p[filterp::rate], 0.1f, 20.f));
        const float lfoAmount = s.p[6] * 5.f;
        const float mix = s.p[kMixParam];
        int nextHit = 0;

        for (int i = 0; i < n; ++i)
        {
            if (ctx.hits != nullptr)
                while (nextHit < ctx.hits->count && ctx.hits->at[nextHit] <= i) { env = 1.f; ++nextHit; }

            const int64_t at = ctx.position + i;
            if (! coefsValid || (at & 15) == 0)
            {
                const float ph = (float) (std::fmod ((double) at, period) / period);
                const float wave = mode == 0 ? std::sin (kTwoPiF * ph)
                                 : mode == 1 ? 1.f - 4.f * std::abs (ph - 0.5f)
                                 : mode == 2 ? 1.f - 2.f * ph
                                             : (ph < 0.5f ? 1.f : -1.f);
                const float hz = juce::jlimit (20.f, (float) (sr * 0.45), std::pow (2.f, base + envAmount * env + lfoAmount * wave * 0.5f));
                filterHz = hz;
                const float g = std::tan (3.14159265f * hz / (float) sr);
                k = 2.f - 1.92f * res;
                a1 = 1.f / (1.f + g * (g + k));
                a2 = g * a1;
                a3 = g * a2;
                coefsValid = true;
            }
            env *= envDecay;

            float* io[2] { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                const float x = *io[c];
                const float v3 = x - svf.ic2[c];
                const float v1 = a1 * svf.ic1[c] + a2 * v3;
                const float v2 = svf.ic2[c] + a2 * svf.ic1[c] + a3 * v3;
                svf.ic1[c] = 2.f * v1 - svf.ic1[c];
                svf.ic2[c] = 2.f * v2 - svf.ic2[c];
                const float hpOut = x - k * v1 - v2;
                const float y = morph <= 1.f ? v2 + (v1 - v2) * morph : v1 + (hpOut - v1) * (morph - 1.f);
                *io[c] = x + mix * (y - x);
            }
        }
    }

    //==========================================================================
    void glitch (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const double period = glitchPeriod (s, sr, ctx.bpm);
        const int segLength = (int) std::ceil (period);
        const float mix = s.p[kMixParam];
        const float fade = smoothCoef (0.001, sr);

        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = r[i];
            ring.push (inL, inR);

            const int64_t at = ctx.position + i;
            // Both come from the position, never counted on: the DAW may loop or change the tempo inside an event.
            const auto index = (int64_t) std::floor ((double) at / period);
            const int segPos = juce::jlimit (0, segLength - 1, (int) (at - (int64_t) std::ceil ((double) index * period)));
            if (index != segment)
            {
                segment = index;
                action = glitchAction (s, index, seed);
                const int divisions = 2 << (int) (hashUnit (index, seed, 0, 22) * 3.f);   // 2, 4, 8
                readRate = action == 4 ? (hashUnit (index, seed, 0, 23) < 0.5f ? 2.0 : 0.5) : 1.0;
                readPos = action == 1 ? std::floor (period / divisions) : 0.0;
            }

            float wl = 0.f, wr = 0.f;   // an event ends at 0; from there blend brings the input back
            double delay = 1.0;
            float gain = 1.f;
            switch (action)
            {
                case 1:   // stutter: repeat the chunk just before the segment
                {
                    const int chunk = juce::jmax (32, (int) readPos);
                    delay = (double) (chunk + segPos - segPos % chunk) + 1.0;
                    const int in = segPos % chunk;
                    gain = juce::jmin (1.f, (float) in / 64.f, (float) (chunk - in) / 64.f);
                    break;
                }
                case 2:   // drop: tape-stop style dive into silence
                {
                    const double x = (double) segPos / segLength;
                    delay = 1.0 + segLength * 0.5 * x * x;
                    gain = (float) juce::jmax (0.0, 1.0 - x);
                    break;
                }
                case 3:   // reverse
                    delay = 1.0 + 2.0 * segPos;
                    gain = juce::jmin (1.f, (float) segPos / 64.f, (float) (segLength - segPos) / 64.f);
                    break;
                case 4:   // octave up (plays the last half twice) or down
                {
                    const int part = readRate > 1.0 ? segLength / 2 : segLength, in = segPos % part;
                    delay = readRate > 1.0 ? (double) (segLength - in) + 1.0 : 1.0 + 0.5 * segPos;
                    gain = juce::jmin (1.f, (float) in / 64.f, (float) (part - in) / 64.f);
                    break;
                }
                default:
                    break;
            }
            if (action != 0)
            {
                wl = ring.read (0, delay) * gain;
                wr = ring.read (1, delay) * gain;
            }
            blend += fade * ((action != 0 ? 1.f : 0.f) - blend);
            l[i] = inL + mix * (wl - inL) * blend;
            r[i] = inR + mix * (wr - inR) * blend;
        }
    }

    //==========================================================================
    void granular (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const double interval = grainInterval (s, sr, ctx.bpm);
        const double reach = expo (s.p[grainp::time], 10.f, 1000.f) * 0.001 * sr;   // Time: how far back a grain may start
        const float fb = s.p[grainp::feedback] * 0.9f, mix = s.p[kMixParam], duck = s.p[grainp::duck];
        const float envAtt = smoothCoef (0.002, sr), envRel = smoothCoef (0.25, sr);

        for (int i = 0; i < n; ++i)
        {
            // One grain in each slot of a grid on the song timeline, placed in its slot by a hash of
            // the slot (Rate's Rnd). Grains depend on the song position only, so a bounce from any
            // bar spawns what played there, however long the effect has been running.
            const int64_t at = ctx.position + i;
            const auto gridSlot = (int64_t) std::floor ((double) at / interval);
            if (gridSlot != spawnSlot)
            {
                spawnSlot = gridSlot;
                spawnAt = grainAt (s, gridSlot, seed, interval, sr).start;
            }

            if (at == spawnAt)
            {
                const int64_t id = gridSlot;
                const auto e = grainAt (s, id, seed, interval, sr);
                for (auto& g : grains)
                {
                    if (g.on) continue;
                    const double ratio = std::pow (2.0, (double) e.semis / 12.0);
                    g.on = true;
                    g.age = 0;
                    g.length = e.length;
                    g.step = 1.0 - ratio;      // change of the delay per sample
                    // start far enough back that a fast grain never catches the write head
                    g.delay = 64.0 + juce::jmax (0.0, ratio - 1.0) * g.length + hashUnit (id, seed, 0, 35) * reach;
                    const float pan = hashUnit (id, seed, 0, 36);
                    g.panL = std::cos (pan * 1.5707963f) * 1.2f;
                    g.panR = std::sin (pan * 1.5707963f) * 1.2f;
                    break;
                }
            }

            float wl = 0.f, wr = 0.f;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const float x = (float) g.age / (float) g.length;
                const float w = 0.5f - 0.5f * std::cos (kTwoPiF * x);
                wl += ring.read (0, g.delay) * w * g.panL;
                wr += ring.read (1, g.delay) * w * g.panR;
                g.delay += g.step;
                if (++g.age >= g.length) g.on = false;
            }
            wl *= 0.7f;
            wr *= 0.7f;

            const float inL = l[i], inR = r[i];
            ring.push (inL + std::tanh (wl) * fb, inR + std::tanh (wr) * fb);
            // Duck: the louder the dry signal, the quieter the grains (as Delay's)
            const float level = juce::jmax (std::abs (inL), std::abs (inR));
            duckEnv += (level > duckEnv ? envAtt : envRel) * (level - duckEnv);
            const float duckGain = 1.f - duck * juce::jmin (1.f, duckEnv * 4.f);
            l[i] = inL + mix * (wl * duckGain - inL);
            r[i] = inR + mix * (wr * duckGain - inR);
        }
    }

    //==========================================================================
    void shaper (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const bool custom = mode == fxModeCount (FxType::Shaper) - 1;
        const auto& pts = custom ? s.points : shaperPreset (mode);
        const double period = juce::jmax (16.0, divisionBeats (s.p[shaperp::rate]) * 60.0 / ctx.bpm * sr);
        const float depth = s.p[shaperp::depth], mix = s.p[kMixParam];
        const bool retrig = s.p[shaperp::retrig] >= 0.5f;
        const float co = smoothCoef (0.001, sr);   // a fixed 2 ms against clicks
        const HitList* hits = retrig ? ctx.hits : nullptr;
        int nextHit = 0;
        // the timeline went back past the last hit (the DAW looped, or stopped and the effects run on their
        // own clock): back to the song grid until the next hit
        if (retrigAt > ctx.position) retrigAt = -1;
        auto phaseAt = [&] (int64_t pos)
        {
            return std::fmod ((double) (retrig && retrigAt >= 0 ? pos - retrigAt : pos), period) / period;
        };

        for (int i = 0; i < n; ++i)
        {
            while (hits != nullptr && nextHit < hits->count && hits->at[nextHit] <= i)
                retrigAt = ctx.position + hits->at[nextHit++];
            const float target = 1.f - depth * (1.f - shapeAt (pts, (float) phaseAt (ctx.position + i)));
            shaperGain += co * (target - shaperGain);
            const float g = 1.f + mix * (shaperGain - 1.f);
            l[i] *= g;
            r[i] *= g;
        }
        displayPhase = (float) phaseAt (ctx.position + n);
    }
};

//==============================================================================
FxProcessor::FxProcessor() : state (std::make_unique<State>()) {}
FxProcessor::~FxProcessor() = default;

void FxProcessor::prepare (double sr, const ImpulseResponses& irs, int seed)
{
    auto& s = *state;
    s.sr = sr;
    s.irs = &irs;
    s.seed = seed;
    shaperPreset (0);                 // build the static tables now, not on the audio thread
    fxModeCount (FxType::None);
    s.ring.prepare ((int) ((kBufferSeconds + 0.02) * sr));   // and room for the Delay's wobble
    s.shifter.prepare (sr);
    s.fdn.prepare (sr);
    for (auto& f : s.fdl)
        f.assign ((size_t) irs.maxPartitions() * ImpulseResponses::kBins * 2, 0.f);
    s.convFactor = irs.factor();
    s.convDown.design (0.375 * irs.rate(), sr);   // 18 kHz at 48 kHz inside: under the fold at 24 kHz
    s.convUp.design (0.375 * irs.rate(), sr);

    const juce::dsp::ProcessSpec spec { sr, 512, 2 };
    s.xLow.prepare (spec);
    s.xHigh.prepare (spec);
    s.xLow.setCutoffFrequency (120.f);
    s.xHigh.setCutoffFrequency (2500.f);
    reset();
}

void FxProcessor::rest() noexcept
{
    shown.phase.store (-1.f, std::memory_order_relaxed);
    shown.cutoff.store (-1.f, std::memory_order_relaxed);
    shown.reduction.store (0.f, std::memory_order_relaxed);
    for (auto& b : shown.bands) b.store (0.f, std::memory_order_relaxed);
    shown.position.store (-1.0, std::memory_order_relaxed);
}

void FxProcessor::reset()
{
    state->clear();
    state->type = FxType::None;
}

void FxProcessor::process (const FxSlot& slot, float* l, float* r, int n, const FxContext& ctx)
{
    auto& s = *state;
    if (slot.type == FxType::None || ! slot.on)
    {
        s.type = FxType::None;   // start clean when it comes back
        rest();
        return;
    }
    // a mode this build does not have (a newer version's) plays as the last one, without a reset per block
    const int mode = juce::jlimit (0, fxModeCount (slot.type) - 1, slot.mode);
    if (slot.type != s.type || mode != s.mode)
    {
        s.clear();
        s.type = slot.type;
        s.mode = mode;
    }

    FxContext c = ctx;
    c.bpm = juce::jlimit (20.0, 400.0, c.bpm);
    c.position = juce::jmax ((int64_t) 0, c.position);

    switch (slot.type)
    {
        case FxType::Delay:      s.delay (slot, l, r, n, c); break;
        case FxType::Reverb:     s.reverbProcess (slot, l, r, n); break;
        case FxType::Dynamics:   s.dynamics (slot, l, r, n); break;
        case FxType::Distortion: s.distortion (slot, l, r, n, c); break;
        case FxType::Filter:     s.filter (slot, l, r, n, c); break;
        case FxType::Glitch:     s.glitch (slot, l, r, n, c); break;
        case FxType::Grains:     s.granular (slot, l, r, n, c); break;
        case FxType::Shaper:     s.shaper (slot, l, r, n, c); break;
        case FxType::None:       break;
    }
    shown.phase.store (slot.type == FxType::Shaper ? s.displayPhase : -1.f, std::memory_order_relaxed);
    shown.cutoff.store (slot.type == FxType::Filter ? s.filterHz : -1.f, std::memory_order_relaxed);
    const bool dyn = slot.type == FxType::Dynamics;
    shown.reduction.store (dyn && s.mode == 0 ? s.blockReduction : 0.f, std::memory_order_relaxed);
    for (int b = 0; b < 3; ++b)
        shown.bands[(size_t) b].store (dyn && s.mode == 1 ? s.bandDb[b] : 0.f, std::memory_order_relaxed);
    shown.position.store ((double) c.position, std::memory_order_relaxed);
    shown.bpm.store ((float) c.bpm, std::memory_order_relaxed);
    shown.sampleRate.store ((float) s.sr, std::memory_order_relaxed);

    bool finite = true;
    for (int i = 0; i < n && finite; ++i)
        finite = std::isfinite (l[i]) && std::isfinite (r[i]);
    if (! finite)   // never pass a broken block on
    {
        s.clear();
        std::fill_n (l, n, 0.f);
        std::fill_n (r, n, 0.f);
    }
}

//==============================================================================
void FxRack::prepare (double sr)
{
    irs.prepare (sr);
    for (int c = 0; c < kChains; ++c)
        for (int i = 0; i < kFxSlots; ++i)
            slots[(size_t) c][(size_t) i].prepare (sr, irs, fxSeed (c, i));
    sleepAfter = (int64_t) (kBufferSeconds * sr);
    quiet.fill (sleepAfter);
}

void FxRack::reset()
{
    for (auto& chain : slots)
        for (auto& s : chain)
            s.reset();
    quiet.fill (sleepAfter);
}

bool FxRack::process (int chain, const FxChain& cfg, float* l, float* r, int n, const FxContext& ctx)
{
    bool any = false;
    for (auto& s : cfg.slots)
        any = any || (s.type != FxType::None && s.on);

    // Asleep: input and output have been silent for longer than any effect remembers (the
    // delay line), so processing silence would give silence. Idle effects then cost nothing.
    auto& silentFor = quiet[(size_t) chain];
    const bool silentIn = isSilent (l, r, n);
    if (any && silentIn && silentFor >= sleepAfter)
    {
        for (auto& s : slots[(size_t) chain]) s.rest();
        return true;
    }

    for (int i = 0; i < kFxSlots; ++i)
        slots[(size_t) chain][(size_t) i].process (cfg.slots[(size_t) i], l, r, n, ctx);

    if (! any)
        silentFor = sleepAfter;   // nothing holds a tail; a slot switched on later starts clean
    else
        silentFor = silentIn && isSilent (l, r, n) ? silentFor + n : 0;
    return any;
}
}
