# Decisions

## 1.14.0 (2026-12-23)

Keep both the optional offline frame limit from PR #1 and the audio validation from 1.13.5. CoreTest covers the exact limit, oversized input and non-finite samples. Offline MCP remains opt-in.

Choices that the specification and the design file do not settle. They may differ from what you expect.

## Sound and behaviour

- **Randomness is repeatable.** Chance, Nudge and Rnd Pitch come from a hash of the pass, the step and a salt. Glitch, Grains and the delay's hiss hash their place on the song timeline, salted by the slot's place in the rack (1.5). Each pass of the loop differs from the last, but the same state always renders the same audio, and dragging twice gives the same file.
- **Drag Audio starts where the song is** (owner's choice, 1.5): at the start of the pass the DAW's play head is on, playing or stopped, or where *Play* is. The random choices then match what played there. What a bounce cannot match: effect tails carried in from before that pass (delay echoes, reverb, the grains' history and feedback), because the bounce starts its effects fresh. The bounce holds the tempo to 20–400 BPM.
- **Content we wrote ourselves:** the guide grooves, the preset rhythms and slice patterns, effect ranges and defaults, and duck depth and release.
- **Inferred from tooltips:** Nudge's "neighbouring slice" below 75 %, how far Tight cuts or fades, the meaning of *Shift by slice*, and custom scales made by clicking notes.
- **Key** is stored as the minor tonic, so C Maj and A Min count as the same key when matching. The Min/Maj choice only changes the name shown.
- **Tempo detection** assumes the loop is 1, 2, 4, 8 or 16 bars of 4/4, and picks the tempo closest to 130 BPM within 70–180.
- **Transient slicing** uses an energy-rise detector. It can miss onsets that do not raise the overall level, such as a legato vocal or a hat over a held bass.
- **Pitch per step** (cell pitch and Rnd Pitch) is resampling, so a higher pitch also makes the slice shorter. Loop pitch, key matching and tempo use the time-stretcher instead.
- **Cutting a cell:**
  - The second part remembers where in the slice it starts, in beats of the loop's own tempo. Host tempo changes, ÷2 and ×2 keep the two parts joined. A loop that is not time-stretched is measured at the host tempo of the moment of the cut.
  - At the cut, the first part runs on by the de-click time and fades out while the second part fades in, so there is no dip.
  - Swing that starts the second part late also moves it on in the audio, so no bit of sound repeats.
  - Fades keep their place. Gate, pitch, gain, repeats and bus sends are copied to both parts.
  - A part that gets another slice (Shuffle, *Slices*, a slice dropped on it) plays that slice from its start.
- **In order** (versions 0.3 to 0.8.1) is gone. Projects laid out with it still play as saved.
- **Grid size:** a bar must be a whole number of grid steps. Odd time signatures make the grid finer instead of drifting against the host.
- **Idle effects sleep.** An effect chain whose input and output have been silent (below −120 dB) for 4 s stops processing until sound arrives. A delay's flutter then resumes from where it stopped instead of having moved on.
- **The editor redraws only what changed:** the playhead strip, the sounding slice's dot, and knobs the host moved. Nothing is redrawn while nothing happens.

## Interface (1.0 and later)

- The layout follows the design file (`docs/ui-layout.md`). Where the design shows something the app can't truthfully show, the app wins:
  - Waveforms show the audio each cell really plays; a short slice fills only the start of a long cell.
  - Cell colours follow the slice number (early slices cyan, late ones pink).
  - The view bar's thumb shows the part of the lane in view.
  - The lines between used slices on the circle join them in cell order.
- The selected cell's bar follows the selected cell instead of staying at the design's fixed place (owner's choice, 2026-12-02).
- The cell bar keeps a lock button, so it is wider than in the design.
- Fade handles sit where each fade ends, with a small circle on the fade line for its curve. The design draws the squares in the cell's corners and no circles; a handle in the corner would not show how long the fade is.
- The part of a cell after its gate point stays a little darker, also on the selected cell (the design fills the selected cell evenly), so the gate can be seen.
- The circle's tool bar shows on hover only. The grid settings button is lit while the settings show.
- Icons are the design file's SVG exports. Strokes keep their pixel width when an icon is drawn smaller or larger, as the design's icons do at their different sizes.
- The library has no tags (owner's choice, 2026-12-02).
- The Keyboard and Effects tabs use the design's lower panel from y 520, so the circles and the Performance knobs stay in view on every tab.
- The shaper has five knobs (Rate, Depth, Smooth, Phase, Mix); they sit in one row above its curve, where the design draws four.
- An effect's type menu ends with *Remove effect*, which empties the slot; the design shows no way to remove one.
- Loop settings show that loop's circle alone, as the design does; the other circles come back when the panel closes.
- The small tab over the slice strip (the design's ⌃) closes loop settings.
- In the slice strip a dragged marker moves when it is let go, as one undo step.
- *Auto* in loop settings is lit while the loop's key is the detected one; otherwise the detected key is shown beside it.
- The library marks a loop as *Added* when that very file is loaded (by name until 1.5); Added can't be added again.

## Patterns (1.1)

- **Preset library:** 31 rhythms and 40 slice patterns, written for ChopShop. Saved projects keep the preset by index, so the 26 from 1.0 keep indices 0–25 (Quarters is now called Four on the Floor, Eighths Straight Eighths) and the new ones follow.
- Rhythms are grouped by feel (Straight, Dotted, Triplet) in the design's order. Slice patterns are in 8 groups of 5, numbered by complexity (hits + 2 × different slices + hits off the eighth notes); the panel can sort them by hits or slices instead.
- **Triplet rhythms move the grid** to 1/8T or 1/16T; picking a straight rhythm or a slice pattern moves it back to 1/16. *Randomize* on the top bar stays with the kind of grid the pattern has.
- **The panel's Randomize** makes a new rhythm in the feel in view with about as many hits a bar as the *Slices* slider says (1–15), every hit its own slice; on the Slice Patterns tab it picks another pattern of the group in view. The design does not say what the slider does; this is our reading.
- **Free** gives every unlocked cell a slice of its own and keeps the rhythm.
- Clicking a pattern applies it and leaves the panel open, so several can be tried in a row.
- Swing delays every second grid step on triplet grids too.

## Cells and loop settings (1.2)

The owner sent hover texts from the original (2026-12-03). Behaviour follows them where they say enough; the rest is our reading.

- **The <> tab** sits at the top of the selected cell, as in the original:
  - **Drag:** slides the audio under the cell. The cell stays; it plays the same length of audio from earlier or later in the loop, across slice boundaries (owner's choice: free within the whole loop, not only within the slice). Dragging right brings earlier audio in, as if the waveform were pulled. The amount is stored per cell in beats of the loop's own tempo (`Cell::slide`), so it survives tempo changes and time-stretching.
  - **Alt-drag:** every unlocked cell slides by the same amount, each kept inside its loop.
  - **Ctrl-drag:** moves the slice to another cell. Onto a cell the two swap (owner's choice); into a gap the cell moves there, shortened to fit. Locked cells don't move. Dragging a cell's body does the same.
  - **Double-click:** back in place (Alt: every cell).
  - Swaps carry the slide with the sound. A cell that gets another slice (Shuffle, *Slices*, a dropped slice) plays it unmoved. Nudge's replacement slices are not moved.
- **Drum** (slice settings) is on per loop and applies at once, without Apply Slicing. Its hover text in the original: "each slice plays its hit right up to the next one, keeping its whole tail (with any mode)". Our reading: a sequence hit from that loop is not stopped at the end of its cell but rings to the end of its slice; the next hit still cuts it. A gate below 100 % (cell or macro) and repeats still stop it as before. The cell's waveform shows only what fits in the cell.
- **The loop's waveform** in the loop settings header shows its slices as gaps; clicking it folds the slice settings away or opens them, as in the original (1.3; 1.2 hid the gaps instead).
- **Hover texts** were rewritten for most controls in our own words, following what the original's say. The sequence's ÷2 and ×2 say why they can't be used.

## Speed, Space and settings (1.3)

- **÷2 / ×2 change the speed**, as in the original (owner's choice, 2026-12-03):
  - ×2 (half speed) doubles every cell and the number of bars. Refused past 8 bars.
  - ÷2 (double speed) halves every cell. If a cell has an odd length the grid gets twice as fine instead (1/16 to 1/32, 1/8T to 1/16T). Refused when that would need a step shorter than 1/32 (or 1/16T). With two or more bars the bar count halves; a one-bar pattern plays twice in its bar.
  - Cut parts keep playing on from the right place (their start in the slice scales with the speed). Slides, pitch and the rest stay.
- **The bar count** is now its own box (1–8, drag or wheel) where the design writes it: more bars repeat the pattern, fewer cut it off. Before 1.3, ÷2 and ×2 did this.
- **Space** starts and stops the sequence from the plugin window while the DAW is stopped (the same as the Play button). While the DAW plays, the plugin leaves Space alone. On Windows, JUCE posts keys the plugin did not use to the host's window, so the DAW's own Space should still work. When Space is handled, its key-down and key-up are claimed too, so the host does not also get them. The editor takes the keyboard focus when clicked; text boxes keep Space for typing. When the DAW starts playing, the internal Play switches off, so stopping the DAW does not set the plugin's sequence running. Since 1.5 the processor keeps this rule, with the window open or closed: the *Play* parameter stays as it is, but the internal transport waits until Play is pressed again. A state saved with Play on does not start the sequence when it is loaded.
- **Settings** opens from the button beside Drag Audio (the design's refresh icon stays). It holds the interface size: 50, 75, 100, 125, 150, 175, 200, 250 or 300 %. The size is kept for every project in `%APPDATA%\ChopShop\ChopShop.settings` (since 1.7 `%APPDATA%\Chopcorn\Chopcorn.settings`). The window corner still resizes freely between 50 and 300 %.

## Themes (1.4)

- **Eleven colour themes** in Settings, under the interface size: *Default* (the design file's colours, unchanged) and ten from the palettes the owner sent on 2026-12-03, in that order: Akane, Koke, Ruri, Kyoto dusk, Moss light, Aurora field, Low tide, Fuji morning, Plum ember, Shrine gate. The choice applies at once to every open ChopShop window and is kept with the size in `ChopShop.settings` (key `theme`, by name).
- **How a palette becomes a theme** (`makeTheme` in `Theme.h`): each theme names a background, a border colour, the text, the accent, a warning colour and three slice colours. Every other colour (panels, lanes, labels, keys, the circles' fill...) is mixed from those in the same proportions as in the default theme. The palette's own stops are drawn as the strip beside each name in Settings.
- **Light themes**: *Moss light* and *Fuji morning* are light (dark text on the light end of the palette); their names and mostly light palettes suggest it. The other eight are dark. On a light theme the sounding slice and the playhead's glow use the accent, because the first slice colour is too pale there. Gated audio and the page behind the library are washed with the background colour instead of darkened.
- **Colours picked, not in the palettes** (palettes have no near-white text, no contrasting warning colour, and their darkest stops are often too dark for slices on a dark lane):

| Theme | Background | Borders | Text | Accent | Warning (locked cells) | Slices |
|---|---|---|---|---|---|---|
| Akane | `#111327` | `#4c3954` picked | `#e7e3e4` picked | `#f44f62` | `#f6a04d` picked | `#e3aeb5` picked, `#f44f62`, `#9c5b9e` picked |
| Koke | `#141e19` picked | `#42563c` picked | `#e4e8c8` picked | `#aab771` | `#e39a5b` picked | `#dde2b7`, `#aab771`, `#7a8d58` picked |
| Ruri | `#101528` picked | `#283a70` picked | `#e4e8e4` | `#87aede` | `#f2a65a` picked | `#e4e8e4`, `#87aede`, `#5073c8` picked |
| Kyoto dusk | `#0a1633` | `#1e3d6e` | `#f3e9df` picked | `#e66c27` | `#f2617a` picked | `#8294a8`, `#ebae7e`, `#e66c27` |
| Moss light | `#dfe3d3` | `#a6b79c` | `#223225` | `#5d765d` | `#b5543c` picked | `#8fa587` picked, `#5d765d`, `#223225` |
| Aurora field | `#050807` | `#204128` picked | `#e3eee6` picked | `#9bc79f` | `#e58fb0` picked | `#8aaedb`, `#9bc79f`, `#5c9a5c` picked |
| Low tide | `#0a1a24` | `#25505c` picked | `#e4ece3` picked | `#86b1ac` | `#e8a26a` picked | `#c8d5c7`, `#86b1ac`, `#4f8d95` picked |
| Fuji morning | `#f4eae2` | `#c0b7be` | `#2b3855` picked | `#5e6e95` picked | `#c8654c` picked | `#d9a08a` picked, `#9a92b0` picked, `#3e5079` |
| Plum ember | `#1b090e` picked | `#501b1e` picked | `#e6e2ea` picked | `#8cbbc4` | `#e8c26a` picked | `#a95140` picked, `#bb866c`, `#8cbbc4` |
| Shrine gate | `#10121e` | `#491f2b` picked | `#e9deda` picked | `#c57b71` | `#e8b04a` picked | `#924445` picked, `#c57b71`, `#e2d3ce` |

  "Picked" colours are mixes of the palette's own stops (or of a stop with white or black), except the warnings, which are chosen to stand apart from the accent.
- **Readability**: the UI test checks every theme for contrast (WCAG ratio): text on the background at least 7, button text on panels 4.5, labels on the lower panel 3.5, the accent on panels 3, the warning on the lane 3, each slice colour on the lane 1.8. It prints the ratios.

## Code review fixes (1.5)

From the review in `review-2026-12.md`; the owner chose the small, clear fixes (2026-12-04).

- **Effect modes this build does not have** (a newer version's state) load and play as the type's last mode.
- **Host tempo:** chunk positions follow the host's own tempo at any value, so tempos outside 20–400 BPM no longer double or drop hits in big host blocks. The effects still hold their rates to 20–400 BPM.
- **The guide follows the time signature** (owner's choice): the grooves are one 4/4 bar of sixteenths, and each bar of the pattern starts one again. In 3/4 the groove's last beat is cut; in 5/4 the bar goes on with the groove's start. The metronome accents each bar and clicks each beat of the signature's unit (eighths in 7/8 and 6/8).
- **Glitch and Grains slots are independent** (owner's choice): each slot salts its random choices with its place in the rack (chain × 4 + slot). The first slot of bus 1 keeps 1.4's Glitch choices; Glitch elsewhere decides differently. Grains changed in every slot: there is one grain in each step of a spawn grid on the song timeline, placed in its step by *Spawn Rnd* (up to 80 % of the gap). Before, the gaps themselves varied by up to ±80 % and counted from when the effect started.
- **Free knob labels:** Glitch *Free* shows its rate as 1–16 Hz (events a second, slow on the left), Grains *Free* its spawn as 60–2 Hz. *Sync* still shows note values. Glitch *Free* and *Sync* turn opposite ways (Sync's 1/32 on the left is fast); the knob mapping was kept so saved projects sound the same.
- **Drag Audio writes 32-bit float WAV** (owner's choice), so a mix above 0 dBFS is not clipped.
- **Temporary WAVs are kept** (owner's choice): each drag writes a new `ChopShop_*.wav` in `%TEMP%`, and nothing deletes them. Deleting them is unsafe, because some DAWs use the dragged file where it is instead of copying it.
- **Loops above 0 dBFS in the state:** such a loop is scaled down by a power of two before the 24-bit FLAC encoding (exact, so saving again does not drift), and the loop stores a `gain` property to undo it. Versions before 1.5 ignore `gain` and play such a loop quieter by that factor.
- **A save re-uses the encoded audio** of each loop until the loop's audio changes. That costs memory: each loop's FLAC, roughly half the size of its 24-bit audio, stays in memory.
- **Each loop remembers its file** (`file` in the loop's state), so undo brings the path back with the loop. The paths are still written beside the project (`file0`–`file3`) for older versions, and read from there for states saved before 1.5. The library marks a row *Added* only for that very file, not another file of the same name.
- **Undo:** one press of *Samples* is one undo step. Audio that only undo steps still hold (replaced or removed loops) is kept up to 512 MB; past it the oldest steps go, but the last step always stays.
- **A loop that fails to load** (unreadable, too short, longer than 120 s) shows why in the library's footer for 4 s.
- **Double-click in the slice strip** adds or removes a marker only on the waveform itself, not on the title row, the view bar or a range handle.
- **On the audio thread:** JUCE's on-screen keyboard state takes a short lock in `processBlock` (standard JUCE practice, kept). MIDI for each 512-sample chunk has 64 KB reserved in `prepare`.

## Themes and Add a sample (1.6)

- **Four more themes**, after Shrine gate, from images the owner sent on 2026-12-04: *Riso halftone*, *Halftone cyan* and *Night halftone* (three halftone palettes, with their colour codes) and *Leaf blur* (a photo of blurred leaves, no codes: its colours were sampled from the picture; the name is mine, the photo's studio name is not used). Riso and Cyan are light; Night and Leaf blur are dark.
- **The halftone field** (the owner chose it over colours only, and over moving dots that would cost CPU in a DAW): on the three halftone themes the stage shows dots on a 7 px square grid in place of the stars. Five soft blobs, placed by a hash of the theme's name (the same picture every time), set each dot's size and colour; below a set strength there is no dot, which leaves open space between the blobs; the dots fade out over 48 px at the top of the window and at the lower panel. The field is drawn once into a picture at the window's real pixel scale and redrawn only when the theme, the interface size or the lower panel's top (loop settings open) changes, so a repaint while playing only copies it. Nothing is drawn over the lower panel, the footer or popovers.
- **Dot strength** is limited by readability: the UI test checks the stage's text (at least 4.5) and labels (at least 3) against the background mixed with each dot colour at full strength. That is why the dots are faint (opacity 0.35, 0.25 and 0.22), why Halftone cyan uses a lighter blue `#3f7fd0` (picked) instead of the palette's navy, and why Night halftone leaves out the palette's near-white `#d9fbff` for dots.
- **Colours picked, not in the images** (as for 1.4):

| Theme | Background | Borders | Text | Accent | Warning | Slices | Dots, opacity |
|---|---|---|---|---|---|---|---|
| Riso halftone | `#f6f1e7` | `#c9bfae` picked | `#1c1b19` picked | `#3a5bff` | `#d93a63` picked | `#c99000` picked, `#ff4f7b`, `#3a5bff` | `#3a5bff` `#ff4f7b` `#ffb800`, 0.35 |
| Halftone cyan | `#ffffff` | `#b9cbe0` picked | `#0b3d91` | `#0088b8` picked | `#e0388f` picked | `#00a3d9`, `#ff5cae`, `#0b3d91` | `#00a3d9` `#3f7fd0` picked `#ff5cae`, 0.25 |
| Night halftone | `#08090c` | `#1f2a3d` picked | `#d9fbff` | `#47c6ff` | `#ffb800` picked | `#d9fbff`, `#47c6ff`, `#1f3fff` | `#47c6ff` `#1f3fff`, 0.22 |
| Leaf blur | `#0c160d` picked | `#2d562f` | `#ecf3ea` picked | `#b1bc50` | `#e8936a` picked | `#bdd6e6`, `#b1bc50`, `#76984c` | none (stars) |

  The palettes' pale yellow and cyan were darkened for slices and the accent where the contrast checks of 1.4 failed (`#ffb800` on the Riso lane: 1.5, where 1.8 is needed; `#c99000` gives 2.4).
- **Add a sample**: the label ran past the 72 px circle (seen on Fuji morning). The circle now holds only a larger "+" (16 px) and the label sits 6 px under it; the circle keeps its place, and the label is clickable too.
- **Settings** ends with the version (`ChopShop 1.6.0`), from CMake's project version (`CHOPSHOP_VERSION`).

## Chopcorn, pixel titles, Fuji morning (1.7)

- **The name is Chopcorn** (the owner's pick on 2026-12-05, after Kirie): plugin and vendor name, the VST3 file (`Chopcorn.vst3`), the Standalone (`Chopcorn.exe`), the window title, Settings' version line and the footer. "Chop Shop" is also a commercial EQ plugin and another company's product. A web search found no plugin called Chopcorn; no trademark check was done.
- **What did not change, on purpose:** the manufacturer and plugin codes (`Chop`, `Chsh`), which make the VST3's ID, so a host should open old projects with Chopcorn (not checked in a host); the saved state's type `CHOPSHOP`, so old projects load; the code's names (`ChopShopProcessor`, the CMake targets, the `ChopShop_artefacts` folder) and the local folder's name. The GitHub repository was renamed `toshy197/Chopcorn` on 2026-12-05 (the old address redirects).
- **Settings folder:** `%APPDATA%\Chopcorn`. On the first start the processor copies `%APPDATA%\ChopShop` there (Sound Lib folder, library cache) and renames the window's `ChopShop.settings` to `Chopcorn.settings` (size, theme). It copies rather than moves, so ChopShop 1.6, if still installed, keeps its own; it runs only while the new folder does not exist.
- **Fonts:** the owner chose "pixel titles" from three test builds (Inter only, pixel titles, pixel everywhere). Text of 13 pt and more is in Pixelify Sans (SIL Open Font License, `Resources/fonts/OFL-PixelifySans.txt`), smaller text in Inter, where a pixel face stops being readable. Monocraft was left out: it is wide and close to a game's lettering.
- **The wordmark** is drawn in code in square pixels (5 x 7 a letter, 3 px a square, 2 squares between letters), not set in Pixelify: Pixelify's capital C has only a notch for an opening, and in spaced capitals the footer read "OHOPOORN" (the owner saw it). This C is open on its whole right side. The squares snap to device pixels at every interface size. The footer's logo is now "CC" in the same squares.
- **Fuji morning is the default theme**: on a first start, and for a saved theme name that no longer exists. The design file's theme, called "Default" until 1.6, is now **Original**, still first in the list. A saved "Default" (the old name) opens Fuji morning, since on the owner's machine it most likely meant "the default"; Original is one click away.
- **Sequence cells** draw their waveform mirrored round the middle of the space below the tags and the <> tab, and whole: it used to sit low (y 40 to 96 in an 86 px lane), so its lower half was cut off at the lane's edge. The keyboard strip, which the owner pointed to, already drew it that way.

## Fonts again (1.7.1)

- **The owner saw Pixelify's "e" blur at small sizes** and asked for other faces. Four were built and compared in snapshots (Pixelify from 13 pt, Pixelify from 17 pt, Pixel Operator, Departure Mono), then three ways of putting every text in a pixel face. The cause, from the font file: Pixelify's strokes are about 90 units of 1000 and start 60 units in, so at no size do they land on whole pixels, and below about 17 pt the three bars of an "e" run together. Pixelify for every text made "c" read as "o" ("Ohanoe", "SLIOE"); he chose **Pixelify Sans from 17 pt and Departure Mono for every other text** (SIL Open Font License, `Resources/fonts/OFL-DepartureMono.txt`), JUCE's menus and text boxes included, and **tooltips left in Inter** (his words: all fonts change except the pop-ups on hover). Tooltips are laid out as JUCE's own (13 px, centred, 400 px a line) in Inter SemiBold, where JUCE used its default face in bold.
- **Departure Mono is wider** (a monospace face) than Inter, so the UI test now measures every label it draws against its box. The ones that did not fit, and what changed: "Drag a slice to the sequence or keyboard" (the loop column is 290 wide, was 250); "Add a sample" 9 pt (was 9.5); the Patterns panel's Randomize and Rnd / Clear's "Rnd all" have less padding round the text; "Randomize keys" and "Reset keys" 6 px wider; the selected cell's hint now reads "Drag: move · right-click: lock" (was "Selected · drag to move · right-click to lock", which needs 258 px where 210 are left of the cell bar); Pitch's key line "F# Maj +3" (the "st" dropped; the tooltip says semitones). Drag Audio's text, which ran into its icon, is 10 pt and stops 6 px before it; with more than one pass it reads "Drag to DAW ×8".

## Pattern chooser (1.7.2)

- **The pattern chooser is 162 px wide** (the design: 132), and ‹ › and the sparkle after it move 30 px right. In Departure Mono 11 of the 31 rhythm names did not fit the old button and were cut short, "Triplet Sixteenths" (126 px) the longest. 1.7.1's fit check missed it: the UI test picks a random pattern, so it only saw a long name now and then (CI's first run on the `v1.7.1` tag did). The test now draws every pattern's name in the chooser.

## Effects like the original (1.8)

The owner asked for the Effects tab to follow the original's parameters, not only its look, and accepted that projects saved before 1.8 may sound different in the changed effects (2026-12-05). The design is `docs/superpowers/specs/2026-12-05-effects-1.8-design.md`; Filter and Dynamics followed in 1.9; Glitch and Grains follow in 1.10.

- **Knobs removed:** Distortion's Bias (a project saved with Bias off centre sounds different), Reverb's Width (now always full width) and Shimmer's amount (a fixed amount that cannot run away at the longest Decay), Shaper's Smooth (a fixed 1 ms smoothing stops clicks) and Phase. Their indices stay unused, so old projects load.
- **Projects saved before 1.8** (state version 3 from 1.8) are moved over on load: a Delay gets Sync on (1.0-1.7 delays always followed the tempo), Noise 30 % (the hiss Tape always had) and Drop 0; the six Conv reverb modes become Convolve with that impulse chosen, and every Reverb gets Size 50 %, High cut open and Duck 0; Bitcrush's Bits are scaled so the same bit depth plays (16 to 2 became 16 to 1), and Jitter starts at 0; a Shaper's Depth takes Depth x Mix, Mix goes to 100 % and Retrig off, which plays the same gain.
- **Our own reverb**: Hall, Plate and Shimmer run an 8-line feedback delay network in place of `juce::Reverb`, so Size and Decay are separate knobs. It measures slightly cheaper (0.34 % of one core against 0.42-0.45 %) at the same wet level.
- **Impulse names are ours**: Room, Chamber, Spring, Gated, Reverse, Cathedral, all synthesised in code; no impulse response or name of the original.
- **A mode switch keeps a knob only when both modes give it the same name**; the others take the new mode's defaults. Until 1.8 a switch kept every knob when the first knob's name matched, so a knob the old mode hid (Tape's Noise, Drop) would come back with a value nobody set.
- **The card**: the slot number ("01") is gone, as in the original. The power sign is drawn in code (there is no power icon in the design file). Filter, Dynamics, Glitch and Grains take the new header now; with six or more knobs their rings split evenly over two rows, the first in the graph's box, because six in a row leave 42 px and "Env Amount" needs 57 px.
- **Tight is drawn on the cells** whenever it is off centre: the dimmed part and the fades are the ones the player uses (one shared function in Core).
- **Animations** (Settings > Display) switches the live parts of Effects; in 1.8 that is the shaper's playhead. Graphs that change only when a value changes are always drawn.
- **Settings in tabs**: Display, Theme, About; the version line moved into About.

## Filter and Dynamics like the original (1.9)

The design is `docs/superpowers/specs/2026-12-06-effects-1.9-design.md`, approved by the owner with every call below (2026-12-06).

- **Filter**: Mix is gone (the original has none); a project saved before 1.9 gets Mix 100 % and *LFO sync* on (the LFO always followed the tempo). Without LFO sync, Rate runs 0.1-20 Hz. The graph's vertical line marks the Cutoff knob; the curve and its point follow the cutoff the envelope and LFO play (Animations on). Dragging the point sets Cutoff from where the mouse is across and Res from how far it moved up (120 px for the whole range), since the point's height also depends on Morph.
- **Dynamics**: two modes, Compressor and OTT, switched by the OTT button; Style is a knob (Smooth, Punch, Natural: the attack, release and knee of the old three modes at their default Attack and Release). Compress moves the threshold from 0 to -36 dB and the ratio from 1:1 to 8:1 together.
- **Limit** is not explained by the original's screenshots: here it pushes the output up to +12 dB into a 0 dBFS ceiling, through a limiter with an instant attack (no sample passes 0 dBFS, no latency) or, with Clip on, the clipper.
- **Auto** measures: the level before and after the compression, averaged over about 1 s, gives the makeup (at most ±12 dB), on both modes. Until 1.9 it was an estimate from the threshold.
- **Projects saved before 1.9**: Smooth, Punch and Natural become the Compressor with that Style; Compress is set so the reduction at -6 dBFS is the old one; the old Gain is Makeup; Clip, Auto and Mix keep theirs; the Attack and Release knobs go. OTT keeps Depth and Time; its Output becomes Makeup; Up and Down start at 100 % (the old OTT did both); its Low / Mid / High gains go (the original has none), so a project with them off centre sounds different.
- **A sleeping chain clears its displays** (the effects skip a chain after 4 s of silence): the filter's curve goes back to the knob, the gain-reduction history runs flat, and the shaper's playhead goes, where in 1.8 it stood still.
- **The header button** is at least 46 px and wider for its text ("LFO sync"); a slider's name box also fits its widest value ("254 ms").

## Glitch, Grains and the circles like the original (1.10)

The design is `docs/superpowers/specs/2026-12-06-effects-1.10-design.md`, approved by the owner with every call below (2026-12-06).

- **Glitch and Grains have one mode**: Free and Sync became the Sync button (on by default). Glitch's Rate sits on a slider (the original's card shows no Rate). Projects saved before 1.10 keep their sound: Sync comes from the old mode, every knob keeps its value.
- **Grains' Time** is how far back a grain may start reading, 10-1000 ms; until 1.10 it was a fixed 150 ms, which older projects get. **Duck** works as Delay's: the louder the dry signal, the quieter the grains. Older projects get Duck 0.
- **The graphs draw the effect's own schedule**: `glitchPeriod`, `glitchAction`, `grainInterval` and `grainAt` (Fx.h) are what the audio plays, and the editor calls them with the song position the processor publishes once per block. Nothing is recorded on the audio thread, and the lanes show events still to come. Glitch shows 16 events, the grain view about 2 s; a grain takes the first of six rows free when it starts, counted from 24 grains before the window so rows do not jump while it scrolls.
- **Grains' sliders over their knobs** (Rnd, Rnd, Oct, Duck) leave room for the name only; hovered or dragged, the value takes the whole slider.
- **The 1.9 minors**: the gain-reduction history starts again after a chain switch, Animations off and on, or the Effects tab hidden and shown; dragging the Filter point moves Cutoff by the mouse's travel (it used to jump to the mouse).
- **Three and four circles**: three as a triangle (one on top), four as a 2 x 2 grid, about 170 px each. Under them the line is the loop's name alone, shortened with "..." if it does not fit (the BPM and key are in the loop column): with the full line, side by side, the lines ran into each other. The corner marks stay around the group.
- **Whole milliseconds**: a time from 10 ms up shows as whole ms ("150 ms"); Delay's free Time used to show every decimal.

## SampleSlicerX, circles and Tight like the original (1.11)

- **Renamed SampleSlicerX** (the owner's choice): product and vendor, the VST3, the exe, the settings folder (`%APPDATA%\SampleSlicerX`, copied from Chopcorn's, or ChopShop's when there is no Chopcorn folder; the old folder stays), bounced files, thread names, the CI's zip. The plugin's IDs (`Chop`, `Chsh`) stay, so hosts should find old projects. The GitHub repository keeps its name until the owner renames it. A web search found no plugin of that name; Image-Line's Slicex is the nearest.
- **The wordmark** SAMPLESLICERX in the footer keeps the 1.7 style (3 px squares, 5 x 7 a letter) and the old centre (x 597): 267 px, which fits between the tabs and Undo. Seven letters were added to the pixel font. The footer mark became SX.
- **No line under the circles**, at any count, as the original: pointing at a circle shows its tools and, in a box under them, the name, tempo and key. The original also shows the sample's author; loops here have none. Loop settings (one circle) keep their line, which the owner did not mention.
- **Delete asks first**, as the original: the strip becomes Delete "name"? Cancel / Delete at the same place. Leaving the circle drops the question. A name over 24 characters is shortened in the question.
- **Tight moves the cells' fades** (the owner chose this over writing Tight into every cell): a cell draws one fade in and one fade out, the ones a hit plays (its own share plus Tight's, over the part Tight keeps), and its handles sit on them. Dragging a handle stores the cell's own share (`cellFadeFor`), so the handle lands where it is dropped. While Tight adds a fade, a handle cannot make it shorter than Tight's share. The sound is as in 1.10; the separate accent line Tight drew from 1.8 is gone, the dimmed cut part stays.
- **Themes**: Koke, Ruri, Plum ember and Leaf blur removed (the owner's choice); eleven remain in the old order. A saved removed theme opens Fuji morning, as an unknown name always did.
- **About** shows the version alone (the owner found the font list too much). The SIL Open Font License asks that the licence travel with the fonts, so the three licence files are copied into the VST3 bundle's `Contents/Resources` at build time.
- **The settings button is a gear** (drawn here, eight teeth and a hub, in the icons' 1.6 px line style); the keyboard's reset keeps the refresh icon.

### 1.11.1 (the owner's notes on 1.11.0)

- **The slices keep off the bottom of each circle**, as the original's do: the dots fill an oval a little above the centre (45 % of the diameter across, 38 % down, 6 % up) and leave the lowest 18 % free. The tool strip stands there, from 22 px above the edge to 4 px below, so it covers no dot. Old layouts move the dots a little; nothing is saved by position.
- **A smaller tool strip**: 164 x 26 (was 218 x 32), buttons 29 px, so it is no wider than a circle of three or four. The delete question is 28 px high at the same place. The name box is at most 260 px; a longer name is shortened with "...".
- **A click right of the loop panel goes back**: in loop settings a click anywhere on the stage outside the panel returns to the main screen. Only the circles' own area (left of x 790) did so before.
- **The wordmark reads SampleSlicerX**, as written, in Departure Mono (the face of the loop names, the owner's pick) at 33 px, three times its design size, so its pixels stay whole at 100 %. The square-pixel letters (`drawPixelText`) are no longer drawn; the footer mark stays SX in squares.

### 1.11.2 (review finding 1.4, measured)

- **Convolve runs at 44.1 or 48 kHz inside.** At 88.2 and 96 kHz the reverb's input is low-passed, every second sample convolved and the result filled back in; at 176.4 and 192 kHz every fourth. The impulses are made at that inner rate, so they are the ones 44.1 or 48 kHz use. Before, the cost grew with the square of the rate: the 2.5 s impulse took 165 % of one core at 192 kHz (it could not play) and 42 % at 96 kHz; now about 10 % at any rate. The impulses were also made per sample before, so they sounded darker at higher rates (3 to 9 dB apart from 48 kHz in places); now 96 and 192 kHz are within 0.05 dB of 48 kHz. The filters are 8th-order Butterworth at 0.375 of the inner rate (18 kHz at 48 kHz): the wet signal loses what lies above that, where the impulses are already 13 dB or more down, and a 30 kHz tone at 192 kHz stays 47 dB under a 3 kHz one instead of folding down. The wet path's delay in time is that of 48 kHz (256 samples there). At 44.1 and 48 kHz nothing changed: the output is the same to the last digit the test prints.
- **A switch of effect forgets, it does not wipe.** Changing a slot's effect or mode used to zero its 4 s ring and the convolution history on the audio thread: 1.3 ms at 44.1 kHz, 5.8 ms at 192 kHz, more than a 512-sample block lasts there (2.7 ms). Now the ring counts the samples written since the switch and reads anything older as silence, and the convolution skips partitions written before it, so a switch costs about 0.04 ms at any rate and a slot still comes back silent.
- **Left as it is** (the owner's choice: allocating per effect means handing memory between the message and audio threads, too risky for the RAM it saves): the memory of a slot. Each still holds a 4 s ring whatever its effect, so an instance holds 42.7 MB at 44.1 kHz and 103.5 MB at 192 kHz (183.5 MB before). The convolution's work still comes once per 256 inner samples, so at 192 kHz with 512-sample blocks every second block carries it: three slots with the 2.5 s impulse average 33 % of one core but reached about 117 % of that one block's time in one run. Larger host blocks even this out.

## Review fixes and the tempo box (1.12)

- **Audio replaced under a playing voice fades it out over 5 ms** (review 1.3). When the stretch worker installs a new buffer (tempo, pitch, key, Stretch or slices changed while playing), the voices on the old one used to stop dead, which could click (a step of the whole level in one sample). Each voice now holds a reference to the audio it plays, keeps reading it through the fade and lets it go when done. The project or its retired list always holds the same buffer too, so the audio thread never frees it; copying and dropping the reference only counts it, nothing is allocated. The new audio starts with the next hit, as before.
- **Closing during a stretch no longer waits for it** (review 2.4). The stretch goes through Signalsmith in pieces of 8192 input samples (about 0.2 s at 44.1 kHz) and asks before each whether the worker is stopping, and the worker asks between loops; a stretch cut off installs nothing. Measured in the processor test: closing in the middle of four 30 s loops took 7.2 s before (with 60 s loops), 2.9 ms now. Each piece maps onto its share of the output in proportion, rounded where pieces meet; the length is the same as before. The stretched audio was not compared sample by sample with 1.11's one-call stretch; every test that plays stretched audio passes.
- **The tempo box** (the owner asked for it): with no tempo from a host, as in the Standalone, the tempo under Play is a box for the *Internal BPM* parameter, 40 to 240 BPM. Dragging moves it in whole BPM (0.5 BPM a pixel), Shift in tenths, the wheel one BPM a notch, and a double-click puts 130 back. While a host gives a tempo, the line shows the host's and cannot be edited, as before. Typing a number is not offered, like the other boxes.

## Moving and copying cells, undo keys (1.13.3)

- **A dragged cell follows the pointer by whole steps** (the owner could not move a cell one step to the right: the drop
  fell inside the cell itself, and a drop in a gap put the start under the pointer). The start moves by the pointer's travel
  rounded to steps; the cell keeps its length where there is room, its own place counts as free, a start inside another
  cell goes to that cell's end, the length is cut at the next cell. An outline shows where it lands.
- **Onto another cell it still swaps** (the owner chose to keep it over pushing or stopping).
- **Ctrl-drag copies** (the owner asked). The copy follows the same rule but needs a free start; the cell stays. Ctrl onto
  another cell gives that cell the sound (slice and settings), keeping its place. A locked cell can be copied; the copy is
  not locked. Ctrl kept its meaning on the handles (every cell) and on the `<>` tab (move the slice). The lane's hint now
  says "ctrl-drag: copy" instead of "ctrl-drag: every cell"; the handles' tooltips still say Ctrl means every cell.
- **Ctrl+Z undo, Ctrl+Y and Ctrl+Shift+Z redo** (the owner asked), when the plugin window has the keys. A text field being
  typed in keeps its own undo. Not tried in FL Studio, which may take the keys first.

## Nine bugs from the review of 2026-12-20 (1.13.4)

- **Glitch's place inside an event comes from the song position**, sample by sample, and is never counted on. Before, a DAW
  that looped inside an event, or slowed down, ran past the event's end and the fade-out went far below zero: up to 562
  times too loud. The event length is no longer rounded to whole samples, which put Glitch 27 to 63 ms off the beat after
  five minutes. Old projects' Glitch changes a little for that reason, and for no other: with the rounding put back, the
  pinned 1.9 sounds come out to the digit.
- **A synced note that does not fit the 4 s buffer is halved until it does** (Glitch and Delay). It used to be cut to what
  fitted, off the beat. Glitch needs twice a note's length, so *1 Bar* is a full bar from 120 BPM up and half a bar
  below; Delay's *1 Bar* is a full bar from 60 BPM up. A longer buffer would cost memory in every slot.
- **÷2 with 3, 5 or 7 bars plays the pattern twice**, as one bar always did. It used to drop the last bar's music.
- **Shift Grid joins the cell it cut**: the part that goes to the top plays on from where the cell stopped, and carries
  `Cell::wrapped`. The next shift joins the two first, so n clicks are one shift by n and shifting back restores the
  cells. Both parts keep the cell's fades, gate and repeats, so nothing is lost for the way back. A part that was
  changed since stays a cell of its own.
- **Presets on a coarse grid**: when a preset's hits do not land on 1/4 or 1/8, the grid goes to 1/16. A preset that does
  land (quarters on 1/4) leaves the grid alone.
- **Locked cells win over the grid**: a preset changes between straight and triplet only if every locked cell lands on the
  new grid exactly (1/16T and 1/32 are tried too). If not, the grid stays and the preset's hits go to the nearest step.
- **Ctrl+Z and Ctrl+Y wait while a mouse button is down**; undo under a drag could crash. A marker drag also ends by itself
  when the loop changes under it.
- **A right double-click on the lane** locks and unlocks, as two right clicks do. It no longer cuts a cell or adds one.

## Bugs from the Antigravity review (1.13.5)

36 findings, 35 fixed. Where the fix is not the one the review proposed:

- **Not a bug (F-3), and half of F-2**: JUCE calls `mouseUp` before `mouseDoubleClick`, so a double-click never nests two
  gestures. Only the mouse wheel during a knob drag was wrong.
- **Loading a state takes `playLock`**, and the audio thread only tries it. A flag would still let a block that had read the
  old Play write it back after the load.
- **Old stretched audio stays until the new one is ready** (D-4). It is dropped at once only when the loop needs no stretch
  and no pitch, because then the original is right straight away. Dropping it always would play the wrong tempo meanwhile.
- **Shift Grid does nothing when the pattern is full and a cell would have to be cut.** Shifting and leaving the cut part out
  would lose music.
- **A drag to the DAW uses 20 to 400 BPM**, the range live playback uses, and makes no file past 2 GB (101 minutes at
  44.1 kHz, 23 minutes at 192 kHz).
- **A sample rate below 8 kHz, or not a number, counts as 44.1 kHz**, checked once in `prepareToPlay`: every buffer needs it,
  not only the drum sounds.
- **Audio files from 1 to 768 kHz open**, wider than the proposed 8 to 384 kHz, so no real file that opened before is refused.
  A FLAC that stops early still loads, with silence for the missing part.
- **Bit Crush and its DC filter follow the sample rate**, and sound as before at 44.1 kHz. At 48 kHz a sample is held up to
  9 % longer.
- **OTT's lift fades out from -60 to -70 dB**, so it lifts at most 18 dB, not 24. It used to drop 24 dB within one sample.
- **Open**: a Glitch Drop starts at full level, so one right after another event still clicks. A short fade-in would soften
  every Drop a little; the owner decides.

## The owner's list for later, items 1 to 4 (1.13)

- **Removing a loop in Loop settings asks first**, as the circles have since 1.11: the trash swaps the header's name and icons for *Delete "name"?* with Cancel and Delete. Delete removes the loop and closes Loop settings; the question goes away when another loop is shown or the panel closes. Undo brings the loop back.
- **Apply Slicing closes Loop settings** and goes back to the main screen. Opening them again shows the applied settings. Leaving without applying is a click on the stage beside the panel, as before.
- **Typing a value** (the owner's pick of three: right-click, so a double-click still resets and nothing known changes): right-click on a number box or an effect knob opens a text field over it with the value shown; Enter or clicking elsewhere applies, Esc cancels. The text is read in the unit shown: the first number in it, a comma as the decimal sign, `k` for thousands on Hz knobs; past the range it is held at the end; text without a number changes nothing. A typed value is applied as a Shift drag would be, so the tempo keeps a typed tenth. Typing is on the tempo box, Bars, Swing, the beats of the time signature, the selected cell's Pitch, Repeats, Gate and Gain, Loop settings' Pitch, Gain, Tempo, Slices, Grid BPM, From, To and De-click, and every effect knob and slider whose unit is a number (Grains' Time box among them). Note values, grid sizes, the beat's note value, impulses and Dynamics' Style take no typing: a menu or the wheel fits them better. A control that takes typing says so at the end of its tooltip. Right-dragging a value no longer changes it.
- **The cell's <> tab moved up** into the row of bar.beat numbers above the cell, centred, its bottom on the selected cell's frame, so it no longer covers the waveform. Above the cell it wins over a fade handle just under it on a narrow cell. The tab may cover a bar number on a narrow cell; the number is still there on the next beat.
- **Effect on/off as a square key** (item 5, from the owner's three reference pictures: a dark key with a white sign, a hollow and a filled circle, a raised and a pressed key). On: an 18 px key filled with the accent, the power sign in the card's panel colour. Off: the key hollow, the well colour inside a 1 px line frame, the sign dim. So the state reads by shape and fill, not by colour alone. The tooltip says the state in words.
- **Slices start at the hit** (1.13.1 and 1.13.2, from the owner's screenshots and loop): see `areas/loops.md`, Past bugs. The
  look-back of the onset curve was not widened, though it would catch slow attacks: at the same Sensitivity it
  doubled the slices on the owner's loop (23 to 48), changing what every setting means. Projects keep their saved
  slices; only a new load or *Apply Slicing* uses the new placement.
- **"Passes" kept** (item 6): 1.13 renamed the menu (*Play once*, *Repeat ×2*, ... with the length in bars and a header). The owner saw the × drawn as "Ã" in the menu and chose to go back to the 1.12 menu and tooltips (*1 pass* ... *8 passes*).
