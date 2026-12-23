# Host and state: processor, parameters, transport, save / load, undo, threads, drag to DAW

## What the user sees

The plugin in a DAW follows the DAW's tempo and transport; the Standalone runs its own (Play,
the tempo box). A project saved in the DAW reopens as it was, loops included. Undo / redo, 60 steps.
Drag to DAW renders the sequence (played once or repeated ×2, ×4, ×8; called passes, `laps`, in the code) to a WAV and drags it out. Settings live in
`%APPDATA%\SampleSlicerX` (moved from Chopcorn's or ChopShop's on the first start).

## Code map

| File | Symbols |
|---|---|
| `PluginProcessor.h/.cpp` | `ids::` (host parameters: `gate`, `nudge`, `chance`, `tight`, `rndPitch`, `pitchScale`, `scaleNotes`, `bipolar`, `gain`, `play`, `midiOnly`, `bpm`, `bus1Return`, `bus2Return`), `createLayout`, `macros()`, `processBlock` (play head, host tempo -> `hostTempo`, internal transport, `hostTookOver`, MIDI keyboard merge, `Engine::process`, file preview), `prepareToPlay`, `isBusesLayoutSupported`, `loadLoop`, `bounceToTempFile` (runs `worker.stretchedTo`, then `renderMix` from the lap the DAW is on), `getStateInformation` / `setStateInformation`, `defaultSettingsDir`, `migrateSettings`, `internalPlayOn`, `toggleInternalPlay`, `currentBpm`, `tempoFromHost` |
| `Core/Project.h/.cpp` | `SharedProject`: `writer` lock for editors, `lock` the audio thread only try-locks; `snapshot`, `edit`, `commit`, `pushUndo`, `undo` / `redo` (60 steps; audio held only by undo capped at 512 MB), `collectGarbage`, `toValueTree` / `fromValueTree` (version 5), `encodedAudio` (24-bit FLAC per loop, scaled by a power of two above 0 dBFS, cached per loop id), `migrateSlot`, `makeDefaultProject` |
| `Core/Engine.h/.cpp` | `Engine::process` (chunks of 512), `renderMix` (offline render for the drag) |
| `Core/StretchWorker.*`, `Core/Library.*` | The two background threads (see loops.md) |
| `Core/Hash.h` | `hashUnit` and friends: all randomness during playback |
| `Core/AudioFiles.*` | 32-bit float WAV for the drag |

## Optional offline tools

[SampleSlicerX Offline](../../Tools/README.md) runs `detectSlices` and `renderMix` in a separate process. It never touches the host instance, project state, or audio callback.

## Threads

- **Audio thread**: `processBlock` -> `Engine` -> `Player` and `FxRack`. Allocates nothing, only try-locks `lock`; if the try-lock fails it outputs silence for that block, never waits. `playLock` guards the Play parameter together with `hostTookOver` and `lastPlay`: `setStateInformation` holds it while it changes them, `processBlock` only tries it and leaves the internal transport stopped for a block that misses it.
- **Message thread**: editor, `ctx.edit`, state save / load, drag render (review 1.5).
- **Stretch worker** and **library** threads: low priority, stop on `threadShouldExit`.

## Rules

- `prepareToPlay` takes a sample rate under 8 kHz, or none, as 44.1 kHz. It is the only place the host's rate comes in, so nothing behind it checks again.
- A bounce holds at most `kLongestMix` samples (2 GB: 101 minutes at 44.1 kHz, 23 at 192 kHz). A longer one gives no file, and the drag does nothing.
- The host's tempo counts only when it is a finite number above 1; otherwise the plugin keeps its own, and the tempo box stays usable. `currentBpm()` is therefore always usable.
- The drag holds the tempo to 20-400 BPM, for the loops as well: `StretchWorker::stretchedTo` stretches and copies the project under one lock, so the worker thread cannot stretch them back in between.
- Numbers read from a state go through `split` (text) or `finiteOr` (binary): JUCE parses the text "nan" as NaN and `jlimit` lets it through.
- Every project change goes through `commit()` under `writer`; old buffers are retired, never freed on the audio thread.
- State is append-only in meaning: a new field needs a default for old projects; a changed meaning bumps the version and adds a step to `migrateSlot` / `fromValueTree`. Enum values saved in the project (`GuideType`, presets, scales) only grow at the end.
- Bus return parameters are appended after the original twelve. Both default to 1 and multiply the project mixer values. Bounce takes one snapshot of the macros. Live changes ramp over 5 ms.
- Plugin IDs never change (FL Studio must open old ChopShop and Chopcorn projects).
- The drag renders from the lap the DAW is on, so its random choices are those that played there.
- Play: pressing Play lets the internal transport run; the DAW playing stops it until Play is pressed again. A loaded state never starts it, whatever moment the audio thread runs at.

## Tests

- `ProcessorTest`: `testLibrary`, `testMigrateSettings`, `testReturnParameters` (order, defaults and legacy restore), `testProcessor`, `testEffectsThroughProcessor`, `testBounce`, `testHostTakesOver`, `testHostWithoutTempo`, `testOddHostCalls`, `testLoadWhileRunning` (blocks running during a state load), `testWorkerStopsQuickly`.
- `ProjectTest`: `testState`, `testStateEdges`, `testFlacEdges`, `testStateNotNumbers`, `testStateCache`, `testMigration` and the effect migrations, `testUndoAudioLimit`, `testMarkersAndUndo`.
- `FxTest`: `testExtremeHostTempo`, `testRenderFromLap`.
- `debug-test.ps1`: all six in Debug, failing on any JUCE assertion or leak.
- pluginval strictness 10 by hand on each version; in CI on tags.

## Open

- A drag that is too long (see Rules) says nothing about why no file comes.
- Review 1.5 (left by the owner): drag render on the message thread.
- Review 2.5 (left by the owner): library scan in the processor constructor.
- Review 1.6 (kept, documented): every drag leaves a `ChopShop_*.wav` in `%TEMP%`.
- Not checked: Ctrl+Z / Ctrl+Y inside FL Studio (whether the plugin window gets them before FL, 1.13.3); every DAW reporting its play head while stopped; dragging a file out to every DAW; the 1.12 closing of FL Studio during a long stretch.

## Past bugs

- Fixed in 1.13.5 (B-8 to B-10, C-4 of `docs/review-antigravity.md`): a bounce of more samples than an int holds crashed;
  so did an empty state or a sample rate of 0, which no known host sends; the sample rate was read by the drag without
  protection.
- Fixed in 1.13.5 (B-4, B-7 of `docs/review-antigravity.md`): a host that reported 0 or NaN BPM kept the plugin silent, its own
  Play included; a drag at a host tempo outside 20-400 BPM had loops stretched to one tempo and a sequence at another.
- Fixed in 1.13.5 (D-1, D-3, D-6 of `docs/review-antigravity.md`), all from a damaged state or extreme audio: a FLAC
  header claiming more samples than an int holds was believed; a sample far past full scale was saved upside down;
  `encodeFlac` read past a buffer of more than two channels; any number in the state that was NaN (not only `gain` and
  `level`) reached the project. A FLAC block cut short still loads, silent from the cut: JUCE fills in the silence.
- Fixed in 1.13.5 (B-2 of `docs/review-antigravity.md`): a state saved with Play on could start the sequence when a
  block ran in the middle of the load. `playLock` instead of the `loadingState` flag the review proposed: a block that
  had read the old Play before the load could still write it to `lastPlay` after it.
- The drag wrote 24-bit integer WAV, clipping above 0 dBFS (review 2.1); FLAC state clipped too (review 2.2): both fixed in 1.5.
- `getStateInformation` re-encoded every loop on each call (review 2.3): FLAC cached per loop id.
- Undo kept 60 full projects with all audio (review 2.6): capped at 512 MB.
- No Debug run was on record (review 5.1): `debug-test.ps1` added.
