# Versions

One row per version: where its code is, what changed, what the owner accepted or rejected, and whether it
went to GitHub. Use it to answer "which version had X" or to roll back. Git holds the code; this file holds
what git does not: the owner's calls and the push/release state.

Every version has its archive in `E:\ChopShop-versions\vX.Y.Z\` (VST3, Standalone, zip, `SOURCE.txt` with the
commit). How a version is built and published: [release.md](release.md). Why things were built the way they
were: [decisions.md](decisions.md). What was checked: [status.md](status.md).

Names: ChopShop up to 1.6, Chopcorn 1.7 to 1.10, SampleSlicerX from 1.11. The repository is
`toshy197/SampleSlicerX` (it was `toshy197/Chopcorn` before that).

## Removed by the owner: do not bring back without asking

| What | Where it was | Why |
|---|---|---|
| v0.6.0 (`<>` move tab, pitched previews) | never kept | Rejected; the number is skipped on purpose. The `<>` idea came back in 1.2.0 with his answers |
| "In order" and Alt-click cut | 0.3.0 to 0.8.1 | Removed in 0.8.2: "không có ý nghĩa" |
| Themes Koke, Ruri, Plum ember, Leaf blur | 1.4.0 / 1.6.0 | Removed in 1.11.0 |
| Drag Audio menu "Play once / Repeat ×N" | 1.13.0, never released | Rolled back to "1 pass ... 8 passes": the × showed as "Ã" in FL Studio |

## Table

| Version | Commit | Branch | Date | What changed | On GitHub |
|---|---|---|---|---|---|
| 0.2.0 | 083c560 | main | 2026-11-30 | Hover feedback, editable key, Tight/Nudge, 9 guide patterns, scale panel, Grid/Slice shift, README, CI | tag + release |
| 0.3.0 | bb1cc55 | main | 11-30 | "In order" lays a loop's slices in their places | with main later |
| 0.4.0 | f5b1389 | main | 11-30 | Speed and cleanup only | with main later |
| 0.5.0 | be6df98 | main | 11-30 | In order keeps exact timing | with main later |
| 0.5.1 | b8f33d3 | main | 11-30 | Previews at the cell's pitch and gain | with main later |
| 0.5.2 | 1578c50 | main | 11-30 | In order keeps every slice; the wheel steps values | with main later |
| 0.5.3 | 51d84ba | main | 11-30 | Previews through the cell's buses; slice strip on the Keyboard tab | tag + release |
| 0.6.0 | - | - | 11-30 | Rejected, see above | never |
| 0.7.0 | 12bea0e | main | 12-01 | MIDI only, Delete key, typed slice starts | with main later |
| 0.8.0 | 38289df | main | 12-01 | Alt-click cut, zoomable slice strip, all 128 MIDI keys (FL names, C5 = middle C) | with main later |
| 0.8.1 | 8d4c2e0 | main | 12-01 | Lane zoom/scroll; default key map from C0 (old projects keep 36) | main |
| 0.8.2 | 27dd1f8, 49bcfcb | main | 12-01 | Double-click cuts a cell on the grid; In order and Alt-click removed | main |
| 1.0.0 | c63d6b1 | main | 12-01 | Main screen rebuilt from the Figma file; Inter font | tag + release |
| 1.1.0 | 149277b .. ca71ceb | main | 12-02 | SVG icons, popovers, Patterns panel (71 presets, triplet grids), Keyboard, Effects, Loop settings, Library from Figma | tag + release |
| 1.2.0 | b7aa4dc | main | 12-03 | `<>` tab slides a cell's audio (Alt all, Ctrl moves the slice); Drum; hover texts | main, no release |
| 1.3.0 | e784c46 | main | 12-03 | ÷2/×2 as speed, bar box, Space play/stop, Settings with interface size 50-300 % | main, no release |
| 1.3.1 | 860390a | main | 12-03 | Loop-settings Play stops on a second click | main, no release |
| 1.4.0 | 742cb47 | main | 12-04 | Colour themes (Original + 10 of the owner's palettes) | tag + release (notes cover 1.2-1.4) |
| 1.4.1 | 0987c79 | main | 12-04 | Crash in FL choosing a Conv reverb mode (null knob name); menus take the theme | tag + release |
| 1.5.0 | 8db5b68 | main | 12-04 | Small fixes from `review-2026-12.md` (owner left out 1.3, 1.4, 1.5, 2.4, 2.5); CI runs pluginval; `debug-test.ps1` | with 1.7.1 |
| 1.6.0 | 6557e12 | release-1.6.0 | 12-04 | Four halftone/blur themes, version line in Settings | with 1.7.1 |
| 1.7.0 | 1f3f26e | release-1.7.0 | 12-05 | Renamed Chopcorn (IDs kept), Pixelify Sans titles, Fuji morning default | with 1.7.1 |
| 1.7.1 | 46a2593 | release-1.7.1 | 12-05 | Pixelify only at 17 pt and up, Departure Mono elsewhere; label-fit test | main + tag + release |
| 1.7.2 | - | release-1.7.2 | 12-05 | A pattern name that did not fit the chooser (CI run 47409134127 caught it) | branch only |
| 1.8.0 | 381fe97 | release-1.8.0 | 12-05 | Effects part 1: parameters like the original, ring knobs, graphs, shaper editor | branch only |
| 1.9.0 | 8c482b1 | release-1.9.0 | 12-06 | Effects part 2: Filter and Dynamics (OTT, Auto, Clip, Limit), state version 4 | branch only |
| 1.10.0 | a5f99f7 | release-1.10.0 | 12-06 | Effects part 3: Glitch and Grains; three and four circles; state version 5 | branch only |
| 1.11.0 | fba976d, ad8a7b2 | release-1.11.0 | 12-06 | Renamed SampleSlicerX; name box on hover; delete asks; Tight moves the cells' fades; four themes removed | branch |
| 1.11.1 | ca8a48e, 3663509 | release-1.11.1 | 12-06 | Smaller tool strip, empty circle bottoms, wordmark in Departure Mono | main + tag + release (notes cover 1.7.2-1.11.1), CI 47669180998 passed |
| 1.11.2 | b0976e9 | release-1.11.2 | 12-07 | Convolve runs at 44.1/48 kHz inside; effect switch forgets buffers (review 1.4 parts 1 and 2) | with main 1.12 |
| 1.12.0 | a4e9341 | release-1.12.0 | 12-07 | Replaced audio fades out; stretch stops at once; tempo box in the Standalone (review 1.3, 2.4) | main + tag + release |
| 1.12.0 docs | 1514248, 33b6071, cc2c38b | main | 12-07 | User manual (Markdown + PDF), `docs/areas/` | main; PDF on the v1.12.0 release |
| 1.13.0 | 1f58685 | release-1.13.0 | 12-07 | Right-click typing, loop-panel trash asks, Apply Slicing closes, `<>` tab in the ruler row, square power key, short README, manual cut to 37 pages. The passes rename was rolled back | main + tag + release (zip + PDF), CI 47799501501 passed |
| 1.13.1 | 40fdcc2 | release-1.13.1 | 12-08 | Transient and RMS slices start at the hit, not in the quiet sound before it | pushed 12-09, released in v1.13.3 |
| 1.13.2 | 82b8378 | release-1.13.2 | 12-08 | The owner still saw slices starting early: three began in the end of the note before. The search now starts at the gap before the hit | pushed 12-09, released in v1.13.3 |
| 1.13.3 | 35ebdf3 | release-1.13.3 | 12-08 | A dragged cell moves by whole steps over its own place; Ctrl-drag copies; Ctrl+Z / Ctrl+Y undo and redo | main + tag + release (zip + PDF, notes cover 1.13.1-1.13.3) |
| 1.13.4 | 5e1a6d7 | release-1.13.4 | 12-20 | Nine bugs from the review of 2026-12-20: Glitch far too loud and off the beat, a crash on Ctrl+Z during a drag, ÷2 with odd bars, Shift Grid, presets on coarse grids, locked cells, right double-click | branch pushed |
| 1.13.5 | ce3f550 | release-1.13.5 | 12-21 | 35 bugs from the Antigravity review, no new features: clicks in Glitch, effects the same at every sample rate, cut cells in Drum mode, loading a project while it plays, a host without a tempo, broken audio files and states, full patterns, crashes on drags and on closing the editor, stuck keyboard notes. A second review found no new bug. Owner has not listened to it yet | branch pushed |
| 1.14.0 | 6bb9b35 | release-1.14.0 | 12-23 | Combines 1.13.4 and 1.13.5 fixes with stereo and high-rate slicing, two automatable bus returns and optional offline MCP tools from PR #1. | [v1.14.0](https://github.com/toshy197/SampleSlicerX/releases/tag/v1.14.0) |

Build folders 0.8.0 to 1.9.0 were deleted on 2026-12-06 to free drive E; the archives are all still there.

## Keeping this current

Add a row in the same commit as the version: commit, branch, one line of changes, and anything the owner
rejected or rolled back. Fill in the GitHub column when it is pushed, tagged or released, with the CI run.
