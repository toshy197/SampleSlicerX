# To do

The owner's wishes and notes that are not done yet. When one is done, move it to "Done" with the
version, and update the area file it touches.

## Open

| # | What | Where to start | Asked |
|---|---|---|---|
| 1 | Revisit "Tone". His words: "chỉnh lại tone tại vì nó có vẻ nhiều hơn chỉ là highpass" (adjust Tone, it seems to be more than just a high-pass). Which Tone is not confirmed: the Distortion knob and graph tab (a low-pass today) or the Delay's Tone graph (Low Cut and High Cut). Ask first, with a reference image. | [areas/effects.md](areas/effects.md) | 2026-12-07 |
| 2 | Next manual revision: remove the themes, above all the grid of all eleven (page 33 of the 1.13.0 PDF, `img/themes.png`, and its entry in `shots.json`). Keep the About line. | [areas/manual.md](areas/manual.md) | 2026-12-07 |
| 5 | Improve the transient detector (he wrote "slide", read as "slice"). 2026-12-08, his screenshots and loop (`PALORIS_Synth_DropSynths_Bmaj_110BPM`, Transient, Sensitivity 0.5, Min Gap Off): cells started with quiet sound before the hit. Cause: `refineOnset` put the start in the steady sound before the hit (fixed in 1.13.1) or in the end of the note before (fixed in 1.13.2). The min-gap merge guessed first was not the cause on his loop. Left: a soft note then a loud note with a slow attack 140 ms later is one slice at Sensitivity 0.5 (needs a higher Sensitivity); widening the onset look-back would catch it but doubles the slices at the same setting. | [areas/loops.md](areas/loops.md) | 2026-12-08 |

## Done

| What | Version |
|---|---|
| Drag a cell by whole steps over its own place; Ctrl-drag copies it | 1.13.3 |
| Ctrl+Z undo, Ctrl+Y and Ctrl+Shift+Z redo | 1.13.3 |
| Slices start at the hit, not in a quiet sound or the note before it | 1.13.1, 1.13.2 |
| Removing a loop in Loop settings asks first | 1.13.0 |
| Right-click a value box to type a number | 1.13.0 |
| Apply Slicing closes Loop settings | 1.13.0 |
| The cell's `< >` tab moved up into the ruler row | 1.13.0 |
| Effect power key reads on (filled) or off (hollow) | 1.13.0 |
| Shorter manual: four sections removed, plainer wording (54 pages to 37) | 1.13.0 |

## Decided against

| What | Why |
|---|---|
| Renaming the Drag Audio "passes" menu to "Play once / Repeat ×N" | Built for 1.13.0, then rolled back by the owner (the × showed as "Ã" in FL Studio). "passes" stays; the manual explains it as repeats of the pattern. |
