# Effects: the Effects tab, eight effects, three chains

## What the user sees

The Effects tab (lower panel): three chains (bus 1, bus 2, master), four slots each, shown as cards.
An empty card offers *+ Add effect* (a picker of the eight effects). A card's header: power, the
effect's name (its menu), the grip (drag onto another card to reorder), ‹ mode ›, the effect's
button, ×. Under it: rings, sliders and a graph. Cells send to bus 1 / bus 2 from the sequencer.

The eight effects and their modes (`FxInfo.cpp`): Delay (Digital, Tape, Ping Pong, Ambient),
Reverb (Hall, Plate, Shimmer on an 8-line FDN; Convolve from synthesised impulses), Dynamics
(Compressor with three styles, or OTT by its button; Auto and Clip toggles), Distortion (Soft Clip,
Hard Clip, Fuzz, Fold, Crunch, Bit Crush), Filter (the mode is the LFO shape: Sine, Triangle, Saw,
Square), Glitch (one mode; Sync button), Grains (one mode; Sync button; Time box in the header),
Shaper (presets such as Pump, Gate, Ramp Up, Ramp Down, and a drawn curve).

## Code map

| File | Symbols |
|---|---|
| `Core/Types.h` | `FxType`, `FxSlot` (type, mode, on, `p[12]` all 0..1, shaper `points`), `FxChain` (4 slots, level), `kFxSlots = 4`, `kChains = 3`, `kFxParams = 12` |
| `Core/Fx.h` | Named knob indices per effect (`delayp`, `reverbp`, `distp`, `crushp`, `shaperp`, `dynp`, `ottp`, `filterp`, `glitchp`, `grainp`); shared maths for DSP and graphs (`distortionCurve`, `filterResponseDb`, `compressorReductionDb`, `shapeAt`, `glitchPeriod`, `glitchAction`, `grainInterval`, `grainAt`, `fxSeed`); `FxDisplay` (atomics the editor reads); `FxProcessor`, `ImpulseResponses`, `FxRack` |
| `Core/Fx.cpp` | Building blocks `Ring` (lazy clear: reads older than `filled` are 0), `Lowpass8`, `Shifter`, `Svf`, `Detector`, `Fdn`. `FxProcessor::State` with one function per effect: `delay`, `reverbProcess` (Convolve runs at 44.1/48 kHz inside: `convFactor`, `convDown`, `convUp`), `dynamics`, `distortion`, `filter`, `glitch` (Glitch and Grains), `shaper`. `FxProcessor::prepare / rest / reset / process`; `FxRack::process` (chain sleep after 4 s of silence in and out) |
| `Core/FxInfo.cpp` | Knob metadata per type and mode (`fxInfo`, `fxModeCount`, `fxParam` for what the slot shows now, `fxValueText`, `defaultSlot`, `shaperPreset`, impulse names); since 1.13 `readNumber` and `fxValueFromText` (typed text to a knob value, the inverse of `fxValueText`) |
| `Core/Engine.cpp` | Player -> dry + bus 1 + bus 2 -> master -> duck -> + guide -> output gain, in chunks of 512 (`kChunk`), with 5 ms smoothing of host trims on the two returns; `renderMix` for the drag |
| `Core/Project.cpp` | `migrateSlot`, `migrateDynamics` (state version 5; older slots moved on load) |
| `UI/EffectsView.h` | `CardLayout` / `cardLayout` (which knobs are rings, sliders, the header button, the header box), `FxSlotView` (a card: `power`, `title`, mode arrows, `toggles`, `picks`, `bend`), graphs `CurveEditor`, `RangeGraph`, `FilterGraph`, `DynamicsGraph`, `GlitchGraph`, `GrainGraph`, `DistortionGraph`, `ImpulseList`; `EffectsView` (the tab, drop target for reordering) |

## How it flows

Knob drag -> `ctx.edit` changes `FxSlot::p[i]` -> the audio thread's project copy -> `FxRack::process` per chain -> `FxProcessor::process` picks the effect by type and clamps the mode.
The processor writes `FxDisplay` once per block; graphs read it on the editor's 30 Hz timer and repaint only when what they show moved and the card is visible.

## Rules

- No allocation and no locks on the audio thread: rings and IR histories are allocated in `prepare`. Switching an effect must not zero large buffers on the audio thread (use the lazy clear).
- A mode is clamped to the type's mode count on load and in `process`.
- Graphs and DSP share the same maths functions; change both or neither.
- Glitch's and Grains' place in time is computed from the song position for every sample, never counted: the DAW may loop or change the tempo at any moment.
- A Glitch event fades its own sound in and out to 0 (`gain`); `blend` carries the input across its edges. Anything that jumps in the buffer inside an event needs a fade there too.
- Times, filter poles and hold lengths scale with the sample rate. Bit Crush and the distortions' DC filter are set at 44.1 kHz.
- `Ring::read` never touches a sample not written since the last clear: it may hold an old NaN.
- A synced time that does not fit the buffer is halved (`fitNote`), never clamped, so it stays on the beat.
- Glitch and Grains decisions hash the song position and `fxSeed (chain, slot)`, so two slots differ and a drag renders what played.
- Knob values are 0..1 in the project; `FxInfo` maps them to units. Old projects are moved by `migrateSlot`; the state version goes up when the meaning of a stored value changes.
- `FxInfo` knob names may be null for unused knobs: never compare them without a check.
- A new unit in `FxUnit` needs a case in `fxValueFromText` (typing, 1.13) as well as in `valueText`.

## Tests

- `FxTest` (largest): `testEveryMode`, `testEngine` (including return trim, bounce and smoothing across blocks), `testIdleCost`, `testModeOutOfRange`, `testExtremeHostTempo`, `testRenderFromLap`, Glitch and Grains schedule tests, `testGlitchLevel` and `testSyncedNotes` (1.13.4), `testNoClicksAnyRate` (Glitch edges and recovery from NaN, Bit Crush, DC filter and OTT at 44.1 and 192 kHz), `testDelayRounding`, `testSlotsIndependent`, one test per effect (`testDelay` ... `testDynamics`), `testRestClearsDisplay`, `testConvolveRates` (44.1/48 kHz output pinned), `testSwitchIsCheap`, `testFreeKnobLabels`, `testTypedValues` (every numeric knob reads its own text back).
- `ProjectTest`: `testTwelveKnobs`, `testGlitchMigration`, `testGrainsMigration`, `testMigration`.
- `ProcessorTest`: `testEffectsThroughProcessor`.
- `UiTest`: `13a_effects_picker`, `13_effects_master`, `14_effects_bus1`, the per-theme card sheets `13b_effect_cards_*`.

## Open

- A Glitch Drop starts at full level (it dives from there), so one right after another event steps up from silence: a click
  like those of A-2. Seen on 2026-12-20, not fixed: a fade-in would change the sound of every Drop; the owner decides.
- Review 1.4 part 3: three long Convolve slots at 192 kHz with 512-sample blocks peaked at 117 % of a block once (bench). Non-uniform partitions would fix it; not done. Part 4 (allocate rings only for effects that use them) declined by the owner.
- Not checked by ear or on screen: most of the 1.8 / 1.9 effects, the cards at 50–300 % in FL Studio (list in `docs/status.md`).

## Past bugs

- Fixed in 1.13.5 (IDs of `docs/review-antigravity.md`): Glitch clicked at the end of every event (A-2) and in the middle of
  an octave-up one (A-3); after a block of NaN it could silence the next good block too (A-1); Bit Crush's Rate and the
  distortions' low end changed with the sample rate (A-4: at 44.1 kHz nothing changes, at 48 kHz Bit Crush holds up to 9 % longer);
  OTT's gain fell 24 dB in one sample at -70 dBFS (A-5: it now lets go from -60 to -70).
- Fixed in 1.13.5, found while fixing A-1: the Delay read one sample past its buffer at some tempos (140 BPM, dotted 1/8,
  44.1 kHz), once each time round the buffer.
- Fixed in 1.13.5 (F-1 of `docs/review-antigravity.md`): dragging or double-clicking a Shaper point crashed, or changed
  another effect, when the DAW loaded a state in the meantime. F-3 of the same review was not a bug (see ui-shell.md, Rules).
- Fixed in 1.13.4 (review of 2026-12-20): Glitch played up to 562 times too loud when the DAW looped or slowed down inside
  an event (it counted on past the event's end); it drifted off the beat (events of whole samples); Glitch's and
  Delay's long synced notes were cut off the beat.
- 1.4.0 crashed in FL Studio on the Convolve reverb and on comparing a null knob name; the six tests and pluginval did not catch it.
- A loaded mode beyond the type's count indexed past the end (review 1.1): fixed in 1.5.
- Glitch and Grains in two slots made the same choices (review 3.3): fixed with `fxSeed`.
- Convolve cost 165 % of a core at 192 kHz and switching an effect wiped buffers for 5.8 ms (review 1.4 parts 1–2): fixed in 1.11.2.
