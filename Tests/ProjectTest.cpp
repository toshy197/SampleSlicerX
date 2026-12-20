// Project state, undo and pattern editing tests. Headless.
#include "TestUtil.h"
#include "Core/Fx.h"
#include "Core/Patterns.h"
#include "Core/Project.h"
#include "Core/Slicer.h"

using namespace cs;
namespace pat = cs::patterns;

static bool wellFormed (const Project& pr)
{
    const auto& p = pr.pattern;
    int end = 0;
    for (auto& c : p.cells)
    {
        if (c.start < end || c.length < 1 || c.endStep() > p.totalSteps()) return false;
        if (c.pid >= (int) p.pids.size()) return false;
        if (c.pid >= 0 && pr.loadedCount() > 0 && ! pat::refExists (pr, p.pids[(size_t) c.pid])) return false;
        end = c.endStep();
    }
    return (int) p.cells.size() <= kMaxCells;
}

static void load (SharedProject& sp, int slot, int hits = 8)
{
    sp.setLoop (slot, "loop" + juce::String (slot), makeHits (hits));
}

static void testLoading()
{
    SharedProject sp;
    CHECK (sp.project.chains[0].slots[0].type == FxType::Delay, "default: delay on bus 1");
    CHECK (sp.project.chains[1].slots[0].type == FxType::Reverb, "default: reverb on bus 2");

    load (sp, 0);
    CHECK (sp.project.loops[0].loaded() && sp.project.loops[0].starts.size() == 8, "load: sliced");
    CHECK (std::abs (sp.project.loops[0].tempo - 120.0) < 0.01, "load: tempo detected");
    CHECK (! sp.project.pattern.cells.empty() && wellFormed (sp.project), "load: first loop makes a sequence");
    CHECK (kRootNote == 0 && sp.project.keyMap[0] == (SliceRef { 0, 0 }) && sp.project.keyMap[7] == (SliceRef { 0, 7 })
           && ! sp.project.keyMap[8].valid(), "load: default keys from C0");

    SharedProject again;
    load (again, 0);
    CHECK (again.project.pattern.cells.size() == sp.project.pattern.cells.size(), "load: first sequence is repeatable");

    const auto cells = sp.project.pattern.cells.size();
    load (sp, 1, 4);
    CHECK (sp.project.pattern.cells.size() == cells, "add loop: sequence kept");
    sp.edit ([] (Project& p) { p.chains[2].slots[0].type = FxType::Filter; });
    sp.setLoop (0, "other", makeHits (4));
    CHECK (sp.project.pattern.cells.size() == cells && wellFormed (sp.project), "replace: sequence kept, refs valid");
    CHECK (sp.project.chains[2].slots[0].type == FxType::Filter, "replace: effects kept");

    sp.removeLoop (0);
    CHECK (! sp.project.loops[0].loaded() && wellFormed (sp.project), "remove: refs move to the other loop");
}

static void testKeyMatching()
{
    SharedProject sp;
    sp.setLoop (0, "a", makeHits(), 120.0, 2);     // D
    sp.setLoop (1, "b", makeHits(), 128.0, 11);    // B
    CHECK (masterKey (sp.project) == 2, "key: first loop is master");
    CHECK (totalSemitones (sp.project, 0) == 0.f, "key: master unshifted");
    CHECK (totalSemitones (sp.project, 1) == 3.f, "key: second loop matched");
    sp.edit ([] (Project& p) { p.globalPitch = -2; p.loops[1].pitch = 1; });
    CHECK (totalSemitones (sp.project, 1) == 2.f, "key: global and loop pitch add up");
}

static void testRandomise()
{
    SharedProject sp;
    load (sp, 0);
    load (sp, 1);
    juce::Random rng (3);
    bool ok = true, sawBoth = false;
    for (int i = 0; i < 300; ++i)
    {
        sp.edit ([&] (Project& p) { pat::randomizeAll (p, rng); });
        ok = ok && wellFormed (sp.project);
        bool a = false, b = false;
        for (auto& r : sp.project.pattern.pids) { a = a || r.loop == 0; b = b || r.loop == 1; }
        sawBoth = sawBoth || (a && b);
    }
    CHECK (ok, "randomize all: always well formed");
    CHECK (sawBoth, "randomize all: uses several loops");

    // locked cells and locked gaps survive
    sp.edit ([&] (Project& p)
    {
        p.pattern.bars = 1;
        pat::applyPreset (p, 1, rng);          // eighths
        pat::deleteCell (p, 7);
        pat::toggleLock (p, 14);               // lock the empty space
        pat::toggleLock (p, 0);
    });
    const auto lockedCell = sp.project.pattern.cells.front();
    const auto lockedRef = pat::refOf (sp.project, lockedCell);
    for (int i = 0; i < 100; ++i)
    {
        sp.edit ([&] (Project& p)
        {
            pat::randomizeAll (p, rng);
            pat::randomizeSlices (p, rng);
            pat::randomizeRepeats (p, rng);
            pat::randomizePitch (p, rng, 0, 12, true);
        });
        const auto& cells = sp.project.pattern.cells;
        ok = ok && wellFormed (sp.project) && ! cells.empty() && cells.front().locked && cells.front().start == 0
             && cells.front().length == lockedCell.length && cells.front().repeats == lockedCell.repeats
             && cells.front().pitch == lockedCell.pitch && pat::refOf (sp.project, cells.front()) == lockedRef;
        const int gap = pat::cellAt (sp.project.pattern, 14);
        ok = ok && gap >= 0 && sp.project.pattern.cells[(size_t) gap].pid < 0;
    }
    CHECK (ok, "lock: cell and empty gap survive randomise");
}

static void testSliceStructure()
{
    SharedProject sp;
    sp.setLoop (0, "a", makeHits (32, 8.0));
    juce::Random rng (5);
    const int preset = 13;   // first slice pattern
    CHECK (! pat::isRhythm (preset) && pat::presetSliceText (preset) == "1 1 2 3 3 2", "slice pattern: slices");
    CHECK (pat::presetName (preset).startsWith (pat::groupName (pat::presetGroup (preset))), "slice pattern: named by its group");
    sp.edit ([&] (Project& p) { p.pattern.bars = 1; pat::clearSequence (p); pat::applyPreset (p, preset, rng); });

    auto shape = [&]
    {
        juce::String s;
        std::vector<SliceRef> seen;
        for (auto& c : sp.project.pattern.cells)
        {
            const auto r = pat::refOf (sp.project, c);
            auto it = std::find (seen.begin(), seen.end(), r);
            if (it == seen.end()) { seen.push_back (r); it = seen.end() - 1; }
            s << (int) (it - seen.begin()) + 1;
        }
        return s;
    };
    CHECK (shape() == "112332", "slice pattern: structure applied");
    sp.edit ([&] (Project& p) { pat::randomizeSlices (p, rng); });
    CHECK (shape() == "112332", "slices button keeps the structure");

    const auto& cells = sp.project.pattern.cells;
    SliceRef unused { 0, 0 };
    while (std::any_of (cells.begin(), cells.end(), [&] (const Cell& c) { return pat::refOf (sp.project, c) == unused; }))
        ++unused.slice;
    sp.edit ([&] (Project& p) { pat::setCellSlice (p, 5, unused); });
    CHECK (shape() == "112334", "editing a cell makes a new pattern");
    sp.edit ([&] (Project& p) { pat::randomizeSlices (p, rng); });
    CHECK (shape() == "112334", "the new pattern is remembered");

    const auto ref = pat::refOf (sp.project, sp.project.pattern.cells[0]);
    sp.edit ([&] (Project& p) { pat::setCellSlice (p, 4, ref); });
    sp.edit ([&] (Project& p) { pat::randomizeSlices (p, rng); });
    CHECK (shape() == "112314", "cells given the same slice stay linked");
}

static void testPresetLibrary()
{
    // saved projects name presets by index: the first 26 keep their place
    CHECK (pat::presetName (0) == "Four on the Floor" && pat::presetName (12) == "Two Bar Drop", "presets: old rhythm indices");
    CHECK (pat::presetSliceText (25) == "1 2 3 1 2 3 1 2 3 4 4 5 5 5 5", "presets: old slice pattern indices");

    int rhythms = 0, slicePatterns = 0;
    bool sorted = true, everyGroupFull = true;
    for (int f = 0; f < pat::kFeels; ++f)
    {
        for (int i : pat::rhythmsOf ((pat::Feel) f))
            rhythms += pat::isRhythm (i) && pat::presetFeel (i) == (pat::Feel) f ? 1 : 100;
    }
    for (int g = 0; g < pat::kSliceGroups; ++g)
    {
        const auto list = pat::slicePatternsOf (g);
        slicePatterns += (int) list.size();
        everyGroupFull = everyGroupFull && list.size() == 5
                         && pat::presetName (list.front()) == pat::groupName (g) + " 01";
        for (size_t i = 1; i < list.size(); ++i)
            sorted = sorted && pat::presetComplexity (list[i - 1]) <= pat::presetComplexity (list[i]);
    }
    CHECK (rhythms + slicePatterns == pat::kPresets && slicePatterns == 40, "presets: every one listed once");
    CHECK (everyGroupFull, "presets: eight groups of five, numbered by complexity");
    CHECK (sorted, "presets: slice patterns sorted by complexity");
    CHECK (pat::presetBars (11) == 2 && pat::presetBars (41) == 1 && pat::presetBars (0) == 1, "presets: own length in bars");

    // a full lap of next visits every preset
    std::vector<int> seen;
    for (int i = 0, p = 0; i < pat::kPresets; ++i, p = pat::neighbourPreset (p, 1))
        seen.push_back (p);
    std::sort (seen.begin(), seen.end());
    CHECK (std::unique (seen.begin(), seen.end()) == seen.end() && pat::neighbourPreset (pat::neighbourPreset (5, 1), -1) == 5,
           "presets: next and previous walk the whole list");

    // triplet presets move the grid to triplets, the rest move it back
    SharedProject sp;
    load (sp, 0);
    juce::Random rng (21);
    const auto& p = sp.project.pattern;
    const int shuffle = pat::rhythmsOf (pat::Feel::triplet).front();
    sp.edit ([&] (Project& pr) { pr.pattern.bars = 1; pat::applyPreset (pr, shuffle, rng); });
    CHECK (pat::isTripletGrid (p.division) && p.totalSteps() == p.division && wellFormed (sp.project), "triplet preset: triplet grid");
    sp.edit ([&] (Project& pr) { pat::applyPreset (pr, 41, rng); });   // triplet sixteenths
    CHECK (p.division == 24 && p.cells.size() == 24, "triplet sixteenths: 1/16T grid");
    bool tripletOnly = true;
    for (int i = 0; i < 50; ++i)
    {
        sp.edit ([&] (Project& pr) { pat::randomizeAll (pr, rng); });
        tripletOnly = tripletOnly && pat::isTripletGrid (p.division) && wellFormed (sp.project);
    }
    CHECK (tripletOnly, "randomize all keeps a triplet grid");
    sp.edit ([&] (Project& pr) { pr.pattern.bars = 1; pat::applyPreset (pr, 1, rng); });
    CHECK (p.division == 16 && p.cells.size() == 8, "straight preset: back to 1/16");

    // Randomize in the panel: about the asked number of hits a bar, every one its own slice
    bool hitsRight = true;
    for (int f = 0; f < pat::kFeels; ++f)
        for (int hits : { 1, 4, 8, 15 })
        {
            sp.edit ([&] (Project& pr) { pr.pattern.bars = 2; pat::randomRhythm (pr, (pat::Feel) f, hits, rng); });
            std::vector<SliceRef> refs;
            for (auto& c : p.cells) refs.push_back (pat::refOf (sp.project, c));
            hitsRight = hitsRight && (int) p.cells.size() == 2 * juce::jmin (hits, p.stepsPerBar()) && p.cells.front().start == 0
                        && (f == 2) == pat::isTripletGrid (p.division) && p.preset == -1 && wellFormed (sp.project);
        }
    CHECK (hitsRight, "random rhythm: hits a bar, feel and grid");

    sp.edit ([&] (Project& pr) { pr.pattern.bars = 1; pat::applyPreset (pr, 13, rng); pat::freeSlices (pr, rng); });
    std::vector<int> pids;
    for (auto& c : p.cells) pids.push_back (c.pid);
    std::sort (pids.begin(), pids.end());
    CHECK (std::unique (pids.begin(), pids.end()) == pids.end() && p.cells.size() == 6, "free: every cell its own slice");

    sp.edit ([&] (Project& pr) { pat::changeDivision (pr, 12); });
    CHECK (p.division == 12, "1/8T is a grid step");
    sp.edit ([&] (Project& pr) { pat::changeDivision (pr, 20); });
    CHECK (p.division == 12, "1/20 is not");
}

// 1.13.4: shifting the grid step by step is one shift by all the steps, and shifting back gives the same cells.
static void testShiftGrid()
{
    SharedProject sp;
    load (sp, 0);
    juce::Random rng (9);
    const auto& p = sp.project.pattern;
    auto shift = [&] (int by) { sp.edit ([by] (Project& pr) { pat::shiftGrid (pr, by, 120.0); }); };
    auto same = [] (const std::vector<Cell>& a, const std::vector<Cell>& b)
    {
        bool equal = a.size() == b.size();
        for (size_t i = 0; equal && i < a.size(); ++i)
            equal = a[i].start == b[i].start && a[i].length == b[i].length && std::abs (a[i].skip - b[i].skip) < 1.0e-5f
                    && a[i].repeats == b[i].repeats && a[i].offset == b[i].offset && a[i].fadeOut == b[i].fadeOut && a[i].locked == b[i].locked;
        return equal;
    };
    auto slicesOf = [&]
    {
        std::vector<SliceRef> refs;
        for (auto& c : p.cells) refs.push_back (pat::refOf (sp.project, c));
        return refs;
    };
    sp.edit ([&] (Project& pr)
    {
        pr.pattern.bars = 1;
        pat::applyPreset (pr, 0, rng);
        auto& c = pr.pattern.cells;
        c[0].repeats = 3;
        c[1].offset = 0.25f;
        c[2].fadeOut = 0.5f;
        c[3].locked = true;
    });
    const auto start = p.cells;
    const auto startRefs = slicesOf();

    shift (2);
    const double played = pat::beatsPlayed (p, sp.project.loops[0], 2.0, p.cells[0].pitch, 120.0);
    CHECK (p.cells.size() == 5 && p.cells[0].start == 0 && p.cells[0].length == 2 && played > 0.0
               && std::abs (p.cells[0].skip - played) < 1.0e-5, "shift: the part at the top plays on, it does not start again");
    shift (-2);

    bool stepwise = same (p.cells, start);
    for (int n = 1; n <= 16; ++n)
    {
        shift (n);
        const auto once = p.cells;
        shift (-n);
        stepwise = stepwise && same (p.cells, start) && slicesOf() == startRefs;
        for (int k = 0; k < n; ++k) shift (1);
        stepwise = stepwise && same (p.cells, once) && wellFormed (sp.project);
        for (int k = 0; k < n; ++k) shift (-1);
        stepwise = stepwise && same (p.cells, start) && slicesOf() == startRefs;
    }
    CHECK (stepwise, "shift: n clicks are one shift by n, and back gives the same cells");

    shift (2);
    SharedProject loaded;
    loaded.fromValueTree (sp.toValueTree());
    CHECK (loaded.project.pattern.cells.size() == 5 && loaded.project.pattern.cells[0].wrapped, "shift: a saved project knows the cut cell");

    // a part the player changed is a cell of its own
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].pitch = 5; });
    shift (-2);
    CHECK (p.cells.size() == 5 && p.cells.back().pitch == 5 && p.cells.back().start == 14, "shift: a changed part stays apart");
}

// The part Shift Grid cut off, changed by the player, stays a cell of its own (C-3 of docs/review-antigravity.md).
static void testShiftAfterEdits()
{
    SharedProject sp;
    load (sp, 0);
    const auto& p = sp.project.pattern;
    // a hit at 12..16 shifted by 2: 14..16, and its tail at 0..2
    const auto shiftBack = [&] (int repeats, const std::function<void (Project&)>& change)
    {
        sp.edit ([&] (Project& pr)
        {
            pr.pattern.bars = 1;
            pr.pattern.pids = { { 0, 0 } };
            Cell c;
            c.pid = 0;
            c.start = 12;
            c.length = 4;
            c.repeats = repeats;
            pr.pattern.cells = { c };
            pat::shiftGrid (pr, 2, 120.0);
            change (pr);
            pat::shiftGrid (pr, -2, 120.0);
        });
        return p.cells.size();
    };
    CHECK (shiftBack (1, [] (Project&) {}) == 1 && p.cells[0].start == 12 && p.cells[0].length == 4, "shift after edits: untouched, the tail joins again");
    CHECK (shiftBack (1, [] (Project& pr) { pat::resizeCell (pr, 0, 0, 2); }) == 1, "shift after edits: an edge put back where it was is no change");
    CHECK (shiftBack (2, [] (Project& pr) { pat::resizeCell (pr, 0, 0, 1); }) == 2 && p.cells.back().length == 1, "shift after edits: a resized tail");
    CHECK (shiftBack (2, [] (Project& pr) { pat::copyToNext (pr, 0); }) == 2 && p.cells[0].start == 0 && ! p.cells[0].wrapped, "shift after edits: a copy to the next cell");
    CHECK (shiftBack (2, [] (Project& pr) { pat::placeCell (pr.pattern, 0, 2, true); }) == 2 && p.cells[0].start == 0 && ! p.cells[0].wrapped, "shift after edits: a dragged copy");
    const auto beside = [] (Project& pr) { pat::copyToNext (pr, 0); pr.pattern.cells[1].wrapped = false; };
    CHECK (shiftBack (2, [&] (Project& pr) { beside (pr); pat::moveCell (pr, 0, 4); }) == 3, "shift after edits: a moved tail");
    CHECK (shiftBack (2, [&] (Project& pr) { beside (pr); pat::placeCell (pr.pattern, 0, 4, false); }) == 3, "shift after edits: a dragged tail");
    CHECK (shiftBack (1, [] (Project& pr) { pat::cutCell (pr, 0, 1, 120.0); }) == 3, "shift after edits: a cut tail");
}

// 1.13.4: a preset's rhythm survives a coarse grid, and locked cells survive a change of grid.
static void testPresetsAndGrids()
{
    SharedProject sp;
    load (sp, 0);
    juce::Random rng (17);
    const auto& p = sp.project.pattern;
    bool right = true;
    for (int preset = 0; preset < pat::kPresets; ++preset)
        for (const int grid : { 4, 8, 12, 16, 24, 32 })
        {
            sp.edit ([&] (Project& pr)
            {
                pr.pattern.bars = 2;
                pr.pattern.cells.clear();
                pat::changeDivision (pr, grid);
                pat::applyPreset (pr, preset, rng);
            });
            Pattern own;                                   // the preset on the grid it is written on
            own.bars = 2;
            own.division = pat::presetDivision (preset);
            const auto hits = pat::presetCells (preset, own);
            bool same = hits.size() == p.cells.size();
            for (size_t i = 0; same && i < hits.size(); ++i)
                same = p.cells[i].start * own.division == hits[i].start * p.division && p.cells[i].length * own.division == hits[i].length * p.division;
            right = right && same;
        }
    CHECK (right, "every preset keeps its rhythm from every grid");

    sp.edit ([&] (Project& pr) { pr.pattern.cells.clear(); pat::changeDivision (pr, 4); pat::applyPreset (pr, 0, rng); });
    CHECK (p.division == 4 && p.cells.size() == 8, "a coarse grid stays when the preset lands on it");

    auto lockTwo = [&] (int grid, int aStart, int aLength, int bStart, int bLength)
    {
        sp.edit ([&] (Project& pr)
        {
            auto& q = pr.pattern;
            q.bars = 1;
            q.cells.clear();
            pat::changeDivision (pr, grid);
            for (const auto& [at, length] : { std::pair (aStart, aLength), std::pair (bStart, bLength) })
            {
                Cell c;
                c.start = at;
                c.length = length;
                c.locked = true;
                c.pid = (int) q.pids.size();
                q.pids.push_back ({ 0, 1 });
                q.cells.push_back (c);
            }
            pat::sanitize (q);
            pat::applyPreset (pr, pat::rhythmsOf (pat::Feel::triplet).front(), rng);
        });
        // where the two are now, in beats of the bar
        int found = 0;
        for (auto& c : p.cells)
            if (c.locked && ((c.start * grid == aStart * p.division && c.length * grid == aLength * p.division)
                             || (c.start * grid == bStart * p.division && c.length * grid == bLength * p.division)))
                ++found;
        return found;
    };
    CHECK (lockTwo (32, 4, 1, 8, 4) == 2 && p.division == 32 && wellFormed (sp.project), "a triplet preset leaves locked 1/32 cells where they are");
    CHECK (lockTwo (16, 2, 2, 8, 4) == 2 && pat::isTripletGrid (p.division), "the grid still changes when the locked cells land on the new one");
}

static void testCellOps()
{
    SharedProject sp;
    load (sp, 0);
    juce::Random rng (9);
    auto reset = [&] { sp.edit ([&] (Project& p) { p.pattern.bars = 1; pat::clearSequence (p); pat::applyPreset (p, 0, rng); }); };
    auto& p = sp.project.pattern;

    reset();
    CHECK (p.cells.size() == 4 && p.totalSteps() == 16, "quarters");
    sp.edit ([&] (Project& pr) { pat::cutCell (pr, 0, 2, 120.0); });
    CHECK (p.cells.size() == 5 && p.cells[0].length == 2 && p.cells[1].start == 2 && p.cells[1].length == 2, "split");
    sp.edit ([] (Project& pr) { pat::deleteCell (pr, 1); });
    CHECK (p.cells.size() == 4 && pat::cellAt (p, 2) < 0, "delete leaves a gap");
    sp.edit ([&] (Project& pr) { pat::addCell (pr, 2, rng); });
    CHECK (pat::cellAt (p, 3) >= 0 && wellFormed (sp.project), "add into a gap");

    reset();
    sp.edit ([] (Project& pr) { pat::resizeCell (pr, 0, 0, 100); });
    CHECK (p.cells[0].length == 4, "resize stops at the neighbour");
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].repeats = 3; pat::swapCells (pr, 0, 1); });
    CHECK (p.cells[1].repeats == 3 && p.cells[0].repeats == 1 && p.cells[0].start == 0, "swap moves contents");
    sp.edit ([] (Project& pr) { pat::copyToNext (pr, 1); });
    CHECK (p.cells[2].repeats == 3 && p.cells[2].pid == p.cells[1].pid, "copy to next");

    // the <> tab: slide the audio, move the slice
    reset();
    float lo = 0.f, hi = 0.f;
    const auto lastSlice = (int) sp.project.loops[0].starts.size() - 1;
    sp.edit ([&] (Project& pr) { pat::setCellSlice (pr, 0, { 0, 0 }); pat::setCellSlice (pr, 3, { 0, lastSlice }); });
    pat::slideRange (sp.project, p.cells[0], lo, hi);
    CHECK (lo == 0.f && hi > 0.f, "slide range: the first slice cannot go before the loop");
    pat::slideRange (sp.project, p.cells[3], lo, hi);
    CHECK (lo < 0.f && hi == 0.f, "slide range: the last slice cannot go past the loop's audio");
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].slide = 0.25f; pat::swapCells (pr, 0, 1); });
    CHECK (p.cells[1].slide == 0.25f && p.cells[0].slide == 0.f, "slide moves with a swap");
    const auto refAt1 = pat::refOf (sp.project, p.cells[1]);
    sp.edit ([] (Project& pr) { pat::deleteCell (pr, 2); });   // a gap at steps 8..11
    int moved = -1;
    sp.edit ([&] (Project& pr) { moved = pat::moveCell (pr, 1, 9); });
    CHECK (moved >= 0 && p.cells[(size_t) moved].start == 9 && p.cells[(size_t) moved].length == 3
               && pat::refOf (sp.project, p.cells[(size_t) moved]) == refAt1 && p.cells[(size_t) moved].slide == 0.25f
               && pat::cellAt (p, 4) < 0 && wellFormed (sp.project),
           "move a cell into a gap: it fits the gap");
    const auto refAt0 = pat::refOf (sp.project, p.cells[0]), refLast = pat::refOf (sp.project, p.cells.back());
    sp.edit ([&] (Project& pr) { moved = pat::moveCell (pr, 0, pr.pattern.cells.back().start); });
    CHECK (moved == (int) p.cells.size() - 1 && pat::refOf (sp.project, p.cells.back()) == refAt0
               && pat::refOf (sp.project, p.cells[0]) == refLast && p.cells[0].start == 0,
           "move a cell onto another: they swap");
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].locked = true; });
    sp.edit ([&] (Project& pr) { moved = pat::moveCell (pr, 0, 5); });
    CHECK (moved == 0 && p.cells[0].start == 0, "a locked cell does not move");
    sp.edit ([&] (Project& pr) { pr.pattern.cells[1].slide = 0.5f; pat::shuffleCell (pr, 1, rng); });
    CHECK (p.cells[1].slide == 0.f, "a new slice plays from its own place");

    // 1.13.3: a cell moved or copied to a start step keeps its length where there is room
    {
        reset();                                                       // quarters at 0, 4, 8, 12
        sp.edit ([] (Project& pr) { pat::deleteCell (pr, 2); });      // a gap at 8..11
        const auto b = pat::refOf (sp.project, p.cells[1]);
        int k = -1;
        sp.edit ([&] (Project& pr) { k = pat::placeCell (pr.pattern, 1, 5, false); });
        CHECK (k >= 0 && p.cells[(size_t) k].start == 5 && p.cells[(size_t) k].length == 4 && pat::cellAt (p, 4) < 0
                   && pat::refOf (sp.project, p.cells[(size_t) k]) == b && wellFormed (sp.project),
               "move a cell one step over its own place");
        sp.edit ([&] (Project& pr) { k = pat::placeCell (pr.pattern, 1, 10, false); });
        CHECK (k >= 0 && p.cells[(size_t) k].start == 10 && p.cells[(size_t) k].length == 2, "a moved cell is cut at the next cell");
        sp.edit ([&] (Project& pr) { k = pat::placeCell (pr.pattern, 1, 2, false); });
        CHECK (k == 1 && p.cells[1].start == 4 && p.cells[1].length == 2, "a start inside another cell goes to that cell's end");
        sp.edit ([&] (Project& pr) { k = pat::placeCell (pr.pattern, 1, 8, true); });
        CHECK (k == 2 && p.cells.size() == 4 && p.cells[1].start == 4 && p.cells[2].start == 8 && p.cells[2].length == 2
                   && p.cells[2].pid == p.cells[1].pid && wellFormed (sp.project),
               "a copy goes to the free place, the cell stays");
        sp.edit ([&] (Project& pr) { k = pat::placeCell (pr.pattern, 1, 5, true); });
        CHECK (k == -1 && p.cells.size() == 4, "a copy needs a free start");
        sp.edit ([&] (Project& pr) { pr.pattern.cells[0].locked = true; k = pat::placeCell (pr.pattern, 0, 1, false); });
        CHECK (k == -1 && p.cells[0].start == 0, "a locked cell does not move");
        sp.edit ([&] (Project& pr) { k = pat::placeCell (pr.pattern, 0, 10, true); });
        CHECK (k == 3 && p.cells[3].start == 10 && p.cells[3].length == 2 && ! p.cells[3].locked && p.cells[0].locked,
               "a locked cell can be copied; the copy is not locked");
        sp.edit ([&] (Project& pr) { k = pat::copyOnto (pr.pattern, 1, 4); });
        CHECK (k == 4 && p.cells[4].pid == p.cells[1].pid && p.cells[4].start == 12 && p.cells[4].length == 4,
               "ctrl onto another cell: it takes the sound, keeps its place");
        const auto lockedRef = pat::refOf (sp.project, p.cells[0]);
        sp.edit ([&] (Project& pr) { pr.pattern.cells[4].gainDb = -6.f; k = pat::copyOnto (pr.pattern, 4, 0); });
        CHECK (k == 4 && pat::refOf (sp.project, p.cells[0]) == lockedRef && p.cells[0].gainDb == 0.f, "a locked cell is not overwritten");
    }

    // /2 and x2: double and half speed, as in the original
    reset();
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
    CHECK (p.bars == 1 && p.division == 16 && p.cells.size() == 8 && p.cells[1].start == 2 && p.cells[1].length == 2
               && p.cells[4].start == 8 && p.cells[4].pid == p.cells[0].pid && wellFormed (sp.project),
           "double speed: half as long, played twice in one bar");
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, false); });
    CHECK (p.bars == 2 && p.cells.size() == 8 && p.cells[1].start == 4 && p.cells[1].length == 4 && wellFormed (sp.project),
           "half speed: twice as long, twice the bars");
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
    CHECK (p.bars == 1 && p.cells.size() == 8 && p.cells[1].length == 2, "double speed from two bars: one bar");
    reset();
    sp.edit ([] (Project& pr) { pat::resizeCell (pr, 0, 0, 3); pr.pattern.cells[1].skip = 1.f; });
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
    CHECK (p.division == 32 && p.cells[0].length == 3 && p.cells[1].start == 4 && p.cells[1].skip == 0.5f && p.totalSteps() == 32
               && p.cells.size() == 8 && p.cells[4].start == 16,
           "double speed with an odd length: a grid twice as fine");
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
    CHECK (pat::speedBlock (p, true) == pat::SpeedBlock::tooShort && p.division == 32 && p.cells[0].length == 3,
           "double speed is refused when a cell would be shorter than a 1/32");
    sp.edit ([&] (Project& pr) { pr.pattern.cells.clear(); pat::changeDivision (pr, 16); pat::applyPreset (pr, 0, rng); pat::setBars (pr, 8); });
    CHECK (pat::speedBlock (p, false) == pat::SpeedBlock::tooLong, "half speed is refused past 8 bars");

    // 1.13.4: 3, 5 and 7 bars do not halve into whole bars: they play twice, and nothing is dropped
    for (const int bars : { 3, 5, 7 })
    {
        reset();
        sp.edit ([&] (Project& pr) { pat::setBars (pr, bars); });
        const auto slow = p.cells;
        sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
        bool kept = p.bars == bars && p.cells.size() == slow.size() * 2 && wellFormed (sp.project);
        for (size_t i = 0; kept && i < p.cells.size(); ++i)
        {
            const auto& was = slow[i % slow.size()];
            kept = p.cells[i].start == was.start / 2 + (i < slow.size() ? 0 : p.totalSteps() / 2) && p.cells[i].length == was.length / 2
                   && p.cells[i].pid == was.pid;
        }
        CHECK (kept, "double speed with an odd number of bars keeps every cell");
    }

    reset();
    sp.edit ([] (Project& pr) { pat::setBars (pr, 2); });
    CHECK (p.cells.size() == 8 && p.totalSteps() == 32 && p.cells[4].pid == p.cells[0].pid, "two bars tiles");
    sp.edit ([] (Project& pr) { pat::setBars (pr, 1); });
    CHECK (p.cells.size() == 4, "one bar clips");
    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 32); });
    CHECK (p.totalSteps() == 32 && p.cells[1].start == 8 && p.cells[1].length == 8, "division 1/32 keeps time");
    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 16); pat::shiftGrid (pr, 2, 120.0); });
    CHECK (p.cells.size() == 5 && p.cells[0].start == 0 && p.cells[0].length == 2 && wellFormed (sp.project), "shift wraps");
    sp.edit ([] (Project& pr) { pat::setTimeSignature (pr, 3, 4); });
    CHECK (p.totalSteps() == 12 && wellFormed (sp.project), "3/4");
    sp.edit ([] (Project& pr) { pat::setTimeSignature (pr, 4, 1); });
    CHECK (p.beatUnit == 1 && p.totalSteps() == 64 && wellFormed (sp.project), "4/1");
    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 4); pat::setTimeSignature (pr, 7, 8); });
    CHECK (p.division == 8 && p.totalSteps() == 7 && wellFormed (sp.project), "7/8 refines a 1/4 grid");
    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 4); });
    CHECK (p.division == 8, "a grid that cannot hold the bar is refused");
    sp.edit ([] (Project& pr) { pat::setTimeSignature (pr, 4, 4); pat::changeDivision (pr, 16); });

    reset();
    const auto before = p.cells;
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].repeats = 3; pat::shiftSlices (pr, 1); });
    CHECK (p.cells[1].repeats == 3 && p.cells[1].pid == before[0].pid && p.cells[0].pid == before[3].pid
               && p.cells[1].start == before[1].start && p.cells[0].repeats == 1,
           "shift by slice moves the sounds, not the rhythm");
    sp.edit ([] (Project& pr) { pr.pattern.cells[2].locked = true; pat::shiftSlices (pr, -1); });
    CHECK (p.cells[2].pid == before[1].pid && p.cells[0].repeats == 3 && p.cells[1].pid == before[2].pid,
           "shift by slice steps over locked cells");

    reset();
    sp.edit ([&] (Project& pr) { pat::randomizeFades (pr, rng, false, true); });
    bool onlyOut = true, someOut = false;
    for (int i = 0; i < 20 && ! someOut; ++i)
    {
        sp.edit ([&] (Project& pr) { pat::randomizeFades (pr, rng, false, true); });
        for (auto& c : p.cells) { onlyOut = onlyOut && c.fadeIn == 0.f; someOut = someOut || c.fadeOut > 0.f; }
    }
    CHECK (onlyOut && someOut, "fade-out only");
    sp.edit ([] (Project& pr) { pat::clearSequence (pr); });
    CHECK (p.cells.empty() && p.pids.empty(), "clear sequence");

    bool inScale = true;
    for (int i = 0; i <= 100; ++i)
    {
        const int v = pat::pickPitch (pat::kOctaves, 12, false, (float) i / 100.f);
        inScale = inScale && (v == 0 || v == 12);
        const int f = pat::pickPitch (pat::kFifths, 12, true, (float) i / 100.f);
        inScale = inScale && (f == -12 || f == -5 || f == 0 || f == 7 || f == 12);
    }
    CHECK (inScale, "scales: octaves and fifths");

    bool custom = true;
    for (int i = 0; i <= 100; ++i)
    {
        const int v = pat::pickPitch (pat::kCustomScale, 12, false, (float) i / 100.f, (1 << 2) | (1 << 3));
        custom = custom && (v == 2 || v == 3);
    }
    CHECK (custom, "scales: custom notes");
    CHECK (pat::scaleName (pat::kOctaves) == "Octaves" && pat::scaleName (pat::kFifths) == "Fifths"
               && pat::scaleMask (1) == 0xab5 && pat::scaleMask (2) == 0x5ad,
           "scales: list order, major and minor");
}

// Double-click in the sequence: a cell cut on a grid line. The loop keeps its slices.
static void testCutCell()
{
    SharedProject sp;
    load (sp, 0);                                     // 8 slices over one bar at 120 BPM
    juce::Random rng (9);
    const auto& p = sp.project;
    const auto& cells = sp.project.pattern.cells;
    sp.edit ([&] (Project& pr)
    {
        pr.pattern.bars = 1;
        pat::clearSequence (pr);
        pat::applyPreset (pr, 0, rng);                // quarters: four cells of four steps
        auto& c = pr.pattern.cells[1];                // steps 4..8
        c.fadeIn = 0.5f;                              // two steps
        c.fadeOut = 0.25f;                            // one step
        c.pitch = 12;
        c.gainDb = -3.f;
        c.bus1 = true;
    });
    const auto whole = cells[1];
    const auto ref = pat::refOf (p, whole);

    int second = -1;
    sp.edit ([&] (Project& pr) { second = pat::cutCell (pr, 1, 7, 120.0); });
    CHECK (second == 2 && cells.size() == 5 && cells[1].start == 4 && cells[1].length == 3 && cells[2].start == 7
               && cells[2].length == 1 && wellFormed (p),
           "cut: the cell in two on the grid line");
    CHECK (pat::refOf (p, cells[2]) == ref && cells[2].pid != cells[1].pid && p.loops[0].starts.size() == 8,
           "cut: the second part keeps the slice under its own id, the loop keeps its slices");
    CHECK (cells[1].skip == 0.f && std::abs (cells[2].skip - 1.5f) < 1.0e-5f,
           "cut: the second part starts where the first one stops (3 steps an octave up = 1.5 beats)");
    CHECK (std::abs (cells[1].fadeIn * 3.f - 2.f) < 1.0e-4f && cells[1].fadeOut == 0.f && cells[2].fadeIn == 0.f
               && std::abs (cells[2].fadeOut - 1.f) < 1.0e-4f,
           "cut: the fades keep their place");
    CHECK (cells[2].pitch == 12 && cells[2].gainDb == -3.f && cells[2].bus1 && cells[2].gate == whole.gate,
           "cut: the second part keeps the cell's settings");
    sp.undo();
    CHECK (cells.size() == 4 && cells[1].length == 4, "cut: undoable");
    sp.redo();

    {
        auto copy = p;
        CHECK (pat::cutCell (copy, 2, 7, 120.0) < 0 && pat::cutCell (copy, 1, 4, 120.0) < 0 && pat::addCell (copy, 5, rng) < 0,
               "cut only strictly inside a cell; add only in a gap");
        copy.pattern.cells[0].locked = true;
        CHECK (pat::cutCell (copy, 0, 2, 120.0) < 0, "cut: a locked cell stays whole");
        copy.pattern.cells[0].locked = false;
        copy.loops[0].stretch = false;               // plays at its recorded 120 BPM in a 60 BPM host
        CHECK (pat::cutCell (copy, 0, 2, 60.0) == 1 && std::abs (copy.pattern.cells[1].skip - 1.f) < 1.0e-3f,
               "cut: a loop that is not stretched counts at its own speed");
    }

    // cutting again: a part cut from a part plays on from where that one stops
    sp.edit ([] (Project& pr) { pat::cutCell (pr, 1, 5, 120.0); });   // 4..5 | 5..7 | 7..8
    sp.edit ([] (Project& pr) { pat::cutCell (pr, 2, 6, 120.0); });   // 5..6 | 6..7
    CHECK (cells.size() == 7 && std::abs (cells[2].skip - 0.5f) < 1.0e-5f && std::abs (cells[3].skip - 1.f) < 1.0e-5f
               && std::abs (cells[4].skip - 1.5f) < 1.0e-5f && wellFormed (p),
           "cut: cutting a part again keeps the chain");

    sp.edit ([] (Project& pr) { pr.pattern.cells[0].offset = -0.25f; });   // as "In order" left them before 0.8.2
    {
        SharedProject copy;
        copy.fromValueTree (sp.toValueTree());
        const auto loaded = copy.snapshot().pattern.cells;
        bool same = loaded.size() == cells.size();
        for (size_t i = 0; same && i < loaded.size(); ++i)
            same = std::abs (loaded[i].skip - cells[i].skip) < 1.0e-6f && std::abs (loaded[i].offset - cells[i].offset) < 1.0e-6f;
        CHECK (same, "cut parts and old offsets are saved");
    }

    // where a part starts in its slice belongs to its sound
    sp.edit ([] (Project& pr) { pat::swapCells (pr, 3, 5); });
    CHECK (std::abs (cells[5].skip - 1.f) < 1.0e-5f && cells[3].skip == 0.f, "drag: the place in the slice moves with the sound");
    sp.edit ([] (Project& pr) { pat::copyToNext (pr, 5); });
    CHECK (std::abs (cells[6].skip - 1.f) < 1.0e-5f && cells[6].pid == cells[5].pid, "copy to next copies it");
    sp.edit ([&] (Project& pr) { pat::shuffleCell (pr, 5, rng); });
    CHECK (cells[5].skip == 0.f, "shuffle: the new slice plays from its start");
    sp.edit ([] (Project& pr) { pat::setCellSlice (pr, 6, { 0, 2 }); });
    CHECK (cells[6].skip == 0.f, "a slice dropped on a cell plays from its start");
    sp.edit ([&] (Project& pr) { pr.pattern.cells[4].locked = true; pat::randomizeSlices (pr, rng); });
    CHECK (cells[2].skip == 0.f && std::abs (cells[4].skip - 1.5f) < 1.0e-5f, "slices: new slices play from the start, locked cells keep theirs");

    // a project saved before 0.8 kept 48 keys from C3
    auto tree = sp.toValueTree();
    auto patternTree = tree.getChildWithName ("PATTERN");
    juce::StringArray old;
    for (int i = 0; i < 48; ++i) old.add (i == 0 ? "0:3" : "-1:-1");
    patternTree.setProperty ("keys", old.joinIntoString (";"), nullptr);
    SharedProject loaded;
    loaded.fromValueTree (tree);
    CHECK (loaded.snapshot().keyMap[kLegacyFirstKey] == (SliceRef { 0, 3 }) && ! loaded.snapshot().keyMap[0].valid(), "keys: old projects keep their notes");
}

static void testMoveMarker()
{
    SharedProject sp;
    load (sp, 0);
    const auto before = sp.project.loops[0].starts;
    sp.moveMarker (0, 3, before[3] + 1000);
    CHECK (sp.project.loops[0].starts[3] == before[3] + 1000 && sp.project.loops[0].starts.size() == before.size(),
           "move marker: a slice starts where it is told");
    sp.moveMarker (0, 3, 0);
    CHECK (sp.project.loops[0].starts[3] == before[2] + kMinSliceSamples, "move marker: kept after its neighbour");
    sp.moveMarker (0, 7, 10000000);
    CHECK (sp.project.loops[0].starts[7] == sp.project.loops[0].end - kMinSliceSamples, "move marker: kept before the end");
    sp.undo();
    sp.undo();
    sp.undo();
    CHECK (sp.project.loops[0].starts == before, "move marker: undoable");
}

static void testMarkersAndUndo()
{
    SharedProject sp;
    load (sp, 0);
    const auto before = sp.project.loops[0].starts;
    const SliceRef keyed = sp.project.keyMap[kRootNote + 5];
    sp.addMarker (0, before[2] + 2000);
    CHECK (sp.project.loops[0].starts.size() == before.size() + 1, "marker added");
    CHECK (sp.project.keyMap[kRootNote + 5] == (SliceRef { 0, keyed.slice + 1 }), "marker: refs follow the audio");
    sp.removeMarker (0, 3);
    CHECK (sp.project.loops[0].starts == before && sp.project.keyMap[kRootNote + 5] == keyed, "marker removed");

    SliceSettings s;
    s.mode = SliceMode::Fixed;
    s.fixedCount = 2;
    sp.reslice (0, s);
    CHECK (sp.project.loops[0].starts.size() == 2 && wellFormed (sp.project), "reslice keeps refs valid");
    CHECK (sp.undo() && sp.project.loops[0].starts == before, "undo reslice");
    CHECK (sp.redo() && sp.project.loops[0].starts.size() == 2, "redo reslice");

    for (int i = 0; i < SharedProject::kUndoDepth + 20; ++i)
        sp.edit ([i] (Project& p) { p.globalPitch = i % 12; });
    int steps = 0;
    while (sp.undo()) ++steps;
    CHECK (steps == SharedProject::kUndoDepth, "undo depth is 60");

    sp.clearAll();
    CHECK (sp.project.loadedCount() == 0 && sp.project.pattern.cells.empty(), "clear all");
}

// A full pattern longer than kMaxCells steps: nothing that would add a cell may push the last one out
// (C-1 and C-2 of docs/review-antigravity.md).
static void testFullPattern()
{
    SharedProject sp;
    load (sp, 0);
    juce::Random rng (4);
    const auto& p = sp.project.pattern;
    const auto setUp = [&] (bool full)
    {
        sp.edit ([full] (Project& pr)
        {
            auto& q = pr.pattern;
            q.bars = 8;
            q.beatsPerBar = 9;
            q.beatUnit = 4;
            q.division = 16;
            q.pids = { { 0, 0 } };
            q.cells.clear();
            Cell c;
            c.pid = 0;
            c.length = 1;
            for (c.start = 1; full && c.start < kMaxCells; ++c.start) q.cells.push_back (c);
            c.start = 286;
            c.length = 2;
            c.locked = true;
            q.cells.push_back (c);
        });
    };
    const auto lastStays = [&] (size_t size)
    {
        return wellFormed (sp.project) && p.cells.size() == size && p.cells.back().start == 286 && p.cells.back().length == 2 && p.cells.back().locked;
    };

    int sixteenths = 0;
    while (sixteenths < pat::kPresets && juce::String (pat::presetName (sixteenths)) != "Sixteenths") ++sixteenths;
    setUp (false);
    CHECK (p.totalSteps() == 288 && sixteenths < pat::kPresets, "full pattern: 288 steps, the preset exists");
    sp.edit ([&] (Project& pr) { pat::applyPreset (pr, sixteenths, rng); });
    CHECK (lastStays ((size_t) kMaxCells), "full pattern: a preset leaves the locked cell at the end");

    setUp (true);
    CHECK (lastStays ((size_t) kMaxCells), "full pattern: 256 cells");
    sp.edit ([] (Project& pr) { pat::toggleLock (pr, 0); });
    CHECK (lastStays ((size_t) kMaxCells), "full pattern: locking a gap");
    setUp (true);
    sp.edit ([] (Project& pr) { pat::copyToNext (pr, 254); });
    CHECK (lastStays ((size_t) kMaxCells), "full pattern: copy to next");
    setUp (true);
    sp.edit ([] (Project& pr) { pat::shiftGrid (pr, 1, 120.0); });
    CHECK (lastStays ((size_t) kMaxCells) && p.cells.front().start == 1, "full pattern: a shift that has to cut a cell does nothing");
    sp.edit ([] (Project& pr) { pat::shiftGrid (pr, 2, 120.0); });
    CHECK (p.cells.size() == (size_t) kMaxCells && p.cells.front().start == 0 && p.cells.front().length == 2, "full pattern: one that cuts nothing works");

    setUp (true);
    sp.edit ([] (Project& pr) { pr.pattern.cells.erase (pr.pattern.cells.begin()); });
    sp.edit ([] (Project& pr) { pat::shiftGrid (pr, 1, 120.0); });
    CHECK (wellFormed (sp.project) && p.cells.size() == (size_t) kMaxCells && p.cells.front().wrapped && p.cells.back().start == 287,
           "full pattern: with room for one more, the cell is cut");
}

static void testProcessed()
{
    SharedProject sp;
    load (sp, 0);
    const auto id = sp.project.loops[0].id;
    auto buf = makeHits();
    const auto& loop = sp.project.loops[0];
    sp.installProcessed (0, id + 1, loop.starts, loop.end, buf, sp.project.loops[0].starts, buf->length(), 140.0, 0.f);
    CHECK (sp.project.loops[0].processed == nullptr, "processed: stale loop id ignored");
    sp.installProcessed (0, id, { 0 }, loop.end, buf, { 0 }, buf->length(), 140.0, 0.f);
    CHECK (sp.project.loops[0].processed == nullptr, "processed: stale slicing ignored");
    const auto before = loop.starts;                  // a marker moved while the worker stretched: as many slices, other places
    sp.moveMarker (0, 2, before[2] + 500);
    sp.installProcessed (0, id, before, loop.end, buf, before, buf->length(), 140.0, 0.f);
    CHECK (loop.starts != before && loop.processed == nullptr && loop.pId == 0, "processed: made before a marker moved, ignored");
    const bool couldUndo = sp.canUndo();
    sp.installProcessed (0, id, loop.starts, loop.end, buf, sp.project.loops[0].starts, buf->length(), 140.0, 1.f);
    CHECK (sp.project.loops[0].processed != nullptr && sp.canUndo() == couldUndo, "processed: installed, not undoable");
    sp.edit ([] (Project& p) { p.globalPitch = 1; });
    sp.undo();
    CHECK (sp.project.loops[0].processed != nullptr, "processed: survives undo of an unrelated edit");

    // undo to where the loop's own audio is what should play: no waiting for the worker (D-4)
    const auto install = [&] (float semis) { sp.installProcessed (0, id, loop.starts, loop.end, buf, loop.starts, buf->length(), loop.tempo, semis); };
    sp.edit ([] (Project& p) { p.loops[0].pitch = 12; });
    install (12.f);
    sp.undo();
    CHECK (loop.pitch == 0 && loop.processed == nullptr, "processed: undoing a pitch plays the loop's own audio at once");
    sp.redo();
    install (12.f);
    sp.edit ([] (Project& p) { p.loops[0].gainDb = -3.f; });
    sp.undo();
    CHECK (loop.pitch == 12 && loop.processed != nullptr, "processed: a pitched loop keeps its audio through undo");
    sp.undo();
    sp.edit ([] (Project& p) { p.loops[0].stretch = false; });
    sp.edit ([] (Project& p) { p.loops[0].stretch = true; });
    sp.installProcessed (0, id, loop.starts, loop.end, buf, loop.starts, buf->length(), loop.tempo * 1.5, 0.f);
    sp.undo();
    CHECK (! loop.stretch && loop.processed == nullptr, "processed: undoing Stretch plays the loop's own audio at once");
    sp.redo();
    install (1.f);

    std::weak_ptr<const Sample> watch = sp.project.loops[0].processed;
    buf.reset();
    sp.clearAll();
    CHECK (! watch.expired(), "garbage: replaced buffer is parked, not freed by the swap");
    sp.collectGarbage();
    CHECK (watch.expired(), "garbage: collected");
}

static void testState()
{
    SharedProject a;
    load (a, 0);
    load (a, 2, 4);
    juce::Random rng (11);
    a.edit ([&] (Project& p)
    {
        pat::randomizeAll (p, rng);
        pat::randomizeFades (p, rng, true, true);
        pat::randomizeBusFx (p, rng);
        pat::toggleLock (p, p.pattern.cells[0].start);
        p.pattern.swing = 0.25f;
        p.globalPitch = 3;
        p.guide = { GuideType::Dubstep, -6.f, 0.5f };
        p.chains[2].slots[3].type = FxType::Shaper;
        p.chains[2].slots[3].points = { { 0.f, 1.f }, { 0.5f, 0.25f }, { 1.f, 1.f } };
        p.chains[1].level = 0.5f;
        p.loops[2].gainDb = -3.f;
        p.loops[2].solo = true;
        p.loops[2].drum = true;
        p.pattern.cells.back().slide = -0.375f;
    });

    juce::MemoryOutputStream out;
    a.toValueTree().writeToStream (out);
    const auto tree = juce::ValueTree::readFromData (out.getData(), out.getDataSize());

    SharedProject b;
    CHECK (b.fromValueTree (tree), "state: loads");
    const auto ta = a.toValueTree(), tb = b.toValueTree();
    CHECK (tb.isEquivalentTo (ta), "state: round trip is exact");
    SharedProject c;
    c.fromValueTree (tb);
    CHECK (c.toValueTree().isEquivalentTo (ta), "state: stable over a second cycle");
    CHECK (b.project.loops[2].loaded() && ! b.project.loops[1].loaded(), "state: slots kept");
    CHECK (b.project.chains[2].slots[3].points.size() == 3, "state: shaper points");
    CHECK (b.project.guide.type == GuideType::Dubstep && wellFormed (b.project), "state: guide and pattern");
    CHECK (b.project.loops[2].drum && ! b.project.loops[0].drum && b.project.pattern.cells.back().slide == -0.375f, "state: drum and slide");

    const auto& x = a.project.loops[0].source->audio;
    const auto& y = b.project.loops[0].source->audio;
    float worst = 0.f;
    for (int i = 0; i < x.getNumSamples(); ++i)
        worst = juce::jmax (worst, std::abs (x.getSample (0, i) - y.getSample (0, i)));
    CHECK (y.getNumSamples() == x.getNumSamples() && worst < 1.0e-5f, "state: 24-bit audio");

    CHECK (! b.fromValueTree (juce::ValueTree ("JUNK")), "state: rejects other trees");
}

// What a saved state can hold that this build cannot play as it is: an effect mode past the type's
// last one, and audio louder than 0 dBFS.
static void testStateEdges()
{
    SharedProject a;
    load (a, 0);
    a.edit ([] (Project& p) { p.chains[2].slots[1] = defaultSlot (FxType::Delay); });
    auto tree = a.toValueTree();
    for (auto chain : tree)
        if (chain.hasType ("CHAIN") && (int) chain.getProperty ("index") == 2)
        {
            auto f = juce::StringArray::fromTokens (chain.getProperty ("s1").toString(), ",", "");
            f.set (1, "9");
            chain.setProperty ("s1", f.joinIntoString (","), nullptr);
        }
    SharedProject b;
    b.fromValueTree (tree);
    CHECK (b.project.chains[2].slots[1].mode == fxModeCount (FxType::Delay) - 1,
           "state: an effect mode past the last one loads as the last");

    auto loud = makeHits();
    loud->audio.applyGain (2.5f);                     // a float file peaking well over 0 dBFS
    SharedProject c;
    c.setLoop (0, "loud", loud, 120.0, 0);
    SharedProject d;
    d.fromValueTree (c.toValueTree());
    const auto& got = d.project.loops[0].source->audio;
    float worst = 0.f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < got.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (got.getSample (ch, i) - loud->audio.getSample (ch, i)));
    CHECK (loud->audio.getMagnitude (0, loud->length()) > 1.5f && got.getNumSamples() == loud->length() && worst < 1.0e-4f,
           "state: audio above 0 dBFS is kept");
    SharedProject e;
    e.fromValueTree (d.toValueTree());
    CHECK (e.toValueTree().isEquivalentTo (d.toValueTree()), "state: loud audio is stable over a second cycle");
}

// The audio codec the state uses, given what it should never be given.
static void testFlacEdges()
{
    juce::AudioBuffer<float> odd (2, 4096);
    odd.clear();
    odd.setSample (0, 0, std::numeric_limits<float>::quiet_NaN());
    odd.setSample (0, 1, std::numeric_limits<float>::infinity());
    odd.setSample (0, 2, 1000.f);
    odd.setSample (0, 3, -1000.f);
    odd.setSample (0, 4, 0.25f);
    juce::MemoryBlock flac;
    encodeFlac (odd, kTestSr, flac);
    const auto got = decodeFlac (flac);
    auto at = [&] (int i) { return got->audio.getSample (0, i); };
    CHECK (got != nullptr && at (0) == 0.f && at (1) == 0.f, "flac: NaN and Inf are saved as silence");
    CHECK (got != nullptr && at (2) > 0.99f && at (3) < -0.99f && at (4) == 0.25f, "flac: past full scale is clipped, the right way up");

    // a block cut short keeps what is there
    const auto hits = makeHits();
    encodeFlac (hits->audio, kTestSr, flac);
    const auto cut = decodeFlac (juce::MemoryBlock (flac.getData(), flac.getSize() / 2));
    CHECK (cut != nullptr && cut->length() == hits->length()
               && std::abs (cut->audio.getSample (0, 1000) - hits->audio.getSample (0, 1000)) < 1.0e-5f
               && cut->audio.getMagnitude (cut->length() - 1000, 1000) == 0.f,
           "flac: a block cut short plays up to the cut, then silence");

    // a header claiming more samples than any loop has: the low 32 bits of the count are bytes 22-25
    auto claim = [&flac] (juce::uint32 samples)
    {
        auto bad = flac;
        for (int i = 0; i < 4; ++i) bad[22 + i] = (char) (samples >> (24 - 8 * i));
        return decodeFlac (bad);
    };
    CHECK (claim (100000000u) == nullptr, "flac: a header claiming too much audio is refused");
    CHECK (claim (0x90000000u) == nullptr, "flac: and one past the range of int");

    juce::AudioBuffer<float> three (3, 4096);
    three.clear();
    three.setSample (1, 7, 0.5f);
    CHECK (encodeFlac (three, kTestSr, flac) && decodeFlac (flac)->audio.getSample (1, 7) == 0.5f,
           "flac: of more than two channels the first two are saved");
}

// Numbers a damaged state can hold that are not numbers. JUCE reads the text "nan" as NaN, and
// jlimit lets it through.
static void testStateNotNumbers()
{
    SharedProject a;
    load (a, 0);
    a.edit ([] (Project& p)
    {
        p.chains[2].slots[0] = defaultSlot (FxType::Shaper);
        p.chains[2].slots[0].points = { { 0.f, 1.f }, { 1.f, 0.f } };
    });
    auto tree = a.toValueTree();
    for (auto child : tree)
    {
        if (child.hasType ("LOOP"))  child.setProperty ("gain", std::numeric_limits<double>::quiet_NaN(), nullptr);
        if (child.hasType ("CHAIN")) child.setProperty ("level", std::numeric_limits<double>::quiet_NaN(), nullptr);
    }
    SharedProject b;
    b.fromValueTree (tree);
    const auto& audio = b.project.loops[0].source->audio;
    CHECK (std::isfinite (audio.getSample (0, 1000)) && audio.getSample (0, 1000) != 0.f, "state: a gain that is not a number is left out");
    CHECK (b.project.chains[2].level == 1.f, "state: a level that is not a number loads as 100 %");

    for (const char* word : { "nan", "inf" })
    {
        tree = a.toValueTree();
        auto spoil = [word] (juce::ValueTree t, const char* id)      // every number in the text
        {
            juce::String out;
            bool inNumber = false;
            for (auto c : t.getProperty (id).toString())
            {
                const bool number = juce::String ("0123456789.-+e").containsChar (c);
                if (! number) out << juce::String::charToString (c);
                else if (! inNumber) out << word;
                inNumber = number;
            }
            t.setProperty (id, out, nullptr);
        };
        spoil (tree, "guide");
        for (auto child : tree)
        {
            if (child.hasType ("LOOP"))    for (auto* id : { "slicing", "mix" }) spoil (child, id);
            if (child.hasType ("PATTERN")) for (auto* id : { "shape", "cells" }) spoil (child, id);
            if (child.hasType ("CHAIN"))   for (auto* id : { "pts0", "pts1", "pts2", "pts3" }) spoil (child, id);
            if (child.hasType ("CHAIN"))
                for (int i = 0; i < kFxSlots; ++i)                   // the type, mode and on switch stay
                {
                    auto f = juce::StringArray::fromTokens (child.getProperty ("s" + juce::String (i)).toString(), ",", "");
                    for (int k = 3; k < f.size(); ++k) f.set (k, word);
                    child.setProperty ("s" + juce::String (i), f.joinIntoString (","), nullptr);
                }
        }
        SharedProject c;
        c.fromValueTree (tree);
        const auto& p = c.project;
        const auto& l = p.loops[0];
        bool ok = std::isfinite (p.guide.volumeDb) && std::isfinite (p.guide.duck) && std::isfinite (p.pattern.swing)
                  && std::isfinite (l.tempo) && std::isfinite (l.gainDb) && std::isfinite (l.slicing.sensitivity)
                  && std::isfinite (l.slicing.rangeStart) && std::isfinite (l.slicing.rangeEnd)
                  && std::isfinite (l.slicing.declickMs) && std::isfinite (l.slicing.gridBpm);
        for (auto& cell : p.pattern.cells)
            for (float v : { cell.gate, cell.fadeIn, cell.fadeOut, cell.curveIn, cell.curveOut, cell.gainDb, cell.offset, cell.skip, cell.slide })
                ok = ok && std::isfinite (v);
        for (auto& chain : p.chains)
            for (auto& s : chain.slots)
            {
                for (float v : s.p) ok = ok && std::isfinite (v);
                for (auto& pt : s.points) ok = ok && std::isfinite (pt.x) && std::isfinite (pt.y) && std::isfinite (pt.curve);
            }
        CHECK (ok && l.loaded() && ! p.pattern.cells.empty() && p.chains[2].slots[0].points.size() == 2 && wellFormed (p),
               "state: text that is not a number loads as 0");
    }
}

// 1.8 widens a slot to 12 knobs. Slots saved with 8 knobs still load; the new knobs take their defaults.
static void testTwelveKnobs()
{
    juce::ValueTree old ("PROJECT");
    juce::ValueTree chain ("CHAIN");
    chain.setProperty ("index", 0, nullptr);
    chain.setProperty ("s0", "4,0,1,0.64,0.45,0.8,0.15,0.1,0,0,0.3", nullptr);   // Soft Clip (every effect migrates since 1.10)
    old.appendChild (chain, nullptr);
    SharedProject a;
    CHECK (a.fromValueTree (old), "state 1.7: loads");
    const auto& s = a.project.chains[0].slots[0];
    const float want[] { 0.64f, 0.45f, 0.8f, 0.15f, 0.1f, 0.f, 0.f, 0.3f };
    bool same = s.type == FxType::Distortion && s.on;
    for (int k = 0; k < 8; ++k) same = same && std::abs (s.p[(size_t) k] - want[k]) < 1.0e-6f;
    bool defaults = s.p[distp::jitter] == 0.f;         // the one knob the 1.8 migration sets
    for (int k = 9; k < kFxParams; ++k)
        defaults = defaults && s.p[(size_t) k] == fxInfo (s.type, s.mode).params[(size_t) k].def;
    CHECK (same && defaults, "state: an 8-value slot from 1.7 loads");

    SharedProject b;
    b.edit ([] (Project& p)
    {
        p.chains[1].slots[2] = defaultSlot (FxType::Delay);
        for (int k = 0; k < kFxParams; ++k) p.chains[1].slots[2].p[(size_t) k] = 0.05f + 0.07f * (float) k;
    });
    SharedProject c;
    c.fromValueTree (b.toValueTree());
    bool equal = kFxParams == 12;
    for (int k = 0; k < kFxParams; ++k)
        equal = equal && std::abs (c.project.chains[1].slots[2].p[(size_t) k] - (0.05f + 0.07f * (float) k)) < 1.0e-6f;
    CHECK (equal, "state: twelve values round trip");

    SharedProject d;
    d.edit ([] (Project& p)
    {
        p.chains[2].slots[0] = defaultSlot (FxType::Shaper);
        p.chains[2].slots[0].points = { { 0.f, 1.f, 0.5f }, { 0.5f, 0.25f, -0.75f }, { 1.f, 1.f, 0.f } };
    });
    SharedProject e;
    e.fromValueTree (d.toValueTree());
    const auto& pts = e.project.chains[2].slots[0].points;
    const bool bent = pts.size() == 3 && pts[0].curve == 0.5f && pts[1].curve == -0.75f && pts[2].curve == 0.f;
    juce::ValueTree xy ("PROJECT");
    juce::ValueTree xyChain ("CHAIN");
    xyChain.setProperty ("index", 0, nullptr);
    xyChain.setProperty ("s0", "8,6,1,0.5,1,0.5,0.5,0,0,0,1", nullptr);
    xyChain.setProperty ("pts0", "0:1,0.5:0.25,1:1", nullptr);
    xy.appendChild (xyChain, nullptr);
    SharedProject f;
    f.fromValueTree (xy);
    const auto& old2 = f.project.chains[0].slots[0].points;
    CHECK (bent && old2.size() == 3 && old2[1].y == 0.25f && old2[1].curve == 0.f,
           "state: a point's bend round trips; x:y loads with bend 0");

    CHECK ((int) b.toValueTree().getProperty ("version") == 5, "state: the state says version 5");
}

// A 1.7 project (state version 2) brought to what the 1.8 knobs mean.
static const FxSlot& loadOldSlot (SharedProject& sp, const char* values, const char* points = "", int version = 2)
{
    juce::ValueTree old ("PROJECT");
    old.setProperty ("version", version, nullptr);
    juce::ValueTree chain ("CHAIN");
    chain.setProperty ("index", 0, nullptr);
    chain.setProperty ("s0", values, nullptr);
    chain.setProperty ("pts0", points, nullptr);
    old.appendChild (chain, nullptr);
    sp.fromValueTree (old);
    return sp.project.chains[0].slots[0];
}

// 1.10: Glitch's Free and Sync modes became the Sync button; every knob keeps its value.
static void testGlitchMigration()
{
    for (int mode = 0; mode < 2; ++mode)
    {
        SharedProject sp;
        const auto& g = loadOldSlot (sp, mode == 0 ? "6,0,1,0.4,0.2,0.25,0.1,0.6,0,0,0.9,0,0,0,0"
                                                   : "6,1,1,0.4,0.2,0.25,0.1,0.6,0,0,0.9,0,0,0,0", "", 4);
        CHECK (g.type == FxType::Glitch && g.mode == 0 && g.p[glitchp::sync] == (float) mode
                   && g.p[glitchp::stutter] == 0.4f && g.p[glitchp::drop] == 0.2f && g.p[glitchp::reverse] == 0.25f
                   && g.p[glitchp::octave] == 0.1f && g.p[glitchp::rate] == 0.6f && g.p[glitchp::mix] == 0.9f,
               mode == 0 ? "migration: a 1.9 Glitch (Free) loads with Sync off" : "migration: a 1.9 Glitch (Sync) loads with Sync on");
    }
    SharedProject a, b;
    a.edit ([] (Project& p) { p.chains[0].slots[1] = defaultSlot (FxType::Glitch); p.chains[0].slots[1].p[glitchp::sync] = 0.f; });
    CHECK ((int) a.toValueTree().getProperty ("version") == 5, "state: version 5");
    b.fromValueTree (a.toValueTree());
    CHECK (b.project.chains[0].slots[1].p[glitchp::sync] == 0.f && b.project.chains[0].slots[1].mode == 0,
           "state: a 1.10 Glitch round-trips Sync off");
}

// 1.10: Grains' Free and Sync modes became the Sync button; Duck starts at 0 and Time at 150 ms, its old reach.
static void testGrainsMigration()
{
    for (int mode = 0; mode < 2; ++mode)
    {
        SharedProject sp;
        const auto& g = loadOldSlot (sp, mode == 0 ? "7,0,1,0.3,0.4,0.35,0.3,0.6,0.4,0.3,0.8,0,0,0,0"
                                                   : "7,1,1,0.3,0.4,0.35,0.3,0.6,0.4,0.3,0.8,0,0,0,0", "", 4);
        const float want[] { 0.3f, 0.4f, 0.35f, 0.3f, 0.6f, 0.4f, 0.3f, 0.8f };
        bool kept = g.type == FxType::Grains && g.mode == 0;
        for (int k = 0; k < 8; ++k) kept = kept && g.p[(size_t) k] == want[k];
        CHECK (kept && g.p[grainp::sync] == (float) mode && g.p[grainp::duck] == 0.f
                   && fxValueText (g, grainp::time, g.p[grainp::time]) == "150 ms",
               mode == 0 ? "migration: a 1.9 Grains (Free) loads with Sync off, Duck 0, Time 150 ms"
                         : "migration: a 1.9 Grains (Sync) loads with Sync on, Duck 0, Time 150 ms");
    }
    SharedProject a, b;
    a.edit ([] (Project& p)
    {
        auto& s = p.chains[1].slots[3];
        s = defaultSlot (FxType::Grains);
        for (int k = 0; k <= grainp::time; ++k) s.p[(size_t) k] = 0.03f + 0.08f * (float) k;
    });
    b.fromValueTree (a.toValueTree());
    bool same = true;
    for (int k = 0; k <= grainp::time; ++k)
        same = same && std::abs (b.project.chains[1].slots[3].p[(size_t) k] - (0.03f + 0.08f * (float) k)) < 1.0e-6f;
    CHECK (same, "state: a 1.10 Grains round-trips its eleven values");
}

static void testMigration()
{
    SharedProject a;
    const auto& d = loadOldSlot (a, "1,1,1,0.64,0.45,0.8,0.15,0.1,0.2,0,0.3");
    CHECK (d.p[delayp::sync] == 1.f && std::abs (d.p[delayp::noise] - 0.3f) < 1.0e-6f && d.p[delayp::drop] == 0.f
               && d.p[delayp::time] == 0.64f && d.p[delayp::duck] == 0.2f && d.p[delayp::mix] == 0.3f,
           "migration: a 1.7 delay loads with Sync on, Noise 30 %, Drop 0");

    SharedProject b;
    const auto& spring = loadOldSlot (b, "2,5,1,0.6,0.1,0.4,0.2,1,0.5,0.5,0.3");
    CHECK (spring.mode == 3 && impulseIndex (spring.p[reverbp::impulse]) == 2 && spring.p[reverbp::preDelay] == 0.1f,
           "migration: a 1.7 Conv Spring loads as Convolve with the Spring impulse");
    SharedProject c;
    const auto& hall = loadOldSlot (c, "2,0,1,0.7,0.1,0.4,0.2,1,0.5,0.5,0.3");
    CHECK (hall.mode == 0 && hall.p[reverbp::decay] == 0.7f && hall.p[reverbp::size] == 0.5f && hall.p[reverbp::highCut] == 1.f
               && hall.p[reverbp::duck] == 0.f && hall.p[reverbp::mix] == 0.3f,
           "migration: a 1.7 Hall keeps Decay, gets Size 50 % and High cut 20 kHz");

    SharedProject e;   // 1.7: bits = 16 - 14 v, so v 0.5 was 9 bits
    const auto& crush = loadOldSlot (e, "4,5,1,0.5,0.3,1,0.5,0,0,0,1");
    CHECK (crush.mode == 5 && std::abs ((16.f - 15.f * crush.p[crushp::bits]) - 9.f) < 1.0e-5f && crush.p[distp::jitter] == 0.f
               && fxValueText (crush, crushp::bits, crush.p[crushp::bits]) == "9.0 bit",
           "migration: a 1.7 bitcrush keeps its bit depth");

    SharedProject f;   // 1.7: gain 1 + mix * (shape gain - 1); Depth x Mix at Mix 100 % is the same
    const auto& shaper = loadOldSlot (f, "8,0,1,0.73,0.8,0.2,0,0,0,0,0.5");
    CHECK (std::abs (shaper.p[shaperp::depth] - 0.4f) < 1.0e-6f && shaper.p[shaperp::mix] == 1.f && shaper.p[shaperp::retrig] == 0.f,
           "migration: a 1.7 shaper with Mix 50 % loads as Depth x Mix and Mix 100 %");

    // 1.9 (state version 4)
    SharedProject g;
    const auto& filter = loadOldSlot (g, "5,2,1,0.7,0.2,0.3,0.6,0.3,0.73,0.4,0.5", "", 3);
    const float kept[] { 0.7f, 0.2f, 0.3f, 0.6f, 0.3f, 0.73f, 0.4f };
    bool same = filter.type == FxType::Filter && filter.mode == 2;
    for (int k = 0; k < 7; ++k) same = same && filter.p[(size_t) k] == kept[k];
    CHECK (same && filter.p[filterp::sync] == 1.f && filter.p[filterp::mix] == 1.f,
           "migration: a 1.8 filter loads with LFO sync on and Mix 100 %");

    // 1.8 Punch: Threshold -20 dB, Ratio 4:1, Gain +3.6 dB, Clip on, Auto on, Mix 80 %
    SharedProject h;
    const auto& punch = loadOldSlot (h, "3,1,1,0.583333,0.157895,0.15,0.25,0.6,1,1,0.8", "", 3);
    CHECK (punch.type == FxType::Dynamics && punch.mode == 0 && dynamicsStyle (punch.p[dynp::style]) == 1
               && punch.p[dynp::makeup] == 0.6f && punch.p[dynp::clip] == 1.f && punch.p[dynp::autoGain] == 1.f
               && punch.p[dynp::mix] == 0.8f && punch.p[dynp::limit] == 0.f,
           "migration: a 1.8 Punch loads as Compressor, Style Punch, Makeup = Gain, Clip and Auto kept");
    const float oldReduction = 14.f * 0.75f;   // -6 dBFS is 14 dB over -20 dB, at 4:1, past the 1 dB knee
    const float newReduction = compressorReductionDb (punch.p[dynp::compress], 1, -6.f);
    std::printf ("migrated Punch: %.2f dB of reduction at -6 dBFS, was %.2f dB\n", newReduction, oldReduction);
    CHECK (std::abs (newReduction - oldReduction) < 2.f, "migration: Compress gives the old reduction at -6 dBFS within 2 dB");

    // 1.8 OTT: Depth 70 %, Time 40 %, band gains, Output +12 dB at index 5
    SharedProject i;
    const auto& ott = loadOldSlot (i, "3,3,1,0.7,0.4,0.6,0.5,0.5,0.833333,0,1", "", 3);
    CHECK (ott.mode == 1 && ott.p[ottp::depth] == 0.7f && ott.p[ottp::time] == 0.4f && ott.p[dynp::up] == 1.f && ott.p[dynp::down] == 1.f
               && ott.p[dynp::makeup] == 0.833333f && ott.p[dynp::clip] == 0.f && ott.p[dynp::autoGain] == 0.f
               && ott.p[dynp::limit] == 0.f && ott.p[dynp::mix] == 1.f,
           "migration: a 1.8 OTT keeps Depth and Time, Makeup = Output, Clip and Auto off");
}

// A save re-uses the encoded audio of loops that have not changed since the last one.
static void testStateCache()
{
    SharedProject sp;
    for (int slot = 0; slot < kMaxLoops; ++slot)
        sp.setLoop (slot, "long", makeHits (16, 30.0), 120.0, 0);
    auto time = [&]
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        sp.toValueTree();
        return juce::Time::getMillisecondCounterHiRes() - t0;
    };
    const double first = time();
    sp.edit ([] (Project& p) { p.globalPitch = 2; });
    const double second = time();
    std::printf ("state of 4 x 30 s loops: first save %.0f ms, second %.1f ms\n", first, second);
    CHECK (second < first / 4.0, "state: unchanged loops are not encoded again");

    sp.setLoop (1, "short", makeHits (8), 120.0, 0);
    SharedProject check;
    check.fromValueTree (sp.toValueTree());
    CHECK (check.project.loops[1].source->length() == makeHits (8)->length() && check.project.loops[1].name == "short"
               && check.project.loops[0].source->length() == sp.project.loops[0].source->length(),
           "state: a replaced loop is encoded again");
}

// Undo keeps a bounded amount of replaced audio: past it, the oldest steps go.
static void testUndoAudioLimit()
{
    const size_t oneLoop = (size_t) makeHits()->length() * 2 * sizeof (float);
    SharedProject sp (oneLoop * 5);                   // room for five replaced loops
    for (int i = 0; i < 12; ++i)
        sp.setLoop (0, "loop" + juce::String (i), makeHits(), 120.0, 0);
    int steps = 0;
    while (sp.undo()) ++steps;
    CHECK (steps == 5 && sp.project.loops[0].name == "loop6", "undo: replaced audio past the limit is let go, oldest first");

    SharedProject roomy;
    for (int i = 0; i < 12; ++i)
        roomy.setLoop (0, "loop" + juce::String (i), makeHits(), 120.0, 0);
    steps = 0;
    while (roomy.undo()) ++steps;
    CHECK (steps == 12, "undo: every step kept under the default limit");

    SharedProject quiet;
    load (quiet, 0);
    CHECK (! quiet.setLoop (1, "too short", makeHits (2, 0.001)) && ! quiet.project.loops[1].loaded(),
           "load: audio too short to slice is refused");
}

int main()
{
    testLoading();
    testKeyMatching();
    testRandomise();
    testSliceStructure();
    testPresetLibrary();
    testCellOps();
    testShiftGrid();
    testShiftAfterEdits();
    testPresetsAndGrids();
    testCutCell();
    testMarkersAndUndo();
    testMoveMarker();
    testFullPattern();
    testProcessed();
    testState();
    testStateEdges();
    testFlacEdges();
    testStateNotNumbers();
    testTwelveKnobs();
    testMigration();
    testGlitchMigration();
    testGrainsMigration();
    testStateCache();
    testUndoAudioLimit();
    return testResult();
}
