# SampleSlicerX code review history

Versions 1.13.4 and 1.13.5 addressed **44 review items**, including preventive changes. Version 1.14.0 combined those fixes with stereo slicing, high sample rate analysis, two automatable effect returns and optional offline tools. The main remaining listening questions concern adjacent Glitch events and slow attacks.

| Version | Code commit | Review outcome |
| --- | --- | --- |
| 1.13.4 | `5e1a6d7` | Nine fixes for timing, pattern edits and mouse gestures |
| 1.13.5 | `ce3f550` | 35 of 36 findings addressed. One proposed fix was unnecessary. |
| 1.14.0 | `6bb9b35` | Integrated both fix sets with PR #1 and added a regression test for the combined file reader |

The numbers below are local to this document. Each section links to the relevant tests. Some defensive changes, especially thread scheduling and very long timeouts, have only code review evidence.

## What still needs checking

| Area | Reproduction | What to listen or look for |
| --- | --- | --- |
| Glitch Drop | Place a Drop immediately after another Glitch event. Compare with a Drop after silence at the same level. | A Drop starts at full level and can still click at the boundary. Compare a short fade-in against the original attack before changing the sound. |
| Slow attacks | Follow a soft note with a louder, slowly rising note 140 ms later. Compare transient sensitivity 0.5 and 0.75. | At 0.5 the detector can merge the notes. The slow-rise regression case uses 0.75. Check for false extra slices on sustained notes before widening the search window. |
| DAW automation | Open a project saved before 1.14.0, automate each return separately, save and reopen. Then load the old project in the same instance. | Old projects should start with both returns at 100%. The dry signal and the saved Effects levels should stay unchanged. Verify automation recall and listen for clicks. |
| Live editing | During playback, drag a cell, press undo, release the mouse, then undo again. Close the editor with a menu open and reopen it. | The drag should complete safely. Undo should work after release. No menu or held note should survive editor closure. |

## 1.13.4 — timing and editing

### Effects

1. **Glitch level.** Looping or slowing transport inside an event could push the fade past its end and cause a large gain spike. Glitch now derives its position from song time on each sample.
2. **Glitch drift.** Rounding every event to whole samples accumulated timing error. Keeping fractional lengths preserves alignment on long runs. Older projects may sound slightly different.
3. **Long synced notes.** Glitch and Delay halve a note until it fits their buffers. Truncating at the buffer boundary broke beat sync at slow tempos.

See [FxTest.cpp](../Tests/FxTest.cpp), especially `testGlitchLevel` and `testSyncedNotes`.

### Patterns and gestures

4. **Odd bar counts.** Applying ÷2 to three, five or seven bars repeats the pattern so the last bar survives.
5. **Shift Grid.** A split cell remembers its continuation across the pattern boundary. Reversing the shift restores the original cell if neither part changed.
6. **Coarse grids.** Presets switch to sixteenths when their hits cannot land on the current coarse grid.
7. **Locked cells.** Presets retain locked positions. If no compatible grid exists, new hits snap to the current grid.
8. **Undo during a drag.** Undo and redo ignore input while a mouse button is held. A loop change ends a marker drag before it can edit stale data.
9. **Right double-click.** The lane treats this as two lock toggles. It no longer adds or cuts a cell.

See [ProjectTest.cpp](../Tests/ProjectTest.cpp) for `testShiftGrid` and `testPresetsAndGrids`, and [UiTest.cpp](../Tests/UiTest.cpp) for mouse and keyboard interactions.

## 1.13.5 — playback, state and editor safety

### Audio and project data

10. **Cut cells in Drum mode.** Only the last joined part can ring out. Previously two voices could overlap.
11. **Loading during playback.** State replacement and transport bookkeeping share `playLock`. The audio callback only tries the lock, preventing an old block from writing stale Play state after a load.
12. **Audio imports.** Validate channel count, rate and length before allocation. Replace non-finite decoded samples with silence while retaining finite peaks above unity.
13. **Embedded FLAC reads.** Check the header and decoder result. A truncated stream that the decoder accepts can end in silence.
14. **Embedded FLAC writes.** Use the actual supported channel count and sanitize samples before 24-bit conversion.
15. **Saved numeric fields.** Filter non-finite values in both numeric properties and text lists before applying range limits.

See [CoreTest.cpp](../Tests/CoreTest.cpp) for `testReadAudioFile`, [ProjectTest.cpp](../Tests/ProjectTest.cpp) for `testFlacEdges` and `testStateNotNumbers`, and [ProcessorTest.cpp](../Tests/ProcessorTest.cpp) for `testLoadWhileRunning`.

### Editor lifetime and input

16. **Cell drag.** Recheck the cell index after the pattern changes.
17. **Curve edit.** Validate the selected point against the current curve before modifying it.
18. **Wheel during knob drag.** Keep automation gestures paired when wheel and drag input overlap.
19. **Open menus.** Dismiss menus before destroying their editor and drawing resources.
20. **Panel layout.** Refresh component bounds when undo or host state changes the loop settings panel.
21. **Delete during drag.** Ignore Delete and Backspace until the active edit ends.

**Rejected finding.** The proposed double-click fix assumed a second drag began before the first ended. JUCE delivers `mouseUp` before `mouseDoubleClick`. The wheel interaction in item 18 was a separate, confirmed problem.

See [UiTest.cpp](../Tests/UiTest.cpp) and [Editor.cpp](../Source/UI/Editor.cpp).

### Effect processing

22. **Delay history.** Guard the interpolation read at the edge of available ring-buffer history.
23. **Glitch exit.** Clear the wet contribution at the transition out of an event.
24. **Glitch octave up.** Fade around the read-position wrap to reduce discontinuities.
25. **Bit Crush.** Scale hold time and the DC filter with sample rate, preserving the 44.1 kHz reference.
26. **OTT.** Fade the upward lift out between −60 and −70 dB to avoid an abrupt gain change near silence.

See [FxTest.cpp](../Tests/FxTest.cpp), especially `testNoClicksAnyRate` and `testDelayRounding`. The separate Drop boundary case remains open.

### Playback, rendering and pattern capacity

27. **Stretch output.** Check the remaining output span before obtaining a write pointer.
28. **Host tempo.** Reject invalid tempo values before using them in playback and stretch calculations.
29. **MIDI note termination.** Schedule all-notes-off and all-sound-off at their sample positions within the block.
30. **Loop replacement.** A fading voice keeps its previous gain so replacing a muted loop cannot briefly expose it.
31. **Drag export.** Use the live playback tempo range of 20–400 BPM for rendering.
32. **Cell placement.** Bound the number of cells created by placement operations.
33. **Full patterns.** Respect capacity during copy and shift. A shift that would lose part of a split cell leaves the full pattern unchanged.
34. **Undo and stretch.** Keep the previous processed audio until a replacement is ready. Switch directly to the original when no stretch or pitch change is needed.
35. **Late worker results.** Reject processed audio when slice starts or the loop end changed while the worker was running.

See [PlayerTest.cpp](../Tests/PlayerTest.cpp), [ProcessorTest.cpp](../Tests/ProcessorTest.cpp) and [ProjectTest.cpp](../Tests/ProjectTest.cpp). Useful cases include `testCutParts`, `testMidiAndPreview`, `testHostWithoutTempo` and `testFullPattern`.

### Boundary conditions and defensive changes

36. **Long renders.** Check the combined body and tail length before integer conversion and allocation. Bound voice durations as well.
37. **Preview requests.** Hand off a complete request. A busy lock defers playback to the next block.
38. **Edited split cells.** Clear the wrap marker after edits so a future shift cannot rejoin unrelated parts.
39. **Library timeout.** Measure elapsed time safely across a timer wrap.
40. **Start field.** Bound the requested loop start before converting seconds to a sample index.
41. **Keyboard lifetime.** Release a held note when the keyboard hides or closes.
42. **Empty state.** Ignore null or empty host state input.
43. **Processor preparation.** Share sample rate and readiness through atomics across the audio and UI threads.
44. **Invalid playback rate.** Fall back to 44.1 kHz during preparation for invalid rates or rates below 8 kHz. This is separate from the file reader's accepted range of 1–768 kHz.

See [PlayerTest.cpp](../Tests/PlayerTest.cpp) for `testRenderAndSafety`, [ProjectTest.cpp](../Tests/ProjectTest.cpp) for `testShiftAfterEdits` and [ProcessorTest.cpp](../Tests/ProcessorTest.cpp) for `testOddHostCalls`.

## 1.14.0 — integration checks

| Change | Behavior to preserve | Evidence |
| --- | --- | --- |
| File reader | Apply the caller's frame cap before allocation and retain header checks and sample cleanup. A 4,096-frame fixture fails at a cap of 4,095 and succeeds at 4,096. | [CoreTest.cpp](../Tests/CoreTest.cpp) · `testReadAudioFile` |
| Stereo slicing | Opposite-polarity channels must still produce hits in Transient and RMS modes. Only the analysis signal changes. | [CoreTest.cpp](../Tests/CoreTest.cpp) · `testStereoSlicing` |
| High sample rates | Keep analysis timing comparable across 44.1–192 kHz. A steady 55 Hz tone should stay in one slice. | [CoreTest.cpp](../Tests/CoreTest.cpp) · `testOnsetTiming` |
| Bus returns | Keep existing parameter IDs and indices. Apply a 5 ms ramp to subsequent changes across block boundaries. | [ProcessorTest.cpp](../Tests/ProcessorTest.cpp) · `testReturnParameters` and [FxTest.cpp](../Tests/FxTest.cpp) · `testEngine` |
| Offline tools | Keep the build optional. Exercise file isolation, analysis, slice export and a single-lane render. | [McpTest.py](../Tests/McpTest.py) and [tool setup](../Tools/README.md) |

**Verification scope.** The local Windows 1.14.0 build passed seven Release tests including MCP, six Debug tests with no JUCE assertion or leak report, and pluginval at strictness 10. The offline renderer exercised a dry and an effects-enabled pattern. These checks leave live DAW playback, automation recall and subjective listening for manual verification.
