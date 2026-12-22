# Loops: loading, circles, loop settings, slicing, stretch, library

## What the user sees

Up to 4 loops. Each shows as a circle (`Orbs`) whose dots are its slices; lines trace the sequence
through them. Pointing at a circle shows its tools; Delete on a circle asks first (Delete "name"?
Cancel / Delete). The loop settings panel (650,113, 510 x 448) holds the loop's waveform, slicing
mode (Transient, RMS, Fixed, Grid, One Shot) with its settings, range, tempo, key (Auto or set),
pitch, gain, Stretch, Mute, Solo, Drum, and the trash button *Remove this loop*. Slicing settings
wait in `pending` until *Apply Slicing*. The wave strip under it picks a slice, types its start,
zooms, adds or removes markers (double-click). The sample library dialog browses the user's loop
folder by category.

## Code map

| File | Symbols |
|---|---|
| `Core/Types.h` | `Loop` (source, slicing, tempo, key, pitch, gain, stretch/mute/solo/drum, `starts`, `end`, `id`; the worker's `processed`, `pStarts`, `pEnd`, `pBpm`, `pSemis`, `pId`), `SliceSettings`, `SliceMode`, `kMaxLoops = 4`, `kMaxSlices = 288`, `kMinSliceSamples = 256` |
| `Core/Slicer.h/.cpp` | The five slicing modes, `estimateBpm` (assumes 1, 2, 4, 8 or 16 bars), `detectKey` (Krumhansl–Schmuckler; minor tonic plus a major flag), `keyName` |
| `Core/Project.cpp` | `SharedProject::setLoop` (refuses audio too short to slice), `removeLoop`, `reslice`, `addMarker`, `removeMarker`, `moveMarker`, `installProcessed`; `masterKey`, `totalSemitones` (global + loop pitch + key matching) |
| `Core/Stretch.h/.cpp` | `stretchAndShift` (Signalsmith, fixed seed, in pieces of 8192 input samples with a `cancelled` callback) |
| `Core/StretchWorker.h/.cpp` | Background thread: `wanted` / `matches` (does a loop need a new stretch), `update` (one loop at a time, stops on `threadShouldExit`), `updateForRender` / `setRendering` (offline renders stretch on their own thread), `kRampSlack`, `stop` |
| `Core/Library.h/.cpp` | `Library` thread: scan (subfolders are categories, up to 5000 files), `analyse`, cache `library.xml`, `randomFile` |
| `Core/AudioFiles.h/.cpp` | Decode audio with an optional frame cap before allocation and write 32-bit float WAV |
| [Offline tools](../../Tools/README.md) | `Tools/SlicerTool.cpp` runs detection, manual boundaries and the native renderer. `Tools/sampleslicerx_mcp.py` exposes three local stdio calls. |
| `PluginProcessor.cpp` | `loadLoop`, `randomizeSamples`, `setLibraryFolder`, `previewFile` / `stopFilePreview` |
| `UI/Orbs.h` | `Orbs` (circles, dots, hover box `shownName`, tool strip, delete question) |
| `UI/LoopPanel.h` | `ModeTile`, `LoopWave`, `LoopPanel` (settings, `pending`, `remove` button with its question `confirming` / `setConfirming` / `cancelDelete` / `confirmDelete` since 1.13; `apply` closes the panel since 1.13), `WaveStrip` (selection, start box, markers, zoom, range handles, Delete) |
| `UI/LibraryPanel.h` | `LibraryPanel` (list, categories, search, Sort, Added mark by file path) |
| `UI/Editor.h` | `AddSample` (the empty-slot button), `LoopInfo`, `Root` (file drop from Explorer) |

## How it flows

Load (drop, Add a sample, library) -> `loadLoop` reads the file -> `setLoop` slices it, estimates
tempo and key, gives it a new `id` -> the stretch worker sees `wanted != matches` and builds
`processed` at the host tempo and the matched key -> `installProcessed` commits it if the loop's
`id` is unchanged -> a sounding voice plays on to its end on the buffer it holds; the next hit uses the new. Only a replaced or removed loop (another `id`) fades its voices out over 5 ms.
Playback uses `source` while `processed` is null.

## Rules

- A loop's `id` changes whenever its audio changes; the worker installs only for the `id` it stretched.
- Tempo ramps: while the tempo moves, a stretch within 1 % of the wanted length stays (`kRampSlack`), so hits stay on the beat and a slice is at most 1 % long or short (live, plus what the tempo moves while the worker stretches). A tempo that rests is stretched exactly: live after 180 ms, offline after 0.25 s of audio, on a render's first block, and at once on the first change after such a rest (a tempo map's step at a bar line).
- An offline render goes only by the blocks it is given; the worker thread stands aside (`setRendering`), so the same render gives the same audio.
- The worker and library threads must stop promptly: check `threadShouldExit` inside long work.
- Every buffer swap goes through `commit()`, which retires old buffers; `collectGarbage` frees them only when nothing else holds them (`use_count == 1`). The audio thread never frees audio.
- Transient and RMS use the RMS magnitude across channels at each sample. Opposite-polarity hits retain their energy. Key detection keeps its signed mono input. Existing saved markers stay in place until a reslice.
- `OnsetWindow` scales the hop, energy window, refinement block and pre-roll together at double and quad rates. At 44.1 and 48 kHz these stay at 256, 512, 32 and 48 samples. The minimum slice length is still 256 source frames.
- Slicing settings change only on *Apply Slicing* (markers and range handles excepted).

## Tests

- `CoreTest`: `testSlicing` (since 1.13.1 hits over a steady sound, since 1.13.2 notes with a 12 ms gap before the next hit: each slice within 3 ms of its hit), `testStereoSlicing` (alternating polarity and inverted stereo ranges at 44.1, 48 and 96 kHz), `testTempoAndKey`, `testStretch`.
- `testOnsetTiming` in `CoreTest` checks a sustained 55 Hz tone and 1 ms and 20 ms attacks at 44.1, 48, 88.2, 96, 176.4 and 192 kHz. The slow rise test uses sensitivity 0.75. The separate default-sensitivity issue in the backlog remains open.
- `McpTest.py` (optional tools build) covers file isolation, all modes, manual boundaries, raw export and rendering through the stdio SDK.
- `ProjectTest`: `testLoading`, `testKeyMatching`, `testMoveMarker`, `testMarkersAndUndo`, `testProcessed`.
- `ProcessorTest`: `testLibrary`, `testTempoRamp` (offline and live ramps), `testWorkerStopsQuickly`.
- `PlayerTest`: `testMidiAndPreview` (a new stretch leaves a sounding hit alone; a replaced or removed loop fades it).
- `UiTest`: library (`02_*`, `03_library`), circles (`07c_three_circles`, `07d_four_circles`, `08a_hover_slice`, `08b_delete_question`, `08b_key`), loop settings per mode (`09`–`11d`), slice start and strip zoom (`11a`, `11b`).

## Open

- A tempo ramp in an offline render stretches every loop again at each 1 % step: 8 bars from 120 to 130 BPM take 1.5 s with four 2 s loops, 5.6 s with four 8 s loops and 26 s with four 30 s loops (15 s of audio).
- A second offline render without a new `prepareToPlay` can differ from the first.
- Review 2.5 (left by the owner): the library scan runs in the processor's constructor on the calling thread; every instance scans and writes the same cache.
- Not checked: slicing and key detection on many real loops; file choosers and drops from Explorer; the library's notice for a file that fails to load.

## Past bugs

- Transient and RMS slices started up to 18 ms before the hit when a steady sound (a synth bed, a tail) was
  above 15 % of the hit's peak: `refineOnset` took the first sample over 15 % of the peak, which lay in that
  sound. Since 1.13.1 the threshold also clears 1.5 times the loudest sample before the rise. Seen on the
  owner's synth loop (22 of 23 slices). 1.13.1 still started three of them in the end of the note before
  (the search began 768 samples back, inside that note); since 1.13.2 the search starts at the quietest
  32-sample block before the rise and the threshold uses what sounds from there on. A soft note followed by a loud one with a slow attack is still one
  slice at Sensitivity 0.5 (the loud one rises over three frames); a higher Sensitivity splits them.
- Closing during a long stretch waited up to 20 s (review 2.4): fixed in 1.12.
- A tempo ramp chopped the sound: every block of a render (every 60 ms live) stretched the loops again, and each new version cut the sounding voices; the sound came back only with the next hit.
- *Added* in the library matched names, not paths; failed loads were silent (review 4.3): fixed in 1.5.
- Double-click on the strip added markers outside the area (review 4.2): fixed in 1.5.
