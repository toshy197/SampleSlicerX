# Sequencer: grid, cells, presets, macros, guide

## What the user sees

The step grid in the lower left: cells on a grid of steps, each playing one slice of a loop.
Cells can be added, deleted, resized, moved, cut (double-click), slid (the cell plays audio from
earlier or later in its loop), locked, faded, gated, repeated, pitched and sent to bus 1 / bus 2.
Above the grid: bars, time signature, division, swing, length lock, speed (faster / slower),
shift (whole sequence or only the sounds). Patterns panel with 71 presets (rhythms and slice
patterns), Rnd / Clear panel. Five macro knobs (Gate, Nudge, Chance, Tight, Rnd Pitch) with the
scale panel. Guide drums from the top bar play under the pattern.

## Code map

| File | Symbols |
|---|---|
| `Core/Types.h` | `Cell` (start, length, skip, slide, pid, locked, gate, repeats, fades and curves, gain, pitch, bus1/2), `Pattern` (bars, time signature, division, swing, cells sorted and never overlapping, `pids`), `SliceRef`, `Macros`, `Guide` |
| `Core/Patterns.h/.cpp` | Presets (`kPresets = 71`, `presetCells`, `applyPreset`, `presetName`), randomize / clear (`randomizeAll`, `randomizeSlices`, `randomizeFades`...), cell edits (`addCell`, `cutCell`, `deleteCell`, `resizeCell`, `moveCell` (swap onto a cell), `placeCell` (move or copy to a start step, 1.13.3), `copyOnto` (Ctrl-drop onto a cell), `swapCells`, `shuffleCell`, `copyToNext`, `toggleLock`, `slideRange`), grid (`setBars`, `changeSpeed`, `speedBlock`, `changeDivision`, `setTimeSignature`, `shiftGrid` (joins the cell the last shift cut, `Cell::wrapped`), `shiftSlices`), scales (`scaleMask`, `pickPitch`), `sanitize`, `repairRefs` |
| `Core/Player.h/.cpp` | `scheduleSequencer` (cells to events for one block; chance, nudge, rnd pitch hashed by lap and step), `swapped` (Nudge), `swung`, `tightFades` / `cellFadeFor` (Tight), `start` (a voice from an event), `release`, `render`, `scheduleGuide` / `renderGuide`; 28 voices (`kVoices`), each holding the audio it plays (`Voice::hold`) |
| `Core/Guide.h/.cpp` | The guide grooves (`guideHit`, `synthDrum`, `guideAt` menu order); `GuideType` values are saved: append only |
| `UI/SequenceView.h` | `CellGrid` (drawing, `Zone` hit areas: body, edges, fades, curves, gate, slide; mouse; body drag by whole steps with `dropStart` / `dropCopy` and its outline; Delete; double-click cut; drop a slice), `CellBar` (the selected cell's settings), `RndClearPanel`, `PresetPanel`, `SequenceView` (the panel, zoom, grid settings row) |
| `UI/MacroView.h` | `Macros` (the five knobs), `ScalePanel` (14 scales, Custom by semitone) |
| `UI/TopBar.h` | `GuidePanel` (guide type, volume, duck) |

## How it flows

Click in `CellGrid` -> `ctx.edit (lambda on Project)` -> `SharedProject::edit` (copy, change, `commit`, one undo step) -> the audio thread's next try-lock sees the new project -> `Player::scheduleSequencer` turns cells into events for the block -> `start` gives each event a voice -> `render` mixes voices into dry / bus 1 / bus 2 -> `Engine` (see effects.md).

A cut makes two cells; the second has `skip` set so it plays on from the cut, and the two parts crossfade.
With Drum on, only the last part rings to the end of the slice; the parts before it still end at their cut.
`Pattern::ppqPerStep = 4 / division`; divisions 12 and 24 are the triplet grids.

## Rules

- `Cell::wrapped` marks the tail Shift Grid cut off. An edit that changes, moves, copies or cuts a cell clears it, so the next shift leaves that cell alone (an edge put back where it was is no change).
- Lengths in samples go through `lengthOf` (Player.cpp), which holds them under what an int can take.
- A pattern holds at most `kMaxCells` (256) cells, and `sanitize` drops the last ones past that, locked or not. Anything that adds a cell checks for room first. `shiftGrid` does nothing when it would have to cut a cell and there is no room for the second part.
- `pattern.cells` stay sorted by start and never overlap; `sanitize` repairs loaded ones.
- Presets are saved by index: keep old indices, append new ones (`kPresets` grows only at the end).
- Random choices during playback come from `hashUnit (lap, step, ...)`, never `juce::Random`, so a drag to the DAW renders what played. `juce::Random` is only for editing actions (Rnd buttons).
- `Player::process` allocates nothing; events go into a fixed array (`kMaxEvents = 2048`).
- A cell's `skip` and `slide` are in beats of the loop's own tempo, so they survive tempo changes.
- MIDI only (`Macros::sequence = false`) silences the sequence, not MIDI.

## Tests

- `PlayerTest`: `testSequencer`, `testBlockSizeIndependence`, `testCellFeatures`, `testOffsets`, `testCutParts`, `testSlideAndDrum`, `testMacros`, `testBusesAndMix`, `testGuide`, `testRenderAndSafety`, and the replaced-audio fade tests (1.12).
- `ProjectTest`: `testRandomise`, `testSliceStructure`, `testPresetLibrary`, `testCellOps` (since 1.13.3 also `placeCell` and `copyOnto`), `testShiftGrid` and `testPresetsAndGrids` (1.13.4), `testFullPattern`, `testShiftAfterEdits`, `testCutCell`.
- `FxTest`: `testCutIsSeamless`, `testCellPitchIsHeard`.
- `UiTest`: Delete and edges during a drag, presets (`04_presets`), cut (`04b_cut`), zoom, slide (`04d_slide`), Rnd / Clear (`05_rnd_clear`), shift (`05a_shift_slice`), macros and scales (`06_*`), guide (`07_guide`), sequence with three loops (`08_sequence_three_loops`).

## Open

- Not checked on a real screen: the 1.13.3 drag outline and Ctrl-drag copy in FL Studio (FL may keep Ctrl for itself).
- Not checked by ear: cutting, sliding and Drum in a DAW; the new presets and triplet grids; the guide in 3/4, 5/4, 7/8.

## Past bugs

- Fixed in 1.13.5 (C-3, B-10 of `docs/review-antigravity.md`): the tail of a shifted cell, resized, moved, copied or cut
  since, was joined to the cell before it by the next shift (cutting was not in the review); a hit of more samples than an
  int holds stopped at once.
- Fixed in 1.13.5 (C-1, C-2 of `docs/review-antigravity.md`): in a pattern longer than 256 steps, a preset or a random
  rhythm, locking a gap, copy to next and a shift could each push the last cell out, locked or not.
- Fixed in 1.13.5 (E-1, E-4 of `docs/review-antigravity.md`): dragging a cell's edge crashed when the DAW loaded a state
  with fewer cells; Delete during a drag removed the cell and the drag went on with the next one.
- Fixed in 1.13.5 (B-1 of `docs/review-antigravity.md`): with Drum on, the first part of a cut cell rang on under the
  second and no later hit stopped it. Test: `testCutParts`.
- Fixed in 1.13.4 (review of 2026-12-20): ÷2 dropped music with 3, 5 or 7 bars; repeated Shift Grid broke cells into
  pieces that all started again; presets were mangled on 1/8 and 1/4 grids; a triplet preset lost or moved locked cells;
  a right double-click cut a cell or added one.
- (1.13.3, not a bug) A cell could not move by one step: a drop inside its own place did nothing and a drop in a gap put
  its start under the pointer. The body now follows the pointer by whole steps (`placeCell`).
- (1.13, not a bug) The `<>` slide tab sat on the cell's top edge over the waveform; it now stands in the bar.beat row above the cell (`CellGrid::slideTab`, `kTop`). Above the cell, `hit` gives the tab priority over a fade handle.

- Voices stopped dead when the stretch worker replaced their audio (review 1.3): fixed in 1.12 with a 5 ms fade and `Voice::hold`.
- Player and Engine computed positions from different tempos (review 1.2): fixed in 1.5.
- Chance, Nudge and Rnd Pitch hashed differently from the drag render (review 1.7): the drag now renders from where the DAW is.
- The guide ignored the time signature (review 3.2): fixed in 1.5.
