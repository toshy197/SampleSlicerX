<!-- SampleSlicerX User Manual. Source for the GitHub page and the PDF (build-manual.ps1). -->

<div class="cover">

# SampleSlicerX

**User Manual**

Version 1.13.3 · December 2026

Loop slicer and pattern sampler · VST3 and Standalone · Windows

</div>

## Contents

1. [Overview](#1-overview)
2. [Installation](#2-installation)
3. [Quick Start](#3-quick-start)
4. [The Interface](#4-the-interface)
5. [General Controls](#5-general-controls)
6. [Top Bar](#6-top-bar)
7. [Loading Loops](#7-loading-loops)
8. [The Circles](#8-the-circles)
9. [Loop Settings](#9-loop-settings)
10. [The Slice Strip](#10-the-slice-strip)
11. [Performance Macros](#11-performance-macros)
12. [Sequence](#12-sequence)
13. [Keyboard](#13-keyboard)
14. [Effects](#14-effects)
15. [Guide Drums](#15-guide-drums)
16. [Drag Audio to DAW](#16-drag-audio-to-daw)
17. [Settings](#17-settings)
18. [Using SampleSlicerX in a DAW](#18-using-sampleslicerx-in-a-daw)
19. [Shortcuts](#19-shortcuts)
20. [FAQ](#20-faq)
21. [Bug Reports and Licences](#21-bug-reports-and-licences)

<div class="chapter"></div>

## 1. Overview

SampleSlicerX cuts up to four loops into slices and lets you arrange them on a step grid. It finds the hits, tempo and key of each loop, stretches it to your project tempo and pitches it into the key of the first loop. When the sequence sounds right, drag it onto a track in your DAW as a WAV with the effects printed in.

No samples ship with the plugin. Apart from the synthesised guide drums, everything you hear comes from your own files.

### Signal flow

![Signal flow](img/signal-flow.png)

Sequence hits play dry. A cell with BUS 1 or BUS 2 on also sends a copy to that bus, which adds its effect on top of the dry sound. The sum goes through the Master chain, the guide Duck lowers it on each guide kick, the guide drums are added, and Out sets the final level. Notes played from MIDI skip the buses and go straight to Master.

<div class="chapter"></div>

## 2. Installation

You need Windows 10 or 11 (64-bit) and either a VST3 host or the Standalone app. There is no macOS or Linux version.

1. Unzip `SampleSlicerX-v1.13.3-Windows-VST3.zip`.
2. Copy the folder `SampleSlicerX.vst3` into `C:\Program Files\Common Files\VST3`.
3. Start your DAW and rescan plugins if needed. SampleSlicerX loads as an instrument.

`SampleSlicerX.exe` is the Standalone. Choose your audio device in its audio settings and set the tempo in the box under Play.

### Files it keeps

| Location | What it holds |
|---|---|
| `%APPDATA%\SampleSlicerX\SampleSlicerX.settings` | Interface size, theme, Animations |
| `%APPDATA%\SampleSlicerX\folder.txt` | Your Sound Lib folder |
| `%APPDATA%\SampleSlicerX\library.xml` | Cached tempo and key of your library |
| `%TEMP%\SampleSlicerX_*.wav` | Files made by Drag Audio to DAW (not deleted for you) |

Everything else, including the loops, is saved in your DAW project. To uninstall, delete `SampleSlicerX.vst3` and, if you like, `%APPDATA%\SampleSlicerX`.

<div class="chapter"></div>

## 3. Quick Start

1. Add SampleSlicerX to an instrument track.
2. Click **Choose a loop**, then **Choose folder**, and press **Add** on a loop. You can also drop an audio file onto the window.
3. The loop appears as a circle with one dot per slice. Click a dot to hear it.
4. If the hits are wrong, click the circle, move **Sensitivity** and press **Apply Slicing**.
5. On the **Sequence** tab, open the pattern chooser and click a rhythm.
6. Press **Space** (or play in your DAW).
7. **Randomize** makes a new pattern with new slices. **Slices** changes only the slices.
8. Click a cell to edit it: drag its edges for length, the top handles for fades, the bottom triangle for gate. The bar under the lane has pitch, repeats, gain and bus sends.
9. Turn on **BUS 1** (delay) or **BUS 2** (reverb) on a few cells. Change the effects on the **Effects** tab.
10. Drag **Drag Audio to DAW** onto an audio track.

<div class="chapter"></div>

## 4. The Interface

![The main screen](img/interface-main.png)

1. [Top Bar](#6-top-bar)
2. Loop column: name, tempo, key and slice count of the loop under the pointer, and the number of loops
3. [Circles](#8-the-circles): one per loop
4. [Performance macros](#11-performance-macros)
5. Lower panel: Sequence, Keyboard or Effects
6. Footer: tabs, Undo, Redo, Clear All

### Loop settings mode

Click a circle to edit that loop.

![Loop settings mode](img/interface-loop-settings.png)

1. The loop's circle
2. [Loop settings panel](#9-loop-settings)
3. [Slice strip](#10-the-slice-strip)
4. Fold tab: closes the mode

A footer tab or a click on the stage outside the panel also takes you back.

### Window size

**Settings → Display → Interface size** sets 50 % to 300 % and is remembered. Dragging the bottom right corner resizes freely in the same range but is not remembered.

<div class="chapter"></div>

## 5. General Controls

### Knobs and value boxes

| Action | Result |
|---|---|
| Drag up or right | Increase |
| Drag down or left | Decrease |
| Shift + drag | Four times finer |
| Double-click | Default value |
| Mouse wheel | One step, or 1 % of the range |
| Right-click | Type a value (Enter or click elsewhere applies, Esc cancels) |

Type the number in the unit shown: `142.4`, `-3` (dB), `250` (ms), `2.5k` (Hz). The unit is optional and a comma works as a decimal sign. Values outside the range stop at its end. Controls that show a choice (note value, grid, impulse, style) cannot be typed.

Bar sliders such as Sensitivity, Volume and Duck jump to where you click. Shift does nothing on them.

Rest the pointer on a control to read its tooltip.

### Undo and redo

The footer buttons, or Ctrl + Z and Ctrl + Y (also Ctrl + Shift + Z) while the plugin window has the keyboard, step through the last 60 actions. One drag is one step. The Performance macros, Out, MIDI only, the tempo box, the Rnd Pitch scale and the guide settings are not undoable.

### Dropping files

Drop a file on a circle to replace that loop. Drop files anywhere else to fill the free slots; files beyond four loops are ignored.

SampleSlicerX reads WAV, AIFF, FLAC, OGG and MP3 (decoded by Windows). A loop must be between 512 samples and 120 seconds long. Mono files play on both sides.

<div class="chapter"></div>

## 6. Top Bar

![Top bar](img/topbar.png)

1. **Drag Audio to DAW.** Drag it onto a track to get the sequence with its effects as a WAV. See [Drag Audio to DAW](#16-drag-audio-to-daw).
2. **Passes menu.** How many times the pattern repeats in that WAV: 1, 2, 4 or 8. Right-clicking button 1 opens it too. The button then reads *Drag to DAW ×N*.
3. **Settings.** Size, animations, theme and version.
4. **Sound Lib.** Opens the library to load a loop into the next free slot. With four loops it does nothing.
5. **Play / Pause.** Runs the sequence while the DAW is stopped. It turns off when the DAW starts, and a saved project does not start playing on its own.
6. **Randomize.** Picks another preset of the same kind (rhythm or slice pattern) with new slices, sets 1 or 2 bars unless the length or a cell is locked, clears each cell's fades, gate, repeats, pitch, gain and sends, then adds random fades, gates and repeats. Locked cells stay.
7. **Samples.** Replaces every loop with another file from your library. Sequence and effects stay.
8. **Slices.** New slices, same rhythm. Locked cells stay.
9. **Tempo.** Shows the DAW tempo. In the Standalone it is a box: 40 to 240 BPM, default 130, Shift for tenths.
10. **MIDI only.** The sequence stays silent and only MIDI notes play. Drag Audio still renders the sequence.
11. **Guide.** Opens [Guide Drums](#15-guide-drums).
12. **Pitch.** Transposes every loop, −12 to +12 st. The line below shows the resulting key.
13. **Out.** Output level, −48 to +12 dB, after everything including the guide.

<div class="chapter"></div>

## 7. Loading Loops

You can load a loop with **Choose a loop** on the empty screen, **Sound Lib**, the **+** circle, **Replace** on a circle or in Loop settings, or by dropping a file. Replacing keeps the sequence and effects.

### The Sample Library

![Sample Library](img/library.png)

1. Search: filters as you type
2. Open file: any file on your disk
3. Choose folder: your loop folder, remembered for every project
4. Close
5. Categories: All sounds, then one per sub-folder
6. Preview
7. Name, tempo, key (`...` while analysing, `—` if no key was found)
8. Waveform
9. Add (or double-click the row). *Added* means this file is already loaded
10. Stretch previews to project BPM (on by default)

If a file cannot be loaded, the footer says why for a few seconds.

### When a loop loads

It is sliced (Transient for a new slot), its tempo and key are detected, then it is stretched to the project tempo and pitched to the first loop's key. Tempo detection assumes 1, 2, 4, 8 or 16 bars of 4/4, picks the result nearest 130 BPM between 70 and 180, and falls back to 120. Correct any of this in [Loop Settings](#9-loop-settings).

<div class="chapter"></div>

## 8. The Circles

![The circles](img/circles.png)

1. Circle, one per loop
2. Slice dot. Dots the sequence uses are bright; the one sounding has a ring
3. Lines joining the used slices in playing order
4. Tool strip, shown when you point at the circle
5. Name, tempo and key
6. Add a sample (with 1 to 3 loops)

| Action | Result |
|---|---|
| Point at a dot | Shows loop, slice number and length |
| Click a dot | Play the slice |
| Drag a dot | Put the slice on a cell, an empty step or a key |
| Click the circle | Open Loop settings |

The tool strip has **Replace**, **S** (solo), **M** (mute), **Delete** (asks first) and **Settings**.

<div class="chapter"></div>

## 9. Loop Settings

Click a circle, or the sliders icon on its tool strip.

![Loop settings panel](img/loop-panel.png)

1. Name, tempo, key, and the shift used to match the first loop (for example *+3 st*)
2. Replace
3. Solo and mute
4. Remove this loop (asks first)
5. Close
6. Play the loop
7. Waveform. Click it to fold the slice settings
8. Pitch, Gain, Tempo, ÷2, ×2
9. Timestretch
10. Key
11. Slice Settings header with the pending result
12. Mode tiles and Drum
13. Settings of the chosen mode
14. Range, Clear, De-click
15. Apply Slicing

Loop fields (8 to 10, solo, mute, Drum) work at once. Slicing settings (mode and rows, Range, De-click) wait for **Apply Slicing**.

### Loop fields

| Control | Range | Default | Notes |
|---|---|---|---|
| Pitch | −24 to +24 st | 0 | This loop only |
| Gain | −24 to +12 dB | 0 dB | |
| Tempo | 40 to 240 BPM | detected | Double-click sets 120, not the detected tempo |
| ÷2, ×2 | 20 to 400 BPM | | For a tempo detected at double or half |
| Timestretch | on / off | on | Off: the loop keeps its own speed and pitch |

### Key

Set the root and Minor or Major, or press **Auto** to use the detected key. The first loop sets the project key and the others are pitched to it by the shortest way, at most 6 semitones. A major key counts as its relative minor. A loop with an unknown key is not shifted.

### Slice modes

| Mode | Cuts | Good for |
|---|---|---|
| Transient | At each sudden rise in energy | Drums, plucks, clear hits |
| RMS | Where the level passes a threshold | Softer attacks |
| Fixed | Into equal parts | Pads, textures |
| Grid | On note values at a tempo | Cuts in time with the beat |
| One Shot | One slice over the whole range | A single hit or phrase |

![Transient](img/slice-transient.png)

**Transient and RMS:** move **Sensitivity** right to find more hits; the box shows the slice count. Transient also has **Min Gap** (Off, 1/32, 1/16, 1/8, 1/4), the shortest slice allowed. Off still keeps 30 ms.

![Fixed](img/slice-fixed.png)

**Fixed:** 1 to 288 slices, default 16.

![Grid](img/slice-grid.png)

**Grid:** BPM 40 to 240 (the loop's tempo until you change it) and a note value from 1/4 to 1/32, default 1/8.

**Drum** lets each hit ring to the end of its slice even if its cell is shorter. The next hit still cuts it. It needs no Apply.

### Range, De-click and Apply

**Range** From and To limit slicing to part of the loop; **Clear** resets it. **De-click** is a fade at each slice edge, 0 to 30 ms, default 3.

**Apply Slicing** reslices and returns to the main screen. Cells keep their slice numbers, so they may play different audio afterwards. Numbers past the new count wrap round. A replaced loop keeps the slicing mode but starts with a fresh range and Grid BPM.

<div class="chapter"></div>

## 10. The Slice Strip

![Slice strip](img/slice-strip.png)

1. Name, slice count, length
2. Start time of the selected slice
3. Range handles
4. Slices
5. Markers
6. View bar
7. Gesture hint and the time span in view
8. Fold tab

| Action | Result |
|---|---|
| Click a slice | Select and play it |
| Drag a marker | Move that slice's start (slices stay at least 256 samples) |
| Drag a range handle | Change the pending range (needs Apply Slicing) |
| Double-click | Add or remove a marker |
| Delete or Backspace | Remove the selected slice's marker (slice 1 has none) |
| Wheel | Zoom |
| Shift + wheel | Scroll |

To set a start time exactly, type it in box 2 in seconds (`1.25`) or milliseconds (`1250 ms`) and press Enter.

Marker edits apply at once. Pressing Apply Slicing later replaces them with a new detection.

<div class="chapter"></div>

## 11. Performance Macros

![Performance macros](img/macros.png)

These five knobs change how every step plays. Your DAW can automate them.

| # | Knob | Range | Default | What it does |
|---|---|---|---|---|
| 1 | Gate | 0 to 100 % | 100 % | How much each cell's gate counts. At 0 every slice plays in full |
| 2 | Nudge | 0 to 100 % | 0 % | Chance a step plays another slice: a neighbour up to 75 %, any slice above |
| 3 | Chance | 0 to 100 % | 100 % | How likely each step is to play |
| 4 | Tight | OUT to IN | off | Left of centre: hits end early with a fade out. Right: they fade in |
| 5 | Rnd Pitch | 0 to 24 st | 0 | Random pitch per step, from the chosen scale |

Tight is drawn on the cells. A cell's own fade handle adds to it.

Chance, Nudge and Rnd Pitch depend on the song position, so the same bar always plays the same way and Drag Audio renders what you heard.

### Rnd Pitch scale

Button 6 (**...**) opens it.

![Rnd Pitch scale](img/scale.png)

1. ±: pitch up and down (default)
2. +: up only
3. Scales (default Octaves)
4. Root and scale name
5. Note keyboard: click notes to build a custom scale. At least one note stays, and the scale moves with the loop key

<div class="chapter"></div>

## 12. Sequence

![Sequence tab](img/sequence.png)

1. Toolbar
2. Lane with the cells
3. Playhead
4. View bar
5. What is selected, and a gesture hint
6. Cell bar
7. Playing or stopped

### The toolbar

![Sequence toolbar](img/sequence-toolbar.png)

1. **Pattern chooser.** Opens the [Patterns panel](#the-patterns-panel).
2. **‹ ›** Previous and next pattern.
3. **Randomize pattern.** Another pattern of the same kind, with new slices.
4. **Swing.** 0 to 100 %: every second step comes late.
5. **Shift.** The arrows move by one. *Grid* moves the whole sequence a step; *Slice* keeps the rhythm and moves the slices along.
6. **÷2 / ×2.** Double or half speed. Greyed when a cell would get shorter than 1/32 or the pattern longer than 8 bars.
7. **Bars.** 1 to 8. More bars repeat the pattern, fewer cut it.
8. **Grid.** 1/4, 1/8, 1/8T, 1/16 (default), 1/16T, 1/32. A grid that does not fit the bar is refused.
9. **Time signature.** 1 to 16 over 1, 2, 4, 8 or 16. The guide drums follow it.
10. **Lock.** Randomize keeps the number of bars.
11. **Grid settings.** Shows or hides items 4 to 10.
12. **Rnd / Clear.** Opens the [Rnd / Clear panel](#the-rnd--clear-panel).

### A cell

![A selected cell](img/cell.png)

1. Waveform: what the cell really plays
2. Fade handles
3. Curve handles (on fades longer than 4 %)
4. `<>` tab: slides the audio inside the cell. A dot beside it means it is slid
5. Gate triangle
6. Lock

Only the selected cell shows handles. A line on the left edge shows the slice colour, and tags show bus sends (B1, B2), pitch (+n) and repeats (×n).

### Mouse on the lane

| Where | Action | Result |
|---|---|---|
| Cell | Click | Select and hear it |
| Cell | Drag | Move it by whole steps; its own place counts as free. Onto another cell: swap. Locked cells stay |
| Cell | Ctrl + drag | Copy it to a free place. Onto another cell: that cell takes its sound |
| Cell | Double-click | Cut at the nearest grid line (sounds the same until you edit a part) |
| Cell | Right-click | Lock or unlock |
| Edge | Drag | Change start or end |
| Fade handle | Drag / double-click | Fade length / remove |
| Curve handle | Drag up or down / double-click | Curve / straight |
| Gate triangle | Drag / double-click | 5 to 100 % / 100 % |
| `<>` tab | Drag / double-click | Slide the audio / reset |
| Empty step | Double-click | New cell |
| Empty step | Right-click | Locked gap, which Randomize will not fill |
| Cell or gap | Drop a slice | Assign it, or make a new cell |
| Lane | Wheel / Shift + wheel | Zoom / scroll |

Hold **Ctrl** on a fade, curve or gate handle to change every unlocked cell. Hold **Alt** on the `<>` tab to slide them all. Ctrl + drag on the tab moves the cell instead. Delete or Backspace removes the selected cell.

### The cell bar

![Cell bar](img/cell-bar.png)

1. BUS 1 send
2. BUS 2 send
3. Pitch, −24 to +24 st (higher also plays faster)
4. Repeats, ×1 to ×8
5. Gate, 5 to 100
6. Gain, −24 to +12 dB
7. Lock: Randomize and Slices leave the cell alone
8. Shuffle: another slice
9. Copy onto the next cell
10. Delete

Ctrl + click a send, or Ctrl + drag a value, to change every cell.

### The Patterns panel

![Patterns: Rhythms](img/patterns-rhythms.png)

1. Randomize
2. Close
3. Rhythms or Slice Patterns
4. Straight, Dotted, Triplet
5. How many hits a bar Randomize makes (1 to 15)
6. Patterns

There are 31 rhythms, which set where the hits fall. On this tab Randomize writes a new rhythm of the feel in view. Triplet rhythms switch the grid to triplets.

![Patterns: Slice Patterns](img/patterns-slices.png)

The 40 slice patterns also set which slice repeats where (shown by colour). They come in eight groups of five and sort by Complexity, Hits or Slices. **Free** gives every unlocked cell a new slice and keeps the rhythm.

Click a row to apply it. The panel stays open so you can try several.

### The Rnd / Clear panel

![Rnd / Clear](img/rnd-clear.png)

| Row | Rnd | Clear |
|---|---|---|
| Fades | Random fades and curves (toggles pick in, out) | No fades |
| Gates | 25 to 75 % on some cells | 100 % |
| Repeats | ×2 to ×4 on some cells | ×1 |
| Slice pitch | From the Rnd Pitch scale (12 st if the knob is at 0) | 0 st |
| Everything | The four above | Those, plus gain and sends |
| Bus FX | 20 % chance of each send | Sends off |

Locked cells are left alone, except by **Clear Sequence**, which removes every cell.

<div class="chapter"></div>

## 13. Keyboard

Play slices from a MIDI controller, a MIDI clip or the mouse.

![Keyboard tab](img/keyboard.png)

1. Randomize keys
2. Reset keys: slices in order from the lowest key
3. The slice under the pointer or last played
4. Keys assigned in view
5. Octave down and up
6. Note bar: all 128 notes
7. Four octaves of keys

| Action | Result |
|---|---|
| Click a key | Play while held |
| Right-click a key | Clear it |
| Drop a slice on a key | Assign it |
| Wheel over the keys | Octave up or down |
| Click the note bar | Jump there |

Note names follow FL Studio (MIDI note 60 is C5). Notes on any channel play, velocity sets the level, and the slice stops when the note or the slice ends. Notes do not feed the buses. Turn on **MIDI only** to silence the sequence while you play.

<div class="chapter"></div>

## 14. Effects

![Effects tab](img/effects.png)

1. Chains: Bus 1, Bus 2, Master
2. Chain level (−inf to +6 dB)
3. Effect card, four slots per chain
4. Empty slot

Bus 1 and Bus 2 receive the cells that send to them; Master receives everything. A send is parallel, so keep **Mix** high on a bus (a new Delay or Reverb there starts at 100 %). A new project has a Delay on Bus 1 and a Reverb on Bus 2. The top-bar Randomize clears sends, so lock the cells whose sends you want to keep.

### The effect card

![Effect card](img/effect-card.png)

1. Power: filled is on, hollow is bypassed
2. Name: change or remove the effect
3. Grip: drag onto another card of the same chain to reorder
4. Mode: step with ‹ › or click the name
5. Header button (Sync, LFO sync, Retrig or the Dynamics chips)
6. Remove
7. Graph
8. Sliders
9. Knobs

Click an empty slot to add an effect. Slots process left to right. Knobs and sliders work as in [General Controls](#5-general-controls). With **Animations** on, the graphs move with the music.

Synced knobs offer 1/32, 1/16T, 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/4D, 1/2 and 1 Bar (T triplet, D dotted).

### Delay

![Delay](img/fx-delay.png)

Modes: **Digital** (clean), **Tape** (saturated, darker, wow, plus Noise and Drop), **Ping Pong** (mono in, repeats bounce left and right), **Ambient** (octave-up shimmer).

| Control | Range | Default | What it does |
|---|---|---|---|
| Time | 1/32 to 1 Bar, or 10 to 2000 ms with Sync off | 1/8D | Time between repeats |
| Feedback | 0 to 95 % | 43 % | Number of repeats |
| Flutter | 0 to 100 % | 10 % | Pitch wobble |
| Noise (Tape) | 0 to 100 % | 30 % | Hiss that follows the echoes |
| Mix | 0 to 100 % | 30 % | Dry stays full up to 50 %, then fades |
| Duck | 0 to 100 % | 0 % | Quieter echoes under loud input |
| Drop (Tape) | 0 to 100 % | 0 % | Random short dips |
| Low Cut | 20 to 4000 Hz | 44 Hz | Thins each repeat |
| High Cut | 200 Hz to 20 kHz | 8 kHz | Darkens each repeat |

Drag in the Tone graph to move the nearer cut; double-click resets it. Double-clicking Mix gives 30 %, even on a bus.

### Reverb

![Reverb](img/fx-reverb.png)

Modes: **Hall**, **Plate** (shorter, brighter), **Shimmer** (octave-up feedback), **Convolve** (six generated impulses).

| Control | Range | Default | What it does |
|---|---|---|---|
| Decay | 0 to 100 % (0.2 to 12 s) | 60 % | Tail length |
| Size | 0 to 100 % | 50 % | Room size |
| Damping | 0 to 100 % | 40 % | Darkens the tail |
| Pre-delay (Convolve) | 0 to 200 ms | 20 ms | Gap before the reverb |
| Mix | 0 to 100 % | 30 % | As on Delay |
| Duck | 0 to 100 % | 0 % | Quieter reverb under loud input |
| Low Cut | 20 to 1000 Hz | 44 Hz | Filters the input (Pre-EQ graph) |
| High Cut | 1 to 20 kHz | off | Filters the input (Pre-EQ graph) |

Convolve has no Decay, Size or Damping. Pick its impulse from the list: Room, Chamber, Spring, Gated, Reverse or Cathedral. It is the heaviest effect (about 10 % of one core for Cathedral).

### Dynamics

![Dynamics](img/fx-dynamics.png)

**OTT** switches between a compressor and three-band up and down compression (split at 120 Hz and 2.5 kHz). **Auto** makes up lost level (on for the compressor, off for OTT). **Clip** replaces the limiter with a hard clip at 0 dB.

| Compressor | Range | Default | What it does |
|---|---|---|---|
| Style | Smooth, Punch, Natural | Smooth | Attack, release and knee |
| Compress | 0 to 100 % | 40 % | Threshold and ratio together |

| OTT | Range | Default | What it does |
|---|---|---|---|
| Depth | 0 to 100 % | 50 % | Scales all gain changes |
| Time | 0 to 100 % | 35 % | Attack and release |
| Up | 0 to 100 % | 100 % | Lifts quiet parts |
| Down | 0 to 100 % | 100 % | Squashes loud parts |

Both have **Makeup** (−18 to +18 dB), **Amount** (dry/wet) and **Limit** (pushes up to 12 dB into the ceiling). The graph shows gain reduction.

### Distortion

![Distortion](img/fx-distortion.png)

Modes: **Soft Clip**, **Hard Clip**, **Fuzz**, **Fold**, **Crunch** and **Bit Crush**.

| Control | Range | Default | What it does |
|---|---|---|---|
| Drive | 0 to 100 % | 40 % | Up to +36 dB into the curve |
| Tone | 500 Hz to 20 kHz | off | Low-pass after the distortion |
| Output | −18 to +18 dB | 0 dB | Output gain |
| Mix | 0 to 100 % | 100 % | Dry/wet |

Bit Crush replaces Drive with **Bits** (16 to 1, default 10) and **Rate** (holds 1 to 64 samples), and adds a **Jitter** slider. The Curve and Tone tabs switch the graph.

### Filter

![Filter](img/fx-filter.png)

The mode is the LFO shape: Sine, Triangle, Saw or Square. The filter is always 100 % wet.

| Control | Range | Default | What it does |
|---|---|---|---|
| Cutoff | 30 Hz to 20 kHz | 2.8 kHz | Frequency |
| Res | 0 to 100 % | 20 % | Resonance |
| Morph | 0 to 100 % | 0 % | Low-pass, band-pass at 50 %, high-pass |
| Env | −100 to +100 % | 0 % | Envelope, restarted by each hit |
| LFO | 0 to 100 % | 0 % | LFO amount |
| Decay | 20 to 800 ms | 254 ms | Envelope decay |
| Rate | note values, or 0.1 to 20 Hz | 1/4 | LFO speed |

Drag the graph sideways for Cutoff and up or down for Res. Double-click resets both.

### Glitch

![Glitch](img/fx-glitch.png)

Cuts the sound into events, one per Rate period. Each may become a stutter, drop, reverse or octave jump.

| Control | Default | What it does |
|---|---|---|
| Stutter | 30 % | Chance of repeating a short chunk |
| Drop | 10 % | Chance of a tape stop |
| Reverse | 15 % | Chance of playing backwards |
| Octave | 10 % | Chance of an octave up or down |
| Mix | 100 % | Dry/wet |
| Rate | 1/8 | Event length (1 to 16 Hz with Sync off) |

With Sync on, fast is at the left of Rate; with Sync off, at the right.

### Grains

![Grains](img/fx-grains.png)

Plays short pieces of the recent sound at random positions, sizes and pitches, up to 24 at once. The **Time** box (10 to 1000 ms, default 150) sets how far back a grain may read.

| Control | Range | Default | What it does |
|---|---|---|---|
| Rate | note values, or 60 to 2 Hz | 1/16 | One grain per period |
| Size | 10 to 400 ms | 147 ms | Grain length |
| Pitch | −12 to +12 st | 0 | Grain pitch |
| Feedback | 0 to 90 % | 18 % | Grains fed back |
| Mix | 0 to 100 % | 50 % | Dry/wet |

The sliders above the knobs add random timing (Rnd over Rate), random size (Rnd over Size), octave jumps (Oct) and ducking (Duck, default 0). The first three default to 20 %.

### Shaper

![Shaper](img/fx-shaper.png)

A repeating volume shape. Presets: Pump, Gate, Ramp Up, Ramp Down, Triangle, Trance, Custom. **Retrig** restarts it on each hit; otherwise it follows the grid.

**Rate** is the cycle length (default 1/4), **Depth** how deep it cuts, and **Curve** bends the segment after the selected point.

| Action | Result |
|---|---|
| Click empty space | Add a point (up to 32) |
| Drag a point | Move it |
| Click a point | Select it for Curve |
| Double-click a point | Remove it |

Editing a preset copies it to Custom.

<div class="chapter"></div>

## 15. Guide Drums

A built-in beat to check your chops against. It is never part of the dragged audio.

![Guide drums](img/guide.png)

1. Guide: None, Kick, House, Drum & Bass, Dubstep Simple, Dubstep Complex, Riddim, Trap, Metronome
2. Volume, −30 to +6 dB
3. Duck, 0 to 100 %
4. Close

The guide follows the time signature and skips all effects. **Duck** pulls everything else down on each guide kick, like a sidechain compressor. The Metronome has no kick, so it never ducks.

<div class="chapter"></div>

## 16. Drag Audio to DAW

1. Pick 1, 2, 4 or 8 passes (repeats of the pattern) with the arrow next to the button.
2. Optionally put your DAW's play head in the bar you want to start from.
3. Drag the button onto an audio track.

You get a 32-bit float WAV at the DAW's sample rate, with 2 seconds of tail. Levels above 0 dBFS are not clipped. It starts at the pass the play head is on, so random macros and effects sound as they did there.

The file includes the sequence, all effects, chain levels and Out. It leaves out the guide drums, MIDI notes and library previews. MIDI only is ignored.

Files are written to `%TEMP%` and stay there until you delete them.

<div class="chapter"></div>

## 17. Settings

Click the gear next to Drag Audio to DAW.

![Settings: Display](img/settings-display.png)

**Display:** interface size (50 to 300 %) and **Animations**, the moving graphs in Effects. Turning them off saves a little CPU.

![Settings: Theme](img/settings-theme.png)

**Theme:** eleven colour themes, applied at once. Fuji morning is the default.

![All themes](img/themes.png)

**About** shows the version. These settings apply to every project.

<div class="chapter"></div>

## 18. Using SampleSlicerX in a DAW

SampleSlicerX follows the DAW's tempo and position. A tempo change restretches the loops about 0.2 s after it settles. While the DAW is stopped, Play or Space runs the plugin on its own. It takes MIDI in and sends none out.

### Automatable parameters

| ID | Name | Range | Default |
|---|---|---|---|
| `gate` | Gate | 0 to 100 % | 100 % |
| `nudge` | Nudge | 0 to 100 % | 0 % |
| `chance` | Chance | 0 to 100 % | 100 % |
| `tight` | Tight | −1 to +1 | 0 |
| `rndPitch` | Rnd Pitch | 0 to 24 st | 0 |
| `pitchScale` | Pitch Scale | Chromatic to Octaves, Custom | Octaves |
| `scaleNotes` | Custom Scale Notes | 1 to 4095 (note mask) | 4095 |
| `bipolar` | Pitch Up And Down | on / off | on |
| `gain` | Output | −48 to +12 dB | 0 dB |
| `play` | Play | on / off | off |
| `midiOnly` | MIDI Only | on / off | off |
| `bpm` | Internal BPM | 40 to 240 | 130 |
| `bus1Return` | Bus 1 Return | 0 to 100 % | 100 % |
| `bus2Return` | Bus 2 Return | 0 to 100 % | 100 % |

Use your DAW's automation lanes to fade either effect return. At 100 % you hear the level set on the Effects tab. At 0 % the return is silent and the effect keeps running. Changes take 5 ms. The dry signal and MIDI notes keep their levels. Drag Audio uses the current values throughout the render.

### What the project saves

The project holds the parameters above, the loops themselves (as 24-bit FLAC, so the original files are not needed) with their settings and markers, the pattern, key map, effects, guide and global Pitch.

**Clear All** in the footer resets all of that. It does not reset the parameters.

<div class="chapter"></div>

## 19. Shortcuts

| Where | Gesture | Action |
|---|---|---|
| Window | Space | Play or stop while the DAW is stopped |
| Window | Ctrl + Z / Ctrl + Y | Undo / redo (Ctrl + Shift + Z redoes too) |
| Any value | Shift + drag | Fine |
| Any value | Double-click | Default |
| Any value | Right-click | Type it |
| Circle | Drag a dot | Place the slice |
| Circle | Drop a file | Replace the loop |
| Sequence | Right-click | Lock |
| Sequence | Double-click | Cut a cell, or add one in a gap |
| Sequence | Ctrl + drag a cell | Copy it |
| Sequence | Ctrl + drag a handle | Every cell |
| Sequence | Alt + drag `<>` | Slide every cell |
| Sequence | Delete | Remove the cell |
| Slice strip | Double-click | Add or remove a marker |
| Slice strip | Delete | Remove the selected marker |
| Lane, strip | Wheel / Shift + wheel | Zoom / scroll |
| Keyboard | Right-click | Clear the key |
| Shaper | Click / double-click | Add / remove a point |

<div class="chapter"></div>

## 20. FAQ

#### I hear nothing.

Check MIDI only, Chance, mute and solo, Out, the chain levels and cell gain. In a DAW, make sure the DAW or the plugin's Play is running.

#### Space does not start playback.

Click inside the plugin window first. While the DAW plays, Space belongs to the DAW.

#### The slices are in the wrong places.

Change Sensitivity or Min Gap and press Apply Slicing, or try RMS or Grid. Then fix single slices in the slice strip.

#### The loop plays at double or half speed.

Press ÷2 or ×2 in Loop settings, or right-click the Tempo box and type the tempo.

#### The loops sound out of tune.

Check each loop's Key in Loop settings. All loops follow the first one.

#### A file does not load.

It must be an audio file between 512 samples and 120 seconds. The library footer says what failed.

#### My bus sends disappeared.

The top-bar Randomize clears them. Lock the cells first, or use Slices.

#### CPU use is high.

Use Hall or Plate in place of Convolve, and turn off Animations.

<div class="chapter"></div>

## 21. Bug Reports and Licences

Report problems at <https://github.com/toshy197/SampleSlicerX/issues> with the version (Settings → About), your DAW, what you did and what happened. A file or screenshot helps.

- JUCE: AGPLv3 or a commercial JUCE licence.
- Signalsmith Stretch and Signalsmith Linear: MIT.
- Inter, Pixelify Sans and Departure Mono fonts: SIL Open Font License 1.1 (licence files in the VST3 under `Contents/Resources`).
- VST is a trademark of Steinberg Media Technologies GmbH.
