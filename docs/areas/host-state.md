# Host and state: processor, parameters, transport, save / load, undo, threads, drag to DAW

## What the user sees

The plugin in a DAW follows the DAW's tempo and transport; the Standalone runs its own (Play,
the tempo box). A project saved in the DAW reopens as it was, loops included. Undo / redo, 60 steps.
Drag to DAW renders the sequence (played once or repeated ×2, ×4, ×8; called passes, `laps`, in the code) to a WAV and drags it out. Settings live in
`%APPDATA%\SampleSlicerX` (moved from Chopcorn's or ChopShop's on the first start).

## Code map

| File | Symbols |
|---|---|
| `PluginProcessor.h/.cpp` | `ids::` (host parameters: `gate`, `nudge`, `chance`, `tight`, `rndPitch`, `pitchScale`, `scaleNotes`, `bipolar`, `gain`, `play`, `midiOnly`, `bpm`, `bus1Return`, `bus2Return`), `createLayout`, `macros()`, `processBlock` (play head, host tempo -> `hostTempo`, internal transport, `hostTookOver`, MIDI keyboard merge, `Engine::process`, file preview), `prepareToPlay`, `setNonRealtime`, `isBusesLayoutSupported`, `loadLoop`, `bounceToTempFile` (runs `worker.update`, then `renderMix` from the lap the DAW is on), `getStateInformation` / `setStateInformation`, `defaultSettingsDir`, `migrateSettings`, `internalPlayOn`, `toggleInternalPlay`, `currentBpm`, `tempoFromHost`, `timerCallback` (tells the host of the user's changes) |
| `Core/Project.h/.cpp` | `SharedProject`: `writer` lock for editors, `lock` the audio thread only try-locks; `snapshot`, `edit`, `commit`, `pushUndo`, `undo` / `redo` (60 steps; audio held only by undo capped at 512 MB), `collectGarbage`, `toValueTree` / `fromValueTree` (version 5), `encodedAudio` (24-bit FLAC per loop, scaled by a power of two above 0 dBFS, cached per loop id), `migrateSlot`, `makeDefaultProject`, `takeUserChange` / `noteUserChange`, `amend` (completes a state load) |
| `Core/Engine.h/.cpp` | `Engine::process` (chunks of 512), `renderMix` (offline render for the drag) |
| `Core/StretchWorker.*`, `Core/Library.*` | The two background threads (see loops.md) |
| `Core/Hash.h` | `hashUnit` and friends: all randomness during playback |
| `Core/AudioFiles.*` | 32-bit float WAV for the drag |

## Optional offline tools

[SampleSlicerX Offline](../../Tools/README.md) runs `detectSlices` and `renderMix` in a separate process. It never touches the host instance, project state, or audio callback.

## Threads

- **Audio thread**: `processBlock` -> `Engine` -> `Player` and `FxRack`. Allocates nothing, only try-locks `lock`; if the try-lock fails it outputs silence for that block, never waits.
- **Message thread**: editor, `ctx.edit`, state save / load, drag render (review 1.5).
- **Stretch worker** and **library** threads: low priority, stop on `threadShouldExit`.
- **Offline render** (`setNonRealtime`): `processBlock` stretches on its own thread (`updateForRender`) and the worker thread stands aside.

## Rules

- Every project change goes through `commit()` under `writer`; old buffers are retired, never freed on the audio thread.
- State is append-only in meaning: a new field needs a default for old projects; a changed meaning bumps the version and adds a step to `migrateSlot` / `fromValueTree`. Enum values saved in the project (`GuideType`, presets, scales) only grow at the end.
- Bus return parameters are appended after the original twelve. Both default to 1 and multiply the project mixer values. Bounce takes one snapshot of the macros. Live changes ramp over 5 ms.
- A change of the user's that alters what a save holds (an edit, undo, redo, another library folder) is told to the host (`updateHostDisplay`, non-parameter state) from the message thread, at most four times a second. A state load, the stretch worker, previews and edits that change nothing are not. Parameters tell the host themselves.
- Plugin IDs never change (FL Studio must open old ChopShop and Chopcorn projects).
- The drag renders from the lap the DAW is on, so its random choices are those that played there.
- Play: pressing Play lets the internal transport run; the DAW playing stops it until Play is pressed again.

## Tests

- `ProcessorTest`: `testLibrary`, `testMigrateSettings`, `testReturnParameters` (order, defaults and legacy restore), `testProcessor`, `testEffectsThroughProcessor`, `testBounce`, `testHostTakesOver`, `testHostToldOfEdits`, `testTempoRamp`, `testWorkerStopsQuickly`.
- `ProjectTest`: `testState`, `testStateEdges`, `testStateCache`, `testMigration` and the effect migrations, `testUndoAudioLimit`, `testMarkersAndUndo`.
- `FxTest`: `testExtremeHostTempo`, `testRenderFromLap`.
- `debug-test.ps1`: all six in Debug, failing on any JUCE assertion or leak.
- pluginval strictness 10 by hand on each version; in CI on tags.

## Open

- Review 1.5 (left by the owner): drag render on the message thread.
- Review 2.5 (left by the owner): library scan in the processor constructor.
- Review 1.6 (kept, documented): every drag leaves a `ChopShop_*.wav` in `%TEMP%`.
- Not checked: Ctrl+Z / Ctrl+Y inside FL Studio (whether the plugin window gets them before FL, 1.13.3); every DAW reporting its play head while stopped; dragging a file out to every DAW; the 1.12 closing of FL Studio during a long stretch.

## Past bugs

- The drag wrote 24-bit integer WAV, clipping above 0 dBFS (review 2.1); FLAC state clipped too (review 2.2): both fixed in 1.5.
- `getStateInformation` re-encoded every loop on each call (review 2.3): FLAC cached per loop id.
- Undo kept 60 full projects with all audio (review 2.6): capped at 512 MB.
- No Debug run was on record (review 5.1): `debug-test.ps1` added.
- The host was never told of edits to the project, so a DAW could close without asking to save.
