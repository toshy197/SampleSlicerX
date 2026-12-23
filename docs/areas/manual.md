# User manual

## What the user sees

`docs/manual/SampleSlicerX-Manual.md` on GitHub, and the same text as `SampleSlicerX-Manual-<version>.pdf`
(committed, and attached to releases). The README links both.

## Code map

All in `docs/manual/`:

| File | What it does |
|---|---|
| `SampleSlicerX-Manual.md` | The only source of the text |
| `shots.json` | Each picture: UI test snapshot, crop and callout numbers, in window points (1280 x 760) |
| `tools/annotate.cjs` | Draws the callouts onto the snapshots with Edge, into `img/` |
| `tools/build.cjs` | Markdown to one HTML page; fails on a broken `#link` or a missing picture |
| `manual.css` | A4 print style (Fuji morning colours) |
| `build-manual.ps1` | Pictures, HTML, then Edge prints the PDF |

## How it flows

1. Only after a UI change: with a build of that version, set `SSX_SHOT_THEME='Fuji morning'` and
   `SSX_SHOT_SCALE=2`, and run `ChopShopUiTest.exe .` inside `E:\chopshop-manual-shots`.
2. `.\docs\manual\build-manual.ps1` (`-SkipPictures` for a text-only change). It needs the `marked`
   package in `E:\chopshop-tools\manual-node` and Microsoft Edge.
3. Look at every page of the PDF. `python -I E:\chopshop-manual-work\sheets.py <pdf>` makes contact sheets
   (that script is outside the repository).

## Rules

- The manual describes what the version really does; check numbers against `Source/` (`FxInfo.cpp` for effects).
- The owner wants it short and plain: no quoted tooltips, no repeated explanations, no AI-sounding filler.
  The `humanizer` skill was used for the 1.13.0 rewrite.
- Left out on purpose (owner, 2026-12-07): upgrading from Chopcorn or ChopShop, how popovers close, the list
  of actions that do not ask first (also the "without asking" warnings), specifications and limits.
- Callout numbers in a picture and the numbered list under it must match.
- No SuperSlicer or Virtual Riot names, screenshots or sounds.
- A new version changes the version number on the cover, in the install file name, in `build-manual.ps1`,
  in `manual.css` (footer) and in the README link.

## Tests

`build.cjs` checks links and pictures. Nothing checks the text against the plugin.

## Open

See [../todo.md](../todo.md).

The manual is still the 1.13.3 one. For the next PDF, from 1.13.4: ÷2 with 3, 5 or 7 bars plays the pattern twice; presets
may refine a coarse grid; a synced note that is too long for Glitch or Delay is halved (*1 Bar* under 120 and 60 BPM).

## Past bugs

- MD list numbers and picture callouts drifted apart (cell anatomy, 1.12.0).
- A per-picture `badge` size in `shots.json` was ignored until `annotate.cjs` read `im.badge`.
- Running `build-manual.ps1` through `powershell -Command` from Git Bash hits the execution policy;
  run it from PowerShell.

## Unreleased manual changes

Section 18 documents Bus 1 Return and Bus 2 Return in the Markdown source. The published PDF still describes the released version.
