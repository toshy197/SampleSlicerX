# Areas: where a feature lives

One file per part of the plugin, so a fix starts from the right files without reading the whole
codebase or old conversations. Each file has the same parts:

- **What the user sees**: the feature in plain words.
- **Code map**: files and the symbols that matter (names, not line numbers: line numbers drift).
- **How it flows**: the path from a click or a host call to sound or to the screen.
- **Rules**: what must stay true; breaking one is a bug even if the tests pass.
- **Tests**: which test program and which test cover it.
- **Open**: known bugs, review items left open, and the owner's ideas for later.
- **Past bugs**: where earlier bugs in this area came from, as hints for where the next one hides.

| File | Covers |
|---|---|
| [sequencer.md](sequencer.md) | The step grid, cells, presets, Rnd / Clear, macros and scales, the guide drums, the player's sequencer |
| [loops.md](loops.md) | Loading a loop, the circles, loop settings and slicing, the wave strip, tempo and key, the stretch worker, the library |
| [keyboard-midi.md](keyboard-midi.md) | The Keyboard tab, the key map, MIDI in, MIDI only, previews |
| [effects.md](effects.md) | The Effects tab, the eight effects, the three chains, effect graphs, sleep |
| [ui-shell.md](ui-shell.md) | Window, themes, fonts, scale, top bar, settings, shared widgets (`Btn`, `Drag`, `Popover`), the UI test's snapshots |
| [host-state.md](host-state.md) | Processor, parameters, transport and tempo, save / load and migration, undo, threads, drag to DAW |
| [manual.md](manual.md) | The user manual: its files, how to rebuild it and the PDF, the owner's writing rules |

## Which file for a symptom

| Symptom | Start in |
|---|---|
| Wrong hit, wrong slice, wrong timing, a cell edit does the wrong thing | sequencer.md |
| Click or pop when something changes while playing | sequencer.md (voices), then loops.md (stretch) |
| Slices in the wrong place, wrong tempo or key, loop does not load | loops.md |
| A key or a MIDI note plays the wrong slice or nothing | keyboard-midi.md |
| An effect sounds wrong, crashes, uses too much CPU, a knob shows the wrong text | effects.md |
| Something drawn wrong, in the wrong colour, at the wrong scale, a popup misplaced | ui-shell.md, then the area's file |
| A project reopens differently, undo goes wrong, the DAW stalls or hangs, the drag file differs | host-state.md |
| The manual is wrong, a picture or the PDF needs rebuilding | manual.md |

## Keeping these current

When a version changes an area, update its file in the same commit: the code map if names moved,
the tests if new ones were added, *Open* when something is fixed or found. `docs/decisions.md`
keeps the why of each choice by version; these files keep the where.

Written on 2026-12-07 for v1.12.0 (commit a4e9341).
