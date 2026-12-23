// Effect and signal-path tests. Headless.
#include "TestUtil.h"
#include "Core/Engine.h"
#include "Core/Patterns.h"
#include "Core/Project.h"
#include "Core/StretchWorker.h"
#include <atomic>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>

using namespace cs;

static std::atomic<bool> counting { false };
static std::atomic<int> allocations { 0 };

void* operator new (std::size_t n)
{
    if (counting) ++allocations;
    if (void* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

using Buffer = juce::AudioBuffer<float>;

// 0.5 s of noise and tone, then silence.
static Buffer burst (int total)
{
    Buffer b (2, total);
    b.clear();
    juce::Random rng (5);
    for (int i = 0; i < juce::jmin (total, (int) (0.5 * kTestSr)); ++i)
    {
        const float v = 0.3f * (float) std::sin (kTwoPi * 220.0 * i / kTestSr) + 0.2f * (rng.nextFloat() * 2.f - 1.f);
        b.setSample (0, i, v);
        b.setSample (1, i, v * 0.8f);
    }
    return b;
}

static void runSlot (FxProcessor& fx, const FxSlot& slot, Buffer& b, int block = 512)
{
    HitList hits;
    hits.add (0);
    for (int pos = 0; pos < b.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, b.getNumSamples() - pos);
        FxContext ctx;
        ctx.bpm = 120.0;
        ctx.position = pos;
        ctx.hits = pos == 0 ? &hits : nullptr;
        counting = true;
        fx.process (slot, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, ctx);
        counting = false;
    }
}

static bool finite (const Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static float difference (const Buffer& a, const Buffer& b)
{
    float worst = 0.f;
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = 0; i < a.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (a.getSample (c, i) - b.getSample (c, i)));
    return worst;
}

static void testEveryMode()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    const int len = (int) (4 * kTestSr);

    for (int t = 1; t < kFxTypes; ++t)
    {
        const auto type = (FxType) t;
        for (int mode = 0; mode < fxModeCount (type); ++mode)
        {
            const juce::String id = juce::String (fxName (type)) + " / " + fxInfo (type, mode).name;
            auto slot = defaultSlot (type, mode);
            slot.p[kMixParam] = 1.f;
            if (type == FxType::Shaper && mode == fxModeCount (type) - 1)
                slot.points = { { 0.f, 0.f }, { 0.5f, 1.f }, { 1.f, 0.f } };
            auto check = [&] (bool ok, const char* what) { CHECK (ok, (id + ": " + what).toRawUTF8()); };

            Buffer silence (2, 44100);
            silence.clear();
            fx.reset();
            runSlot (fx, slot, silence);
            check (silence.getMagnitude (0, silence.getNumSamples()) < 1.0e-6f, "silence in, silence out");

            const auto dry = burst (len);
            auto wet = dry;
            fx.reset();
            runSlot (fx, slot, wet);
            check (finite (wet) && wet.getMagnitude (0, len) < 8.f, "finite and bounded");
            check (difference (wet, dry) > 0.01f, "does something");
            // cathedral and shimmer ring longest
            check (wet.getMagnitude (len - 4410, 4410) < 0.06f, "tail decays");

            auto again = dry;
            fx.reset();
            runSlot (fx, slot, again, 173);
            check (difference (again, wet) < 2.0e-3f, "independent of block size");

            auto bypass = dry;
            auto offSlot = slot;
            offSlot.on = false;
            runSlot (fx, offSlot, bypass);
            check (difference (bypass, dry) == 0.f, "bypass is transparent");

            bool extremesOk = true;
            for (float v : { 0.f, 1.f })
            {
                auto s = slot;
                s.p.fill (v);
                auto b = burst (len / 2);
                fx.reset();
                runSlot (fx, s, b);
                extremesOk = extremesOk && finite (b) && b.getMagnitude (0, b.getNumSamples()) < 40.f;
            }
            check (extremesOk, "extreme knobs stay finite");

            bool named = fxModeCount (type) > 0;
            for (int p = 0; p < kFxParams; ++p)
                if (fxInfo (type, mode).params[(size_t) p].name != nullptr)
                    named = named && fxValueText (type, mode, p, 0.5f).isNotEmpty();
            check (named, "knobs have value text");
        }
    }

    auto empty = defaultSlot (FxType::None);
    auto b = burst (4096);
    const auto dry = b;
    runSlot (fx, empty, b);
    CHECK (difference (b, dry) == 0.f, "empty slot is transparent");

    // dry stays at unity on a half-mixed delay
    auto slot = defaultSlot (FxType::Delay);
    slot.p[kMixParam] = 0.3f;
    fx.reset();
    auto m = burst (2000);
    const auto md = m;
    runSlot (fx, slot, m);
    CHECK (difference (m, md) < 1.0e-6f, "delay mix keeps the dry signal until the first echo");
}

static Project engineProject()
{
    Project pr = makeDefaultProject();
    auto& l = pr.loops[0];
    auto audio = makeHits();
    l.source = audio;
    l.id = 1;
    l.end = audio->length();
    for (int i = 0; i < 8; ++i)
        l.starts.push_back (i * audio->length() / 8);
    juce::Random rng (2);
    pr.pattern.lengthLocked = true;
    patterns::applyPreset (pr, 1, rng);      // eighths
    for (auto& c : pr.pattern.cells)
        c.bus1 = c.bus2 = true;
    return pr;
}

static Buffer runEngine (Engine& e, const Project& pr, const Macros& m, int total, int block,
                         double bpm = 120.0, double startPpq = 0.0)
{
    Buffer b (2, total);
    b.clear();
    const juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        Transport t;
        t.playing = true;
        t.bpm = bpm;
        t.ppq = startPpq + pos * bpm / 60.0 / kTestSr;
        counting = true;
        e.process (pr, m, t, midi, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n);
        counting = false;
    }
    return b;
}

static void testEngine()
{
    const int bar = 88200;
    auto engine = std::make_unique<Engine>();
    engine->prepare (kTestSr);
    auto fresh = [&] (const Project& pr, const Macros& m, int total, int block)
    {
        engine->reset();
        return runEngine (*engine, pr, m, total, block);
    };

    auto pr = engineProject();
    const auto withFx = fresh (pr, {}, bar, 512);
    CHECK (finite (withFx) && withFx.getMagnitude (0, bar) > 0.1f, "engine: plays");

    auto bare = pr;
    for (auto& c : bare.chains) c = FxChain {};
    const auto noFx = fresh (bare, {}, bar, 512);
    CHECK (difference (withFx, noFx) > 0.01f, "engine: send effects are heard");

    auto noSend = bare;
    for (auto& c : noSend.pattern.cells) c.bus1 = c.bus2 = false;
    CHECK (difference (fresh (noSend, {}, bar, 512), noFx) == 0.f, "engine: an empty bus adds nothing");

    auto quiet = pr;
    quiet.chains[0].level = quiet.chains[1].level = 0.f;
    CHECK (difference (fresh (quiet, {}, bar, 512), noFx) < 1.0e-6f, "engine: bus level 0 removes the sends");

    Macros trims;
    trims.busReturn = { 0.f, 0.f };
    CHECK (difference (fresh (pr, trims, bar, 97), noFx) < 1.0e-6f, "returns: both off, dry only");
    trims.busReturn = { 0.35f, 0.7f };
    auto scaled = pr;
    for (size_t bus = 0; bus < 2; ++bus)
        scaled.chains[bus].level *= trims.busReturn[bus];
    CHECK (difference (fresh (pr, trims, bar, 512), fresh (scaled, {}, bar, 512)) < 1.0e-6f,
           "returns: independent trims multiply the saved levels");
    CHECK (difference (renderMix (pr, trims, kTestSr, 120.0, 1, 0.0), fresh (scaled, {}, bar, 512)) < 1.0e-5f,
           "returns: bounce uses the same gains as playback");

    // Switch off both returns in the middle of a ringing effect. The first
    // 5 ms must interpolate wet to dry equally on both channels.
    engine->reset();
    const int at = 22050, count = 1088;
    runEngine (*engine, pr, {}, at, 512);
    trims.busReturn = { 0.f, 0.f };
    const auto ramp = runEngine (*engine, pr, trims, count, 97, 120.0, 1.0);
    const int fade = (int) (0.005 * kTestSr);
    float error = 0.f, wetPeak = 0.f;
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < count; ++i)
        {
            const float drySample = noFx.getSample (channel, at + i);
            const float wetSample = withFx.getSample (channel, at + i) - drySample;
            if (i < fade) wetPeak = juce::jmax (wetPeak, std::abs (wetSample));
            const float expected = drySample + wetSample * juce::jmax (0.f, 1.f - (float) (i + 1) / (float) fade);
            error = juce::jmax (error, std::abs (ramp.getSample (channel, i) - expected));
        }
    CHECK (wetPeak > 1.0e-4f && error < 1.0e-4f, "returns: 5 ms ramp across short host blocks");

    Macros quietOut;
    quietOut.outGainDb = -6.0206f;
    auto half = fresh (bare, quietOut, bar, 512);
    half.applyGain (2.f);
    CHECK (difference (half, noFx) < 1.0e-4f, "engine: output gain");

    // every effect type in use at once, all random macros on
    auto all = pr;
    int t = 1;
    for (int c = 0; c < kChains; ++c)
        for (int s = 0; s < kFxSlots && t < kFxTypes; ++s)
            all.chains[(size_t) c].slots[(size_t) s] = defaultSlot ((FxType) t++, 0, c < 2);
    all.guide = { GuideType::House, 0.f, 0.7f };
    Macros wild;
    wild.nudge = 0.5f;
    wild.rndPitch = 0.3f;
    auto heavy = all;                                    // plus the longest convolution on top
    heavy.chains[2].slots[3] = defaultSlot (FxType::Reverb, fxModeCount (FxType::Reverb) - 1);
    heavy.chains[2].slots[3].p[reverbp::impulse] = impulseValue (ImpulseResponses::kCount - 1);   // Cathedral
    const auto started = juce::Time::getMillisecondCounterHiRes();
    fresh (heavy, wild, 4 * bar, 512);
    const double load = (juce::Time::getMillisecondCounterHiRes() - started) / (4.0 * bar / kTestSr * 10.0);
    std::printf ("full rack load: %.1f %% of one core at %.0f Hz\n", load, kTestSr);
    CHECK (load < 60.0, "engine: faster than real time with margin");
    const auto a = fresh (all, wild, 2 * bar, 512);
    const auto b = fresh (all, wild, 2 * bar, 97);
    const auto c = fresh (all, wild, 2 * bar, 2048);
    CHECK (finite (a) && a.getMagnitude (0, 2 * bar) < 8.f, "engine: full rack stays bounded");
    CHECK (difference (a, b) < 2.0e-3f && difference (a, c) < 2.0e-3f, "engine: full rack independent of block size");

    // duck pushes the whole sampler output down at each kick
    auto ducked = bare;
    ducked.guide = { GuideType::Kick, -60.f, 1.f };      // guide itself muted
    const auto d = fresh (ducked, {}, bar, 512);
    CHECK (rmsOf (d, 200, 800) < 0.2f * rmsOf (noFx, 200, 800), "engine: duck");

    const auto offline = renderMix (pr, {}, kTestSr, 120.0, 2, 1.0);
    CHECK (offline.getNumSamples() == 2 * bar + (int) kTestSr, "render: length");
    auto live = fresh (pr, {}, 2 * bar, 512);
    Buffer head (2, 2 * bar);
    for (int ch = 0; ch < 2; ++ch) head.copyFrom (ch, 0, offline, ch, 0, 2 * bar);
    CHECK (difference (head, live) < 1.0e-5f, "render: matches playback");
    CHECK (offline.getMagnitude (2 * bar + 200, 8000) > 1.0e-4f, "render: effect tail is kept");

    auto guided = pr;
    guided.guide = { GuideType::House, 0.f, 1.f };
    CHECK (difference (renderMix (guided, {}, kTestSr, 120.0, 1, 0.0), renderMix (pr, {}, kTestSr, 120.0, 1, 0.0)) == 0.f,
           "render: no guide, no duck");

    // effects asleep through 5 s of silence wake up as if fresh
    engine->reset();
    Buffer block (2, 512);
    const juce::MidiBuffer none;
    for (int pos = 0; pos < (int) (5 * kTestSr); pos += 512)
        engine->process (pr, {}, Transport {}, none, block.getWritePointer (0), block.getWritePointer (1), 512);
    const auto woken = runEngine (*engine, pr, {}, bar, 512);
    CHECK (difference (woken, fresh (pr, {}, bar, 512)) < 1.0e-6f, "engine: sleeping effects wake up clean");
}

// CPU of the engine with nothing to do: stopped, and playing with nothing sent to the buses.
static void testIdleCost()
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (kTestSr);
    const juce::MidiBuffer midi;
    Buffer b (2, 512);
    constexpr double seconds = 20.0;
    const int total = (int) (seconds * kTestSr);

    auto measure = [&] (const Project& pr, bool playing)
    {
        engine->reset();
        float peak = 0.f;
        const auto started = juce::Time::getMillisecondCounterHiRes();
        for (int pos = 0; pos < total; pos += 512)
        {
            Transport t;
            t.playing = playing;
            t.bpm = 120.0;
            t.ppq = pos * 2.0 / kTestSr;
            engine->process (pr, {}, t, midi, b.getWritePointer (0), b.getWritePointer (1), 512);
            peak = juce::jmax (peak, b.getMagnitude (0, 512));
        }
        return std::make_pair ((juce::Time::getMillisecondCounterHiRes() - started) / (seconds * 10.0), peak);
    };

    const auto stopped = measure (makeDefaultProject(), false);
    std::printf ("idle load, stopped: %.3f %% of one core\n", stopped.first);
    CHECK (stopped.second == 0.f, "idle: a stopped engine is silent");

    auto noSends = engineProject();
    for (auto& c : noSends.pattern.cells) c.bus1 = c.bus2 = false;
    const auto playing = measure (noSends, true);
    std::printf ("load, playing without sends: %.3f %% of one core\n", playing.first);
    CHECK (playing.second > 0.1f, "idle: playing without sends still plays");
}

// A continuous vocal-like loop in one long cell, cut into parts on and off the beat, renders like
// the uncut cell: as recorded and time-stretched.
static void testCutIsSeamless()
{
    const double bpm = 152.0;
    const int len = (int) std::round (2 * 4 * 60.0 / bpm * kTestSr);   // two bars
    auto s = std::make_shared<Sample>();
    s->sampleRate = kTestSr;
    s->audio.setSize (2, len);
    juce::Random rng (11);
    float env = 0.f;
    int next = 0;
    double f = 200.0, ph = 0.0;
    for (int i = 0; i < len; ++i)
    {
        if (i >= next) { env = 1.f; next = i + (int) ((0.08 + 0.22 * rng.nextFloat()) * kTestSr); f = 150.0 + 300.0 * rng.nextFloat(); }
        env = 0.25f + (env - 0.25f) * 0.9995f;   // syllables that never go quiet
        ph += f / kTestSr;
        const float v = env * 0.5f * (float) std::sin (kTwoPi * ph);
        s->audio.setSample (0, i, v);
        s->audio.setSample (1, i, v);
    }

    for (const double host : { 152.0, 150.0 })            // as recorded, and time-stretched
    {
        SharedProject sp;
        sp.setLoop (0, "vocal", s, bpm, 0);
        auto settings = sp.snapshot().loops[0].slicing;
        settings.mode = SliceMode::OneShot;                // the whole loop is one slice
        sp.reslice (0, settings);
        sp.edit ([] (Project& p)
        {
            patterns::clearSequence (p);
            p.pattern.bars = 2;
            p.pattern.division = 16;
            p.pattern.swing = 0.f;
            Cell c;
            c.length = p.pattern.totalSteps();
            c.pid = 0;
            p.pattern.pids.push_back ({ 0, 0 });
            p.pattern.cells.push_back (c);
        });
        StretchWorker worker (sp);
        worker.update (host);
        const auto whole = renderMix (sp.snapshot(), {}, kTestSr, host, 1, 0.0);

        sp.edit ([host] (Project& p)
        {
            for (int step : { 3, 8, 13, 16, 21, 27 })
                patterns::cutCell (p, patterns::cellAt (p.pattern, step), step, host);
        });
        worker.update (host);
        const auto pr = sp.snapshot();
        const auto parts = renderMix (pr, {}, kTestSr, host, 1, 0.0);

        int longest = 0, run = 0;
        double error = 0.0, level = 0.0;
        for (int i = 0; i < parts.getNumSamples(); ++i)
        {
            run = std::abs (parts.getSample (0, i)) < 1.0e-3f ? run + 1 : 0;
            longest = juce::jmax (longest, run);
            const double d = parts.getSample (0, i) - whole.getSample (0, i);
            error += d * d;
            level += (double) whole.getSample (0, i) * whole.getSample (0, i);
        }
        const double relative = std::sqrt (error / juce::jmax (1.0e-9, level));
        std::printf ("cut into %d parts, host %.0f bpm: longest quiet run %.2f ms, difference from the uncut cell %.1f dB\n",
                     (int) pr.pattern.cells.size(), host, longest * 1000.0 / kTestSr, juce::Decibels::gainToDecibels (relative, -200.0));
        CHECK (pr.pattern.cells.size() == 7 && (pr.loops[0].processed == nullptr) == (host == bpm),
               "cut: seven parts; the stretched audio plays when the host tempo differs");
        // what is left is the hit landing on a whole sample: up to one sample after the cut
        CHECK (longest < (int) (0.001 * kTestSr) && relative < 0.05, "cut: a continuous loop cut into parts plays back unbroken");
    }
}

// A cell's pitch is heard in the bounce, on the time-stretched audio too.
static void testCellPitchIsHeard()
{
    auto tone = makeChord ({ 57 }, 2.0);                 // A3, 220 Hz
    for (const double host : { 120.0, 100.0 })           // the loop's own tempo, and stretched
    {
        SharedProject sp;
        sp.setLoop (0, "tone", tone, 120.0, 9);
        auto settings = sp.snapshot().loops[0].slicing;
        settings.mode = SliceMode::Fixed;
        settings.fixedCount = 4;
        sp.reslice (0, settings);
        sp.edit ([] (Project& p)
        {
            patterns::clearSequence (p);
            p.pattern.bars = 1;
            for (int i = 0; i < 4; ++i)                  // the four slices on the beats, where they were recorded
            {
                Cell c;
                c.start = 4 * i;
                c.length = 4;
                c.pid = i;
                p.pattern.pids.push_back ({ 0, i });
                p.pattern.cells.push_back (c);
            }
            p.pattern.cells[1].pitch = 12;
        });
        StretchWorker worker (sp);
        worker.update (host);
        const auto pr = sp.snapshot();
        const auto out = renderMix (pr, {}, kTestSr, host, 1, 0.0);

        // count rising zero crossings over 0.1 s inside the first two cells
        const double beat = 60.0 / host * kTestSr;
        auto hz = [&] (double startBeat)
        {
            const int a = (int) (startBeat * beat + 0.1 * beat), b = a + (int) (0.1 * kTestSr);
            int n = 0;
            for (int i = a + 1; i < b; ++i)
                if (out.getSample (0, i - 1) < 0.f && out.getSample (0, i) >= 0.f) ++n;
            return n * 10.0;
        };
        const double plain = hz (0.0), raised = hz (1.0);    // four slices of one beat each
        std::printf ("cell pitch at %.0f bpm: cell 1 %.0f Hz, cell 2 (+12 st) %.0f Hz\n", host, plain, raised);
        CHECK (std::abs (plain - 220.0) < 20.0 && std::abs (raised - 440.0) < 30.0, "a cell's pitch is heard in the sequence");
    }
}

// A saved slot whose mode this build does not have (a newer version's) plays as the last mode. It was
// reset on every block, which wiped a delay's echoes.
static void testModeOutOfRange()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    const int len = (int) (2 * kTestSr);
    auto last = defaultSlot (FxType::Delay, fxModeCount (FxType::Delay) - 1);
    last.p[kMixParam] = 1.f;
    auto past = last;
    past.mode = fxModeCount (FxType::Delay);
    auto a = burst (len), b = burst (len);
    fx.reset();
    runSlot (fx, last, a);
    fx.reset();
    runSlot (fx, past, b);
    CHECK (a.getMagnitude (len / 2, len / 2) > 0.01f && difference (a, b) < 1.0e-6f,
           "fx: a mode past the last one plays as the last mode");
}

// Host tempos outside 20..400 BPM: the chunks inside a big host block sit where the host's own tempo
// puts them, so the block size changes nothing.
static void testExtremeHostTempo()
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (kTestSr);
    const auto pr = engineProject();
    for (const double bpm : { 450.0, 15.0 })
    {
        const int total = (int) (3 * kTestSr);
        engine->reset();
        const auto small = runEngine (*engine, pr, {}, total, 512, bpm);
        engine->reset();
        const auto big = runEngine (*engine, pr, {}, total, 2048, bpm);
        CHECK (small.getMagnitude (0, total) > 0.1f && difference (small, big) < 2.0e-3f,
               bpm > 400.0 ? "engine: 450 BPM from the host, any block size" : "engine: 15 BPM from the host, any block size");
    }
}

// A bounce from a later lap is what the engine plays there: Chance, Nudge, Rnd Pitch, Glitch and
// Grains all choose by song position.
static void testRenderFromLap()
{
    auto pr = engineProject();
    pr.chains[0].slots[1] = defaultSlot (FxType::Glitch, 0, true);
    pr.chains[1].slots[1] = defaultSlot (FxType::Grains, 0, true);
    Macros m;
    m.chance = 0.5f;
    m.nudge = 0.3f;
    m.rndPitch = 0.3f;
    const double lapPpq = pr.pattern.totalSteps() * pr.pattern.ppqPerStep();
    const double from = 3 * lapPpq;
    const int lap = (int) std::lround (lapPpq * 60.0 / 120.0 * kTestSr);

    auto engine = std::make_unique<Engine>();
    engine->prepare (kTestSr);
    const auto live = runEngine (*engine, pr, m, lap, 512, 120.0, from);
    const auto bounce = renderMix (pr, m, kTestSr, 120.0, 1, 0.0, from);
    const auto fromTop = renderMix (pr, m, kTestSr, 120.0, 1, 0.0);
    CHECK (bounce.getNumSamples() == lap && live.getMagnitude (0, lap) > 0.1f && difference (live, bounce) < 1.0e-5f
               && difference (live, fromTop) > 0.01f,
           "render: a bounce from a later lap matches what played there");
}

// Grains spawn by song position: a slot started part way through (a bounce from bar 17 starts fresh)
// spawns the same grains as one that ran from the top, once its history has filled.
static void testGrainsFollowPosition()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fromTop, fresh;
    fromTop.prepare (kTestSr, irs);
    fresh.prepare (kTestSr, irs);
    const int total = (int) (6 * kTestSr), late = (int) (2 * kTestSr) + 123, compareFrom = (int) (4 * kTestSr);

    Buffer input (2, total);
    juce::Random rng (9);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < total; ++i)
            input.setSample (c, i, 0.3f * (rng.nextFloat() * 2.f - 1.f));

    for (int mode = 0; mode < 2; ++mode)   // Sync off, on
    {
        auto slot = defaultSlot (FxType::Grains);
        slot.p[grainp::sync] = (float) mode;
        slot.p[1] = 0.6f;                 // spawn jitter
        slot.p[6] = 0.f;                  // no feedback: the history is only the input
        slot.p[kMixParam] = 1.f;
        auto run = [&] (FxProcessor& fx, Buffer& b, int from)
        {
            fx.reset();
            for (int pos = from; pos < total; pos += 512)
            {
                const int n = juce::jmin (512, total - pos);
                FxContext ctx;
                ctx.bpm = 120.0;
                ctx.position = pos;
                fx.process (slot, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, ctx);
            }
        };
        auto a = input, b = input;
        run (fromTop, a, 0);
        run (fresh, b, late);
        float worst = 0.f;
        for (int c = 0; c < 2; ++c)
            for (int i = compareFrom; i < total; ++i)
                worst = juce::jmax (worst, std::abs (a.getSample (c, i) - b.getSample (c, i)));
        CHECK (worst < 1.0e-5f, mode == 0 ? "grains (Free): spawns follow the song position" : "grains (Sync): spawns follow the song position");
    }
}

// Glitch, 1.10: one mode; the Sync button chooses a note value or events a second.
static void testGlitchSync()
{
    auto g = defaultSlot (FxType::Glitch);
    CHECK (fxModeCount (FxType::Glitch) == 1 && g.p[glitchp::sync] == 1.f, "glitch: one mode, Sync on by default");
    CHECK (fxValueText (g, glitchp::rate, 0.f) == "1/32", "glitch: Sync rate as a note value");
    g.p[glitchp::sync] = 0.f;
    CHECK (fxValueText (g, glitchp::rate, 0.f) == "1 Hz" && fxValueText (g, glitchp::rate, 1.f) == "16 Hz",
           "glitch: Sync off, rate in events a second");
}

// 1.13.4: the place inside an event comes from the song position, so a DAW that loops inside an event, or
// slows down, never makes it louder than what goes in.
static void testGlitchLevel()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    const auto tone = [] (Buffer& b, int from)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (c, i, 0.5f * (float) std::sin (kTwoPi * 110.0 * (from + i) / kTestSr));
    };
    for (int action = glitchp::stutter; action <= glitchp::octave; ++action)
        for (const bool looping : { true, false })
        {
            FxProcessor fx;
            fx.prepare (kTestSr, irs, 5);
            auto slot = defaultSlot (FxType::Glitch);
            for (int k = glitchp::stutter; k <= glitchp::octave; ++k) slot.p[k] = k == action ? 1.f : 0.f;
            slot.p[glitchp::mix] = 1.f;
            slot.p[glitchp::rate] = 10.f / 11.f;                    // 1/2
            float peak = 0.f;
            int64_t at = 0;
            const int beat = (int) (kTestSr * 0.5), block = 490;
            for (int k = 0; k < 900; ++k)
            {
                Buffer b (2, block);
                tone (b, k * block);
                FxContext ctx;
                ctx.bpm = looping ? 120.0 : 120.0 - 20.0 * k / 900.0;
                ctx.position = at;
                fx.process (slot, b.getWritePointer (0), b.getWritePointer (1), block, ctx);
                peak = juce::jmax (peak, b.getMagnitude (0, block));
                at += block;
                if (looping && at + block > beat) at = 0;           // the DAW loops one beat, half an event
            }
            CHECK (peak > 0.1f && peak < 0.51f, looping ? "glitch: a loop inside an event is no louder than the input"
                                                        : "glitch: slowing down is no louder than the input");
        }
}

// 1.13.4: synced notes stay on the beat: exactly the note, or half of it as often as the buffer needs.
static void testSyncedNotes()
{
    static constexpr double kBeats[] { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75, 1.0, 1.5, 2.0, 4.0 };
    auto slot = defaultSlot (FxType::Glitch);
    bool onBeat = true;
    for (const double sr : { 44100.0, 48000.0, 96000.0 })
        for (const double bpm : { 20.0, 60.0, 97.0, 120.0, 174.0, 400.0 })
            for (int note = 0; note < 12; ++note)
            {
                slot.p[glitchp::rate] = (float) note / 11.f;
                const double whole = kBeats[note] * 60.0 / bpm * sr, times = whole / glitchPeriod (slot, sr, bpm);
                onBeat = onBeat && std::abs (std::log2 (times) - std::round (std::log2 (times))) < 1.0e-9;
            }
    CHECK (onBeat, "glitch: every synced note is on the beat at every tempo");
    slot.p[glitchp::rate] = 1.f;
    CHECK (std::abs (glitchPeriod (slot, kTestSr, 120.0) - 2.0 * kTestSr) < 1.0e-6, "glitch: 1 Bar at 120 BPM is a bar");

    ImpulseResponses irs;
    irs.prepare (kTestSr);
    for (const auto& [bpm, seconds] : { std::pair (120.0, 2.0), std::pair (60.0, 4.0), std::pair (50.0, 2.4) })
    {
        FxProcessor fx;
        fx.prepare (kTestSr, irs);
        auto echo = defaultSlot (FxType::Delay, 0);
        echo.p[delayp::sync] = echo.p[delayp::time] = echo.p[kMixParam] = 1.f;   // 1 Bar
        echo.p[delayp::feedback] = echo.p[delayp::flutter] = 0.f;
        Buffer b (2, (int) (5 * kTestSr));
        b.clear();
        b.setSample (0, 0, 1.f);
        b.setSample (1, 0, 1.f);
        for (int pos = 0; pos < b.getNumSamples(); pos += 512)
        {
            FxContext ctx;
            ctx.bpm = bpm;
            ctx.position = pos;
            fx.process (echo, b.getWritePointer (0, pos), b.getWritePointer (1, pos), juce::jmin (512, b.getNumSamples() - pos), ctx);
        }
        int peak = 0;
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (std::abs (b.getSample (0, i)) > std::abs (b.getSample (0, peak))) peak = i;
        CHECK (b.getMagnitude (0, b.getNumSamples()) > 0.1f && std::abs (peak - seconds * kTestSr) <= 1.0, "delay: 1 Bar lands on the beat");
    }
}

// The schedule the editor draws is the one the audio plays: an event without an action passes the input, once the
// event before it has faded out (a 1 ms time constant: under float's last bit within 20 ms).
static void testGlitchSchedule()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs, 5);
    auto slot = defaultSlot (FxType::Glitch);
    slot.p[glitchp::stutter] = 0.4f;
    slot.p[glitchp::drop] = 0.2f;
    slot.p[glitchp::reverse] = 0.2f;
    slot.p[glitchp::octave] = 0.1f;
    slot.p[glitchp::mix] = 1.f;
    // 97 BPM: an event is no whole number of samples; a long way into the song it is still on the beat (1.13.4)
    const double period = glitchPeriod (slot, kTestSr, 97.0);
    const int events = 64, first = 20000, total = (int) (period * events);
    const auto startOf = [&] (int e) { return (int) ((int64_t) std::ceil ((first + e) * period) - (int64_t) std::ceil (first * period)); };
    Buffer in (2, total);
    juce::Random rng (3);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < total; ++i)
            in.setSample (c, i, 0.3f * (rng.nextFloat() * 2.f - 1.f));
    auto out = in;
    for (int pos = 0; pos < total; pos += 512)
    {
        FxContext ctx;
        ctx.bpm = 97.0;
        ctx.position = (int64_t) std::ceil (first * period) + pos;
        fx.process (slot, out.getWritePointer (0, pos), out.getWritePointer (1, pos), juce::jmin (512, total - pos), ctx);
    }
    int right = 0, quiet = 0, busy = 0;
    for (int e = 1; e < events - 1; ++e)
    {
        float worst = 0.f;
        const int action = glitchAction (slot, first + e, 5);
        for (int i = startOf (e) + (action == 0 ? (int) (0.02 * kTestSr) : 0); i < startOf (e + 1); ++i)
            worst = juce::jmax (worst, std::abs (out.getSample (0, i) - in.getSample (0, i)));
        (action == 0 ? quiet : busy)++;
        if ((action == 0) == (worst == 0.f)) ++right;
    }
    CHECK (period > 64 && quiet > 4 && busy > 4 && right == events - 2, "glitch: the shared schedule is what plays");
}

// The display carries the song position, the tempo and the rate the editor draws Glitch and Grains from.
static void testDisplayPosition()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs, 2);
    Buffer b (2, 512);
    b.clear();
    FxContext ctx;
    ctx.bpm = 97.0;
    ctx.position = 48000;
    fx.process (defaultSlot (FxType::Glitch), b.getWritePointer (0), b.getWritePointer (1), 512, ctx);
    const auto& d = fx.display();
    CHECK (d.position.load() == 48000.0 && d.bpm.load() == 97.f && d.sampleRate.load() == (float) kTestSr,
           "display: the song position, tempo and sample rate of the block");
    fx.rest();
    CHECK (d.position.load() < 0.0, "display: no position while resting");
    CHECK (fxSeed (1, 2) == kFxSlots + 2, "the seed of a slot is its place in the rack");
}

// Grains, 1.10: one mode; Rate, Rnd, Size, Rnd, Pitch, Oct, Feedback, Mix, Sync, Duck, Time.
static void testGrainsParams()
{
    auto g = defaultSlot (FxType::Grains);
    const char* want[] { "Rate", "Rnd", "Size", "Rnd", "Pitch", "Oct", "Feedback", "Mix", "Sync", "Duck", "Time" };
    bool names = fxModeCount (FxType::Grains) == 1;
    for (int i = 0; i < 11; ++i)
        names = names && fxParam (g, i).name != nullptr && juce::String (fxParam (g, i).name) == want[i];
    CHECK (names, "grains: one mode and the original's knobs");
    CHECK (g.p[grainp::sync] == 1.f && g.p[grainp::duck] == 0.f && fxValueText (g, grainp::time, 0.588f) == "150 ms"
               && fxValueText (g, grainp::time, 0.f) == "10 ms" && fxValueText (g, grainp::time, 1.f) == "1000 ms",
           "grains: Sync on, Duck 0, Time 10-1000 ms");
    CHECK (fxValueText (g, grainp::rate, 0.f) == "1/32", "grains: Sync rate as a note value");
    g.p[grainp::sync] = 0.f;
    CHECK (fxValueText (g, grainp::rate, 0.f) == "60 Hz" && fxValueText (g, grainp::rate, 1.f) == "2 Hz",
           "grains: Sync off, rate in grains a second");
}

static FxSlot quietGrains()   // one pitch, no feedback, all wet
{
    auto g = defaultSlot (FxType::Grains);
    g.p[grainp::pitch] = 0.5f;
    g.p[grainp::octave] = 0.f;
    g.p[grainp::feedback] = 0.f;
    g.p[grainp::sizeRnd] = 0.f;
    g.p[grainp::mix] = 1.f;
    return g;
}

// Time: how far back a grain may start reading. A burst at the start is out of reach of a 10 ms Time a
// moment later, and within reach of a 1000 ms one.
static void testGrainsTime()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    double late[2] {};
    for (int k = 0; k < 2; ++k)
    {
        FxProcessor fx;
        fx.prepare (kTestSr, irs, 3);
        auto g = quietGrains();
        g.p[grainp::sync] = 0.f;
        g.p[grainp::rate] = 0.f;          // 60 grains a second
        g.p[grainp::size] = 0.1f;
        g.p[grainp::time] = k == 0 ? 0.f : 1.f;
        const int total = (int) kTestSr;
        Buffer b (2, total);
        b.clear();
        for (int i = 0; i < (int) (0.1 * kTestSr); ++i) b.setSample (0, i, 0.8f), b.setSample (1, i, 0.8f);
        runSlot (fx, g, b);
        for (int i = (int) (0.2 * kTestSr); i < total; ++i) late[k] += std::abs (b.getSample (0, i));
    }
    CHECK (late[0] == 0.0 && late[1] > 0.01, "grains: Time sets how far back the grains reach");
}

// Duck: a loud dry signal pushes the grains down.
static void testGrainsDuck()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    double rms[2] {};
    for (int k = 0; k < 2; ++k)
    {
        FxProcessor fx;
        fx.prepare (kTestSr, irs, 3);
        auto g = quietGrains();
        g.p[grainp::duck] = (float) k;
        const int total = (int) kTestSr;
        Buffer b (2, total);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < total; ++i) b.setSample (c, i, 0.5f * (float) std::sin (kTwoPi * 200.0 * i / kTestSr));
        runSlot (fx, g, b);
        for (int i = total / 2; i < total; ++i) rms[k] += (double) b.getSample (0, i) * b.getSample (0, i);
    }
    CHECK (rms[0] > 0.0 && rms[1] < rms[0] * 0.25, "grains: Duck 100 % lowers the grains under a loud input");
}

// The shared schedule is where the audio spawns: a grain reading a steady input starts at its start + 1.
static void testGrainSchedule()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs, 5);
    auto g = quietGrains();
    g.p[grainp::rate] = 8.f / 11.f;       // 1/4: one grain every 0.5 s at 120 BPM
    g.p[grainp::rateRnd] = 0.7f;
    g.p[grainp::size] = 0.f;              // 10 ms: grains never overlap
    const int total = (int) (5 * kTestSr);
    Buffer b (2, total);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < total; ++i) b.setSample (c, i, 1.f);
    runSlot (fx, g, b);
    const double interval = grainInterval (g, kTestSr, 120.0);
    int right = 0, moved = 0;
    for (int64_t slot = 1; slot < 8; ++slot)
    {
        const auto e = grainAt (g, slot, 5, interval, kTestSr);
        const bool starts = b.getSample (0, (int) e.start) == 0.f && b.getSample (0, (int) e.start + 1) != 0.f
                         && b.getSample (0, (int) e.start - 1) == 0.f;
        right += starts ? 1 : 0;
        moved += e.start != (int64_t) std::ceil ((double) slot * interval) ? 1 : 0;
        CHECK (e.length >= 64 && e.semis == 0.f, "grains: a grain's length and pitch");
    }
    CHECK (std::abs (interval - 0.5 * kTestSr) < 1.0 && right == 7 && moved > 3, "grains: the shared schedule is where grains start");
}

// A slot as a 1.9 project (version 4) saved it, loaded by this build.
static FxSlot slotFrom19 (const char* values)
{
    juce::ValueTree old ("PROJECT");
    old.setProperty ("version", 4, nullptr);
    juce::ValueTree chain ("CHAIN");
    chain.setProperty ("index", 0, nullptr);
    chain.setProperty ("s0", values, nullptr);
    old.appendChild (chain, nullptr);
    SharedProject sp;
    sp.fromValueTree (old);
    return sp.project.chains[0].slots[0];
}

// The sound of a slot over 4 s of tone and noise at 120 BPM, seed 5, as two numbers: the energy, and a
// sum weighted by a pseudo-random pattern of the sample index (it changes when anything moves in time).
static std::pair<double, double> fingerprint (const FxSlot& slot)
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs, 5);
    const int total = (int) (4 * kTestSr);
    Buffer b (2, total);
    juce::Random rng (11);
    for (int i = 0; i < total; ++i)
    {
        const float v = 0.3f * (float) std::sin (kTwoPi * 330.0 * i / kTestSr) + 0.2f * (rng.nextFloat() * 2.f - 1.f);
        b.setSample (0, i, v);
        b.setSample (1, i, -0.7f * v);
    }
    runSlot (fx, slot, b);
    double energy = 0.0, shape = 0.0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < total; ++i)
        {
            const double x = b.getSample (c, i);
            energy += x * x;
            shape += x * (double) ((int64_t) i * 7919 % 1009 - 504);
        }
    return { energy, shape };
}

// 1.10 turns Glitch's and Grains' Free / Sync modes into a Sync button and adds Grains' Duck and Time:
// a slot from 1.9 plays what it played. The numbers were taken from the 1.9 code (commit 8c482b1).
// "glitch Free" is from 1.13.4: an event is no longer rounded to whole samples, which drifted off the beat.
// With the rounding put back it gave the 1.9 numbers (12133.4321, -1495.43565).
// Both Glitch numbers changed again after 1.13.4, for two clicks taken out and nothing else: the 1 ms back to the
// input after an event, and the fade where octave up starts its loop again (A-2 and A-3 of
// docs/review-antigravity.md). Before them: Free 12132.1732, -3633.92552; Sync (as in 1.9) 11814.8613, -200.507652.
static void testSameSoundAs19()
{
    struct Case { const char* name; const char* values; double energy, shape; };
    const Case cases[] {
        { "glitch Free", "6,0,1,0.4,0.2,0.2,0.1,0.45,0,0,1,0,0,0,0", 12120.4936, -3652.73421 },   // see above
        { "glitch Sync", "6,1,1,0.4,0.2,0.2,0.1,0.45,0,0,1,0,0,0,0", 11803.553, -221.416337 },    // see above
        { "grains Free", "7,0,1,0.3,0.4,0.35,0.3,0.5,0.4,0.3,0.8,0,0,0,0", 3869.5873, 6402.44144 },
        { "grains Sync", "7,1,1,0.3,0.4,0.35,0.3,0.5,0.4,0.3,0.8,0,0,0,0", 1523.15129, 4512.83516 },
    };
    for (const auto& c : cases)
    {
        const auto f = fingerprint (slotFrom19 (c.values));
        std::printf ("  %s: energy %.9g shape %.9g\n", c.name, f.first, f.second);
        // Grains' Time (150 ms) is now a knob, so its reach differs by about 0.001 sample: 1e-4, not exact
        const bool same = std::abs (f.first - c.energy) <= 1.0e-4 * std::abs (c.energy)
                       && std::abs (f.second - c.shape) <= 1.0e-5 * std::abs (c.energy) * 504.0;
        CHECK (same, (juce::String (c.name) + ": a 1.9 slot sounds as it did").toRawUTF8());
    }
}

// The same Glitch or Grains on two chains makes its own choices.
static void testSlotsIndependent()
{
    FxRack rack;
    rack.prepare (kTestSr);
    for (const auto type : { FxType::Glitch, FxType::Grains })
    {
        FxChain chain;
        chain.slots[0] = defaultSlot (type, 1);
        chain.slots[0].p[kMixParam] = 1.f;
        const int len = (int) (0.5 * kTestSr);
        auto a = burst (len), b = a;
        rack.reset();
        for (int pos = 0; pos < len; pos += 512)
        {
            const int n = juce::jmin (512, len - pos);
            FxContext ctx;
            ctx.bpm = 120.0;
            ctx.position = pos;
            rack.process (0, chain, a.getWritePointer (0, pos), a.getWritePointer (1, pos), n, ctx);
            rack.process (1, chain, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, ctx);
        }
        CHECK (difference (a, b) > 0.01f, type == FxType::Glitch ? "glitch: two slots make their own choices"
                                                                 : "grains: two slots make their own choices");
    }
}

// Delay, 1.8: free time in ms, tape Noise and Drop.
static float delayTimeValue (float ms) { return std::log (ms / 10.f) / std::log (200.f); }   // 10-2000 ms, exponential

static void runFrom (FxProcessor& fx, const FxSlot& slot, Buffer& b, int from)
{
    fx.reset();
    for (int pos = from; pos < b.getNumSamples(); pos += 512)
    {
        const int n = juce::jmin (512, b.getNumSamples() - pos);
        FxContext ctx;
        ctx.bpm = 120.0;
        ctx.position = pos;
        counting = true;
        fx.process (slot, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, ctx);
        counting = false;
    }
}

static void testDelay()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);

    auto slot = defaultSlot (FxType::Delay, 0);
    slot.p[delayp::sync] = 0.f;
    slot.p[delayp::time] = delayTimeValue (250.f);
    slot.p[delayp::feedback] = 0.f;
    slot.p[delayp::flutter] = 0.f;
    slot.p[kMixParam] = 1.f;
    Buffer impulse (2, (int) kTestSr);
    impulse.clear();
    impulse.setSample (0, 0, 1.f);
    impulse.setSample (1, 0, 1.f);
    runFrom (fx, slot, impulse, 0);
    int peak = 0;
    for (int i = 0; i < impulse.getNumSamples(); ++i)
        if (std::abs (impulse.getSample (0, i)) > std::abs (impulse.getSample (0, peak))) peak = i;
    CHECK (std::abs (peak - (int) std::lround (0.25 * kTestSr)) <= 1 && fxValueText (slot, delayp::time, slot.p[0]) == "250 ms",
           "delay: Sync off, an echo at the set ms");

    auto tape = slot;
    tape.mode = 1;
    auto hissAt = [&] (float noise)
    {
        auto s = tape;
        s.p[delayp::noise] = noise;
        auto b = burst ((int) (1.5 * kTestSr));
        runFrom (fx, s, b, 0);
        return b.getMagnitude ((int) (0.8 * kTestSr), (int) (0.4 * kTestSr));
    };
    CHECK (hissAt (0.f) == 0.f && hissAt (0.3f) > 0.f, "tape: Noise 0 gives no hiss");

    // a steady tone in, so the echoes are steady and a dip shows
    const int total = (int) (6 * kTestSr), late = (int) (2 * kTestSr) + 77, compareFrom = (int) (3 * kTestSr);
    Buffer tone (2, total);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < total; ++i)
            tone.setSample (c, i, 0.3f * (float) std::sin (kTwoPi * 330.0 * i / kTestSr));
    auto render = [&] (float drop, int from)
    {
        auto s = tape;
        s.p[delayp::noise] = 0.f;
        s.p[delayp::drop] = drop;
        auto b = tone;
        runFrom (fx, s, b, from);
        return b;
    };
    const auto steady = render (0.f, 0), worn = render (1.f, 0), again = render (1.f, 0), fromLate = render (1.f, late);
    float worstLap = 0.f;
    for (int c = 0; c < 2; ++c)
        for (int i = compareFrom; i < total; ++i)
            worstLap = juce::jmax (worstLap, std::abs (worn.getSample (c, i) - fromLate.getSample (c, i)));
    float deepest = 0.f;   // dB under the steady echoes, over 30 ms windows
    const int win = (int) (0.03 * kTestSr);
    for (int at = (int) (0.5 * kTestSr); at + win < total; at += win / 3)
        deepest = juce::jmax (deepest, juce::Decibels::gainToDecibels (steady.getRMSLevel (0, at, win))
                                           - juce::Decibels::gainToDecibels (worn.getRMSLevel (0, at, win), -100.f));
    std::printf ("tape Drop: deepest dip %.1f dB, later lap differs by %g\n", deepest, worstLap);
    CHECK (difference (worn, again) == 0.f && worstLap < 1.0e-5f && deepest >= 12.f,
           "tape: Drop dips the echoes and repeats");
}

// Reverb, 1.8: our own FDN with Size and Decay apart, a Pre-EQ high cut, Duck, Convolve with a list.
static Buffer reverbImpulse (FxProcessor& fx, FxSlot slot, double seconds)
{
    slot.p[kMixParam] = 1.f;
    Buffer b (2, (int) (seconds * kTestSr));
    b.clear();
    b.setSample (0, 0, 1.f);
    b.setSample (1, 0, 1.f);
    runFrom (fx, slot, b, 0);
    return b;
}

// T30 from the backward-integrated energy (Schroeder), in seconds.
static double rt60 (const Buffer& b)
{
    const int n = b.getNumSamples();
    std::vector<double> tail ((size_t) n + 1, 0.0);
    for (int i = n - 1; i >= 0; --i)
        tail[(size_t) i] = tail[(size_t) i + 1] + (double) b.getSample (0, i) * b.getSample (0, i) + (double) b.getSample (1, i) * b.getSample (1, i);
    int t5 = -1, t35 = -1;
    for (int i = 0; i < n && t35 < 0; ++i)
    {
        const double db = 10.0 * std::log10 (juce::jmax (1.0e-30, tail[(size_t) i] / tail[0]));
        if (t5 < 0 && db <= -5.0) t5 = i;
        if (db <= -35.0) t35 = i;
    }
    return t5 < 0 || t35 < 0 ? (double) n / kTestSr * 2.0 : 2.0 * (t35 - t5) / kTestSr;
}

static double rmsDb (const Buffer& b, int from, int count)
{
    return juce::Decibels::gainToDecibels (juce::jmax (b.getRMSLevel (0, from, count), b.getRMSLevel (1, from, count)), -200.f);
}

static void testReverb()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    const auto hall = defaultSlot (FxType::Reverb, 0);

    {   // CPU of one Hall on 10 s of noise, for status.md
        auto slot = hall;
        slot.p[kMixParam] = 1.f;
        Buffer b (2, (int) (10 * kTestSr));
        juce::Random rng (3);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, 0.2f * (rng.nextFloat() * 2.f - 1.f));
        const auto started = juce::Time::getMillisecondCounterHiRes();
        runFrom (fx, slot, b, 0);
        const double load = (juce::Time::getMillisecondCounterHiRes() - started) / (10.0 * 10.0);
        std::printf ("reverb Hall: %.2f %% of one core, wet RMS %.3f from noise at 0.115\n", load, b.getRMSLevel (0, 0, b.getNumSamples()));
    }

    auto at = [&] (float decay, float size)
    {
        auto s = hall;
        s.p[reverbp::decay] = decay;
        s.p[reverbp::size] = size;
        s.p[reverbp::damping] = 0.f;
        return reverbImpulse (fx, s, 14.0);
    };
    const double shortTail = rt60 (at (0.2f, 0.5f)), longTail = rt60 (at (0.8f, 0.5f));
    const auto small = at (0.5f, 0.1f), large = at (0.5f, 0.9f);
    const double smallT = rt60 (small), largeT = rt60 (large);
    const int early = (int) (0.05 * kTestSr);
    const double earlyDiff = std::abs (rmsDb (small, 0, early) - rmsDb (large, 0, early));
    std::printf ("reverb: RT60 %.2f s at Decay 0.2, %.2f s at 0.8; Size 0.1 %.2f s, 0.9 %.2f s, first 50 ms differ %.1f dB\n",
                 shortTail, longTail, smallT, largeT, earlyDiff);
    CHECK (longTail > 2.0 * shortTail, "reverb: Decay sets the decay time");
    CHECK (juce::jmax (smallT, largeT) < 1.5 * juce::jmin (smallT, largeT) && earlyDiff >= 3.0,
           "reverb: Size changes the sound, not only the length");

    bool playsAll = true;
    std::vector<Buffer> tails;
    for (int ir = 0; ir < ImpulseResponses::kCount; ++ir)
    {
        auto s = defaultSlot (FxType::Reverb, 3);
        s.p[reverbp::impulse] = impulseValue (ir);
        playsAll = playsAll && impulseIndex (s.p[reverbp::impulse]) == ir;
        tails.push_back (reverbImpulse (fx, s, 3.0));
        playsAll = playsAll && finite (tails.back()) && tails.back().getMagnitude (0, tails.back().getNumSamples()) > 1.0e-3f;
        for (int k = 0; k + 1 < (int) tails.size(); ++k)
            playsAll = playsAll && difference (tails[(size_t) k], tails.back()) > 1.0e-3f;
    }
    CHECK (playsAll && juce::String (impulseName (2)) == "Spring" && juce::String (fxInfo (FxType::Reverb, 3).name) == "Convolve",
           "convolve: each impulse plays");

    auto noiseThrough = [&] (float highCut)
    {
        auto s = hall;
        s.p[reverbp::highCut] = highCut;
        s.p[kMixParam] = 1.f;
        Buffer b (2, (int) (2 * kTestSr));
        juce::Random rng (4);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, i < kTestSr ? 0.2f * (rng.nextFloat() * 2.f - 1.f) : 0.f);
        runFrom (fx, s, b, 0);
        double top = 0.0, all = 0.0;   // energy of the first difference against the whole
        for (int i = 1; i < b.getNumSamples(); ++i)
        {
            const double d = b.getSample (0, i) - b.getSample (0, i - 1);
            top += d * d;
            all += (double) b.getSample (0, i) * b.getSample (0, i);
        }
        return top / juce::jmax (1.0e-30, all);
    };
    CHECK (noiseThrough (0.f) < 0.5 * noiseThrough (1.f), "reverb: High cut takes the top off");

    auto tailUnder = [&] (float duck)
    {
        auto s = hall;
        s.p[reverbp::duck] = duck;
        s.p[kMixParam] = 1.f;
        Buffer b (2, (int) (2 * kTestSr));
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (c, i, i < kTestSr ? 0.3f * (float) std::sin (kTwoPi * 220.0 * i / kTestSr) : 0.f);
        runFrom (fx, s, b, 0);
        return rmsDb (b, (int) (0.5 * kTestSr), (int) (0.4 * kTestSr));
    };
    CHECK (tailUnder (1.f) < tailUnder (0.f) - 6.0, "reverb: Duck lowers the tail under input");

    auto shimmer = defaultSlot (FxType::Reverb, 2);
    shimmer.p[reverbp::decay] = 1.f;
    const auto ring = reverbImpulse (fx, shimmer, 40.0);
    CHECK (ring.getMagnitude ((int) (38 * kTestSr), (int) (2 * kTestSr)) < 0.01f * ring.getMagnitude (0, (int) (2 * kTestSr)),
           "reverb: Shimmer at the longest Decay still fades");
}

// Distortion, 1.8: no Bias, Bitcrush down to 1 bit with Jitter, the curve shared with the graph.
static void testDistortion()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    const int len = (int) (2 * kTestSr);
    Buffer sine (2, len);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < len; ++i) sine.setSample (c, i, 0.9f * (float) std::sin (kTwoPi * 441.0 * i / kTestSr));

    auto crush = defaultSlot (FxType::Distortion, 5);
    crush.p[crushp::bits] = 1.f;
    crush.p[crushp::rate] = 0.f;
    crush.p[crushp::tone] = 1.f;
    crush.p[crushp::output] = 0.5f;
    crush.p[kMixParam] = 1.f;
    Buffer one (2, len);   // a phase that never lands on 0: exact silence stays 0, by design
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < len; ++i) one.setSample (c, i, 0.9f * (float) std::sin (kTwoPi * 441.0 * i / kTestSr + 0.3));
    runFrom (fx, crush, one, 0);
    std::set<float> levels;
    for (int i = 0; i < len; ++i) levels.insert (one.getSample (0, i));
    CHECK (levels.size() == 2 && fxValueText (crush, crushp::bits, 1.f) == "1.0 bit" && fxValueText (crush, crushp::bits, 0.8f) == "4.0 bit",
           "bitcrush: 1 bit gives two levels");

    crush.p[crushp::bits] = 0.5f;
    crush.p[crushp::rate] = 0.5f;
    auto render = [&] (float jitter, int from)
    {
        auto s = crush;
        s.p[distp::jitter] = jitter;
        auto b = sine;
        runFrom (fx, s, b, from);
        return b;
    };
    const auto steady = render (0.f, 0), shaky = render (1.f, 0), again = render (1.f, 0), late = render (1.f, (int) (0.7 * kTestSr) + 31);
    float worst = 0.f;
    for (int c = 0; c < 2; ++c)
        for (int i = len / 2; i < len; ++i)
            worst = juce::jmax (worst, std::abs (shaky.getSample (c, i) - late.getSample (c, i)));
    CHECK (difference (steady, shaky) > 0.01f && difference (shaky, again) == 0.f && worst < 1.0e-6f,
           "bitcrush: Jitter varies the hold and repeats");

    auto soft = defaultSlot (FxType::Distortion, 0);
    soft.p[kMixParam] = 1.f;
    auto a = sine, b = sine;
    soft.p[distp::bias_] = 0.f;
    runFrom (fx, soft, a, 0);
    soft.p[distp::bias_] = 1.f;
    runFrom (fx, soft, b, 0);
    CHECK (difference (a, b) == 0.f, "distortion: Bias has no effect");

    // the DSP after its DC filter has settled: the curve less its average over one period (100 samples)
    bool same = true;
    for (int mode = 0; mode < 5; ++mode)
    {
        auto s = defaultSlot (FxType::Distortion, mode);
        s.p[distp::tone] = 1.f;
        s.p[distp::output] = 0.5f;
        s.p[kMixParam] = 1.f;
        auto out = sine;
        runFrom (fx, s, out, 0);
        double mean = 0.0;
        for (int i = 0; i < 100; ++i) mean += distortionCurve (mode, s.p[distp::drive], sine.getSample (0, i));
        mean /= 100.0;
        float err = 0.f;
        for (int i = len - 4410; i < len; ++i)
            err = juce::jmax (err, std::abs (out.getSample (0, i) - (distortionCurve (mode, s.p[distp::drive], sine.getSample (0, i)) - (float) mean)));
        std::printf ("distortion mode %d: largest difference from the curve %.4f\n", mode, err);
        same = same && err < 0.05f;
    }
    CHECK (same, "distortionCurve is what the DSP applies");
}

// Shaper, 1.8: Retrig at hits, a bend per point, the phase published for the display.
static void testShaper()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    const int len = (int) kTestSr;
    // DC in, so the output is the gain; hits at the given samples
    auto run = [&] (const FxSlot& slot, std::initializer_list<int> hitsAt)
    {
        Buffer b (2, len);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < len; ++i) b.setSample (c, i, 1.f);
        fx.reset();
        for (int pos = 0; pos < len; pos += 512)
        {
            const int n = juce::jmin (512, len - pos);
            HitList hits;
            for (int h : hitsAt)
                if (h >= pos && h < pos + n) hits.add (h - pos);
            FxContext ctx;
            ctx.bpm = 120.0;
            ctx.position = pos;
            ctx.hits = &hits;
            counting = true;
            fx.process (slot, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, ctx);
            counting = false;
        }
        return b;
    };

    auto ramp = defaultSlot (FxType::Shaper, 2);   // Ramp Up
    ramp.p[shaperp::depth] = 1.f;
    ramp.p[shaperp::retrig] = 1.f;
    const double period = 0.5 * kTestSr;          // Rate's default: 1/4 at 120 BPM
    const auto retrig = run (ramp, { 3000, 9000 });
    const float want = shapeAt (shaperPreset (2), (float) (200.0 / period));
    CHECK (std::abs (retrig.getSample (0, 3200) - want) < 0.02f && std::abs (retrig.getSample (0, 9200) - want) < 0.02f,
           "shaper: Retrig restarts at each hit");

    // a hit late in the song, then the timeline goes back (the DAW loops, or it stops and the effects run on
    // their own clock): the shape runs on the grid again, never stuck at its first point
    {
        auto pump = defaultSlot (FxType::Shaper, 0);
        pump.p[shaperp::depth] = 1.f;
        pump.p[shaperp::retrig] = 1.f;
        fx.reset();
        Buffer b (2, 512);
        FxContext ctx;
        ctx.bpm = 120.0;
        HitList late;
        late.add (100);
        ctx.hits = &late;
        ctx.position = 400000;
        b.clear();
        fx.process (pump, b.getWritePointer (0), b.getWritePointer (1), 512, ctx);
        HitList none;
        ctx.hits = &none;
        int64_t last = 0;
        for (int64_t pos = 0; pos < 20000; pos += 512)
        {
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i) b.setSample (c, i, 1.f);
            ctx.position = last = pos;
            fx.process (pump, b.getWritePointer (0), b.getWritePointer (1), 512, ctx);
        }
        const float gain = b.getSample (0, 511);
        const float want = shapeAt (shaperPreset (0), (float) std::fmod ((double) (last + 511) / period, 1.0));
        std::printf ("shaper Retrig after the timeline went back: gain %.3f, the grid's %.3f\n", gain, want);
        CHECK (std::abs (gain - want) < 0.05f, "shaper: Retrig after the timeline goes back runs on the grid");
    }

    auto custom = defaultSlot (FxType::Shaper, fxModeCount (FxType::Shaper) - 1);
    custom.p[shaperp::depth] = 1.f;
    custom.points = { { 0.f, 0.f, 0.f }, { 1.f, 1.f, 0.f } };
    const auto straight = run (custom, {});
    custom.points[0].curve = 0.5f;
    const auto bent = run (custom, {});
    const int mid = (int) (period / 2);
    CHECK (std::abs (shapeAt (custom.points, 0.5f) - std::pow (0.5f, 2.5f)) < 1.0e-6f
               && std::abs (bent.getSample (0, mid) - std::pow (0.5f, 2.5f)) < 0.02f
               && straight.getSample (0, mid) - bent.getSample (0, mid) > 0.2f,
           "shaper: a bend changes the gain between points");

    auto plain = defaultSlot (FxType::Shaper, 0);
    Buffer b (2, 1024);
    b.clear();
    fx.reset();
    FxContext ctx;
    ctx.position = 1000;
    fx.process (plain, b.getWritePointer (0), b.getWritePointer (1), 512, ctx);
    const float first = fx.display().phase.load();
    ctx.position = 1512;
    fx.process (plain, b.getWritePointer (0, 512), b.getWritePointer (1, 512), 512, ctx);
    const float second = fx.display().phase.load();
    CHECK (first >= 0.f && first < 1.f && std::abs (first - (float) (1512.0 / period)) < 1.0e-4f
               && std::abs (second - first - (float) (512.0 / period)) < 1.0e-4f,
           "shaper: the display phase follows the block");
}

// 1.9: the filter's LFO in Hz or on the tempo; the response the UI draws is the one that plays.
static void testFilter()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);

    auto slot = defaultSlot (FxType::Filter);
    slot.p[filterp::sync] = 0.f;
    CHECK (fxValueText (slot, filterp::rate, 0.f) == "0.1 Hz" && fxValueText (slot, filterp::rate, 1.f) == "20 Hz",
           "filter: LFO sync off reads Rate in Hz");
    slot.p[filterp::sync] = 1.f;
    CHECK (fxValueText (slot, filterp::rate, 0.f) == "1/32", "filter: LFO sync on reads Rate as a note value");

    // the display's cutoff after each 64-sample block; the mean time between the square LFO's flips
    auto flips = [&] (const FxSlot& s, double bpm)
    {
        fx.reset();
        Buffer b (2, 64);
        std::vector<float> shown;
        for (int64_t pos = 0; pos < (int64_t) (2.0 * kTestSr); pos += 64)
        {
            b.clear();
            b.setSample (0, 0, 0.1f);
            FxContext ctx;
            ctx.bpm = bpm;
            ctx.position = pos;
            counting = true;
            fx.process (s, b.getWritePointer (0), b.getWritePointer (1), 64, ctx);
            counting = false;
            shown.push_back (fx.display().cutoff.load());
        }
        const auto range = std::minmax_element (shown.begin(), shown.end());
        const float median = 0.5f * (*range.first + *range.second);   // halfway: a square has two levels
        std::vector<int> at;
        for (size_t i = 1; i < shown.size(); ++i)
            if ((shown[i] > median) != (shown[i - 1] > median)) at.push_back ((int) i * 64);
        return at.size() < 3 ? 0.0 : (double) (at.back() - at.front()) / (double) (at.size() - 1);
    };
    auto square = defaultSlot (FxType::Filter, 3);
    square.p[filterp::lfo] = 1.f;
    square.p[filterp::env] = 0.5f;
    square.p[filterp::cutoff] = 0.5f;
    square.p[filterp::sync] = 0.f;
    square.p[filterp::rate] = (float) (std::log (2.0 / 0.1) / std::log (200.0));   // 2 Hz
    const double free = flips (square, 120.0);
    std::printf ("filter free 2 Hz: a flip every %.0f samples (want %.0f)\n", free, 0.25 * kTestSr);
    CHECK (std::abs (free / (0.25 * kTestSr) - 1.0) < 0.03, "filter: free Rate sets the LFO period");
    square.p[filterp::sync] = 1.f;
    square.p[filterp::rate] = 8.f / 11.f;   // 1/4
    const double at120 = flips (square, 120.0), at60 = flips (square, 60.0);
    CHECK (std::abs (at120 / (0.25 * kTestSr) - 1.0) < 0.03 && std::abs (at60 / (0.5 * kTestSr) - 1.0) < 0.03,
           "filter: LFO sync follows the tempo");

    // the response: sines at a quarter, one and four times the cutoff
    const float fc = 30.f * std::pow (20000.f / 30.f, 0.5f);
    bool close = true;
    for (float morph : { 0.f, 0.5f, 1.f })
        for (float ratio : { 0.25f, 1.f, 4.f })
        {
            auto s = defaultSlot (FxType::Filter);
            s.p[filterp::cutoff] = 0.5f;
            s.p[filterp::res] = 0.8f;
            s.p[filterp::morph] = morph;
            s.p[filterp::env] = 0.5f;
            s.p[filterp::lfo] = 0.f;
            const int len = (int) kTestSr;
            Buffer b (2, len);
            for (int i = 0; i < len; ++i)
                for (int c = 0; c < 2; ++c) b.setSample (c, i, 0.1f * (float) std::sin (kTwoPi * fc * ratio * i / kTestSr));
            fx.reset();
            runSlot (fx, s, b);
            const float gotDb = juce::Decibels::gainToDecibels (b.getRMSLevel (0, len / 2, len / 2) / (0.1f / std::sqrt (2.f)));
            const float wantDb = filterResponseDb (morph, 0.8f, fc, fc * ratio);
            std::printf ("filter morph %.1f at %.2f x cutoff: %.2f dB, drawn %.2f dB\n", morph, ratio, gotDb, wantDb);
            close = close && std::abs (gotDb - wantDb) < 1.5f;
        }
    CHECK (close, "filter: the drawn response is what plays");

    auto still = defaultSlot (FxType::Filter);
    still.p[filterp::cutoff] = 0.5f;
    still.p[filterp::env] = 0.5f;
    still.p[filterp::lfo] = 0.f;
    Buffer b (2, 512);
    b.clear();
    fx.reset();
    runSlot (fx, still, b);
    CHECK (std::abs (fx.display().cutoff.load() / fc - 1.f) < 0.01f, "filter: the display shows the cutoff");
}

// 1.9: Dynamics as the original. Compressor (Style, Compress) or OTT (Up, Down); Makeup, Auto, Clip, Limit, Amount.
static void testDynamics()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    // a 220 Hz sine at `peak`, from sample `from` on (quiet at 0.01 before it when `step`)
    auto sine = [] (int len, float peak, int from = 0)
    {
        Buffer b (2, len);
        for (int i = 0; i < len; ++i)
        {
            const float a = i < from ? 0.01f : peak;
            const float v = a * (float) std::sin (kTwoPi * 220.0 * i / kTestSr);
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        return b;
    };
    auto run = [&] (const FxSlot& s, Buffer b) { fx.reset(); runSlot (fx, s, b); return b; };
    auto rmsDb = [] (const Buffer& b, int from, int n) { return juce::Decibels::gainToDecibels (b.getRMSLevel (0, from, n), -120.f); };
    auto comp = [] (float style, float compress)
    {
        auto s = defaultSlot (FxType::Dynamics, 0);
        s.p[dynp::style] = style;
        s.p[dynp::compress] = compress;
        s.p[dynp::autoGain] = 0.f;
        s.p[dynp::makeup] = 0.5f;
        return s;
    };
    const int len = (int) kTestSr;

    {
        const auto in = sine (len, 0.25f);
        const auto out = run (comp (0.f, 0.f), in);
        CHECK (std::abs (rmsDb (out, len / 2, len / 2) - rmsDb (in, len / 2, len / 2)) < 0.1f, "dynamics: Compress 0 leaves the level");
    }
    {
        const int step = len / 2, at = step + (int) (0.004 * kTestSr), n = (int) (0.002 * kTestSr);
        const auto in = sine (len, 0.5f, step);
        const float smooth = rmsDb (in, at, n) - rmsDb (run (comp (0.f, 0.6f), in), at, n);
        const float punch = rmsDb (in, at, n) - rmsDb (run (comp (0.5f, 0.6f), in), at, n);
        std::printf ("dynamics 5 ms after a step: Smooth takes %.2f dB, Punch %.2f dB\n", smooth, punch);
        CHECK (punch > smooth + 0.5f, "dynamics: Style changes the attack");
    }
    {
        // a square at -6 dBFS: its level is constant, so the detector reads -6 dB exactly (a sine's peak
        // detector settles about 1 dB under the peak, between the peaks)
        bool close = true;
        Buffer in (2, 2 * len);
        for (int i = 0; i < in.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c) in.setSample (c, i, (i / 100) % 2 == 0 ? 0.5f : -0.5f);
        for (float style : { 0.f, 0.5f, 1.f })
        {
            const auto out = run (comp (style, 0.5f), in);
            const float got = rmsDb (in, len, len) - rmsDb (out, len, len);
            const float want = compressorReductionDb (0.5f, dynamicsStyle (style), -6.f);
            std::printf ("dynamics %s at -6 dBFS: %.2f dB of reduction, the curve says %.2f dB\n",
                         fxValueText (FxType::Dynamics, 0, dynp::style, style).toRawUTF8(), got, want);
            close = close && std::abs (got - want) < 1.f;
        }
        CHECK (close, "dynamics: the curve is what plays");
    }
    {
        auto ott = defaultSlot (FxType::Dynamics, 1);
        ott.p[ottp::depth] = 1.f;
        ott.p[dynp::autoGain] = 0.f;
        const auto quiet = sine (len, 0.01f), loud = sine (len, 0.7f);
        auto lift = [&] (float up) { auto s = ott; s.p[dynp::up] = up; return rmsDb (run (s, quiet), len / 2, len / 2) - rmsDb (quiet, len / 2, len / 2); };
        auto cut = [&] (float down) { auto s = ott; s.p[dynp::down] = down; return rmsDb (loud, len / 2, len / 2) - rmsDb (run (s, loud), len / 2, len / 2); };
        std::printf ("OTT on a quiet sine: Up 0 lifts %.2f dB, Up 1 %.2f dB; on a loud one: Down 0 cuts %.2f dB, Down 1 %.2f dB\n",
                     lift (0.f), lift (1.f), cut (0.f), cut (1.f));
        CHECK (lift (0.f) < 0.1f && lift (1.f) > 3.f, "dynamics: OTT Up 0 does not lift a quiet signal");
        CHECK (cut (0.f) < 0.1f && cut (1.f) > 3.f, "dynamics: OTT Down 0 does not cut a loud one");
    }
    {
        bool under = true;
        for (int mode : { 0, 1 })
        {
            auto s = defaultSlot (FxType::Dynamics, mode);
            s.p[dynp::limit] = 1.f;
            s.p[dynp::makeup] = 1.f;
            s.p[dynp::clip] = 0.f;
            const auto out = run (s, burst (len));
            std::printf ("dynamics mode %d, Limit 100 %%, Makeup +18 dB: peak %.4f\n", mode, out.getMagnitude (0, len));
            under = under && finite (out) && out.getMagnitude (0, len) <= 1.0001f;
        }
        CHECK (under, "dynamics: Limit keeps the peak at or under 0 dBFS");
        auto clip = defaultSlot (FxType::Dynamics, 0);
        clip.p[dynp::clip] = 1.f;
        clip.p[dynp::makeup] = 1.f;
        CHECK (run (clip, burst (len)).getMagnitude (0, len) <= 1.f, "dynamics: Clip clips at 0 dBFS");
    }
    {
        const auto in = sine (2 * len, 0.5f);
        auto s = comp (0.f, 0.8f);
        const float off = rmsDb (run (s, in), len, len);
        s.p[dynp::autoGain] = 1.f;
        const float on = rmsDb (run (s, in), len, len);
        std::printf ("dynamics Compress 80 %%: Auto off %.2f dB, on %.2f dB\n", off, on);
        CHECK (on > off + 3.f, "dynamics: Auto raises a compressed signal");
    }
    {
        auto b = sine (2048, 0.7f);
        fx.reset();
        runSlot (fx, comp (0.f, 0.8f), b);
        const float reduction = fx.display().reduction.load();
        b = sine (len, 0.7f);
        fx.reset();
        runSlot (fx, defaultSlot (FxType::Dynamics, 1), b);
        bool bandsOk = false;
        for (auto& band : fx.display().bands)
            bandsOk = bandsOk || (std::isfinite (band.load()) && std::abs (band.load()) > 0.1f);
        std::printf ("dynamics display: reduction %.2f dB, bands %.2f %.2f %.2f dB\n", reduction,
                     fx.display().bands[0].load(), fx.display().bands[1].load(), fx.display().bands[2].load());
        CHECK (reduction > 1.f && bandsOk, "dynamics: the display shows the reduction and the bands");
    }
}

// A chain asleep processes nothing, so its displays would stand still: they go to "none".
static void testRestClearsDisplay()
{
    auto rack = std::make_unique<FxRack>();
    rack->prepare (kTestSr);
    FxChain chain;
    chain.slots[0] = defaultSlot (FxType::Filter);
    chain.slots[1] = defaultSlot (FxType::Shaper);
    auto b = burst ((int) (0.5 * kTestSr));
    Buffer quiet (2, 512);
    bool shownWhilePlaying = false;
    for (int64_t pos = 0; pos < (int64_t) (6.0 * kTestSr); pos += 512)
    {
        FxContext ctx;
        ctx.position = pos;
        float* l = quiet.getWritePointer (0);
        float* r = quiet.getWritePointer (1);
        quiet.clear();
        if (pos + 512 <= b.getNumSamples())
        {
            quiet.copyFrom (0, 0, b, 0, (int) pos, 512);
            quiet.copyFrom (1, 0, b, 1, (int) pos, 512);
        }
        rack->process (2, chain, l, r, 512, ctx);
        if (pos < 10000) shownWhilePlaying = shownWhilePlaying || rack->display (2, 0).cutoff.load() > 0.f;
    }
    CHECK (shownWhilePlaying && rack->display (2, 0).cutoff.load() == -1.f && rack->display (2, 1).phase.load() == -1.f,
           "a chain asleep clears its displays");
}

// 1.11.2 (review 1.4): above 48 kHz the Convolve reverb runs at half or a quarter of the rate inside.
// The same tones at 48 and 192 kHz: 100 ms of three sines, then silence.
static Buffer convolveTones (double sr, int impulse, double seconds, double toneHz = 0.0)
{
    ImpulseResponses irs;
    irs.prepare (sr);
    FxProcessor fx;
    fx.prepare (sr, irs);
    auto s = defaultSlot (FxType::Reverb, 3);
    s.p[kMixParam] = 1.f;
    s.p[reverbp::impulse] = impulseValue (impulse);
    Buffer b (2, (int) (seconds * sr));
    b.clear();
    for (int i = 0; i < (int) (0.1 * sr); ++i)
    {
        const double t = i / sr;
        const float v = toneHz > 0.0 ? 0.3f * (float) std::sin (kTwoPi * toneHz * t)
                                     : (float) (0.2 * std::sin (kTwoPi * 220.0 * t) + 0.15 * std::sin (kTwoPi * 1000.0 * t)
                                                + 0.1 * std::sin (kTwoPi * 3100.0 * t));
        b.setSample (0, i, v);
        b.setSample (1, i, v * 0.8f);
    }
    runFrom (fx, s, b, 0);
    return b;
}

static double windowDb (const Buffer& b, double sr, double from, double length)
{
    const int start = (int) (from * sr), count = (int) (length * sr);
    double sum = 0.0;
    for (int c = 0; c < 2; ++c)
        for (int i = start; i < start + count; ++i) sum += (double) b.getSample (c, i) * b.getSample (c, i);
    return 10.0 * std::log10 (sum / (2.0 * count) + 1.0e-30);
}

static void testConvolveRates()
{
    ImpulseResponses at48, at96, at192;
    at48.prepare (48000.0);
    at96.prepare (96000.0);
    at192.prepare (192000.0);
    CHECK (at96.maxPartitions() == at48.maxPartitions() && at192.maxPartitions() == at48.maxPartitions(),
           "convolve: 96 and 192 kHz hold the impulses of 48 kHz");

    // the sound at 44.1 and 48 kHz is the one 1.11.1 made
    for (double sr : { 44100.0, 48000.0 })
    {
        const auto b = convolveTones (sr, 2, 2.0);
        double energy = 0.0, weighted = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            energy += (double) b.getSample (0, i) * b.getSample (0, i);
            weighted += std::abs ((double) b.getSample (1, i)) * i / b.getNumSamples();
        }
        std::printf ("convolve %.0f Hz fingerprint: %.9g %.9g\n", sr, energy, weighted);
        const double wantEnergy = sr == 48000.0 ? 909.696567 : 769.094444, wantWeighted = sr == 48000.0 ? 325.0009 : 286.994344;
        CHECK (std::abs (energy / wantEnergy - 1.0) < 1.0e-6 && std::abs (weighted / wantWeighted - 1.0) < 1.0e-6,
               "convolve: 44.1 and 48 kHz sound as in 1.11.1");
    }

    // the same tones at 96 and 192 kHz decay like at 48 kHz, window by window
    for (int ir : { 2, 5 })
    {
        const auto ref = convolveTones (48000.0, ir, 3.0);
        for (double sr : { 96000.0, 192000.0 })
        {
            const auto b = convolveTones (sr, ir, 3.0);
            double worst = 0.0;
            for (double t = 0.05; t < 2.9; t += 0.05)
            {
                const double r = windowDb (ref, 48000.0, t, 0.05);
                if (r > -70.0) worst = juce::jmax (worst, std::abs (windowDb (b, sr, t, 0.05) - r));
            }
            std::printf ("convolve impulse %d at %.0f Hz: at most %.2f dB from 48 kHz per 50 ms\n", ir, sr, worst);
            CHECK (worst < 1.5, "convolve: 96 and 192 kHz decay like 48 kHz");
        }
    }

    // a tone above what 48 kHz holds is filtered out, not folded down into the audible range
    {
        const double hiDb = windowDb (convolveTones (192000.0, 0, 1.0, 30000.0), 192000.0, 0.05, 0.5);
        const double loDb = windowDb (convolveTones (192000.0, 0, 1.0, 3000.0), 192000.0, 0.05, 0.5);
        std::printf ("convolve at 192 kHz: 30 kHz tone %.1f dB against 3 kHz %.1f dB\n", hiDb, loDb);
        CHECK (hiDb < loDb - 40.0, "convolve: a 30 kHz tone at 192 kHz does not fold down");
    }

    {   // CPU of the longest impulse at 192 kHz, for status.md
        const auto started = juce::Time::getMillisecondCounterHiRes();
        convolveTones (192000.0, 5, 5.0);
        std::printf ("convolve 2.5 s at 192 kHz: %.1f %% of one core\n",
                     (juce::Time::getMillisecondCounterHiRes() - started) / (5.0 * 10.0));
    }
}

// 1.11.2 (review 1.4): switching a slot's effect does not wipe megabytes on the audio thread, and the
// slot still comes back without what it heard before.
static void testSwitchIsCheap()
{
    {
        const double sr = 192000.0;
        ImpulseResponses irs;
        irs.prepare (sr);
        FxProcessor fx;
        fx.prepare (sr, irs);
        const auto a = defaultSlot (FxType::Filter, 0), b = defaultSlot (FxType::Dynamics, 0);
        float l[64] {}, r[64] {};
        FxContext ctx;
        double worst = 0.0;
        for (int k = 0; k < 40; ++k)
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            fx.process ((k % 2) ? a : b, l, r, 64, ctx);
            worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t0);
        }
        std::printf ("switching Filter and Dynamics at 192 kHz: worst %.3f ms\n", worst);
        CHECK (worst < 0.5, "switching an effect at 192 kHz takes under 0.5 ms (a 512 block is 2.7 ms)");
    }

    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    auto play = [&] (const FxSlot& slot, Buffer& b, int64_t& pos)
    {
        for (int i = 0; i < b.getNumSamples(); i += 512)
        {
            const int n = juce::jmin (512, b.getNumSamples() - i);
            FxContext ctx;
            ctx.bpm = 120.0;
            ctx.position = pos;
            fx.process (slot, b.getWritePointer (0, i), b.getWritePointer (1, i), n, ctx);
            pos += n;
        }
    };
    auto delay = defaultSlot (FxType::Delay, 0);
    delay.p[delayp::feedback] = 0.9f;
    delay.p[delayp::noise] = 0.f;
    auto conv = defaultSlot (FxType::Reverb, 3);
    conv.p[reverbp::impulse] = impulseValue (5);
    const std::pair<const char*, FxSlot> slots[] { { "Delay", delay }, { "Hall", defaultSlot (FxType::Reverb, 0) },
                                                   { "Convolve", conv }, { "Glitch", defaultSlot (FxType::Glitch, 0) },
                                                   { "Grains", defaultSlot (FxType::Grains, 0) } };
    for (const auto& [name, slot] : slots)
    {
        int64_t pos = 0;
        fx.reset();
        Buffer loud = burst ((int) kTestSr);
        play (slot, loud, pos);
        Buffer other (2, 512);
        other.clear();
        play (defaultSlot (FxType::Filter, 0), other, pos);
        Buffer after (2, (int) (2 * kTestSr));
        after.clear();
        play (slot, after, pos);
        const float left = after.getMagnitude (0, after.getNumSamples());
        if (left > 1.0e-6f) std::printf ("%s after a switch: %g left\n", name, left);
        CHECK (left <= 1.0e-6f, "a slot switched away and back starts silent");
    }
}

// Free modes read their knob in Hz; Sync modes as a note value.
static void testFreeKnobLabels()
{
}

// 1.13: a value typed into a knob reads back as the same text, for every numeric knob of every effect
static void testTypedValues()
{
    double x = 0.0;
    CHECK (readNumber ("142,4 BPM", x) && std::abs (x - 142.4) < 1.0e-9, "a comma reads as a decimal point");
    CHECK (readNumber ("-3 dB", x) && x == -3.0 && readNumber ("+2 st", x) && x == 2.0 && readNumber (".5", x) && x == 0.5,
           "signs and a leading point");
    CHECK (! readNumber ("abc", x) && ! readNumber ("", x), "no number, no value");

    int checked = 0, bad = 0;
    for (int t = 1; t < kFxTypes; ++t)
        for (int m = 0; m < fxModeCount ((FxType) t); ++m)
            for (int i = 0; i < kFxParams; ++i)
            {
                const auto& info = fxInfo ((FxType) t, m).params[(size_t) i];
                if (info.name == nullptr) continue;
                const bool number = info.unit != FxUnit::division && info.unit != FxUnit::toggle
                                    && info.unit != FxUnit::impulse && info.unit != FxUnit::style && info.unit != FxUnit::none;
                if (! number)
                {
                    if (fxValueFromText (info, "1") >= 0.f) ++bad;
                    continue;
                }
                for (float v : { 0.f, 0.13f, 0.5f, 0.87f, 1.f })
                {
                    const auto text = fxValueText ((FxType) t, m, i, v);
                    const float back = fxValueFromText (info, text);
                    ++checked;
                    if (back < 0.f || fxValueText ((FxType) t, m, i, back) != text)
                    {
                        ++bad;
                        std::printf ("  %s %s: \"%s\" read back as %f (\"%s\")\n", fxName ((FxType) t), info.name, text.toRawUTF8(),
                                     (double) back, fxValueText ((FxType) t, m, i, back).toRawUTF8());
                    }
                }
            }
    CHECK (checked > 100 && bad == 0, "every numeric knob reads its own text back; menus and switches take no typing");

    const auto& time = fxInfo (FxType::Grains, 0).params[grainp::time];
    CHECK (fxValueText (FxType::Grains, 0, grainp::time, fxValueFromText (time, "250 ms")) == "250 ms", "Grains Time: 250 ms typed");
    CHECK (fxValueFromText (time, "5") == 0.f && fxValueFromText (time, "5000") == 1.f, "a typed value past the range is clamped");
    const FxParamInfo cutoff { "Cutoff", 0.5f, FxUnit::hz, 20.f, 20000.f };
    CHECK (std::abs (fxValueFromText (cutoff, "2.5k") - fxValueFromText (cutoff, "2500 Hz")) < 1.0e-6f, "2.5k is 2500 Hz");
}

// After 1.13.4 (A-1 to A-5 of docs/review-antigravity.md), at the lowest and the highest usual sample rate.
static void testNoClicksAnyRate()
{
    float crushHolds[2] {}, subLevel[2] {};
    int which = 0;
    for (const double sr : { 44100.0, 192000.0 })
    {
        ImpulseResponses irs;
        irs.prepare (sr);
        FxProcessor fx, clean;
        fx.prepare (sr, irs, 5);
        clean.prepare (sr, irs, 5);
        const auto playOn = [] (FxProcessor& on, const FxSlot& slot, Buffer& b, int64_t from)
        {
            for (int pos = 0; pos < b.getNumSamples(); pos += 512)
            {
                FxContext ctx;
                ctx.bpm = 120.0;
                ctx.position = from + pos;
                on.process (slot, b.getWritePointer (0, pos), b.getWritePointer (1, pos), juce::jmin (512, b.getNumSamples() - pos), ctx);
            }
        };
        const auto play = [&] (const FxSlot& slot, Buffer& b, int64_t from) { playOn (fx, slot, b, from); };
        const auto tone = [sr] (double hz, float peak, double seconds)
        {
            Buffer b (2, (int) (seconds * sr));
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, peak * (float) std::sin (kTwoPi * hz * i / sr));
            return b;
        };
        const auto report = [sr] (bool ok, const char* what) { CHECK (ok, (juce::String (what) + " at " + juce::String (sr)).toRawUTF8()); };

        // Glitch: no step at the end of an event, nor where octave up starts its loop again
        for (int action = glitchp::stutter; action <= glitchp::octave; ++action)
        {
            auto slot = defaultSlot (FxType::Glitch);
            for (int k = glitchp::stutter; k <= glitchp::octave; ++k) slot.p[k] = k == action ? 0.5f : 0.f;
            slot.p[glitchp::mix] = 1.f;
            const double period = glitchPeriod (slot, sr, 120.0);
            const auto actionAt = [&] (int i) { return glitchAction (slot, (int64_t) std::floor (i / period), 5); };
            auto b = tone (113.7, 0.5f, 10.0);   // no event ends where the tone is at 0
            fx.reset();
            play (slot, b, 0);
            float step = 0.f;
            for (int i = 1; i < b.getNumSamples(); ++i)
                if (action != glitchp::drop || actionAt (i) == 0)   // a drop starts at full level, on purpose
                    step = juce::jmax (step, std::abs (b.getSample (0, i) - b.getSample (0, i - 1)));
            std::printf ("glitch action %d at %.0f Hz: largest step %.4f\n", action, sr, step);
            report (step < 0.04f, "glitch: no click inside or after an event");

            // two broken blocks (the second leaves its NaNs at the start of the cleared ring), then a good one
            // right at the start of an event: it plays as on an effect that never saw them
            bool recovers = true;
            for (int e = 1; e < 40; ++e)
            {
                const auto start = (int64_t) std::ceil (e * period);
                auto bad = tone (113.7, 0.5f, 1024.5 / sr), good = bad, want = bad;
                for (int c = 0; c < 2; ++c)
                    juce::FloatVectorOperations::fill (bad.getWritePointer (c), std::numeric_limits<float>::quiet_NaN(), bad.getNumSamples());
                play (slot, bad, start - bad.getNumSamples());
                play (slot, good, start);
                clean.reset();
                playOn (clean, slot, want, start);
                recovers = recovers && bad.getMagnitude (0, bad.getNumSamples()) == 0.f && finite (good) && difference (good, want) == 0.f;
            }
            report (recovers, "glitch: plays again right after a broken block");
        }

        // Bit Crush holds and the DC filter last as long at any rate
        auto crush = defaultSlot (FxType::Distortion, 5);
        crush.p[crushp::bits] = 0.f;
        crush.p[crushp::rate] = crush.p[crushp::tone] = crush.p[kMixParam] = 1.f;
        crush.p[distp::jitter] = 0.f;
        crush.p[crushp::output] = 0.5f;
        const auto changes = [&] (float rate)
        {
            crush.p[crushp::rate] = rate;
            auto b = tone (97.0, 0.9f, 1.0);
            fx.reset();
            play (crush, b, 0);
            int n = 0;
            for (int i = 1; i < b.getNumSamples(); ++i) n += std::abs (b.getSample (0, i) - b.getSample (0, i - 1)) > 1.0e-4f ? 1 : 0;
            return (float) n;
        };
        crushHolds[which] = changes (1.f);
        report (changes (0.f) > 0.9 * sr, "bitcrush: Rate 0 holds nothing");
        auto soft = defaultSlot (FxType::Distortion, 0);
        soft.p[distp::tone] = soft.p[kMixParam] = 1.f;
        auto low = tone (30.0, 0.01f, 1.0);
        fx.reset();
        play (soft, low, 0);
        subLevel[which] = juce::Decibels::gainToDecibels (low.getRMSLevel (0, low.getNumSamples() / 2, low.getNumSamples() / 2));

        // OTT on a level falling from -50 to -90 dBFS: its gain comes down smoothly
        auto ott = defaultSlot (FxType::Dynamics, 1);
        ott.p[ottp::depth] = ott.p[dynp::up] = ott.p[kMixParam] = 1.f;
        ott.p[dynp::autoGain] = ott.p[dynp::limit] = ott.p[dynp::clip] = 0.f;
        ott.p[dynp::makeup] = 0.5f;
        Buffer fall (2, (int) sr);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < fall.getNumSamples(); ++i) fall.setSample (c, i, std::pow (10.f, (-50.f - 40.f * (float) i / (float) sr) / 20.f));
        const auto before = fall;
        fx.reset();
        play (ott, fall, 0);
        float jump = 0.f, most = 0.f, last = 0.f;
        for (int i = (int) (0.1 * sr); i < fall.getNumSamples(); ++i)
        {
            const float gain = juce::Decibels::gainToDecibels (std::abs (fall.getSample (0, i) / before.getSample (0, i)));
            if (last != 0.f) jump = juce::jmax (jump, std::abs (gain - last));
            most = juce::jmax (most, gain);
            last = gain;
        }
        std::printf ("OTT at %.0f Hz on a falling level: at most %.2f dB of lift, largest step %.3f dB, %.2f dB at the end\n", sr, most, jump, last);
        report (jump < 0.2f && most > 12.f && std::abs (last) < 0.3f, "dynamics: OTT lets go of a tail smoothly");
        ++which;
    }
    std::printf ("bitcrush Rate 100 %%: %.0f and %.0f levels a second; 30 Hz through Soft Clip: %.2f and %.2f dB\n",
                 crushHolds[0], crushHolds[1], subLevel[0], subLevel[1]);
    CHECK (std::abs (crushHolds[0] - crushHolds[1]) < 0.02f * crushHolds[0], "bitcrush: the same hold time at 44.1 and 192 kHz");
    CHECK (std::abs (subLevel[0] - subLevel[1]) < 0.1f, "distortion: the same lows at 44.1 and 192 kHz");
}

// 140 BPM, a dotted 1/8 at 44.1 kHz: the echo is 14175.000000000002 samples, and rounding made the ring read one
// sample past its end each time round (a debug build stops there).
static void testDelayRounding()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    auto echo = defaultSlot (FxType::Delay, 0);
    echo.p[delayp::sync] = echo.p[kMixParam] = 1.f;
    echo.p[delayp::time] = 7.f / 11.f;
    echo.p[delayp::feedback] = echo.p[delayp::flutter] = 0.f;
    Buffer b (2, (int) (9 * kTestSr));
    for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill (b.getWritePointer (c), 0.5f, b.getNumSamples());
    for (int pos = 0; pos < b.getNumSamples(); pos += 512)
    {
        FxContext ctx;
        ctx.bpm = 140.0;
        ctx.position = pos;
        fx.process (echo, b.getWritePointer (0, pos), b.getWritePointer (1, pos), juce::jmin (512, b.getNumSamples() - pos), ctx);
    }
    float step = 0.f;
    for (int i = (int) kTestSr; i < b.getNumSamples(); ++i) step = juce::jmax (step, std::abs (b.getSample (0, i) - b.getSample (0, i - 1)));
    CHECK (step < 0.01f, "delay: an echo a hair over a whole sample reads inside its buffer");
}

int main()
{
    testCellPitchIsHeard();
    testCutIsSeamless();
    testEveryMode();
    testEngine();
    testModeOutOfRange();
    testExtremeHostTempo();
    testRenderFromLap();
    testGrainsFollowPosition();
    testSameSoundAs19();
    testGlitchSync();
    testGlitchLevel();
    testSyncedNotes();
    testNoClicksAnyRate();
    testGlitchSchedule();
    testDisplayPosition();
    testGrainsParams();
    testGrainsTime();
    testGrainsDuck();
    testGrainSchedule();
    testSlotsIndependent();
    testFreeKnobLabels();
    testTypedValues();
    testDelay();
    testReverb();
    testDistortion();
    testShaper();
    testFilter();
    testDynamics();
    testRestClearsDisplay();
    testConvolveRates();
    testSwitchIsCheap();
    testIdleCost();
    testDelayRounding();
    CHECK (allocations == 0, "no C++ allocations while processing");
    return testResult();
}
