#include "StretchWorker.h"
#include "Stretch.h"
#include <cmath>

namespace cs
{
StretchWorker::StretchWorker (SharedProject& s) : juce::Thread ("SampleSlicerX stretch"), shared (s) {}
StretchWorker::~StretchWorker() { stop(); }

void StretchWorker::start() { startThread (juce::Thread::Priority::low); }
// The worker checks for a stop between loops and between pieces of a stretch, so this returns
// within a piece's time (milliseconds); the long limit is only a last resort.
void StretchWorker::stop()  { stopThread (20000); }

StretchWorker::Job StretchWorker::wanted (const Project& p, int slot, double bpm)
{
    Job j;
    const auto& l = p.loops[(size_t) slot];
    if (! l.loaded()) return j;
    j.loopId = l.id;
    j.starts = l.starts;
    j.end = l.end;
    j.ratio = l.stretch && bpm > 1.0 ? juce::jlimit (0.25, 4.0, l.tempo / bpm) : 1.0;
    j.semis = totalSemitones (p, slot);
    return j;
}

bool StretchWorker::matches (const Project& p, int slot, const Job& j, double slack) const
{
    const auto& d = done[(size_t) slot];
    const auto& l = p.loops[(size_t) slot];
    return d.loopId == j.loopId && l.pId != 0 && l.pId == d.installedId && d.starts == j.starts && d.end == j.end
           && std::abs (d.ratio - j.ratio) < juce::jmax (1.0e-4, slack * j.ratio) && std::abs (d.semis - j.semis) < 0.01f;
}

bool StretchWorker::upToDate (double bpm) const
{
    const juce::ScopedLock sl (busy);
    const auto p = shared.snapshot();
    for (int i = 0; i < kMaxLoops; ++i)
        if (p.loops[(size_t) i].loaded() && ! matches (p, i, wanted (p, i, bpm), 0.0))
            return false;
    return true;
}

void StretchWorker::update (double bpm, double slack)
{
    const juce::ScopedLock sl (busy);
    // On the worker thread a stop ends the pass at once, with nothing half done installed. On any
    // other thread (a drag, the tests) threadShouldExit() stays false.
    auto stopping = [this] { return threadShouldExit(); };
    for (int i = 0; i < kMaxLoops; ++i)
    {
        if (stopping()) return;
        const auto p = shared.snapshot();
        const auto& l = p.loops[(size_t) i];
        if (! l.loaded()) continue;
        auto j = wanted (p, i, bpm);
        if (matches (p, i, j, slack)) continue;

        std::shared_ptr<Sample> out = stretchAndShift (*l.source, j.ratio, j.semis, stopping);
        if (stopping()) return;
        std::vector<int> starts;
        int end = j.end;
        if (out != nullptr)
        {
            const double scale = juce::jlimit (0.25, 4.0, j.ratio);
            for (int s : j.starts)
                starts.push_back (juce::jmin (out->length() - 1, juce::roundToInt (s * scale)));
            end = juce::jmin (out->length(), juce::roundToInt (j.end * scale));
        }
        else
            starts = j.starts;   // neutral: play the source

        shared.installProcessed (i, j.loopId, out, std::move (starts), end, bpm, j.semis);
        j.installedId = shared.snapshot().loops[(size_t) i].pId;
        done[(size_t) i] = std::move (j);
    }
}

void StretchWorker::setRendering (bool now) noexcept
{
    if (rendering.exchange (now) != now) newRender = true;
}

void StretchWorker::updateForRender (double bpm, double seconds)
{
    const juce::ScopedLock sl (busy);   // waits out a pass the worker thread is in
    bool ramping = false;   // the first change after a rest (a tempo map's step) is no ramp yet
    if (newRender.exchange (false))                   { renderBpm = bpm; rested = kRestSeconds; }
    else if (std::abs (bpm - renderBpm) > kRestBpm)   { ramping = rested < kRestSeconds; renderBpm = bpm; rested = 0.0; }
    else                                              { rested += seconds; ramping = rested < kRestSeconds; }
    update (bpm, ramping ? kRampSlack : 0.0);
}

void StretchWorker::run()
{
    double last = 0.0;
    int stable = 0, unsettled = 0;
    while (! threadShouldExit())
    {
        // wait for the tempo to settle so a tempo ramp doesn't restretch on every step; while it
        // goes on moving (300 ms), redo what has drifted more than kRampSlack
        const double bpm = tempo.load();
        if (std::abs (bpm - last) <= kRestBpm) ++stable;
        else { stable = 0; last = bpm; }
        unsettled = stable >= 3 ? 0 : unsettled + 1;
        if (! rendering.load())         // a render stretches for itself (updateForRender)
        {
            const juce::ScopedLock sl (busy);
            const int version = shared.version.load();
            if (! rendering.load())     // unless one began while this waited
            {
                if (stable >= 3 && (version != checkedVersion || bpm != checkedBpm))
                {
                    update (bpm);       // its own installs bump the version: one more pass confirms
                    checkedVersion = version;
                    checkedBpm = bpm;
                }
                else if (unsettled >= 5)
                    update (bpm, kRampSlack);
            }
        }
        shared.collectGarbage();
        wait (60);
    }
}
}
