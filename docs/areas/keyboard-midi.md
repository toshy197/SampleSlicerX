# Keyboard and MIDI: key map, notes in, MIDI only, previews

## What the user sees

The Keyboard tab (lower panel): all 128 MIDI notes, C0..G10, named as FL Studio does (C5 is middle C),
four octaves at a time. The row of cells above the keys shows all 128 notes with the open window:
click it, use the arrows, or turn the wheel over the keys to move. The line at the top shows the
slice of the key under the mouse, or of the last key played. Click a key to play it; right-click
clears it; drop a slice (from a circle or a cell) on a key to map it. MIDI from the host plays the
same map. *MIDI only* in the top bar silences the step sequence and keeps MIDI. Clicking a dot,
a cell or a slice previews it.

## Code map

| File | Symbols |
|---|---|
| `Core/Types.h` | `Project::keyMap` (`std::array<SliceRef, kKeys>`, indexed by note number), `kKeys = 128`, `kRootNote = 0` (C0), `kLegacyFirstKey = 36` (pre-0.8 projects kept 48 keys from C3) |
| `Core/Patterns.cpp` | `assignDefaultKeys` (slices in order from `kRootNote`), `randomizeKeys`, `repairRefs` (clears keys whose slice is gone) |
| `Core/Player.cpp` | In `Player::process`: MIDI note on -> `EventKind::noteOn` with `keyMap[note]` and velocity; note off; All Notes Off / All Sound Off (`EventKind::allNotesOff`) release MIDI voices over 5 ms, each at its own place among the notes of the block. `Lane { sequencer, midi, preview }`; `preview`, `stopPreview`, `previewingLoop` |
| `PluginProcessor.h/.cpp` | `keyboard` (`juce::MidiKeyboardState`): the on-screen keys inject notes into the host's MIDI in `processBlock` (`processNextMidiBuffer`); `ids::midiOnly` -> `Macros::sequence = false` |
| `UI/KeyboardView.h` | `KeyboardView` (window of four octaves, `keyAt`, `paintFocus`, `paintCells`, `paintKey`, mouse, wheel, drop target `draggedSlice`) |
| `UI/TopBar.h` | The MIDI only switch (`midiOnly`) |

## How it flows

Mouse down on a key -> `keyboard.noteOn (1, key, 1)` -> next `processBlock` merges it into the MIDI buffer ->
`Player::process` reads `keyMap[note]` -> a voice on the MIDI lane. Host MIDI takes the same path.
A drop on a key -> `ctx.edit` sets `keyMap[key]`, one undo step.

## Rules

- A preview request (`Player::preview`, `stopPreview`) is one `Event` behind `previewLock`; the audio thread only tries the lock, and takes a request it missed in the next block. The last request wins.
- A key held with the mouse is let go when the Keyboard tab is hidden or the window closes (`KeyboardView::releasePressed`).
- Keys are note numbers 0..127 with no offset; old projects are moved on load (`kLegacyFirstKey`).
- A key whose slice no longer exists plays nothing (`refExists` check); `repairRefs` cleans the map.
- MIDI voices end on note off or All Notes Off with a short release, never at once.

## Tests

- `PlayerTest`: `testMidiOnly`, `testMidiAndPreview`.
- `ProjectTest`: `testState` and `testMigration` (key map saved and moved from old projects).
- `UiTest`: `12_keyboard`, `12a_keyboard_top`, the MIDI only checks.

## Open

- Review 1.8 (partly fixed): `MidiKeyboardState::processNextMidiBuffer` takes a blocking lock on the audio thread (JUCE's; kept and documented). 64 KB of MIDI reserved per chunk.
- Not checked: whether a DAW gives the plugin window the keyboard (Space, arrows) while it plays.

## Past bugs

- Fixed in 1.13.5 (B-11, F-5 of `docs/review-antigravity.md`): two previews in quick succession could play one's slice with
  the other's gain, pitch or bus; a key held while the window closed sounded on.
- Fixed in 1.13.5 (B-5 of `docs/review-antigravity.md`): All Notes Off was carried out before the notes of its block, so a
  note just before it sounded on, and held notes stopped up to a block early. Test: `testMidiAndPreview`.
- The keyboard held 48 keys from C3 before 0.8; projects from then are moved by `kLegacyFirstKey`.
