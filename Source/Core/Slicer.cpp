#include "Slicer.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>

namespace cs
{
namespace
{
// Preserve the original 44.1/48 kHz timing at their multiples. A fixed window
// gets too short to follow a slow attack or average a bass cycle at high rates.
struct OnsetWindow
{
    explicit OnsetWindow (double sr)
        : scale (juce::jlimit (1, 16, juce::roundToInt (sr / 48000.0))) {}

    const int scale;
    const int hop = 256 * scale;
    const int size = 512 * scale;
};

struct Onset { int sample; float score; };

std::vector<float> toMono (const juce::AudioBuffer<float>& a, int from, int to)
{
    const int nc = a.getNumChannels();
    std::vector<float> m ((size_t) juce::jmax (0, to - from), 0.f);
    for (int c = 0; c < nc; ++c)
    {
        auto* d = a.getReadPointer (c) + from;
        for (size_t i = 0; i < m.size(); ++i) m[i] += d[i];
    }
    if (nc > 1)
        for (auto& v : m) v /= (float) nc;
    return m;
}

// Analysis only. Averaging signed samples can erase a wide hit. The frame detector
// needs power, and refineOnset needs magnitude, so use the RMS across channels.
// Key detection still uses the signed waveform for its FFT.
std::vector<float> sliceSignal (const juce::AudioBuffer<float>& audio, int from, int to)
{
    const int channels = audio.getNumChannels();
    if (channels < 2) return toMono (audio, from, to);

    std::vector<float> magnitude ((size_t) (to - from), 0.f);
    for (int ch = 0; ch < channels; ++ch)
    {
        const auto* samples = audio.getReadPointer (ch, from);
        for (size_t i = 0; i < magnitude.size(); ++i)
            magnitude[i] += samples[i] * samples[i];
    }
    for (auto& v : magnitude) v = std::sqrt (v / (float) channels);
    return magnitude;
}

struct Frames { std::vector<float> e; float peak = 0.f; };

Frames energyFrames (const std::vector<float>& x, const OnsetWindow& window)
{
    Frames f;
    const int n = (int) x.size();
    if (n < window.size) return f;
    const int frames = (n - window.size) / window.hop + 1;
    f.e.resize ((size_t) frames);
    for (int i = 0; i < frames; ++i)
    {
        double s = 0.0;
        const float* p = x.data() + (size_t) i * window.hop;
        for (int k = 0; k < window.size; ++k) s += (double) p[k] * p[k];
        f.e[(size_t) i] = (float) (s / window.size);
        f.peak = std::max (f.peak, f.e[(size_t) i]);
    }
    return f;
}

// Find where the hit at a detected frame starts. The search begins at the quietest moment before the
// rise (the gap after the last sound), and the threshold also clears the loudest of what sounds from
// there to the rise. 15 % of the peak alone landed in a steady synth under the hit (1.13.0), and a
// search from 768 samples back landed in the end of the note before (1.13.1), up to 20 ms early.
// The start then backs up a touch so the attack isn't clipped.
int refineOnset (const std::vector<float>& x, int frame, int lowerBound, const OnsetWindow& window)
{
    const int blk = 32 * window.scale;
    const int n = (int) x.size();
    const int a = std::max (lowerBound, frame * window.hop - 3 * window.hop);
    const int b = std::min (n, frame * window.hop + 2 * window.size);
    const int blocks = (b - a) / blk;
    if (blocks < 3) return std::max (0, std::min (a, n - 1));

    auto peakOf = [&] (int k)
    {
        float p = 0.f;
        for (int i = a + k * blk; i < a + (k + 1) * blk; ++i) p = std::max (p, std::abs (x[(size_t) i]));
        return p;
    };
    float m = 0.f;
    for (int k = 0; k < blocks; ++k) m = std::max (m, peakOf (k));
    if (m <= 0.f) return a;

    const int pre = juce::jlimit (1, blocks - 1, (frame * window.hop - window.hop - a) / blk);   // blocks before frame - 1
    int quiet = 0;
    for (int k = 1; k < pre; ++k)
        if (peakOf (k) < peakOf (quiet)) quiet = k;
    float before = 0.f;
    for (int k = quiet; k < pre; ++k) before = std::max (before, peakOf (k));

    const float threshold = std::max (0.15f * m, std::min (0.5f * m, 1.5f * before));
    const int from = a + quiet * blk;
    int i = from;
    while (i < b && std::abs (x[(size_t) i]) < threshold) ++i;
    if (i >= b) i = from;
    return std::max (lowerBound, i - 48 * window.scale);
}

std::vector<Onset> findOnsets (const std::vector<float>& x, float minRiseDb, int minGap, const OnsetWindow& window)
{
    auto fr = energyFrames (x, window);
    const int F = (int) fr.e.size();
    if (F < 4 || fr.peak <= 1.0e-9f) return {};

    std::vector<float> db ((size_t) F), odf ((size_t) F, 0.f);
    for (int f = 0; f < F; ++f)
        db[(size_t) f] = 10.f * std::log10 (std::max (fr.e[(size_t) f], fr.peak * 1.0e-8f));

    const float floorE = fr.peak * 1.0e-4f;   // ignore anything 40 dB under the loudest frame
    for (int f = 2; f < F; ++f)
        if (fr.e[(size_t) f] > floorE)
            odf[(size_t) f] = std::max (0.f, db[(size_t) f] - std::min (db[(size_t) f - 1], db[(size_t) f - 2]));

    std::vector<Onset> out;
    for (int f = 1; f < F; ++f)
    {
        const float v = odf[(size_t) f];
        if (v < minRiseDb) continue;

        bool isMax = true;
        for (int k = -3; k <= 3 && isMax; ++k)
        {
            const int g = f + k;
            if (k == 0 || g < 0 || g >= F) continue;
            const float w = odf[(size_t) g];
            if (w > v || (w == v && g < f)) isMax = false;
        }
        if (! isMax) continue;

        const int lb = out.empty() ? 0 : out.back().sample + 1;
        const int s = refineOnset (x, f, lb, window);
        if (! out.empty() && s - out.back().sample < minGap)
        {
            if (v > out.back().score)
            {
                const int lb2 = out.size() > 1 ? out[out.size() - 2].sample + 1 : 0;
                out.back() = { refineOnset (x, f, lb2, window), v };
            }
            continue;
        }
        out.push_back ({ s, v });
    }
    return out;
}

// One slice wherever the level climbs back over a gate.
std::vector<Onset> rmsOnsets (const std::vector<float>& x, float sensitivity, int minGap, const OnsetWindow& window)
{
    auto fr = energyFrames (x, window);
    const int F = (int) fr.e.size();
    if (F < 4 || fr.peak <= 1.0e-9f) return {};

    const float open = std::sqrt (fr.peak) * juce::jmap (sensitivity, 0.5f, 0.03f);
    const float close = open * 0.5f;

    std::vector<Onset> out;
    bool isOpen = false;
    for (int f = 0; f < F; ++f)
    {
        const float r = std::sqrt (fr.e[(size_t) f]);
        if (! isOpen && r > open)
        {
            isOpen = true;
            const int lb = out.empty() ? 0 : out.back().sample + 1;
            const int s = refineOnset (x, f, lb, window);
            if (out.empty() || s - out.back().sample >= minGap)
                out.push_back ({ s, r });
        }
        else if (isOpen && r < close)
            isOpen = false;
    }
    return out;
}

void keepStrongest (std::vector<Onset>& on, size_t k)
{
    if (on.size() > k)
    {
        std::nth_element (on.begin(), on.begin() + (std::ptrdiff_t) k, on.end(),
                          [] (const Onset& a, const Onset& b) { return a.score > b.score; });
        on.resize (k);
        std::sort (on.begin(), on.end(), [] (const Onset& a, const Onset& b) { return a.sample < b.sample; });
    }
}
}

SliceResult detectSlices (const juce::AudioBuffer<float>& audio, double sr, const SliceSettings& s, double loopBpm)
{
    const int len = audio.getNumSamples();
    SliceResult r;
    r.end = len;
    r.starts = { 0 };
    if (len < 2 * kMinSliceSamples || sr <= 0.0) return r;

    int from = juce::jlimit (0, len - kMinSliceSamples, juce::roundToInt (s.rangeStart * sr));
    int to = s.rangeEnd > 0.0 ? juce::roundToInt (s.rangeEnd * sr) : len;
    to = juce::jlimit (from + kMinSliceSamples, len, to);
    const int n = to - from;
    r.end = to;
    r.starts = { from };

    const double bpm = loopBpm > 1.0 ? loopBpm : 120.0;
    const float sens = juce::jlimit (0.f, 1.f, s.sensitivity);
    std::vector<int> found;   // offsets from `from`

    switch (s.mode)
    {
        case SliceMode::OneShot:
            break;

        case SliceMode::Fixed:
        {
            const int count = juce::jlimit (1, juce::jmin (kMaxSlices, n / kMinSliceSamples), s.fixedCount);
            for (int i = 1; i < count; ++i)
                found.push_back ((int) ((int64_t) n * i / count));
            break;
        }
        case SliceMode::Grid:
        {
            const double gridBpm = s.gridBpm > 1.0 ? s.gridBpm : bpm;
            const double step = juce::jmax ((double) kMinSliceSamples,
                                            sr * 60.0 / gridBpm * 4.0 / juce::jlimit (1, 64, s.gridDiv));
            for (int i = 1; i < kMaxSlices && i * step < (double) n; ++i)
                found.push_back (juce::roundToInt (i * step));
            break;
        }
        case SliceMode::Transient:
        {
            int minGap = (int) (0.03 * sr);
            if (s.minGap > 0)
            {
                const int note = 32 >> (juce::jlimit (1, 4, s.minGap) - 1);   // 32, 16, 8, 4
                // 2 % slack so hits that sit exactly one note apart survive onset jitter
                minGap = (int) (0.98 * sr * 60.0 / bpm * 4.0 / note);
            }
            auto on = findOnsets (sliceSignal (audio, from, to), juce::jmap (sens, 14.f, 3.f), minGap, OnsetWindow (sr));
            if (s.minGap > 0)
                on.erase (std::remove_if (on.begin(), on.end(), [&] (const Onset& o) { return o.sample < minGap; }), on.end());
            keepStrongest (on, (size_t) kMaxSlices - 1);
            for (auto& o : on) found.push_back (o.sample);
            break;
        }
        case SliceMode::Rms:
        {
            auto on = rmsOnsets (sliceSignal (audio, from, to), sens, (int) (0.03 * sr), OnsetWindow (sr));
            keepStrongest (on, (size_t) kMaxSlices - 1);
            for (auto& o : on) found.push_back (o.sample);
            break;
        }
    }

    std::sort (found.begin(), found.end());
    for (int offset : found)
        if (from + offset - r.starts.back() >= kMinSliceSamples && n - offset >= kMinSliceSamples
            && (int) r.starts.size() < kMaxSlices)
            r.starts.push_back (from + offset);
    return r;
}

double estimateBpm (int numSamples, double sr)
{
    if (numSamples <= 0 || sr <= 0.0) return 120.0;
    const double sec = numSamples / sr;
    double best = 120.0, bestDist = 1.0e9;
    for (int bars : { 1, 2, 4, 8, 16 })
    {
        const double bpm = 240.0 * bars / sec;
        if (bpm < 70.0 || bpm > 180.0) continue;
        const double d = std::abs (std::log (bpm / 130.0));
        if (d < bestDist) { bestDist = d; best = bpm; }
    }
    return best;
}

int detectKey (const juce::AudioBuffer<float>& audio, double sr, bool* isMajor)
{
    if (isMajor != nullptr) *isMajor = false;
    constexpr int order = 13, size = 1 << order, hop = size / 2;
    const auto x = toMono (audio, 0, audio.getNumSamples());
    if (x.empty() || sr <= 0.0) return -1;

    juce::dsp::FFT fft (order);
    juce::dsp::WindowingFunction<float> window ((size_t) size, juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<float> buf ((size_t) size * 2, 0.f);
    std::array<double, 12> chroma {};

    const int lo = juce::jmax (2, (int) (55.0 * size / sr));
    const int hi = juce::jmin (size / 2 - 2, (int) (4000.0 * size / sr));

    for (int pos = 0; pos < (int) x.size(); pos += hop)
    {
        std::fill (buf.begin(), buf.end(), 0.f);
        const int count = juce::jmin (size, (int) x.size() - pos);
        std::copy_n (x.begin() + pos, count, buf.begin());
        window.multiplyWithWindowingTable (buf.data(), (size_t) size);
        fft.performFrequencyOnlyForwardTransform (buf.data());

        for (int b = lo; b <= hi; ++b)
        {
            const float m = buf[(size_t) b], l = buf[(size_t) b - 1], rt = buf[(size_t) b + 1];
            if (m <= l || m < rt || m <= 1.0e-3f) continue;   // spectral peaks only

            const float denom = l - 2.f * m + rt;
            const float delta = denom != 0.f ? 0.5f * (l - rt) / denom : 0.f;
            const double freq = (b + delta) * sr / size;
            const int midi = juce::roundToInt (69.0 + 12.0 * std::log2 (freq / 440.0));
            chroma[(size_t) (((midi % 12) + 12) % 12)] += std::sqrt ((double) m);
        }
    }

    double total = 0.0;
    for (double v : chroma) total += v;
    if (total <= 0.0) return -1;

    static constexpr double major[12] { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static constexpr double minor[12] { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    auto correlate = [&] (const double* profile, int tonic)
    {
        double mx = total / 12.0, my = 0.0;
        for (int i = 0; i < 12; ++i) my += profile[i];
        my /= 12.0;
        double num = 0.0, dx = 0.0, dy = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const double a = chroma[(size_t) ((tonic + i) % 12)] - mx, b = profile[i] - my;
            num += a * b; dx += a * a; dy += b * b;
        }
        return dx > 0.0 ? num / std::sqrt (dx * dy) : 0.0;
    };

    int best = 0;
    double bestScore = -2.0;
    bool bestMajor = false;
    for (int t = 0; t < 12; ++t)
    {
        const double maj = correlate (major, t), min = correlate (minor, t);
        if (maj > bestScore) { bestScore = maj; best = (t + 9) % 12; bestMajor = true; }
        if (min > bestScore) { bestScore = min; best = t; bestMajor = false; }
    }
    if (isMajor != nullptr) *isMajor = bestMajor;
    return best;
}

int semitonesBetween (int fromKey, int toKey)
{
    if (fromKey < 0 || toKey < 0) return 0;
    int d = ((toKey - fromKey) % 12 + 12) % 12;
    return d > 6 ? d - 12 : d;
}

juce::String keyName (int minorTonic, bool major)
{
    static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (minorTonic < 0) return "-";
    return juce::String (names[(minorTonic + (major ? 3 : 0)) % 12]) + (major ? " Maj" : " Min");
}
}
