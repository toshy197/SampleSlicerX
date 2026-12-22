#pragma once

#include "Project.h"
#include <juce_core/juce_core.h>

namespace cs
{
// Keeps every loop's `processed` buffer stretched to the host tempo and pitched to the master key.
class StretchWorker : private juce::Thread
{
public:
    explicit StretchWorker (SharedProject&);
    ~StretchWorker() override;

    void start();
    void stop();
    void setTempo (double bpm) noexcept { tempo.store (bpm); }

    // Brings every loop up to date on the calling thread. Not for a real-time thread. A stretch within
    // `slack` (a share of the wanted length) stays as it is.
    void update (double bpm, double slack = 0.0);
    bool upToDate (double bpm) const;

    // One block of an offline render, `seconds` long, on the render's thread. While the tempo moves,
    // stretches within kRampSlack stay; they are exact on the first block of a render, on the first
    // change after a rest and once the tempo has rested for kRestSeconds. Goes by the blocks given
    // alone, so a render repeats.
    void updateForRender (double bpm, double seconds);
    // While rendering, the worker thread leaves the stretching to updateForRender.
    void setRendering (bool) noexcept;
    void restartRender() noexcept { newRender = true; }

    // While the tempo moves a stretched loop may be this far off its exact length, as a share: each
    // redo stretches every loop again, and 1 % is 1.2 ms of a sixteenth at 125 BPM.
    static constexpr double kRampSlack = 0.01;
    static constexpr double kRestBpm = 0.001;       // the tempo rests while it stays this close
    static constexpr double kRestSeconds = 0.25;    // of audio, offline

private:
    struct Job
    {
        uint64_t loopId = 0, installedId = 0;
        std::vector<int> starts;
        int end = 0;
        double ratio = 0.0;
        float semis = 0.0f;
    };

    static Job wanted (const Project&, int slot, double bpm);
    bool matches (const Project&, int slot, const Job&, double slack) const;
    void run() override;

    SharedProject& shared;
    std::atomic<double> tempo { 120.0 };
    std::atomic<bool> rendering { false }, newRender { true };
    double renderBpm = 0.0, rested = 0.0;   // the render's tempo and how long it has rested; under `busy`
    juce::CriticalSection busy;
    std::array<Job, kMaxLoops> done;
    int checkedVersion = -1;      // project version and tempo the last update saw
    double checkedBpm = 0.0;
};
}
