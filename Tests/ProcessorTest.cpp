// Plugin processor, stretch worker and library, without a host or a window.
#include "TestUtil.h"
#include "PluginProcessor.h"
#include "Core/AudioFiles.h"
#include "Core/Fx.h"
#include "Core/Patterns.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

using namespace cs;
using juce::File;

constexpr double kSr = 48000.0;

struct Head : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0, from = 0.0;   // `from`: where run() starts the song
    bool playing = true;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (playing);
        return p;
    }
};

static void set (ChopShopProcessor& p, const char* id, float v)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (v));
}

static juce::AudioBuffer<float> run (ChopShopProcessor& p, int total, int block = 256, Head* head = nullptr,
                                     const juce::MidiMessage* note = nullptr)
{
    juce::AudioBuffer<float> out (2, total);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
        juce::MidiBuffer midi;
        if (note != nullptr && pos == 0) midi.addEvent (*note, 0);
        if (head != nullptr) head->ppq = head->from + pos * head->bpm / 60.0 / kSr;
        p.processBlock (view, midi);
    }
    return out;
}

static float peak (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples()); }

static File makeLibrary (const File& root)
{
    auto write = [&] (const char* path, int hits, double seconds)
    {
        const auto f = root.getChildFile (path);
        f.getParentDirectory().createDirectory();
        auto s = makeHits (hits, seconds, kSr);
        writeWav (f, s->audio, kSr);
        return f;
    };
    write ("Perc/hits_a.wav", 8, 2.0);
    write ("Perc/hits_b.wav", 4, 2.0);
    write ("Bass/long.wav", 16, 4.0);
    write ("top.wav", 8, 240.0 / 150.0);
    root.getChildFile ("Perc/notes.txt").replaceWithText ("not audio");
    root.getChildFile ("Perc/broken.wav").replaceWithText ("not audio either");
    return root;
}

static void testLibrary (const File& dir, const File& temp)
{
    const auto cacheFile = temp.getChildFile ("cache.xml");
    Library lib (cacheFile);
    lib.setFolder (dir);
    CHECK (lib.size() == 5, "library: audio files listed, text skipped");
    CHECK (lib.waitUntilAnalysed (30000), "library: analysis finishes");
    CHECK (lib.categories() == juce::StringArray ("Bass", "Other", "Perc"), "library: categories from folders");
    CHECK (lib.entries ("Perc").size() == 3 && lib.entries ({}, "HITS").size() == 2, "library: filter and search");

    LibraryEntry e;
    CHECK (lib.find (dir.getChildFile ("top.wav"), e) && e.analysed && std::abs (e.bpm - 150.0) < 0.1
           && (int) e.peaks.size() == Library::kPeaks, "library: bpm and thumbnail");
    CHECK (lib.find (dir.getChildFile ("Perc/broken.wav"), e) && ! e.analysed, "library: broken file stays unanalysed");

    juce::Random rng (1);
    juce::Array<File> avoid;
    for (int i = 0; i < 5; ++i)
    {
        const auto f = lib.randomFile (rng, avoid);
        CHECK (f != File() && ! avoid.contains (f), "library: random avoids");
        avoid.add (f);
    }
    CHECK (lib.randomFile (rng, avoid) == File(), "library: random runs out");

    CHECK (cacheFile.existsAsFile(), "library: cache written");
    Library again (cacheFile);
    again.setFolder (dir);
    CHECK (again.find (dir.getChildFile ("top.wav"), e) && e.analysed, "library: cache reused at once");
}

// 1.7: the settings move from the ChopShop folder to the Chopcorn one, once; the old folder stays.
// 1.11: to the SampleSlicerX one, from Chopcorn's or, with no Chopcorn folder, from ChopShop's.
static void testMigrateSettings (const File& temp)
{
    {
        const auto chopcorn = temp.getChildFile ("AppData11/Chopcorn"), to = temp.getChildFile ("AppData11/SampleSlicerX");
        chopcorn.createDirectory();
        chopcorn.getChildFile ("Chopcorn.settings").replaceWithText ("<PROPERTIES><VALUE name=\"theme\" val=\"Akane\"/></PROPERTIES>");
        chopcorn.getChildFile ("folder.txt").replaceWithText (R"(D:\Loops)");
        CHECK (ChopShopProcessor::migrateSettings (chopcorn, to)
                   && to.getChildFile ("SampleSlicerX.settings").loadFileAsString().contains ("Akane")
                   && ! to.getChildFile ("Chopcorn.settings").exists() && to.getChildFile ("folder.txt").loadFileAsString() == R"(D:\Loops)"
                   && chopcorn.getChildFile ("Chopcorn.settings").existsAsFile(),
               "settings: Chopcorn's folder is copied to SampleSlicerX's, the window's settings renamed, the old folder kept");
    }
    const auto from = temp.getChildFile ("AppData/ChopShop"), to = temp.getChildFile ("AppData/SampleSlicerX");
    CHECK (! ChopShopProcessor::migrateSettings (from, to) && ! to.exists(), "settings: nothing to move, nothing made");

    from.createDirectory();
    from.getChildFile ("ChopShop.settings").replaceWithText ("<PROPERTIES><VALUE name=\"theme\" val=\"Akane\"/></PROPERTIES>");
    from.getChildFile ("folder.txt").replaceWithText (R"(D:\Samples)");
    from.getChildFile ("library.xml").replaceWithText ("<LIBRARY/>");
    CHECK (ChopShopProcessor::migrateSettings (from, to), "settings: the old folder is moved over");
    CHECK (to.getChildFile ("SampleSlicerX.settings").loadFileAsString().contains ("Akane") && ! to.getChildFile ("ChopShop.settings").exists()
               && to.getChildFile ("folder.txt").loadFileAsString() == R"(D:\Samples)" && to.getChildFile ("library.xml").existsAsFile(),
           "settings: the window's settings renamed, the library folder and cache kept");
    CHECK (from.getChildFile ("ChopShop.settings").existsAsFile() && from.getChildFile ("folder.txt").existsAsFile(),
           "settings: the old folder stays for older versions");

    to.getChildFile ("folder.txt").replaceWithText (R"(E:\New)");
    CHECK (! ChopShopProcessor::migrateSettings (from, to) && to.getChildFile ("folder.txt").loadFileAsString() == R"(E:\New)",
           "settings: moved only once; later changes are kept");
}

static void testReturnParameters (const File& temp)
{
    auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("return_settings"));
    const char* idsInOrder[] = { "gate", "nudge", "chance", "tight", "rndPitch", "pitchScale",
                                "scaleNotes", "bipolar", "gain", "play", "midiOnly", "bpm",
                                "bus1Return", "bus2Return" };
    int index = 0;
    for (const auto* id : idsInOrder)
    {
        auto* param = p->apvts.getParameter (id);
        CHECK (param != nullptr && param->getParameterIndex() == index, "host: stable parameter order");
        ++index;
    }
    for (auto* id : { ids::bus1Return, ids::bus2Return })
    {
        const auto* param = p->apvts.getParameter (id);
        if (param == nullptr) return;     // the missing ID was reported above
        CHECK (param->isAutomatable() && std::abs (param->getDefaultValue() - 1.f) < 0.0001f
               && std::abs (param->getValueForText ("35 %") - 0.35f) < 0.0001f,
               "host: bus return default and text entry");
    }

    set (*p, ids::bus1Return, 0.25f);
    set (*p, ids::bus2Return, 0.75f);
    juce::MemoryBlock state;
    p->getStateInformation (state);
    set (*p, ids::bus1Return, 0.f);
    set (*p, ids::bus2Return, 0.f);
    p->setStateInformation (state.getData(), (int) state.getSize());
    auto m = p->macros();
    CHECK (std::abs (m.busReturn[0] - 0.25f) < 0.0001f && std::abs (m.busReturn[1] - 0.75f) < 0.0001f,
           "state: independent bus return values survive reload");

    // Load an old project into a used instance. Missing parameters must reset to unity.
    auto tree = juce::ValueTree::readFromData (state.getData(), state.getSize());
    auto params = tree.getChildWithName ("PARAMS");
    for (auto* id : { ids::bus1Return, ids::bus2Return })
        params.removeChild (params.getChildWithProperty ("id", id), nullptr);
    juce::MemoryOutputStream legacy;
    tree.writeToStream (legacy);
    p->setStateInformation (legacy.getData(), (int) legacy.getDataSize());
    m = p->macros();
    CHECK (std::abs (m.busReturn[0] - 1.f) < 0.0001f && std::abs (m.busReturn[1] - 1.f) < 0.0001f,
           "state: old projects keep full returns");
}

static void testProcessor (const File& dir, const File& temp)
{
    const auto settings = temp.getChildFile ("settings");
    auto p = std::make_unique<ChopShopProcessor> (settings);
    p->setLibraryFolder (dir);
    CHECK (p->library.waitUntilAnalysed (30000), "processor: library ready");
    CHECK (p->getName() == "SampleSlicerX", "the plugin is called SampleSlicerX");

    auto layout = p->getBusesLayout();
    CHECK (p->isBusesLayoutSupported (layout), "layout: stereo");
    layout.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
    CHECK (! p->isBusesLayoutSupported (layout), "layout: not mono");

    p->setPlayConfigDetails (0, 2, kSr, 256);
    p->prepareToPlay (kSr, 256);
    CHECK (peak (run (*p, 4096)) == 0.f, "empty plugin is silent");

    CHECK (p->loadLoop (dir.getChildFile ("Perc/hits_a.wav")) == 0, "load into the first free slot");
    CHECK (p->loadLoop (dir.getChildFile ("Perc/broken.wav")) == -1, "broken file rejected");
    CHECK (! p->shared.snapshot().pattern.cells.empty(), "first loop creates a sequence");

    CHECK (peak (run (*p, 4800)) == 0.f, "stopped: silent");
    set (*p, ids::play, 1.f);
    set (*p, ids::bpm, 120.f);
    CHECK (peak (run (*p, 96000)) > 0.05f && p->isRunning(), "internal play");
    set (*p, ids::chance, 0.f);
    run (*p, 48000);
    CHECK (peak (run (*p, 48000)) < 0.02f, "chance macro reaches the engine");
    set (*p, ids::chance, 1.f);
    set (*p, ids::play, 0.f);
    run (*p, 96000);

    const auto note = juce::MidiMessage::noteOn (1, kRootNote, 1.0f);
    CHECK (peak (run (*p, 4800, 256, nullptr, &note)) > 0.05f, "midi note plays while stopped");
    run (*p, 48000);                                  // let it ring out
    {
        set (*p, ids::midiOnly, 1.f);
        Head host;
        p->setPlayHead (&host);
        CHECK (peak (run (*p, 48000, 256, &host)) < 1.0e-4f, "MIDI only: the host plays, the sequence stays silent");
        CHECK (peak (run (*p, 4800, 256, &host, &note)) > 0.05f, "MIDI only: notes still play");
        p->setPlayHead (nullptr);
        set (*p, ids::midiOnly, 0.f);
        run (*p, 48000);
    }

    Head head;
    head.bpm = 150.0;
    p->setPlayHead (&head);
    CHECK (peak (run (*p, 96000, 256, &head)) > 0.05f && std::abs (p->currentBpm() - 150.0) < 0.01, "follows the host");
    CHECK (peak (run (*p, 8192, 4096, &head)) >= 0.f, "blocks larger than prepared");

    p->worker.update (150.0);
    {
        const auto pr = p->shared.snapshot();
        const auto& l = pr.loops[0];
        const int expected = juce::roundToInt (l.source->length() * l.tempo / 150.0);
        CHECK (l.processed != nullptr && std::abs (l.processed->length() - expected) <= 2, "worker stretches to the host tempo");
        CHECK (l.pStarts.size() == l.starts.size() && l.pStarts.back() < l.processed->length(), "stretched slice starts");
        CHECK (p->worker.upToDate (150.0) && ! p->worker.upToDate (160.0), "worker knows what is current");
    }
    p->shared.edit ([] (Project& pr) { pr.loops[0].stretch = false; });
    p->worker.update (150.0);
    CHECK (p->shared.snapshot().loops[0].processed == nullptr && p->worker.upToDate (150.0), "stretch off, no pitch: plays the source");
    p->shared.edit ([] (Project& pr) { pr.loops[0].stretch = true; pr.loops[0].pitch = 3; });

    // an offline render brings the stretch up to date itself
    head.bpm = 100.0;
    p->setNonRealtime (true);
    run (*p, 2048, 256, &head);
    p->setNonRealtime (false);
    CHECK (p->worker.upToDate (100.0), "non-realtime processing stretches inline");
    p->setPlayHead (nullptr);

    // state round trip
    set (*p, ids::tight, 0.4f);
    set (*p, ids::gain, -3.f);
    CHECK (p->loadLoop (dir.getChildFile ("Bass/long.wav")) == 1, "second loop");
    p->randomizeAll();
    juce::MemoryBlock state;
    p->getStateInformation (state);

    auto q = std::make_unique<ChopShopProcessor> (temp.getChildFile ("settings2"));
    q->setStateInformation (state.getData(), (int) state.getSize());
    CHECK (std::abs (q->macros().tight - 0.4f) < 1.0e-4f && std::abs (q->macros().outGainDb + 3.f) < 0.05f, "state: parameters");
    CHECK (q->shared.toValueTree().isEquivalentTo (p->shared.toValueTree()), "state: project");
    CHECK (q->library.folder() == dir, "state: library folder");
    q->setStateInformation ("junk", 4);
    CHECK (q->shared.snapshot().loadedCount() == 2, "state: junk is ignored");

    // bounce
    set (*p, ids::bpm, 100.f);
    p->worker.update (p->currentBpm());
    set (*p, ids::midiOnly, 1.f);                     // the bounce renders the sequence anyway
    const auto wav = p->bounceToTempFile (2);
    set (*p, ids::midiOnly, 0.f);
    CHECK (wav.existsAsFile(), "bounce: file written");
    CHECK (wav.getFileName().startsWith ("SampleSlicerX_"), "bounce: the file is named after SampleSlicerX");
    if (wav.existsAsFile())
    {
        const auto s = readAudioFile (wav);
        const auto& pattern = p->shared.snapshot().pattern;
        const double lap = pattern.totalSteps() * pattern.ppqPerStep() * 60.0 / p->currentBpm();
        CHECK (s != nullptr && std::abs (s->length() / kSr - (2 * lap + 2.0)) < 0.01, "bounce: two laps and a tail");
        CHECK (s != nullptr && peak (s->audio) > 0.05f, "bounce: has audio");
        wav.deleteFile();
    }

    // samples button
    const auto before = p->shared.snapshot();
    p->randomizeSamples();
    const auto after = p->shared.snapshot();
    CHECK (after.loops[0].name != before.loops[0].name && after.loops[1].name != before.loops[1].name, "samples: new files");
    CHECK (after.pattern.cells.size() == before.pattern.cells.size(), "samples: sequence kept");
    CHECK (after.loops[0].file.isNotEmpty() && after.loops[0].file != before.loops[0].file, "samples: each loop knows its file");
    {
        const bool undone = p->shared.undo();
        const auto back = p->shared.snapshot();
        CHECK (undone && back.loops[0].name == before.loops[0].name && back.loops[1].name == before.loops[1].name
                   && back.loops[0].file == before.loops[0].file,
               "samples: one undo brings every loop back");
        p->shared.redo();
    }

    // library preview
    p->previewFile (dir.getChildFile ("top.wav"), true);
    CHECK (peak (run (*p, 4800)) > 0.05f, "file preview is heard");
    p->stopFilePreview();
    run (*p, 96000);
    CHECK (peak (run (*p, 4800)) < 0.02f, "file preview stops");

    ChopShopProcessor remembered (settings);
    CHECK (remembered.library.folder() == dir, "library folder is remembered");
}

// Effects heard through processBlock: a send to bus 1, and an effect on the master chain.
static void testEffectsThroughProcessor (const File& dir, const File& temp)
{
    auto render = [&] (const std::function<void (Project&)>& setup, bool keys)
    {
        auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("fx_settings"));
        p->setPlayConfigDetails (0, 2, kSr, 256);
        p->prepareToPlay (kSr, 256);
        p->loadLoop (dir.getChildFile ("Perc/hits_a.wav"));
        p->shared.edit ([&] (Project& pr)
        {
            juce::Random rng (5);                     // the same sequence in every render
            pr.pattern.bars = 1;
            patterns::applyPreset (pr, 0, rng);
            setup (pr);
        });
        p->worker.update (120.0);
        Head head;
        if (keys)
        {
            const auto note = juce::MidiMessage::noteOn (1, kRootNote + 2, 1.0f);
            return run (*p, (int) (2 * kSr), 256, nullptr, &note);
        }
        p->setPlayHead (&head);
        auto out = run (*p, (int) (2 * kSr), 256, &head);
        p->setPlayHead (nullptr);
        return out;
    };
    auto difference = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        float worst = 0.f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < a.getNumSamples(); ++i)
                worst = juce::jmax (worst, std::abs (a.getSample (c, i) - b.getSample (c, i)));
        return worst;
    };

    const auto plain = render ([] (Project&) {}, false);
    const auto sent = render ([] (Project& pr) { for (auto& c : pr.pattern.cells) c.bus1 = true; }, false);
    const auto master = render ([] (Project& pr) { pr.chains[2].slots[0] = defaultSlot (FxType::Distortion); }, false);
    std::printf ("effects through processBlock: send to bus 1 %.4f, distortion on master %.4f\n",
                 difference (plain, sent), difference (plain, master));
    CHECK (peak (plain) > 0.05f && difference (plain, sent) > 0.01f, "processor: a send to bus 1 is heard");
    CHECK (difference (plain, master) > 0.01f, "processor: a master effect is heard");

    const auto keyPlain = render ([] (Project&) {}, true);
    const auto keyMaster = render ([] (Project& pr) { pr.chains[2].slots[0] = defaultSlot (FxType::Distortion); }, true);
    const auto keySent = render ([] (Project& pr) { for (auto& c : pr.pattern.cells) c.bus1 = true; }, true);
    std::printf ("keys: master effect %.4f, cells sent to bus 1 %.4f\n", difference (keyPlain, keyMaster), difference (keyPlain, keySent));

    // the Effects tab reads the shaper's phase from the processor (1.8)
    auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("fx_settings"));
    p->setPlayConfigDetails (0, 2, kSr, 256);
    p->prepareToPlay (kSr, 256);
    p->loadLoop (dir.getChildFile ("Perc/hits_a.wav"));
    p->shared.edit ([] (Project& pr) { pr.chains[2].slots[1] = defaultSlot (FxType::Shaper); });
    Head head;
    p->setPlayHead (&head);
    run (*p, (int) (0.5 * kSr), 256, &head);
    p->setPlayHead (nullptr);
    const float phase = p->fxDisplay (2, 1).phase.load();
    CHECK (phase >= 0.f && phase < 1.f && p->fxDisplay (2, 0).phase.load() == -1.f,
           "processor: the shaper's phase reaches the display");
}

// Drag to DAW renders from the lap the DAW is on, so Chance and the rest choose what played there,
// and writes floats, so a mix above 0 dBFS is not clipped.
static void testBounce (const File& dir, const File& temp)
{
    auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("bounce_settings"));
    p->setPlayConfigDetails (0, 2, kSr, 512);
    p->prepareToPlay (kSr, 512);
    p->loadLoop (dir.getChildFile ("Perc/hits_a.wav"));
    p->shared.edit ([] (Project& pr)
    {
        juce::Random rng (5);
        pr.pattern.bars = 1;
        patterns::applyPreset (pr, 1, rng);           // eighths
    });
    set (*p, ids::chance, 0.5f);

    Head head;
    const auto pattern = p->shared.snapshot().pattern;
    const double lapPpq = pattern.totalSteps() * pattern.ppqPerStep();
    const int lap = (int) std::lround (lapPpq * 60.0 / head.bpm * kSr);
    head.from = 5 * lapPpq;
    p->worker.update (head.bpm);
    p->setPlayHead (&head);
    const auto live = run (*p, lap, 512, &head);
    head.playing = false;                             // the DAW stops at the start of that lap
    run (*p, 512, 512, &head);
    const auto wav = p->bounceToTempFile (1);
    p->setPlayHead (nullptr);
    const auto s = readAudioFile (wav);
    wav.deleteFile();
    float worst = 1.f;
    if (s != nullptr && s->length() >= lap)
    {
        worst = 0.f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < lap; ++i)
                worst = juce::jmax (worst, std::abs (s->audio.getSample (c, i) - live.getSample (c, i)));
    }
    std::printf ("bounce from lap 5 against what played there: worst difference %.6f\n", worst);
    CHECK (peak (live) > 0.05f && worst < 1.0e-4f, "bounce: starts at the lap the DAW is on");

    set (*p, ids::gain, 12.f);
    p->shared.edit ([] (Project& pr) { pr.loops[0].gainDb = 12.f; });
    const auto hot = p->bounceToTempFile (1);
    const auto h = readAudioFile (hot);
    hot.deleteFile();
    CHECK (h != nullptr && peak (h->audio) > 1.05f, "bounce: a mix above 0 dBFS is written unclipped");
}

// Once the DAW has played, stopping it does not set the sequence running at the internal tempo:
// Play has to be pressed again. The processor keeps this rule, whether the window is open or not.
static void testHostTakesOver (const File& dir, const File& temp)
{
    auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("takeover_settings"));
    p->setPlayConfigDetails (0, 2, kSr, 256);
    p->prepareToPlay (kSr, 256);
    p->loadLoop (dir.getChildFile ("Perc/hits_a.wav"));
    p->toggleInternalPlay();
    run (*p, 4800);
    CHECK (p->isRunning() && p->internalPlayOn(), "Play starts the internal transport");

    Head head;
    p->setPlayHead (&head);
    run (*p, 48000, 256, &head);
    head.playing = false;
    run (*p, 48000, 256, &head);
    CHECK (! p->isRunning() && ! p->internalPlayOn(), "the DAW played and stopped: the sequence stays stopped");
    p->setPlayHead (nullptr);
    run (*p, 4800);
    CHECK (! p->isRunning(), "and stays stopped without a play head");

    p->toggleInternalPlay();
    run (*p, 4800);
    CHECK (p->isRunning() && p->internalPlayOn(), "Play pressed again starts it");
    p->toggleInternalPlay();
    run (*p, 4800);
    CHECK (! p->isRunning() && ! p->internalPlayOn(), "and Play again stops it");

    // a state saved while Play was on does not start the sequence when it is loaded
    set (*p, ids::play, 1.f);
    run (*p, 256);
    CHECK (p->isRunning(), "the Play parameter switched on starts it");
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = std::make_unique<ChopShopProcessor> (temp.getChildFile ("takeover_settings2"));
    q->setPlayConfigDetails (0, 2, kSr, 256);
    q->prepareToPlay (kSr, 256);
    q->setStateInformation (state.getData(), (int) state.getSize());
    run (*q, 4800);
    CHECK (! q->isRunning() && ! q->internalPlayOn(), "a loaded state does not start the sequence");
}

// Listens as a host does for "the project changed" (updateHostDisplay, non-parameter state).
struct StateListener : juce::AudioProcessorListener
{
    int changes = 0, offThread = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override
    {
        if (! d.nonParameterStateChanged) return;
        ++changes;
        if (! juce::MessageManager::getInstance()->isThisTheMessageThread()) ++offThread;
    }
};

// Runs the message loop, which the test otherwise does not have, for `ms`.
static void pump (int ms)
{
    const auto from = juce::Time::getMillisecondCounter();
    do
    {
        MSG m;
        while (PeekMessageW (&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&m); DispatchMessageW (&m); }
        juce::Thread::sleep (5);
    } while (juce::Time::getMillisecondCounter() - from < (juce::uint32) ms);
}

// The host hears of every change to what it would save, so it asks to save before closing, and of
// nothing else.
static void testHostToldOfEdits (const File& dir, const File& temp)
{
    auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("told_settings"));
    p->setPlayConfigDetails (0, 2, kSr, 256);
    p->prepareToPlay (kSr, 256);
    StateListener host;
    p->addListener (&host);
    auto told = [&] (const std::function<void()>& fn)
    {
        pump (400);
        const int before = host.changes;
        fn();
        pump (400);
        return host.changes - before;
    };
    // exactly one report: waits for it, however busy the machine is, then for a second that must not come
    auto toldOnce = [&] (const std::function<void()>& fn)
    {
        const int before = host.changes;
        fn();
        for (int waited = 0; host.changes == before && waited < 30000; waited += 50) pump (50);
        pump (400);
        return host.changes - before == 1;
    };

    CHECK (toldOnce ([&] { p->loadLoop (dir.getChildFile ("Perc/hits_a.wav")); }), "host told: a loaded loop");
    CHECK (toldOnce ([&] { p->shared.edit ([] (Project& pr) { patterns::deleteCell (pr, 0); }); }), "host told: a deleted cell");
    CHECK (toldOnce ([&] { p->shared.undo(); }), "host told: undo");
    CHECK (toldOnce ([&] { p->shared.redo(); }), "host told: redo");
    CHECK (toldOnce ([&] { p->shared.moveMarker (0, 2, p->shared.snapshot().loops[0].starts[2] + 500); }),
           "host told: a moved slice marker");
    CHECK (toldOnce ([&] { p->shared.edit ([] (Project& pr) { pr.guide.volumeDb = -6.f; }, false); }),
           "host told: a guide setting, which undo does not take");
    CHECK (toldOnce ([&] { p->setLibraryFolder (dir); }), "host told: another library folder, saved with the project");

    CHECK (told ([&] { p->setLibraryFolder (dir); }) == 0, "host not told: the same folder again");
    CHECK (told ([&] { p->shared.edit ([] (Project&) {}); }) == 0, "host not told: an edit that changed nothing");
    CHECK (told ([&] { p->worker.update (150.0); }) == 0, "host not told: the stretch worker's audio");
    CHECK (told ([&] { p->previewFile (dir.getChildFile ("top.wav"), false); run (*p, 4800); p->stopFilePreview(); }) == 0,
           "host not told: a preview");
    juce::MemoryBlock state;
    CHECK (told ([&] { p->getStateInformation (state); }) == 0, "host not told: a save");
    CHECK (told ([&] { p->setStateInformation (state.getData(), (int) state.getSize()); }) == 0, "host not told: a state it loads");
    auto tree = juce::ValueTree::readFromData (state.getData(), state.getSize());
    for (auto child : tree.getChildWithName ("PROJECT"))
        if (child.hasType ("LOOP")) child.removeProperty ("file", nullptr);   // before 1.5: the load fills the paths in
    juce::MemoryOutputStream old;
    tree.writeToStream (old);
    CHECK (told ([&] { p->setStateInformation (old.getData(), (int) old.getDataSize()); }) == 0
               && p->shared.snapshot().loops[0].file.isNotEmpty(),
           "host not told: an old state it loads");

    // a drag: many edits, one undo step
    pump (400);
    const int before = host.changes;
    p->shared.pushUndo();
    int edits = 0;
    for (const auto from = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - from < 1500; ++edits)
    {
        p->shared.edit ([edits] (Project& pr) { pr.pattern.swing = (float) (edits % 100) / 100.f; }, false);
        pump (5);
    }
    pump (400);
    std::printf ("host told %d times of a 1.5 s drag of %d edits\n", host.changes - before, edits);
    CHECK (edits > 20 && host.changes - before >= 1 && host.changes - before <= 8, "host told: a long drag does not flood it");
    CHECK (host.offThread == 0, "host told: from the message thread");
    p->removeListener (&host);
}

// One bar of `hits` equal slices over a steady tone, so any silence in the output is the player's.
static std::unique_ptr<ChopShopProcessor> toneProcessor (const File& settings, int hits = 16)
{
    auto p = std::make_unique<ChopShopProcessor> (settings);
    p->setPlayConfigDetails (0, 2, kSr, 512);
    p->prepareToPlay (kSr, 512);
    auto tone = std::make_shared<Sample>();
    tone->sampleRate = kSr;
    tone->audio.setSize (2, (int) (2 * kSr));
    for (int i = 0; i < tone->length(); ++i)
        for (int c = 0; c < 2; ++c)
            tone->audio.setSample (c, i, 0.4f * (float) std::sin (kTwoPi * 220.0 * i / kSr));
    p->shared.setLoop (0, "tone", tone, 120.0, 0);
    auto slicing = p->shared.snapshot().loops[0].slicing;
    slicing.mode = SliceMode::Fixed;
    slicing.fixedCount = hits;
    p->shared.reslice (0, slicing);
    p->shared.edit ([hits] (Project& pr)
    {
        pr.pattern = {};
        for (int i = 0; i < hits; ++i)
        {
            Cell c;
            c.length = 16 / hits;
            c.start = i * c.length;
            c.pid = i;
            pr.pattern.pids.push_back ({ 0, i });
            pr.pattern.cells.push_back (c);
        }
    });
    return p;
}

// `seconds` of 512-sample blocks, the host's tempo going from `from` to `to`; `live` keeps them in
// step with the clock, so the stretch worker runs beside them.
static void play (ChopShopProcessor& p, Head& head, double from, double to, double seconds, bool live,
                  std::vector<float>& out, int* stretches = nullptr)
{
    constexpr int block = 512;
    juce::AudioBuffer<float> b (2, block);
    const int blocks = (int) (seconds * kSr / block);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    auto id = p.shared.snapshot().loops[0].pId;
    for (int i = 0; i < blocks; ++i)
    {
        while (live && juce::Time::getMillisecondCounterHiRes() - start < i * 1000.0 * block / kSr)
            juce::Thread::sleep (1);
        head.bpm = from + (to - from) * i / blocks;
        juce::MidiBuffer midi;
        b.clear();
        p.processBlock (b, midi);
        head.ppq += block * head.bpm / 60.0 / kSr;
        out.insert (out.end(), b.getReadPointer (0), b.getReadPointer (0) + block);
        if (stretches != nullptr)
            if (const auto now = p.shared.snapshot().loops[0].pId; now != id)
            {
                id = now;
                ++*stretches;
            }
    }
}

// The share of 1 ms windows that sound.
static double soundShare (const std::vector<float>& a)
{
    const int w = (int) (kSr / 1000.0);
    int on = 0, all = 0;
    for (int pos = 0; pos + w <= (int) a.size(); pos += w, ++all)
    {
        double sum = 0.0;
        for (int i = pos; i < pos + w; ++i) sum += (double) a[(size_t) i] * a[(size_t) i];
        on += std::sqrt (sum / w) > 0.02 ? 1 : 0;
    }
    return all > 0 ? (double) on / all : 0.0;
}

// A tempo ramp in the host does not chop the sound, offline or live, an offline ramp is quick and
// repeats, and the tempo it ends on is stretched exactly.
static void testTempoRamp (const File& temp)
{
    double steady = 0.0;
    auto render = [&] (double from, double to, std::vector<float>& out, int* stretches)
    {
        auto p = toneProcessor (temp.getChildFile ("ramp_settings"));
        Head head;
        head.bpm = from;
        p->setPlayHead (&head);
        p->setNonRealtime (true);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        play (*p, head, from, to, 4.0, false, out, stretches);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::vector<float> rest;
        play (*p, head, to, to, 0.5, false, rest);
        CHECK (p->worker.upToDate (to), "offline: the tempo the ramp ends on is stretched exactly");
        p->setPlayHead (nullptr);
        return ms;
    };
    std::vector<float> fixed, ramp, again;
    render (123.0, 123.0, fixed, nullptr);
    steady = soundShare (fixed);
    int stretches = 0;
    const double ms = render (120.0, 126.0, ramp, &stretches);
    render (120.0, 126.0, again, nullptr);
    std::printf ("offline ramp 120 to 126: sound %.1f %% (fixed tempo %.1f %%), 4 s in %.0f ms, %d stretches\n",
                 100.0 * soundShare (ramp), 100.0 * steady, ms, stretches);
    CHECK (soundShare (ramp) >= 0.97 * steady, "offline ramp: the sound goes on");
    CHECK (stretches <= 10, "offline ramp: few stretches");
   #if ! JUCE_DEBUG
    CHECK (ms < 2000.0, "offline ramp: much faster than real time");   // a Debug stretch is far slower
   #else
    juce::ignoreUnused (ms);
   #endif
    CHECK (ramp == again, "offline ramp: the same audio every time");

    // A tempo map's step under 1 % at a bar line, the host splitting its block there: the bar-long
    // hit starting on the line is stretched for the new tempo, so no gap opens before the bar ends.
    {
        auto p = toneProcessor (temp.getChildFile ("ramp_settings"), 1);
        Head head;
        p->setPlayHead (&head);
        p->setNonRealtime (true);
        double silent[2] {};
        for (int bar = 0; bar < 2; ++bar)
        {
            head.bpm = bar == 0 ? 120.9 : 120.0;
            std::vector<float> out;
            const double line = 4.0 * (bar + 1);
            while (head.ppq < line - 1.0e-9)
            {
                const int n = juce::jlimit (1, 512, (int) std::ceil ((line - head.ppq) * 60.0 * kSr / head.bpm - 1.0e-6));
                juce::AudioBuffer<float> b (2, n);
                juce::MidiBuffer midi;
                b.clear();
                p->processBlock (b, midi);
                head.ppq += n * head.bpm / 60.0 / kSr;
                out.insert (out.end(), b.getReadPointer (0), b.getReadPointer (0) + n);
            }
            silent[bar] = (1.0 - soundShare (out)) * (double) out.size() / kSr * 1000.0;
        }
        std::printf ("offline step 120.9 to 120: silent %.0f ms of the bar before, %.0f ms of the bar after\n", silent[0], silent[1]);
        CHECK (silent[1] <= silent[0] + 2.0, "offline: a small step after a rest is stretched exactly from its first block");
        p->setPlayHead (nullptr);
    }

    auto p = toneProcessor (temp.getChildFile ("ramp_settings"));
    Head head;
    head.bpm = 126.0;
    p->setPlayHead (&head);
    std::vector<float> settle, moving, creeping, rest;
    // A stretch takes far longer on a loaded computer or in a Debug build, so each stage goes on
    // until its state is reached, a minute at most.
    constexpr double tick = 10.5 * 512 / kSr;                          // ten blocks
    auto late = [] (juce::uint32 since) { return juce::Time::getMillisecondCounter() - since > 60000u; };
    auto restAt = [&] (double bpm, std::vector<float>& out)
    {
        for (const auto since = juce::Time::getMillisecondCounter(); ! late (since);)
        {
            play (*p, head, bpm, bpm, tick, true, out);
            if (p->worker.upToDate (bpm)) return true;
        }
        return false;
    };
    CHECK (restAt (126.0, settle), "live: the first tempo is stretched");

    // Fast, 2 BPM a second: down to 123.6, then between there and 124.4, for 1.5 s at least and until
    // a stretch made on the way is in.
    double bpm = 126.0, by = -0.2, followed = 0.0;
    const auto since = juce::Time::getMillisecondCounter();
    for (int i = 0; (i < 15 || followed == 0.0) && ! late (since); ++i)
    {
        play (*p, head, bpm, bpm + by, tick, true, moving);
        bpm += by;
        if (bpm < 123.6) by = 0.2;
        if (bpm > 124.4) by = -0.2;
        const double at = p->shared.snapshot().loops[0].pBpm;
        if (followed == 0.0 && at > 0.0 && at < 125.0) followed = at;
    }
    play (*p, head, bpm, 123.0, 0.5, true, moving);
    play (*p, head, 123.0, 122.85, 1.5, true, creeping);               // slow: under 0.01 BPM in 60 ms
    const bool exact = restAt (122.85, rest);
    std::printf ("live ramp 126 to 122.85: sound %.1f %% fast, %.1f %% slow, stretched for %.2f BPM while it moved\n",
                 100.0 * soundShare (moving), 100.0 * soundShare (creeping), followed);
    CHECK (soundShare (moving) >= 0.97 * steady, "live ramp: the sound goes on");
    CHECK (soundShare (creeping) >= 0.97 * steady, "slow live ramp: the sound goes on");
    CHECK (followed > 0.0, "live ramp: the stretch follows a moving tempo");
    CHECK (exact, "live: the tempo the ramp ends on is stretched exactly");
    p->setPlayHead (nullptr);
}

// 1.12 (review 2.4): closing the plugin while long loops are being stretched does not wait for the
// stretch, and what was cut off installs nothing.
static void testWorkerStopsQuickly()
{
    SharedProject sp;
    for (int slot = 0; slot < kMaxLoops; ++slot)
        sp.setLoop (slot, "long " + juce::String (slot), makeHits (32, 30.0, kSr), 120.0, 0);

    double full = 0.0;
    {
        StretchWorker w (sp);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        w.update (97.0);
        full = juce::Time::getMillisecondCounterHiRes() - t0;
    }

    StretchWorker w (sp);
    w.setTempo (83.0);
    w.start();
    juce::Thread::sleep (500);   // the worker waits about 180 ms for the tempo to settle, then stretches
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    w.stop();
    const double stopMs = juce::Time::getMillisecondCounterHiRes() - t0;
    std::printf ("worker: a full stretch of four 30 s loops %.0f ms, stop during one %.1f ms\n", full, stopMs);
    // The 100 ms promise is for the Release build. Unoptimised (Debug), one 8192-sample piece of
    // Signalsmith takes about 125 ms on the owner's machine (1.13), so Debug allows 500 ms.
#if JUCE_DEBUG
    constexpr double budgetMs = 500.0;
#else
    constexpr double budgetMs = 100.0;
#endif
    CHECK (full > 1000.0 && stopMs < budgetMs, "closing during a stretch takes under 100 ms (Release; 500 ms in Debug)");

    const auto pr = sp.snapshot();
    bool whole = true;
    for (const auto& l : pr.loops)
        if (l.loaded())
            whole = whole && l.processed != nullptr
                    && std::abs (l.processed->length() - juce::roundToInt (l.source->length() * 120.0 / l.pBpm)) <= 2;
    CHECK (whole, "a stretch cut off installs nothing half done");
}

int main()
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("chopshop_test_" + juce::Uuid().toString());
    temp.createDirectory();
    const auto lib = makeLibrary (temp.getChildFile ("lib"));

    testLibrary (lib, temp);
    testMigrateSettings (temp);
    testReturnParameters (temp);
    testProcessor (lib, temp);
    testEffectsThroughProcessor (lib, temp);
    testBounce (lib, temp);
    testHostTakesOver (lib, temp);
    testHostToldOfEdits (lib, temp);
    testTempoRamp (temp);
    testWorkerStopsQuickly();

    temp.deleteRecursively();
    return testResult();
}
