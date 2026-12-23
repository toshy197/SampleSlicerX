// Slicing, tempo, key and stretch tests. Headless.
#include "TestUtil.h"
#include "Core/AudioFiles.h"
#include <limits>
#include "Core/Slicer.h"
#include "Core/Stretch.h"

using namespace cs;

static bool wellFormed (const SliceResult& r)
{
    if (r.starts.empty() || (int) r.starts.size() > kMaxSlices) return false;
    for (size_t i = 0; i < r.starts.size(); ++i)
    {
        const int next = i + 1 < r.starts.size() ? r.starts[i + 1] : r.end;
        if (next - r.starts[i] < kMinSliceSamples) return false;
    }
    return true;
}

static bool onHits (const SliceResult& r, int hits, int spacing)
{
    if ((int) r.starts.size() != hits) return false;
    for (int i = 0; i < hits; ++i)
        if (std::abs (r.starts[(size_t) i] - i * spacing) > 600) return false;
    return true;
}

static void testSlicing()
{
    auto loop = makeHits();                    // 8 hits, 0.25 s apart (1/8 notes at 120 bpm)
    const int len = loop->length(), spacing = len / 8;
    auto run = [&] (SliceSettings s) { return detectSlices (loop->audio, loop->sampleRate, s, 120.0); };

    SliceSettings s;
    auto r = run (s);
    CHECK (wellFormed (r), "transient: well formed");
    CHECK (onHits (r, 8, spacing), "transient: one slice per hit");
    CHECK (r.end == len, "transient: ends at file end");

    s.minGap = 4;                              // 1/4 note: every second hit
    r = run (s);
    CHECK (wellFormed (r) && (int) r.starts.size() == 4, "transient: 1/4 min gap halves the hits");
    s.minGap = 3;
    CHECK ((int) run (s).starts.size() == 8, "transient: 1/8 min gap keeps all hits");

    s = {};
    s.mode = SliceMode::Rms;
    r = run (s);
    CHECK (wellFormed (r) && onHits (r, 8, spacing), "rms: one slice per hit");

    s = {};
    s.mode = SliceMode::Fixed;
    s.fixedCount = 16;
    r = run (s);
    CHECK (wellFormed (r) && r.starts.size() == 16 && r.starts[8] == len / 2, "fixed: 16 equal slices");
    s.fixedCount = 100000;
    CHECK (wellFormed (run (s)), "fixed: huge count is clamped");

    s = {};
    s.mode = SliceMode::Grid;
    s.gridDiv = 16;
    r = run (s);
    CHECK (wellFormed (r) && r.starts.size() == 16, "grid: 1/16 at 120 bpm over 2 s");
    s.gridBpm = 240.0;
    CHECK (run (s).starts.size() == 32, "grid: bpm override");

    s = {};
    s.mode = SliceMode::OneShot;
    CHECK (run (s).starts.size() == 1, "one shot");

    s = {};
    s.mode = SliceMode::Fixed;
    s.fixedCount = 4;
    s.rangeStart = 0.5;
    s.rangeEnd = 1.5;
    r = run (s);
    CHECK (r.starts.front() == (int) (0.5 * kTestSr) && r.end == (int) (1.5 * kTestSr), "range: bounds");
    CHECK (r.starts.size() == 4 && wellFormed (r), "range: slices inside");
    s.rangeStart = 99.0;
    CHECK (wellFormed (run (s)), "range: out of file is clamped");

    auto lng = makeHits (500, 60.0);
    s = {};
    s.mode = SliceMode::Grid;
    s.gridDiv = 32;
    r = detectSlices (lng->audio, lng->sampleRate, s, 150.0);
    CHECK ((int) r.starts.size() == kMaxSlices, "cap at 288 slices");

    juce::AudioBuffer<float> silence (2, 44100);
    silence.clear();
    CHECK (detectSlices (silence, kTestSr, {}, 120.0).starts.size() == 1, "silence: single slice");
    juce::AudioBuffer<float> tiny (2, 10);
    tiny.clear();
    CHECK (detectSlices (tiny, kTestSr, {}, 120.0).starts.size() == 1, "tiny buffer: single slice");

    // Hits over a steady sound at a fifth of their level (a synth loop): each slice must start at
    // its hit, not up to 18 ms before it in the quiet sound (1.13.0 did, on the owner's loop).
    {
        const int n = (int) (2.0 * kTestSr), gap = n / 8, first = 3000;
        juce::AudioBuffer<float> bed (1, n);
        juce::Random rnd (7);
        for (int i = 0; i < n; ++i)
        {
            float v = 0.2f * (2.f * rnd.nextFloat() - 1.f);
            const int k = (i - first) / gap, t = (i - first) % gap;
            if (i >= first && k < 8) v += (2.f * rnd.nextFloat() - 1.f) * std::exp (-(float) t / (0.08f * (float) kTestSr));
            bed.setSample (0, i, v);
        }
        r = detectSlices (bed, kTestSr, {}, 120.0);
        int worst = 0;
        bool all = (int) r.starts.size() == 9;
        for (int k = 0; all && k < 8; ++k)
            worst = juce::jmax (worst, std::abs (r.starts[(size_t) k + 1] - (first + k * gap)));
        std::printf ("hits over a bed: %d slices, worst start %.1f ms from its hit\n",
                     (int) r.starts.size(), worst * 1000.0 / kTestSr);
        CHECK (all && worst < (int) (0.003 * kTestSr), "transient: slices start at the hit over a steady sound");
    }

    // Notes whose body runs until 12 ms before the next hit, then a softer gap: the slice must start at
    // the hit, not in the end of the previous note (1.13.1 started up to 20 ms early there).
    {
        const int n = (int) (2.0 * kTestSr), step = n / 9, first = 3000, g = (int) (0.012 * kTestSr);
        juce::AudioBuffer<float> notes (1, n);
        notes.clear();
        juce::Random rnd (3);
        auto noise = [&] (float amp) { return amp * (2.f * rnd.nextFloat() - 1.f); };
        for (int k = 0; k < 8; ++k)
            for (int t = 0; t < step && first + k * step + t < n; ++t)
                notes.setSample (0, first + k * step + t, t < 900 ? noise (1.f) : noise (t < step - g ? 0.55f : 0.3f));
        r = detectSlices (notes, kTestSr, {}, 120.0);
        int worst = 0;
        for (size_t i = 1; i < r.starts.size(); ++i)
        {
            int nearest = n;
            for (int k = 0; k < 8; ++k) nearest = juce::jmin (nearest, std::abs (r.starts[i] - (first + k * step)));
            worst = juce::jmax (worst, nearest);
        }
        std::printf ("notes with a gap: %d slices, worst start %.1f ms from its hit\n",
                     (int) r.starts.size(), worst * 1000.0 / kTestSr);
        CHECK (r.starts.size() >= 3 && worst < (int) (0.003 * kTestSr), "transient: slices start at the hit, not in the note before");
    }
}

// Polarity is inaudible to a single channel's energy detector. A mono fold-down loses
// even-numbered hits here completely, leaving only the odd-numbered ones.
static void testStereoSlicing()
{
    for (const double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const auto ref = makeHits (8, 2.0, sr);
        const int step = ref->length() / 8;
        auto stereo = ref->audio;
        for (int i = 0; i < 8; i += 2)
            stereo.applyGain (1, i * step, step, -1.f);
        for (const auto mode : { SliceMode::Transient, SliceMode::Rms })
        {
            SliceSettings settings;
            settings.mode = mode;
            const auto mono = detectSlices (ref->audio, sr, settings, 120.0);
            const auto mixed = detectSlices (stereo, sr, settings, 120.0);
            CHECK (onHits (mono, 8, step) && mixed.starts == mono.starts && mixed.end == mono.end,
                   "stereo: alternating polarity preserves every hit and its position");
            settings.rangeStart = 0.5;
            settings.rangeEnd = 1.5;
            auto inverted = ref->audio;
            inverted.applyGain (1, 0, inverted.getNumSamples(), -1.f);
            const auto range = detectSlices (inverted, sr, settings, 120.0);
            CHECK (range.starts == detectSlices (ref->audio, sr, settings, 120.0).starts
                   && range.starts.size() == 4 && range.end == 6 * step,
                   "stereo: opposite channels do not cancel in a subrange");
        }
    }
}

// Keep time constants comparable at double and quad sample rates. A 512-sample
// window at 192 kHz sees only 2.7 ms of a steady 55 Hz tone.
static void testOnsetTiming()
{
    for (const double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        const int n = juce::roundToInt (0.48 * sr);
        juce::AudioBuffer<float> tone (1, n);
        auto fill = [&] (double hz, double rise)
        {
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                const double amp = rise > 0 ? std::pow (5.0, juce::jlimit (0.0, 1.0, (t - 0.14) / rise)) : 1.0;
                tone.setSample (0, i, (float) (0.16 * amp * std::sin (kTwoPi * hz * t)));
            }
        };

        SliceSettings s;
        fill (55.0, 0.0);
        CHECK (detectSlices (tone, sr, s, 120.0).starts.size() == 1,
               "transient: sustained A1 has no extra markers at default sensitivity");
        s.sensitivity = 0.9f;
        CHECK (detectSlices (tone, sr, s, 120.0).starts.size() == 1,
               "transient: sustained A1 stays uncut at high sensitivity");
        fill (500.0, 0.020);
        s.sensitivity = 0.75f;
        auto r = detectSlices (tone, sr, s, 120.0);
        CHECK (r.starts.size() == 2 && r.starts[1] / sr > 0.137 && r.starts[1] / sr < 0.16,
               "transient: a 20 ms rise stays detectable at the same sensitivity");
        fill (500.0, 0.001);
        s.sensitivity = 0.5f;
        r = detectSlices (tone, sr, s, 120.0);
        CHECK (r.starts.size() == 2 && std::abs (r.starts[1] / sr - 0.14) < 0.003,
               "transient: fast attack remains within 3 ms at every rate");
    }
}

static void testTempoAndKey()
{
    CHECK (std::abs (estimateBpm ((int) (2.0 * kTestSr), kTestSr) - 120.0) < 0.01, "bpm: 1 bar of 120");
    CHECK (std::abs (estimateBpm ((int) (240.0 * 4 / 140.0 * kTestSr), kTestSr) - 140.0) < 0.05, "bpm: 4 bars of 140");
    CHECK (estimateBpm (0, kTestSr) == 120.0, "bpm: empty falls back");

    // C=0 ... A=9
    auto aMin = makeChord ({ 57, 60, 64, 69 });
    CHECK (detectKey (aMin->audio, aMin->sampleRate) == 9, "key: A minor triad");
    auto cMaj = makeChord ({ 60, 64, 67, 72 });
    CHECK (detectKey (cMaj->audio, cMaj->sampleRate) == 9, "key: C major maps to A minor");
    bool major = false;
    detectKey (cMaj->audio, cMaj->sampleRate, &major);
    CHECK (major, "key: C major is reported as major");
    detectKey (aMin->audio, aMin->sampleRate, &major);
    CHECK (! major, "key: A minor is reported as minor");
    CHECK (keyName (9) == "A Min" && keyName (9, true) == "C Maj" && keyName (-1, true) == "-", "key: names");
    auto eMin = makeChord ({ 52, 55, 59, 64 });
    CHECK (detectKey (eMin->audio, eMin->sampleRate) == 4, "key: E minor triad");

    juce::AudioBuffer<float> silence (2, 44100);
    silence.clear();
    CHECK (detectKey (silence, kTestSr) == -1, "key: silence is unknown");

    CHECK (semitonesBetween (2, 5) == 3, "shift: D to F is +3");
    CHECK (semitonesBetween (11, 1) == 2, "shift: wraps upward");
    CHECK (semitonesBetween (1, 11) == -2, "shift: wraps downward");
    CHECK (semitonesBetween (-1, 5) == 0, "shift: unknown key");
}

static int firstAbove (const juce::AudioBuffer<float>& b, float level)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > level) return i;
    return -1;
}

static void testStretch()
{
    auto loop = makeHits();
    CHECK (stretchAndShift (*loop, 1.0, 0.f) == nullptr, "stretch: neutral returns null");

    for (double ratio : { 0.75, 1.25, 2.0 })
    {
        auto out = stretchAndShift (*loop, ratio, 0.f);
        CHECK (out != nullptr && out->length() == juce::roundToInt (loop->length() * ratio), "stretch: length");
        if (out == nullptr) continue;
        const int onset = firstAbove (out->audio, 0.1f);
        CHECK (onset >= 0 && onset < (int) (0.03 * kTestSr), "stretch: first transient stays at the start");
        // fifth hit should land near 4/8 of the new length
        const int at = out->length() / 2;
        CHECK (rmsOf (out->audio, at, 1500) > 3.f * rmsOf (out->audio, at - 2500, 1500),
               "stretch: later transient stays in time");
    }

    auto tone = makeChord ({ 69 }, 1.0);
    auto up = stretchAndShift (*tone, 1.0, 12.f);
    CHECK (up != nullptr && up->length() == tone->length(), "pitch: length unchanged");
    if (up != nullptr)
    {
        int crossings = 0;
        const int a = up->length() / 4, b = a + (int) (0.5 * kTestSr);
        for (int i = a + 1; i < b; ++i)
            if (up->audio.getSample (0, i - 1) < 0.f && up->audio.getSample (0, i) >= 0.f) ++crossings;
        CHECK (std::abs (crossings * 2 - 880) < 20, "pitch: +12 st doubles the frequency");
    }

    // Timing: every hit must start where its slice marker will be (source position x ratio).
    for (const auto& [ratio, semis] : std::initializer_list<std::pair<double, float>> {
             { 0.75, 0.f }, { 0.95, 0.f }, { 1.002, 0.f }, { 1.05, 0.f }, { 1.25, 0.f }, { 1.0, 3.f }, { 1.05, -2.f } })
    {
        auto out = stretchAndShift (*loop, ratio, semis);
        if (out == nullptr) continue;
        double worst = 0.0, sum = 0.0;
        for (int h = 1; h < 8; ++h)
        {
            const int expected = juce::roundToInt (h * loop->length() / 8 * ratio);
            const int from = expected - (int) (0.05 * kTestSr);
            float peak = 0.f;
            for (int i = from; i < expected + (int) (0.05 * kTestSr); ++i)
                peak = juce::jmax (peak, std::abs (out->audio.getSample (0, i)));
            int onset = from;
            while (std::abs (out->audio.getSample (0, onset)) < 0.25f * peak) ++onset;
            const double ms = (onset - expected) * 1000.0 / kTestSr;
            worst = juce::jmax (worst, std::abs (ms));
            sum += ms;
        }
        std::printf ("stretch timing ratio %.3f, %+.0f st: mean %+.2f ms, worst %.2f ms\n", ratio, semis, sum / 7.0, worst);
        CHECK (worst < 3.0, "stretch: hits land on their slice markers");
    }

    CHECK (stretchAndShift (*loop, std::numeric_limits<double>::quiet_NaN(), 0.f) == nullptr
               && stretchAndShift (*loop, std::numeric_limits<double>::infinity(), 0.f) == nullptr
               && stretchAndShift (*loop, 1.5, std::numeric_limits<float>::quiet_NaN()) == nullptr, "stretch: no length or pitch to speak of returns null");

    // At a quarter of the length the output can be complete before the last input sample: that happens when one or
    // two samples are left for the last piece, which depends on the length. Every length of a small window is tried.
    bool lengths = true;
    for (int n = 3085; n < 3097; ++n)   // at 3091 the input is 16385 = 2 pieces of 8192 and one sample
    {
        Sample s;
        s.sampleRate = kTestSr;
        s.audio.setSize (2, n);
        for (int ch = 0; ch < 2; ++ch) s.audio.copyFrom (ch, 0, loop->audio, ch, 0, n);
        const auto out = stretchAndShift (s, 0.25, 0.f);
        lengths = lengths && out != nullptr && out->length() == juce::roundToInt (n * 0.25);
    }
    CHECK (lengths, "stretch: a quarter of the length, whatever is left for the last piece");

    auto a = stretchAndShift (*loop, 1.1, 2.f), b = stretchAndShift (*loop, 1.1, 2.f);
    bool same = a != nullptr && b != nullptr && a->length() == b->length();
    for (int i = 0; same && i < a->length(); ++i)
        same = a->audio.getSample (0, i) == b->audio.getSample (0, i);
    CHECK (same, "stretch: deterministic");
}

// Files whose header or samples are broken. The library reads every file in the user's folder.
static void testReadAudioFile()
{
    const juce::TemporaryFile temp (".wav");
    const auto file = temp.getFile();
    juce::AudioBuffer<float> a (2, 4096);
    a.clear();
    a.setSample (0, 10, 0.5f);
    a.setSample (0, 11, std::numeric_limits<float>::quiet_NaN());
    a.setSample (1, 12, -std::numeric_limits<float>::infinity());
    a.setSample (1, 13, 3.f);
    writeWav (file, a, kTestSr);
    const auto s = readAudioFile (file);
    CHECK (s != nullptr && s->audio.getSample (0, 10) == 0.5f && s->audio.getSample (0, 11) == 0.f
               && s->audio.getSample (1, 12) == 0.f && s->audio.getSample (1, 13) == 3.f,
           "read: NaN and Inf in a float file become silence, the rest is kept");
    CHECK (readAudioFile (file, 4095) == nullptr, "read: reject files over the caller's frame cap");
    const auto capped = readAudioFile (file, 4096);
    CHECK (capped != nullptr && capped->audio.getNumSamples() == 4096
               && capped->audio.getSample (0, 11) == 0.f && capped->audio.getSample (1, 13) == 3.f,
           "read: accept the exact frame cap and sanitize non-finite samples");

    // an 8-bit mono WAV whose header gives this sample rate and length
    auto claim = [&file] (int rate, juce::uint32 samples)
    {
        juce::MemoryOutputStream w;
        w.write ("RIFF", 4);  w.writeInt ((int) (samples + 36));  w.write ("WAVEfmt ", 8);
        w.writeInt (16);      w.writeShort (1);                  w.writeShort (1);
        w.writeInt (rate);    w.writeInt (rate);                 w.writeShort (1);   w.writeShort (8);
        w.write ("data", 4);  w.writeInt ((int) samples);        w.writeRepeatedByte (128, 4096);
        file.replaceWithData (w.getData(), w.getDataSize());
        return readAudioFile (file);
    };
    CHECK (claim (5512, 4096) != nullptr && claim (768000, 4096) != nullptr, "read: the lowest and highest rates in use load");
    CHECK (claim (20000000, 4096) == nullptr && claim (40, 4096) == nullptr, "read: a sample rate no audio has is refused");
    CHECK (claim (20000000, 2300000000u) == nullptr, "read: and so is a length past the range of int");
}

int main()
{
    testSlicing();
    testStereoSlicing();
    testOnsetTiming();
    testTempoAndKey();
    testStretch();
    testReadAudioFile();
    return testResult();
}
