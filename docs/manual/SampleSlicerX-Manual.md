<!-- SampleSlicerX User Manual. Source for the GitHub page and the PDF (build-manual.ps1). -->

<div class="cover">

# SampleSlicerX

**User Manual**

Version 1.12.0 · December 2026

Loop slicer and pattern sampler · VST3 and Standalone · Windows

</div>

## Contents

1. [Overview](#1-overview)
2. [Requirements and Installation](#2-requirements-and-installation)
3. [Quick Start](#3-quick-start)
4. [The Interface](#4-the-interface)
5. [General Controls](#5-general-controls)
6. [Top Bar](#6-top-bar)
7. [Loading Loops and the Sample Library](#7-loading-loops-and-the-sample-library)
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
19. [Shortcut and Mouse Reference](#19-shortcut-and-mouse-reference)
20. [Specifications and Limits](#20-specifications-and-limits)
21. [FAQ and Troubleshooting](#21-faq-and-troubleshooting)
22. [Bug Reports, Credits and Licences](#22-bug-reports-credits-and-licences)

<div class="chapter"></div>

## 1. Overview

SampleSlicerX cuts loops into slices and lets you arrange those slices on a step grid.

You load up to four loops. SampleSlicerX finds the hits in each loop, detects its tempo and key, stretches it to your project tempo and pitches it into the key of the first loop. Every slice appears as a dot on the loop's circle. A pattern then places slices on the grid, and you shape each step: its length, gate, fades, pitch, repeats, level and effect sends.

When the sequence sounds right, drag it from the plugin onto a track in your DAW. It arrives as a WAV file with the effects printed in.

#### What is in the box

- Up to **4 loops**, each with up to **288 slices**.
- Five slicing modes: **Transient**, **RMS**, **Fixed**, **Grid** and **One Shot**.
- A step **Sequence** of 1 to 8 bars with 31 rhythm presets and 40 slice patterns, plus Randomize.
- A **Keyboard** that plays slices from MIDI notes.
- Five **Performance** macros that add movement: Gate, Nudge, Chance, Tight and Rnd Pitch.
- **Effects** on three chains (Bus 1, Bus 2, Master) with four slots each and eight effect types.
- Built-in **Guide Drums** to chop against, with a sidechain-style Duck.
- **Drag Audio to DAW**: the sequence rendered to a 32-bit float WAV.

No samples ship with the plugin. Everything you hear comes from your own files, apart from the synthesised guide drums.

### Signal flow

![Signal flow](img/signal-flow.png)

1. Every hit from the sequence plays **dry**.
2. A cell with **BUS 1** or **BUS 2** turned on also sends a copy to that bus. The send is parallel: the bus adds its effect on top of the dry sound.
3. Each bus output is multiplied by its **Level** and added to the dry sum.
4. The sum goes through the **Master** chain and Master Level.
5. The **guide Duck** lowers the result on each guide kick.
6. The **guide drums** are added. They never pass through an effect.
7. **Out** sets the final level.

Notes played from MIDI (the Keyboard tab) skip the buses and go straight to Master.

<div class="chapter"></div>

## 2. Requirements and Installation

### Requirements

- Windows 10 or 11, 64-bit.
- A host that loads **VST3** plugins, or the **Standalone** app.
- SampleSlicerX is built and maintained for Windows only. There is no macOS or Linux version.

### Installing the VST3

1. Unzip `SampleSlicerX-v1.12.0-Windows-VST3.zip`.
2. Copy the folder `SampleSlicerX.vst3` into `C:\Program Files\Common Files\VST3`.
3. Start your DAW and rescan plugins if it does not find SampleSlicerX by itself.
4. SampleSlicerX loads as an **instrument** (a synth): it takes MIDI in and produces audio.

### The Standalone app

`SampleSlicerX.exe` runs without a DAW. Choose your audio device in the app's own audio settings. Without a DAW there is no host tempo, so the Standalone shows a **tempo box** under the Play button (see [Top Bar](#6-top-bar)).

### Upgrading from Chopcorn or ChopShop

SampleSlicerX was called **ChopShop** up to 1.6 and **Chopcorn** from 1.7 to 1.10.

- Delete the old `ChopShop.vst3` or `Chopcorn.vst3` from your VST3 folder. All three names share the same plugin ID, so keep only one.
- On first start, SampleSlicerX copies your old settings folder (`%APPDATA%\Chopcorn`, or `%APPDATA%\ChopShop` if there is no Chopcorn folder) to `%APPDATA%\SampleSlicerX`. The old folder is left untouched.
- A theme that no longer exists (Koke, Ruri, Plum ember, Leaf blur) opens as Fuji morning.

### Files SampleSlicerX keeps

| Location | What it holds |
|---|---|
| `%APPDATA%\SampleSlicerX\SampleSlicerX.settings` | Interface size, theme, Animations on/off |
| `%APPDATA%\SampleSlicerX\folder.txt` | Your Sound Lib folder |
| `%APPDATA%\SampleSlicerX\library.xml` | Cache of the library analysis (tempo, key) |
| Your DAW project | Everything else, including the loops themselves (see [Using SampleSlicerX in a DAW](#18-using-sampleslicerx-in-a-daw)) |
| `%TEMP%\SampleSlicerX_*.wav` | Files made by Drag Audio to DAW. They are not deleted automatically. |

### Uninstalling

Delete `SampleSlicerX.vst3` from the VST3 folder and, if you like, the folder `%APPDATA%\SampleSlicerX`.

<div class="chapter"></div>

## 3. Quick Start

This walk-through goes from an empty plugin to audio in your DAW.

1. **Add SampleSlicerX** to an instrument track in your DAW.
2. **Load a loop.** Click **Choose a loop** in the middle of the screen, then **Choose folder** and pick the folder that holds your loops. Click **Add** on a loop. You can also drop an audio file from Explorer onto the window.
3. **Look at the circle.** The loop appears as a circle. Each small dot on it is a slice. Point at a dot to see the slice's number and length; click it to hear it.
4. **Check the slicing.** Click the circle to open **Loop settings**. If the hits are not where you expect, move **Sensitivity** and press **Apply Slicing**. Click the stage beside the panel to go back.
5. **Pick a pattern.** On the **Sequence** tab, open the pattern chooser (left of the toolbar) and click a rhythm. The slices fill the grid.
6. **Press Space** (or the Play button at the top) to hear the sequence. In a DAW, you can also just press play in the DAW.
7. **Randomize.** Press **Randomize** at the top for a new pattern with new slices. **Slices** keeps the rhythm and changes only the slices.
8. **Edit a cell.** Click a cell to select it. Drag its edges to change its length, its top handles for fades, and the small triangle at the bottom for its gate. The bar under the lane sets its pitch, repeats, gain and bus sends.
9. **Add effects.** Turn on **BUS 1** for a few cells: by default Bus 1 holds a delay and Bus 2 a reverb. Open the **Effects** tab to change them.
10. **Add a guide drum** from the **Guide** menu at the top right, to hear your chops against a beat.
11. **Drag Audio to DAW.** Drag the button at the top left onto an audio track in your DAW. The sequence lands there as a WAV file, with its effects.

<div class="chapter"></div>

## 4. The Interface

![The main screen](img/interface-main.png)

1. **Top Bar** – drag-out, settings, transport, Randomize, tempo, guide drums, global pitch and output. See [Top Bar](#6-top-bar).
2. **Loop column** – name, tempo, key and slice count of the loop under the pointer (or of the first loop), and how many loops are loaded.
3. **Circles** – one circle per loop, one dot per slice. See [The Circles](#8-the-circles).
4. **Performance** – five macros that add variation to every step. See [Performance Macros](#11-performance-macros).
5. **Lower panel** – shows the **Sequence**, **Keyboard** or **Effects** tab.
6. **Footer** – the tabs, the wordmark, **Undo**, **Redo** and **Clear All**.

### Loop settings mode

Clicking a circle switches the whole window into **Loop settings** for that loop.

![Loop settings mode](img/interface-loop-settings.png)

1. **The loop's circle**, alone, on the left.
2. **The loop settings panel**. See [Loop Settings](#9-loop-settings).
3. **The slice strip** replaces the lower panel. See [The Slice Strip](#10-the-slice-strip).
4. **Fold tab** – closes Loop settings.

In this mode the Performance macros and the loop column are hidden, and no footer tab is shown as selected. Clicking a footer tab, the fold tab, or the stage outside the panel takes you back.

### Window size

The interface is drawn at 1280 × 760 points and scales as a whole:

- **Settings → Display → Interface size** sets 50 % to 300 % in fixed steps. This size is remembered.
- The **corner** at the bottom right resizes the window freely between 50 % and 300 %, keeping the shape. This size is **not** remembered.

<div class="chapter"></div>

## 5. General Controls

These rules hold everywhere in SampleSlicerX.

### Value controls (knobs, rings, boxes)

| Action | Result |
|---|---|
| Drag up or right | Increase the value |
| Drag down or left | Decrease the value |
| **Shift** + drag | Fine adjustment: four times slower |
| Double-click | Back to the default value |
| Mouse wheel | One step per notch (a semitone, a repeat, a grid size), or 1 % of the range for continuous values |
| Hover | Shows the value |

**Bar sliders** (for example Sensitivity, Volume, Duck) jump to where you click and follow the mouse. Shift has no effect on them. Double-click still resets them.

### Popovers

Panels such as Patterns, Rnd / Clear, Guide and Settings open over the screen. Click anywhere outside one, or its **×**, to close it. Only the Sample Library darkens the screen behind it.

### Tooltips

Most controls explain themselves when you rest the pointer on them. This manual quotes many of those tooltips.

### Modifier keys in the Sequence

- **Ctrl** applies a change to **every unlocked cell**: a fade, curve or gate handle, a bus chip, or a value in the cell bar.
- **Alt** on the **<>** tab slides the audio of every cell together.

### Undo and Redo

- The **Undo** and **Redo** buttons in the footer step through the last **60** actions. They are greyed when there is nothing to undo or redo.
- There is **no keyboard shortcut** for undo or redo.
- One drag is one step, however long it lasts. Each wheel notch is its own step.
- **Not undoable:** the Performance macros, Out, MIDI only, the tempo box, the Rnd Pitch scale, and the guide drum settings. These are plugin parameters (your DAW can automate most of them) or guide settings.

### Keyboard keys

| Key | Where | Result |
|---|---|---|
| **Space** | Anywhere in the window | Play / stop the sequence, while the DAW is stopped. While the DAW plays, Space goes to the DAW. Text boxes keep Space for typing. |
| **Delete** or **Backspace** | Sequence lane | Delete the selected cell and select the next one |
| **Delete** or **Backspace** | Slice strip | Remove the selected slice's marker (slice 1 has none) |
| **Enter** | Slice start box | Apply the typed time |
| **Esc** | Slice start box | Cancel typing |

The window takes the keyboard when you click in it.

### Dropping files

Drag audio files from Explorer onto the window:

- **Onto a circle:** the first file replaces that loop.
- **Anywhere else:** the files fill the free loop slots in order. Files beyond four loops are ignored.

Accepted: **WAV, AIFF, FLAC, OGG and MP3** (MP3 is decoded by Windows). A loop must be at least 512 samples and at most **120 seconds** long. Mono files play on both sides.

### Things that happen without asking

Three actions do not ask for confirmation. You can undo each of them.

- **Clear All** in the footer.
- The **trash** icon in Loop settings.
- **Clear Sequence** in the Rnd / Clear panel.

Only the trash icon on a circle's tool strip asks first.

<div class="chapter"></div>

## 6. Top Bar

![Top bar](img/topbar.png)

1. **Drag Audio to DAW**
2. **Passes menu** (chevron)
3. **Settings** (gear)
4. **Sound Lib**
5. **Play / Pause**
6. **Randomize**
7. **Samples**
8. **Slices**
9. **Tempo**
10. **MIDI only**
11. **Guide**
12. **Pitch**
13. **Out**

### 1 · Drag Audio to DAW

Drag this button onto a track in your DAW. After you move about 6 pixels, SampleSlicerX renders the sequence with its effects and hands the DAW a WAV file.

> "Drag onto a track in your DAW: the sequence with its effects as a WAV file. Right-click or the arrow: how many passes."

- With more than one pass chosen, the label reads **Drag to DAW ×N**.
- **Right-click** the button for the passes menu (same as the chevron).
- With no loop or no cells, the button is faded and renders nothing.
- Full details: [Drag Audio to DAW](#16-drag-audio-to-daw).

### 2 · Passes menu

Chooses how many times the pattern is rendered: **1 pass**, **2 passes**, **4 passes** or **8 passes**. The choice lasts while the plugin window is open.

### 3 · Settings

Opens the Settings panel: interface size, Animations, theme and version. See [Settings](#17-settings).

### 4 · Sound Lib

Opens the [Sample Library](#7-loading-loops-and-the-sample-library) to load a loop into the first free slot. With four loops loaded it does nothing; use **Replace** on a circle instead.

### 5 · Play / Pause

Starts and stops SampleSlicerX's own transport.

> "Play the sequence when the DAW is stopped"

- Shows a triangle when stopped and a pause sign while running.
- It is also lit while the DAW plays.
- When the DAW starts, the internal Play turns off. Press it again after the DAW stops.
- A project saved with Play on does not start by itself when it opens.
- **Space** does the same while the DAW is stopped.

### 6 · Randomize

> "A new pattern with new slices"

- Picks a random preset of the same kind as the current one (a rhythm or a slice pattern).
- Sets the length to 1 or 2 bars, unless the length is locked or a cell is locked.
- Clears the cells' fades, gates, repeats, pitch, gain and bus sends, then adds random fades (35 % chance), gates (35 %) and repeats (30 %).
- **Locked cells** stay as they are.

### 7 · Samples

> "Replace every loop with another one from your library"

Swaps each loaded loop for another file from your Sound Lib folder. The sequence and effects stay. One press is one undo step.

### 8 · Slices

> "New slices, same rhythm"

Gives the cells new slices and keeps the rhythm and its repetition structure. Locked cells keep theirs.

### 9 · Tempo

- **In a DAW:** shows the host tempo, for example **130 BPM**. It cannot be edited; SampleSlicerX follows the DAW.
- **Without a host tempo (Standalone):** a tempo box.

| Tempo box | |
|---|---|
| Range | 40 – 240 BPM |
| Default | 130 BPM |
| Drag | whole BPM |
| Shift + drag | tenths of a BPM |
| Wheel | 1 BPM per notch |
| Double-click | 130 BPM |

> "Tempo while no DAW sets one: drag, Shift for tenths, or use the wheel. Double-click for 130"

You cannot type a tempo.

### 10 · MIDI only

> "Only MIDI notes play: the sequence stays silent when the DAW or Play runs. Drag Audio still renders the sequence."

Use it when you play slices from a MIDI clip on the [Keyboard](#13-keyboard) and do not want the sequence on top. It is a plugin parameter, saved with your project.

### 11 · Guide

Shows the current guide drum and opens the [Guide Drums](#15-guide-drums) panel.

### 12 · Pitch

Transposes **every loop**, in semitones.

| | |
|---|---|
| Range | −12 to +12 st |
| Default | 0 st |
| Drag | 24 steps over 200 px |
| Wheel | 1 st per notch |

> "Pitch of every loop, in semitones; the key it lands in shows below"

The line under the dial shows the key you end up in, for example **E Min** or **F# Maj +3**. While you drag it shows the shift, for example **+3 st**. Pitch is saved in the project and is undoable.

### 13 · Out

The output level of the plugin.

| | |
|---|---|
| Range | −48 to +12 dB, in 0.1 dB steps |
| Default | 0.0 dB |

> "Output level"

Out is a plugin parameter. It applies after everything else, the guide drums included.

<div class="chapter"></div>

## 7. Loading Loops and the Sample Library

### Ways to load a loop

| Way | Loads into |
|---|---|
| **Choose a loop** (empty screen) | The first slot |
| **Sound Lib** (top bar) | The first free slot |
| **Add a sample** (the + circle beside the circles) | The first free slot |
| **Replace** on a circle's tool strip, or in Loop settings | That loop's slot; the sequence and effects stay |
| Dropping files from Explorer | See [Dropping files](#dropping-files) |

### The Sample Library

![Sample Library](img/library.png)

1. **Search** – filters the list as you type ("Search sounds").
2. **Open file** – loads one file from anywhere on your disk ("Open a loop").
3. **Choose folder** – picks your loop folder. Its tooltip shows the current path.
4. **Close** – closes the library and stops the preview.
5. **Categories** – **All sounds**, then one row per sub-folder of your loop folder, each with a count. Click a row to show only that category.
6. **Preview** – plays or stops the loop.
7. **Name, Tempo, Key** – the detected tempo and key. **...** means the file is still being analysed; **—** means no key was found.
8. **Waveform** – a picture of the loop.
9. **Add** – loads the loop and closes the library. **Added** means this exact file is already loaded.
10. **Stretch previews to project BPM** – previews play at the project tempo. On by default.

#### More details

- **Double-click a row** to load it, the same as Add.
- The list scrolls with the mouse wheel or its scrollbar.
- Sub-folders of your loop folder become **categories**.
- The folder is remembered for every project (in `folder.txt`) and is also saved in the project.
- The footer shows **N sounds · M folders**.
- If a file cannot be loaded, the footer says so in the warning colour for four seconds:
  *Could not load "file": not audio, too short, or longer than 120 s*.
- With no folder chosen, the library says: *No folder yet. Pick one with your own loops: sub-folders become categories.*
- **Stretch previews to project BPM** lasts while the plugin stays loaded.

### What happens when a loop loads

1. The loop is sliced with the current slicing mode of that slot (Transient for a new slot).
2. Its **tempo** is detected. SampleSlicerX assumes the loop is 1, 2, 4, 8 or 16 bars of 4/4 and picks the tempo nearest 130 BPM within 70–180 BPM. If that fails, it uses 120 BPM.
3. Its **key** is detected.
4. The loop is **time-stretched** to the project tempo (if Timestretch is on) and **pitched** to the key of the first loop.

Each of these can be corrected in [Loop Settings](#9-loop-settings).

<div class="chapter"></div>

## 8. The Circles

![The circles](img/circles.png)

1. **Circle** – one per loop.
2. **Slice dot** – one per slice.
3. **Lines** – join the slices the sequence uses, in the order they play.
4. **Tool strip** – appears when you point at a circle.
5. **Name box** – the loop's name, tempo and key.
6. **Add a sample** – loads another loop.

### Layout

- 1 or 2 loops: circles side by side.
- 3 loops: a triangle.
- 4 loops: a 2 × 2 grid.

Corner brackets frame the group.

### Dots

- Each slice is a small hollow dot, spread over the circle.
- Slices used by the sequence are **bright**. Lines join them in the order the cells play them.
- The slice that is sounding right now gets a **ring**.
- On a muted loop the dots are faded.

### Mouse

| Action | Result |
|---|---|
| Point at a dot | Highlights it and shows *name · Slice N · 0.20 s* |
| Click a dot | Plays the slice |
| Drag a dot | Drag the slice onto a sequence cell, an empty step, or a keyboard key |
| Click the circle (not on a dot) | Opens [Loop settings](#9-loop-settings) for that loop |
| Point at the circle | Shows the tool strip and the name box |

### The tool strip

| Icon | Tooltip | Action |
|---|---|---|
| ⇄ | Replace sample | Opens the library to replace this loop. The sequence and effects stay. |
| **S** | Solo | Hear only this loop (lit while on) |
| **M** | Mute | Silence this loop (lit while on) |
| Trash | Delete loop | Asks first, see below |
| Sliders | Loop and slice settings | Opens Loop settings |

**Deleting a loop.** The strip turns into **Delete "name"?** with **Cancel** and **Delete**. Moving the pointer off the circle cancels the question.

### Add a sample

The **+** circle beside the group loads another loop into the first free slot.

> "Load another loop, up to four: from the Sound Lib, or drop a file outside the circles"

It shows only with 1 to 3 loops loaded.

### The loop column

The left side of the stage describes the loop under the pointer, or the first loop if you point at none:

- **LOOP 0N** and the loop's name
- **tempo / key**, for example *120 BPM / G# Min* (the key shows **-** when unknown)
- a coloured dot, the slice count and the slicing mode
- the hint *Drag a slice to the sequence or keyboard*
- **0N / 04 LOOPS**

### With no loops

The stage shows two empty rings, the button **Choose a loop** (opens the library) and the words **OR DROP YOUR OWN**.

<div class="chapter"></div>

## 9. Loop Settings

Click a circle, or the sliders icon on its tool strip, to open Loop settings.

![Loop settings panel](img/loop-panel.png)

1. **Name and summary** – the loop's name, then *tempo · key*. When the loop is pitched to match the first loop's key, the shift is added, for example *· +3 st*.
2. **Replace** – "Replace this loop, keeping the sequence and the effects".
3. **S / M** – solo and mute.
4. **Trash** – "Remove this loop". Removes it **at once, without asking**. Undo brings it back.
5. **Close** (×).
6. **Play** – "Play the loop; click again to stop".
7. **Waveform** – the loop with its slices. Click it to fold or open the Slice Settings below.
8. **Pitch, Gain, Tempo, ÷2, ×2**
9. **Timestretch**
10. **Key** – root, Minor / Major, **Auto** and the detected key.
11. **Slice Settings** header – fold chevron and a summary of the pending result, for example *Transient · 8 Slices*.
12. **Mode tiles** and **Drum**.
13. **Mode rows** – the settings of the chosen mode.
14. **Range**, **Clear** and **De-click**.
15. **Apply Slicing**.

### Two kinds of settings

- **Loop fields** (Pitch, Gain, Tempo, ÷2, ×2, Timestretch, Key, S, M, Drum) take effect **at once**. Each change is undoable.
- **Slicing settings** (mode, Sensitivity, Min Gap, Slices, Grid, Range, De-click) are **pending**. The summary and the slice count update as you move them, but the loop is not resliced until you press **Apply Slicing**.

### Loop fields

| Control | Range | Default | Notes |
|---|---|---|---|
| **Pitch** | −24 to +24 st, steps of 1 | 0 st | This loop only, on top of the global Pitch and the key matching |
| **Gain** | −24 to +12 dB, steps of 0.5 | 0 dB | This loop's level |
| **Tempo** | 40 – 240 BPM, steps of 0.1 | detected | Double-click sets **120 BPM**, not the detected tempo. Drag range 600 px. |
| **÷2** | | | "Halve the tempo: the loop counts as twice as long in beats" (down to 20 BPM) |
| **×2** | | | "Double the tempo: the loop counts as half as long in beats" (up to 400 BPM) |
| **Timestretch** | on / off | on | "Timestretch: the loop follows the project tempo without changing pitch" |

**When to use ÷2 and ×2.** Tempo detection can land on half or double the real tempo. If a loop plays twice as fast or twice as slow as it should, press ÷2 or ×2.

**Timestretch off.** The loop plays at its own speed and pitch, whatever the project tempo.

### Key

| Control | Values | Notes |
|---|---|---|
| **Root** | Unknown, C, C#, D … B | "Key of this loop. The other loops are pitched to match the first one." Shows **-** when unknown. |
| **Minor / Major** | Minor, Major | |
| **Auto** | | "Use the detected key". Lit while the key equals the detected key. |
| **Detected** | | Shows *Detected key*, or *Detected: G# Min* when you have set another key |

**Key matching.** The first loaded loop sets the key. Every other loop is pitched to it by the shortest way, at most 6 semitones up or down. A major key counts as its relative minor, so C Major and A Minor need no shift. A loop with an unknown key is not shifted.

### Slice Settings: the modes

| Mode | How it cuts | Use it for |
|---|---|---|
| **Transient** | At each sudden rise in energy | Drums, plucks, chops, anything with clear hits |
| **RMS** | Where the level rises past a threshold | Material with softer attacks |
| **Fixed** | Into equal parts | Pads, textures, glitchy cuts |
| **Grid** | On note values at a tempo | Loops cut in time with the beat |
| **One Shot** | One slice over the whole range | A single hit or phrase |

#### Transient

![Transient](img/slice-transient.png)

- **Sensitivity** (bar) – more to the right finds more hits. Default in the middle; double-click resets. The box beside it shows how many slices you will get, for example **8 Slices**.
- **Min Gap** – the shortest slice Transient makes: **Off**, **1/32**, **1/16**, **1/8** or **1/4** (note values at the loop's tempo). "Off" still keeps slices at least 30 ms apart.

Transient detection may miss soft, legato onsets. Add a marker by hand in the [slice strip](#10-the-slice-strip) if it does.

#### RMS

- **Sensitivity** and the slice count, as in Transient. *Level-based slice detection.*

#### Fixed

![Fixed](img/slice-fixed.png)

- **Slices** (bar) – 1 to 288 equal slices. Default 16. *Equal-length slices.*

#### Grid

![Grid](img/slice-grid.png)

- **BPM** – 40 to 240 BPM. It shows the loop's tempo until you change it. Double-click sets 120.
- **Note** – **1/4**, **1/8**, **1/16** or **1/32**. Default 1/8. *Tempo-synced slice boundaries.*

#### One Shot

- *One continuous slice across the selected range.*

#### Drum (switch, beside the tiles)

> "Drum: each hit rings on to the end of its slice, keeping its whole tail, instead of stopping with its cell; the next hit still cuts it. Works with every slicing mode, no Apply needed."

Turn it on for drum loops whose tails should not be cut short by short cells.

### Rows for every mode

| Control | Range | Default | Notes |
|---|---|---|---|
| **Range – From** | 0 to the end, in seconds | 0 s | "Where slicing starts; drag, or move the handle under the waveform". Double-click: 0 s. |
| **Range – To** | From + 0.05 s to the end | the end | "Where slicing ends". Double-click: the end. |
| **Clear** | | | Resets the range to the whole loop |
| **De-click** | 0 – 30 ms, steps of 0.5 | 3 ms | A short fade at each slice edge, against clicks |

The range lets you slice only part of a loop: everything outside it is left out.

### Apply Slicing

Reslices the loop with the pending settings. It is one undo step.

Reslicing renumbers the slices. Cells keep their slice numbers, so they may play different audio afterwards. A number past the new slice count wraps round.

When you **replace** a loop, the new loop keeps the slicing mode, but its range and Grid BPM start fresh.

<div class="chapter"></div>

## 10. The Slice Strip

In Loop settings, the lower panel shows the whole loop with its slices.

![Slice strip](img/slice-strip.png)

1. **Title** – *name · N Slices · length*.
2. **Slice start box** – appears when a slice is selected: *Slice N starts at [ ] s*.
3. **Range handles ‹›** – the start and end of the slicing range.
4. **Slices** – each in its own colour. The selected slice is outlined.
5. **Markers** – the line at the start of each slice.
6. **View bar** – shows which part of the loop is in view.
7. **Hint** – the gestures, and on the right *Full loop* or the time span in view.
8. **Fold tab** – "Close the loop settings".

### Mouse

| Action | Result |
|---|---|
| Click a slice | Select it and play it |
| Drag a marker | Move the start of that slice. The new position applies when you release (one undo step). Slices stay at least 256 samples long. |
| Drag a range handle ‹› | Change the pending range From / To (press **Apply Slicing** to use it) |
| Double-click the waveform | Add a marker there, or remove the marker within 5 px. At most 288 slices. |
| Wheel | Zoom in or out around the pointer (down to 2048 samples in view) |
| Shift + wheel, or a sideways wheel | Scroll |
| Click or drag the view bar | Move the view |

The pointer turns into ↔ over a marker or a handle.

### Keys

- **Delete** or **Backspace** removes the selected slice's marker (merging it with the slice before). Slice 1 has no marker.

### Typing a start time

> "Where the selected slice starts, in seconds (or type ms). Enter applies."

- Type seconds (`1.25`) or milliseconds (`1250 ms`). A comma works as the decimal sign.
- **Enter** applies. **Esc**, or clicking elsewhere, cancels.

Moving markers here does **not** need Apply Slicing: the change is made at once. Pressing Apply Slicing later replaces hand-made markers with a fresh detection.

<div class="chapter"></div>

## 11. Performance Macros

Five knobs at the bottom right of the stage change how every step plays. They are plugin parameters, so your DAW can automate them. They are not undoable.

![Performance macros](img/macros.png)

1. **Gate**
2. **Nudge**
3. **Chance**
4. **Tight**
5. **Rnd Pitch**
6. **...** – the Rnd Pitch scale panel.

| Knob | Range | Default | Shown as |
|---|---|---|---|
| **Gate** | 0 – 100 % | 100 % | 75% |
| **Nudge** | 0 – 100 % | 0 % | 12% |
| **Chance** | 0 – 100 % | 100 % | 100% |
| **Tight** | −100 % to +100 % | 0 (off) | 0%, OUT 30%, IN 30% |
| **Rnd Pitch** | 0 – 24 st | 0 st | ±7 st, or +7 st when up only |

Drag, Shift-drag, the wheel and double-click work as described in [General Controls](#5-general-controls).

### Gate

> "Gate: how much each step's gate setting counts. At 0% every slice plays at full length."

Scales the gate you set on each cell. At 100 % each cell's gate applies fully.

### Nudge

> "Nudge: chance that a step plays a different slice. Up to 75% it takes a neighbouring slice, above that any slice."

Up to 75 % the replacement is a neighbouring slice of the same loop. Above 75 % it can be any slice of any loop.

### Chance

> "Chance: how likely each step is to play. Turn it down to drop hits at random."

### Tight

> "Tight: left of centre ends slices early with a fade out, right of centre fades them in. Centre is off."

- Left of centre reads **OUT n%**: each hit ends early with a fade out.
- Right of centre reads **IN n%**: each hit fades in.
- The arc grows from the centre.
- Tight is drawn on the cells: their fade handles move with it. A cell's own fade handle then sets that cell's share on top of Tight.

### Rnd Pitch

> "Rnd Pitch: moves each step's pitch by a random amount. Pick the scale with the ... button."

Each step gets a random pitch, up to the amount shown, chosen from the notes of the scale below.

### Random but repeatable

Chance, Nudge and Rnd Pitch decide from the position in the song, not from a dice roll each time. The same bar always plays the same way, and Drag Audio to DAW renders exactly what you heard there.

### The Rnd Pitch scale panel

Click **...** above the knobs.

![Rnd Pitch scale](img/scale.png)

1. **±** – "Pitch up and down" (default).
2. **+** – "Pitch up only".
3. **Scales** – Chromatic, Major, Minor, Dorian, Phrygian, Lydian, Mixolydian, Harm. Minor, Maj Penta, Min Penta, Blues, Fifths, Octaves. The default is **Octaves**.
4. **Root and scale** – *ROOT E*, and *scale · click notes to customize*.
5. **Note keyboard** – one octave from the project's key. Click a note to add it to or remove it from the scale. Any change makes the scale **Custom** (the title then reads *Rnd Pitch – Custom*). The last note cannot be removed.

*Custom note mask follows the loop key*: a custom scale moves with the key.

The direction, scale and custom notes are plugin parameters (*Pitch Up And Down*, *Pitch Scale*, *Custom Scale Notes*).

<div class="chapter"></div>

## 12. Sequence

The Sequence tab is where the slices are arranged.

![Sequence tab](img/sequence.png)

1. **Toolbar**
2. **Lane** – the cells on the grid.
3. **Playhead**
4. **View bar**
5. **Title and hint** – what is selected, and the gestures.
6. **Cell bar** – settings of the selected cell.
7. **Status** – *● PLAYING* or *STOPPED*.

### The toolbar

![Sequence toolbar](img/sequence-toolbar.png)

1. **Pattern chooser**
2. **‹ ›** previous / next pattern
3. **Randomize pattern** (sparkle)
4. **Swing**
5. **Shift ‹ Grid / Slice ›**
6. **÷2 / ×2**
7. **Bars**
8. **Grid**
9. **Time signature**
10. **Lock**
11. **Grid settings** (sliders icon)
12. **Rnd / Clear**

**1 · Pattern chooser** – shows the pattern's name (or *Choose…*) and opens the [Patterns panel](#the-patterns-panel). "Patterns: rhythms and slice patterns to pick from".

**2 · ‹ ›** – "The previous pattern in the Patterns list" / "The next pattern in the Patterns list". The list wraps round.

**3 · Randomize pattern** – "Randomize: another pattern of the kind shown (a rhythm or a slice pattern), with new slices".

**4 · Swing** – 0 to 100 %, default 0 %. "Swing: every second grid step comes late".

**5 · Shift ‹ Grid / Slice ›** – the arrows move the sequence by one; the middle switches what moves.

- **Grid**: "the whole sequence moves one grid step".
- **Slice**: "the rhythm stays, the slices move one cell along".

**6 · ÷2 and ×2**

- **÷2** – "Double speed: everything twice as fast, in half the bars", or "…played twice in the bar" when the pattern is one bar.
- **×2** – "Half speed: twice as long".
- They are greyed when they cannot work: ÷2 when a cell would be shorter than a 1/32 step, ×2 when the pattern would be longer than 8 bars.

**7 · Bars** – 1 to 8 bars, default 1. "Length in bars: more bars repeat the pattern, fewer cut it off. Drag or use the wheel".

**8 · Grid** – the note value of one step: **1/4**, **1/8**, **1/8T**, **1/16**, **1/16T**, **1/32** (T = triplet). Default 1/16. A grid that does not fit a whole number of steps into the bar is refused.

**9 · Time signature** – beats per bar 1 to 16 (default 4) over a note value of 1, 2, 4, 8 or 16 (default 4). The guide drums follow it.

**10 · Lock** – "Lock the length: Randomize keeps the number of bars". Lit when on.

**11 · Grid settings** – "Show or hide the grid settings". Hides Swing through Lock to keep the toolbar tidy.

**12 · Rnd / Clear** – opens the [Rnd / Clear panel](#the-rnd--clear-panel).

### Anatomy of a cell

![A selected cell](img/cell.png)

1. **Waveform** – the audio the cell really plays, from its place in the slice for as long as the cell lasts. If the slice is shorter than the cell, the rest stays empty.
2. **Fade in / fade out handles** – the small squares at the top corners.
3. **Curve handles** – the circles on the fade lines (shown when a fade is longer than 4 %).
4. **<> tab** – slides the audio inside the cell (shown when the cell is at least 34 px wide). A dot beside it means the audio is slid.
5. **Gate triangle** – at the bottom; the part after the gate is darkened.
6. **Lock** – a locked cell shows a lock and a warning tint. A locked gap shows *empty*.

Also on a cell:

- **Slice colour** – a line down the left edge.
- **Tight tail** – the part Tight fades away, dimmed.
- **Tags** – **B1** / **B2** (bus sends), **+n** (pitch), **×n** (repeats).

Only the **selected** cell shows its handles and the <> tab.

### Mouse on the lane

| Where | Action | Result |
|---|---|---|
| Cell body | Click | Select it and hear it, with its pitch, gain and bus sends |
| Cell body | Drag | Move it. Onto another cell: **swap** them. Into a gap: move it there. Locked cells do not move. |
| Cell body | Double-click | **Cut** it at the nearest grid line. The second part plays on from where the first stops, so the sound does not change until you edit a part. (Not on locked, empty or one-step cells.) |
| Cell body | Right-click | Lock / unlock the cell |
| Cell edge | Drag | Change where the cell starts or ends |
| Fade handle | Drag | Fade length. **Ctrl**: every cell. |
| Fade handle | Double-click | No fade. **Ctrl**: every cell. |
| Curve handle | Drag up / down | Fade curve, −1 to +1. **Ctrl**: every cell. |
| Curve handle | Double-click | Straight. **Ctrl**: every cell. |
| Gate triangle | Drag | How much of the cell sounds, 5 – 100 %. **Ctrl**: every cell. |
| Gate triangle | Double-click | 100 %. **Ctrl**: every cell. |
| <> tab | Drag | Slide the audio under the cell. It can reach into the slices before and after. |
| <> tab | **Alt** + drag | Slide every unlocked cell together |
| <> tab | **Ctrl** + drag | Move the slice to another cell, like dragging the body |
| <> tab | Double-click | Back in place. **Alt**: every cell. |
| Empty step | Double-click | Add a cell |
| Empty step | Right-click | Create a locked gap (Randomize will not fill it) |
| Cell or gap | Drop a slice from a circle | On a cell: give it that slice. In a gap: a new cell. |
| Anywhere | Wheel | Zoom around the pointer (down to 4 steps in view) |
| Anywhere | Shift + wheel, or sideways wheel | Scroll |
| View bar | Click or drag | Move the view |

**Tooltips on the lane** say the same in short:

- Body: "Click: hear it · drag: move it (onto a cell: swap) · double-click: cut on the grid · right-click: lock"
- Edges: "Drag: start or end of the cell"
- Fades: "Fade in · Ctrl: every cell · double-click: none"
- Curves: "Drag up or down: fade curve · Ctrl: every cell · double-click: straight"
- Gate: "Gate: how much of the cell sounds · Ctrl: every cell · double-click: all"
- <> tab: "Drag: slide the audio · Alt: every cell together · Ctrl: move the slice · double-click: back in place"
- Empty step: "Double-click: new cell · right-click: lock the gap · or drop a slice from the circles"

**Keys:** Delete or Backspace deletes the selected cell and selects the next.

### Under the lane

- **Title**: *SEQUENCE*; or *SLICE N* (with *· LOOP M* when several loops are loaded); or *LOCKED GAP* / *EMPTY*.
- **Hint**: with nothing selected, *Double-click: cut on the grid or add · right-click: lock · ctrl-drag: every cell · wheel: zoom · shift-wheel: scroll*; with a cell selected, *Drag: move · right-click: lock*.
- **Status**: *● PLAYING* or *STOPPED*.

### The cell bar

Appears under the selected cell and follows it.

![Cell bar](img/cell-bar.png)

1. **BUS 1** – "Send this cell to bus 1 and its effects". **Ctrl+click**: every cell.
2. **BUS 2** – the same for bus 2.
3. **Pitch** – −24 to +24 st, default 0. "Pitch of this cell, in semitones (it also plays faster or slower). Ctrl-drag: every cell"
4. **Repeats** – ×1 to ×8, default ×1. "Repeats: the cell plays its slice this many times, evenly. Ctrl-drag: every cell"
5. **Gate** – 5 to 100, default 100. "Gate: how much of the cell sounds. Ctrl-drag: every cell"
6. **Gain** – −24 to +12 dB, default 0. "Level of this cell. Ctrl-drag: every cell"
7. **Lock** – "Lock: Randomize and Slices leave this cell alone (right-click a cell does the same)"
8. **Shuffle** – "Shuffle: another slice in this cell". It also plays the cell.
9. **Copy** – "Copy this cell onto the next one"
10. **Delete** – "Delete the cell (or the Delete key)"

Cell pitch works like a turntable: a higher pitch also plays the slice faster and shorter.

### The Patterns panel

![Patterns – Rhythms](img/patterns-rhythms.png)

1. **Randomize ✧** – "A new rhythm of the feel in view, or a pattern of the group in view".
2. **Close** (×).
3. **Tabs** – **Rhythms** and **Slice Patterns**.
4. **Feel** – **Straight**, **Dotted**, **Triplet**: each jumps to its section and is lit for the section in view.
5. **Slices** – *Approx. N hits*, 1 to 15, default 8. "How many hits a bar Randomize makes".
6. **Rows** – each pattern's name and its hits drawn as bars. The current one is highlighted.

**Rhythms (31).** A rhythm sets where the hits fall; the slices are chosen for it.

| Feel | Rhythms |
|---|---|
| **Straight** (15) | Four on the Floor, Straight Eighths, Sixteenths, Boom Bap, Backbeat, Amen Roll, Sixteenth Drive, Syncopated, Offbeat, Half Time, Breakbeat, Gallop, Sparse, Stutter End, Two Bar Drop |
| **Dotted** (8) | Tresillo, Dotted Eighths, Dotted Quarters, Habanera, Dotted Push, Dotted Bounce, Two Bar Roller, Dotted Half |
| **Triplet** (8) | Triplet Quarters, Triplet Eighths, Shuffle, Half-Time Shuffle, Gallop Triplet, Triplet Sixteenths, Triplet Roll, Trap Roll |

Triplet rhythms switch the grid to 1/8T or 1/16T.

On the Rhythms tab, **Randomize** writes a brand-new rhythm of the feel in view with about the number of hits the Slices slider asks for.

![Patterns – Slice Patterns](img/patterns-slices.png)

**Slice Patterns (40).** A slice pattern sets the hits **and** which slice repeats where (shown by colour).

- **Groups**: Spacious, Dotted, Quarters, Eighths, Driving, Syncopated, Tresillo, Broken – five patterns each, named *Group 01* to *Group 05*.
- **Sort**: Complexity, Hits or Slices.
- **Free** (top row) – "Any slice, anywhere": every unlocked cell gets a new slice; the rhythm stays.
- On this tab, **Randomize** picks another pattern of the group in view.

#### Mouse

- Click a row to apply it. The panel stays open, so you can audition patterns one after another.
- The wheel or the scrollbar scrolls the list.
- The panel opens on the current pattern.

### The Rnd / Clear panel

![Rnd / Clear](img/rnd-clear.png)

| Row | Rnd ✧ | Clear |
|---|---|---|
| **Fades** | Random fades and curves. The two toggles choose fades in and/or out (both on by default). | No fades |
| **Gates** | Random gates (25 – 75 % on some cells) | Gate 100 % |
| **Repeats** | ×2 to ×4 on some cells | ×1 |
| **Slice pitch** | Random pitch from the Rnd Pitch scale, direction and range (12 st when the Rnd Pitch knob is at 0) | 0 st |
| **Everything** | **Rnd all ✧**: fades, gates, repeats and pitch (not the buses) | **Clear all**: fades, gates, repeats, pitch, gain and buses |
| **Bus FX** | Each cell has a 20 % chance of BUS 1 and 20 % of BUS 2 | Both off |

**Clear Sequence** removes every cell, locked ones too, **without asking**.

Everything else in this panel leaves locked cells alone.

<div class="chapter"></div>

## 13. Keyboard

The Keyboard tab maps slices to MIDI notes. Play them from a MIDI controller, a MIDI clip in your DAW, or with the mouse.

![Keyboard tab](img/keyboard.png)

1. **Randomize keys** – "Put the slices on the keys in a random order".
2. **Reset keys** – "Back to the slices in order, from the lowest key".
3. **Info line** – the key and slice under the pointer or last played: *C#1 · Slice 2*, *0.27 s · loop name*, the slice's waveform and where it sits in the loop.
4. **Count** – *N / 48 keys assigned* in the four octaves in view.
5. **‹ ›** – "An octave down" / "An octave up".
6. **Note bar** – all 128 MIDI notes. Coloured cells have a slice; held keys light up. The outline shows the four octaves in view.
7. **Keys** – four octaves, 48 keys.

### Keys

- White keys show the slice's waveform, a colour bar, and the note name on each C (otherwise the slice number).
- Black keys show the waveform, the colour bar and the slice number.
- Keys held from MIDI or the mouse light in the warning colour.
- Note names follow FL Studio: **MIDI note 60 is C5**. The keyboard runs from **C0** (note 0) to **G10** (note 127).
- By default the slices sit in order from C0 upwards.

### Mouse

| Action | Result |
|---|---|
| Click a key | Play its slice while the button is held |
| Right-click a key | Clear the key |
| Drop a slice from a circle onto a key | Assign that slice |
| Wheel over the keys | One octave up or down |
| Click or drag on the note bar | Jump there: the octave you click becomes the second octave in view |
| Point at a key | Show its slice in the info line |

### How MIDI notes play

- Notes on **any MIDI channel** play the slice on that key. Velocity sets the level.
- The slice plays until the note ends (with a 5 ms release) or the slice ends.
- Notes play **dry**: bus sends belong to sequence cells. The **Master** chain still applies.
- Turn on **MIDI only** in the top bar to silence the sequence while you play from MIDI.

The octave in view resets to C0 each time the window opens.

<div class="chapter"></div>

## 14. Effects

![Effects tab](img/effects.png)

1. **Chain tabs** – **Bus 1**, **Bus 2**, **Master**.
2. **Level** – the chain's output level.
3. **Effect card** – one per slot, four slots per chain.
4. **Empty slot** – *+ Add effect*.

### Chains and routing

| Chain | Gets | Caption |
|---|---|---|
| **Bus 1** | Cells with **BUS 1** on | WET CHAIN |
| **Bus 2** | Cells with **BUS 2** on | WET CHAIN |
| **Master** | Everything: the dry sum, both buses and MIDI notes | OUTPUT |

- Bus sends are **per cell**. Turn them on in the [cell bar](#the-cell-bar), or with **Rnd / Clear → Bus FX**.
- A send is **parallel**: the cell still plays dry, and the bus adds its processed copy on top. So bus effects behave like send effects in a mixer; set their **Mix** high (a new Delay or Reverb on a bus starts at 100 %).
- A bus with no active effect adds nothing, so its sends do not double the sound.
- MIDI notes from the Keyboard tab never feed the buses.
- The top-bar **Randomize** clears the bus sends of unlocked cells. Lock the cells whose sends you want to keep.
- The tab opens on **Master**.

**Default project:** Bus 1 holds a Delay (Digital, Mix 100 %), Bus 2 a Reverb (Hall, Mix 100 %), and Master is empty.

**Level** – "Chain level". From −inf to +6.0 dB, default 0.0 dB. One per chain.

### The effect card

![Effect card](img/effect-card.png)

1. **Power** – "Effect on / off". Lit when on. An effect switched off passes the sound untouched and starts clean when switched on again.
2. **Name** – click for a menu of the eight effects and **Remove effect**. Picking another effect starts it from its defaults.
3. **Grip** (six dots) – drag the card by its header onto another card of the same chain to move it there. The cards in between shift along by one. Effects cannot move between chains.
4. **‹ Mode ›** – "Previous mode" / "Next mode" step through the modes and wrap round. Click the mode's name for a menu. When the mode changes, a knob keeps its value only if the new mode has a knob of the same name.
5. **Header button** – Sync, LFO sync, Retrig, or the Dynamics chips. Lit means on.
6. **×** – "Remove this effect".
7. **Graph** – the effect's display. Some graphs can be edited with the mouse (see each effect).
8. **Sliders** – small horizontal controls above the knobs.
9. **Knobs** – rings. Point at one, or drag it, to read its value in place of its name.

Slots run **left to right**: slot 1 processes first.

**Adding an effect.** Click an empty slot. The **Add effect** picker lists Delay, Reverb, Dynamics, Distortion, Filter, Glitch, Grains and Shaper. Click beside the buttons to close it.

**Undo.** Changing an effect's type, mode or power, removing or moving it, choosing an impulse, and every knob drag are each one undo step.

### Knobs and sliders on the cards

| Action | Result |
|---|---|
| Drag up / right | Increase. A full turn is 160 px for knobs, 100 px for sliders. |
| Shift + drag | Four times finer |
| Double-click | Default value |
| Wheel | 1 % of the range per notch |
| Hover | Shows the value |

### Note values

The Sync knobs choose from: **1/32, 1/16T, 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/4D, 1/2, 1 Bar** (T = triplet, D = dotted).

### Animations

With **Settings → Display → Animations** on, the graphs move with the music: the filter curve follows the cutoff it plays, Dynamics shows its gain reduction, the Shaper shows where it is playing, and Glitch and Grains draw their events. Turning Animations off saves a little CPU; the sound does not change.

### Sleeping chains

A chain whose input and output have been silent (below −120 dB) for four seconds stops processing until sound arrives again. Its displays clear. This saves CPU and changes nothing you can hear.

---

### Delay

![Delay](img/fx-delay.png)

#### Modes

- **Digital** – a clean delay.
- **Tape** – saturation in the feedback, darker repeats, slower time changes, more wow. Adds **Noise** and **Drop**.
- **Ping Pong** – the input is summed to mono on the left; the repeats bounce between left and right.
- **Ambient** – an octave-up shimmer blended into the repeats.

**Header button: Sync** (on by default) – Time as a note value (on) or in milliseconds (off).

| Control | Type | Range | Default | What it does |
|---|---|---|---|---|
| **Time** | knob | Sync: 1/32 – 1 Bar. Free: 10 – 2000 ms | 1/8D (free: 297 ms) | Time between repeats. Changes glide over 30 ms (150 ms on Tape). |
| **Feedback** | knob | 0 – 95 % | 43 % | How many repeats |
| **Flutter** | knob | 0 – 100 % | 10 % | Pitch wobble of the repeats |
| **Noise** | knob, Tape | 0 – 100 % | 30 % | Tape hiss that follows the echoes; silence stays silent |
| **Mix** | knob | 0 – 100 % | 30 % (100 % when added on a bus) | Dry stays at full level up to 50 %, then fades out; the wet reaches full level at 50 % |
| **Duck** | slider | 0 – 100 % | 0 % | The louder the dry sound, the quieter the echoes |
| **Drop** | slider, Tape | 0 – 100 % | 0 % | Random short dips, like worn tape |
| **Low Cut** | graph handle | 20 – 4000 Hz | 44 Hz | Thins each repeat |
| **High Cut** | graph handle | 200 Hz – 20 kHz | 8.0 kHz | Darkens each repeat (Tape darker still) |

**Tone graph.** Shows the two cuts from 20 Hz to 20 kHz. Drag left or right: the handle nearer the mouse follows. The handles cannot cross. Double-click resets the nearer handle. The cuts sit inside the feedback, so the first echo is untouched and each later repeat gets darker or thinner.

Double-click on **Mix** sets 30 %, also on a bus.

---

### Reverb

![Reverb](img/fx-reverb.png)

#### Modes

- **Hall** – a smooth, dense hall.
- **Plate** – shorter and brighter.
- **Shimmer** – a hall with octave-up feedback.
- **Convolve** – a recorded-space style reverb from one of six built-in impulse responses.

| Control | Type | Range | Default | What it does |
|---|---|---|---|---|
| **Decay** | knob (not Convolve) | 0 – 100 % | 60 % | Decay time from 0.2 to 12 s (default about 2.3 s) |
| **Size** | knob (not Convolve) | 0 – 100 % | 50 % | Room size |
| **Damping** | knob (not Convolve) | 0 – 100 % | 40 % | Darkens the tail (20 kHz down to 1.5 kHz) |
| **Pre-delay** | knob (Convolve) | 0 – 200 ms | 20 ms | Gap before the reverb starts |
| **Mix** | knob | 0 – 100 % | 30 % (100 % when added on a bus) | Same mix law as Delay |
| **Duck** | slider | 0 – 100 % | 0 % | The louder the dry sound, the quieter the reverb |
| **Low Cut** | Pre-EQ handle | 20 – 1000 Hz | 44 Hz | Filters the sound going into the reverb |
| **High Cut** | Pre-EQ handle | 1 – 20 kHz | 20 kHz (off) | Filters the sound going into the reverb |
| **Impulse** | list (Convolve) | Room, Chamber, Spring, Gated, Reverse, Cathedral | Room | The space |

**Pre-EQ graph** works like the Delay's Tone graph.

**Impulse list (Convolve).** Click a row to choose it; the wheel scrolls. Lengths: Room 0.4 s, Chamber 0.9 s, Spring 1.2 s, Gated 0.35 s, Reverse 0.8 s, Cathedral 2.5 s. The impulses are generated by the plugin.

Convolve is the heaviest effect on the CPU (about 10 % of one core for Cathedral).

---

### Dynamics

![Dynamics](img/fx-dynamics.png)

#### Header chips

- **OTT** – "OTT: three bands squashed from above and below; off: a compressor".
- **Auto** – "Auto: make up the level the compression takes". On by default for the compressor, off for OTT. Makes up at most ±12 dB, averaged over about a second.
- **Clip** – "Clip: clip the output at 0 dB". Off by default. Replaces the limiter with a hard clip.

#### Compressor (OTT off)

| Control | Type | Range | Default | What it does |
|---|---|---|---|---|
| **Style** | knob | Smooth, Punch, Natural | Smooth | Attack, release and knee. Smooth: slow and soft. Punch: fast, hard knee. Natural: in between. |
| **Compress** | knob | 0 – 100 % | 40 % | Threshold (0 to −36 dB) and ratio (1:1 to 8:1) together |
| **Makeup** | knob | −18 to +18 dB | 0.0 dB | Output gain |
| **Amount** | knob | 0 – 100 % | 100 % | Dry / wet |
| **Limit** | slider | 0 – 100 % | 0 % | Pushes up to +12 dB into a 0 dBFS ceiling (or into the clipper when Clip is on) |

The graph shows the **gain reduction** over the last four seconds.

**OTT** (OTT on) – three bands, split at 120 Hz and 2.5 kHz, each compressed downward (loud parts) and upward (quiet parts).

| Control | Range | Default | What it does |
|---|---|---|---|
| **Depth** | 0 – 100 % | 50 % | Scales all gain changes |
| **Time** | 0 – 100 % | 35 % | Attack 1.5 – 13.5 ms and release 22.5 – 202.5 ms together |
| **Up** | 0 – 100 % | 100 % | Upward compression: lifts quiet parts (below −30 dB), up to +24 dB |
| **Down** | 0 – 100 % | 100 % | Downward compression: 4:1 above −18 dB |
| **Makeup** | −18 to +18 dB | 0.0 dB | Output gain |
| **Amount** | 0 – 100 % | 100 % | Dry / wet |
| **Limit** | 0 – 100 % | 0 % | As for the compressor |

The graph shows three meters, **Low**, **Mid** and **High**, with each band's gain change in dB.

Switching OTT on or off keeps Makeup, Amount, Limit, Auto and Clip. The Dynamics graphs are not editable and need Animations on.

---

### Distortion

![Distortion](img/fx-distortion.png)

#### Modes

- **Soft Clip** – smooth saturation.
- **Hard Clip** – flat-topped clipping.
- **Fuzz** – uneven, asymmetric clipping.
- **Fold** – a wavefolder: loud parts fold back on themselves.
- **Crunch** – saturation with a ripple.
- **Bit Crush** – lower bit depth and sample rate.

#### Clip modes (all except Bit Crush)

| Control | Range | Default | What it does |
|---|---|---|---|
| **Drive** | 0 – 100 % | 40 % | 0 to +36 dB into the curve |
| **Tone** | 500 Hz – 20 kHz | 20 kHz (off) | Low-pass after the distortion |
| **Output** | −18 to +18 dB | 0.0 dB | Output gain |
| **Mix** | 0 – 100 % | 100 % | Dry / wet |

#### Bit Crush

| Control | Range | Default | What it does |
|---|---|---|---|
| **Bits** | 16 to 1 bit | 10 bit | Bit depth |
| **Rate** | 0 – 100 % | 30 % | Holds each sample for 1 to 64 samples |
| **Tone** | 500 Hz – 20 kHz | 20 kHz (off) | Low-pass |
| **Output** | −18 to +18 dB | 0.0 dB | Output gain |
| **Mix** | 0 – 100 % | 100 % | Dry / wet |
| **Jitter** | slider, 0 – 100 % | 0 % | Randomises the hold lengths by up to ±25 % |

**Graph.** Two tabs at its top right: **Curve** shows the distortion curve at the current Drive (Bit Crush: the staircase of its bits); **Tone** shows the low-pass. Click a tab to switch. The graph itself is not draggable.

---

### Filter

![Filter](img/fx-filter.png)

**Mode** = the shape of the LFO: **Sine**, **Triangle**, **Saw** or **Square**. The header shows *LFO* and the shape. Tooltip: "The LFO's shape".

**Header button: LFO sync** (on by default) – the LFO Rate as a note value (on) or in Hz (off).

| Control | Type | Range | Default | What it does |
|---|---|---|---|---|
| **Cutoff** | knob | 30 Hz – 20 kHz | 2.8 kHz | Filter frequency |
| **Res** | knob | 0 – 100 % | 20 % | Resonance |
| **Morph** | knob | 0 – 100 % | 0 % | Filter type: low-pass at 0 %, band-pass at 50 %, high-pass at 100 % |
| **Env** | knob | −100 to +100 % | 0 % | Envelope amount, up to ±6 octaves. The envelope restarts on each slice hit in this chain. |
| **LFO** | knob | 0 – 100 % | 0 % | LFO amount, up to ±2.5 octaves |
| **Decay** | slider | 20 – 800 ms | 254 ms | Envelope decay |
| **Rate** | slider | Sync: note values (default 1/4). Free: 0.1 – 20 Hz (default 4.8 Hz) | | LFO speed. The LFO is locked to the song position. |

**Response graph.** Shows the filter from +24 to −24 dB, with a point at the cutoff.

- **Drag left / right** – moves Cutoff.
- **Drag up / down** – sets Res (up is more).
- **Double-click** – resets Cutoff and Res.
- With Animations on, the curve and point follow the cutoff the envelope and LFO are playing.

The Filter has no Mix: it is always 100 % wet.

---

### Glitch

![Glitch](img/fx-glitch.png)

Glitch cuts the music into short events, one per **Rate** period. Each event either passes through or becomes a stutter, a drop, a reverse or an octave jump.

**Header button: Sync** (on by default) – Rate as a note value (on) or in Hz (off).

| Control | Type | Range | Default | What it does |
|---|---|---|---|---|
| **Stutter** | knob | 0 – 100 % | 30 % | Chance an event repeats a short chunk (1/2, 1/4 or 1/8 of the event) |
| **Drop** | knob | 0 – 100 % | 10 % | Chance of a tape-stop dive into silence |
| **Reverse** | knob | 0 – 100 % | 15 % | Chance the event plays backwards |
| **Octave** | knob | 0 – 100 % | 10 % | Chance of an octave up or down |
| **Mix** | knob | 0 – 100 % | 100 % | Dry / wet |
| **Rate** | slider | Sync: note values (default 1/8). Free: 1 – 16 Hz (default about 3.5 Hz) | | Event length |

Each event is decided once, in the order Stutter, Drop, Reverse, Octave. Edges are faded so the cuts do not click.

**Note:** with Sync on, the fast end of Rate is on the **left** (1/32); with Sync off it is on the **right** (16 Hz).

**Graph.** Four lanes (Stutter, Drop, Reverse, Octave) show the next 16 events. With Animations on they scroll with the song. Not editable.

---

### Grains

![Grains](img/fx-grains.png)

Grains plays many short pieces (grains) of the recent sound, at random positions, sizes and pitches.

#### Header

- **Time box** – 10 – 1000 ms, default 150 ms: how far back in time a grain may start reading. Drag it like a knob.
- **Sync** (on by default) – Rate as a note value (on) or in Hz (off).

| Control | Type | Range | Default | What it does |
|---|---|---|---|---|
| **Rate** | knob | Sync: note values (default 1/16). Free: 60 – 2 Hz (default 30 Hz; left is denser) | | One grain per period |
| **Size** | knob | 10 – 400 ms | about 147 ms | Grain length |
| **Pitch** | knob | −12 to +12 st | 0 st | Grain pitch |
| **Feedback** | knob | 0 – 90 % | 18 % | Feeds the grains back into themselves |
| **Mix** | knob | 0 – 100 % | 50 % | Dry / wet |
| **Rnd** (over Rate) | slider | 0 – 100 % | 20 % | Moves each grain up to 80 % into its period |
| **Rnd** (over Size) | slider | 0 – 100 % | 20 % | Varies each grain's size by up to ±80 % |
| **Oct** (over Pitch) | slider | 0 – 100 % | 20 % | Chance a grain jumps an octave up or down |
| **Duck** (over Mix) | slider | 0 – 100 % | 0 % | The louder the dry sound, the quieter the grains |

At most 24 grains play at once, each with a smooth window and a random pan position.

**Graph.** The grains drawn as they play, about two seconds across. Not editable.

---

### Shaper

![Shaper](img/fx-shaper.png)

A volume shape that repeats in time: pumping, gating, ramps.

**Modes (presets):** **Pump**, **Gate**, **Ramp Up**, **Ramp Down**, **Triangle**, **Trance**, **Custom**.

**Header button: Retrig** (off by default) – restarts the shape on each slice hit in this chain. Off, the shape is locked to the song's grid.

| Control | Range | Default | What it does |
|---|---|---|---|
| **Rate** | note values only | 1/4 | Length of one cycle of the shape |
| **Depth** | 0 – 100 % | 100 % | How deep the shape cuts. At 0 % nothing changes. |
| **Curve** | −100 to +100 % | 0 % | Bends the segment after the selected point. Reads *Select a point* and does nothing until you select one. |

#### Editing the shape

| Action | Result |
|---|---|
| Click empty space | Add a point there (up to 32) and grab it |
| Drag a point | Move it. It stays between its neighbours. |
| Click a point | Select it for the Curve knob |
| Double-click a point | Remove it (at least 2 points stay) |

Editing a preset copies it into **Custom** and switches to it, as one undo step. With Animations on, a line shows where the shape is playing.

<div class="chapter"></div>

## 15. Guide Drums

Guide drums are a simple built-in beat to chop against. They help you hear whether your chops groove, and they never end up in the file you drag to your DAW.

![Guide drums](img/guide.png)

1. **Guide list** – the current guide has a check mark.
2. **Volume**
3. **Duck**
4. **Close** (×)

**Guides:** None, Kick, House, Drum & Bass, Dubstep Simple, Dubstep Complex, Riddim, Trap, Metronome.

| Control | Range | Default |
|---|---|---|
| **Volume** | −30 to +6 dB | 0.0 dB |
| **Duck** | 0 – 100 % | 0 % |

Both are bar sliders: click or drag to set, double-click to reset.

#### How the guide plays

- The guides are synthesised. Each groove is one bar long and restarts every bar.
- The guide follows the sequence's **time signature**. The Metronome accents the first beat and clicks every beat.
- The guide bypasses every effect. Out still changes its level.

**Duck.** Each guide kick pulls the level of everything else down by the Duck amount, then lets it recover (2 ms attack, about 90 ms recovery), like a sidechain compressor. It works after the Master chain. The Metronome has no kick, so it never ducks.

**Not saved in the drag.** Neither the guide nor its Duck is in the audio from Drag Audio to DAW.

Guide settings are saved with the project but are **not undoable**.

<div class="chapter"></div>

## 16. Drag Audio to DAW

#### How to use it

1. Choose the number of passes with the chevron next to the button (or right-click the button): 1, 2, 4 or 8.
2. Optional: in your DAW, put the play head in the bar you want to start from.
3. Drag **Drag Audio to DAW** onto an audio track or the arrangement in your DAW, and drop it.

#### What you get

- A **WAV file, 32-bit float**, at the DAW's sample rate. A mix that goes above 0 dBFS is not clipped.
- The pattern rendered the chosen number of times, plus **2 seconds of tail** for echoes and reverb.
- Rendering starts at the pass the DAW's play head is on (or where internal Play is). Because Chance, Nudge, Rnd Pitch, Glitch and Grains depend on the song position, the file contains exactly what played there.

**Included:** the sequence, all effects (buses and Master), the chain Levels and Out.

**Not included:** the guide drums and their Duck, MIDI notes, library previews, and effect tails from before the start.

**MIDI only** is ignored here: the sequence is always rendered.

The file is saved as `%TEMP%\SampleSlicerX_<loop>_<bpm>bpm_<n>.wav`. These files are not deleted automatically; clear them out of `%TEMP%` from time to time.

<div class="chapter"></div>

## 17. Settings

Click the **gear** beside Drag Audio to DAW.

![Settings – Display](img/settings-display.png)

#### Display

- **Interface size** – 50%, 75%, 100%, 125%, 150%, 175%, 200%, 250%, 300%. The current size is lit.
- **Animations** – *Displays in Effects*. On by default. "Animations: the moving displays in Effects. Off saves a little CPU."

![Settings – Theme](img/settings-theme.png)

**Theme** – eleven colour themes. Click one to apply it at once. Tooltip: "Colour theme: name".

| # | Theme | Notes |
|---|---|---|
| 1 | Original | The design's own colours, dark |
| 2 | Akane | |
| 3 | Kyoto dusk | |
| 4 | Moss light | Light |
| 5 | Aurora field | |
| 6 | Low tide | |
| 7 | **Fuji morning** | Light. The default. |
| 8 | Shrine gate | |
| 9 | Riso halftone | Light, halftone dots |
| 10 | Halftone cyan | Light, halftone dots |
| 11 | Night halftone | Halftone dots |

The three halftone themes draw a still dot pattern behind the circles; the others draw stars.

![All themes](img/themes.png)

**About** – the version: *SampleSlicerX 1.12.0*.

**Saving.** Size, theme and Animations are saved in `%APPDATA%\SampleSlicerX\SampleSlicerX.settings` and apply to every project. The tab you last used is remembered while the plugin stays loaded.

<div class="chapter"></div>

## 18. Using SampleSlicerX in a DAW

### Tempo

- When the DAW gives a tempo, SampleSlicerX follows it. Loops are stretched to it in the background; a new stretch starts once the tempo has stayed put for about 0.2 s.
- Without a host tempo (the Standalone) the **Internal BPM** parameter is used: the tempo box in the top bar, 40 – 240 BPM, default 130.

### Transport

- When the DAW plays, the sequence plays in time with it, from the DAW's position.
- When the DAW is stopped, **Play** or **Space** runs SampleSlicerX on its own.
- When the DAW starts, internal Play turns off.

### MIDI

SampleSlicerX takes MIDI in and gives none out. Use a MIDI clip to play slices from the [Keyboard](#13-keyboard) map, and **MIDI only** to keep the sequence quiet while you do.

### Automatable parameters

| ID | Name | Range | Default |
|---|---|---|---|
| `gate` | Gate | 0 – 100 % | 100 % |
| `nudge` | Nudge | 0 – 100 % | 0 % |
| `chance` | Chance | 0 – 100 % | 100 % |
| `tight` | Tight | −1 to +1 | 0 |
| `rndPitch` | Rnd Pitch | 0 – 100 % (0 – 24 st) | 0 |
| `pitchScale` | Pitch Scale | Chromatic … Octaves, Custom | Octaves |
| `scaleNotes` | Custom Scale Notes | 1 – 4095 (a note mask) | 4095 |
| `bipolar` | Pitch Up And Down | on / off | on |
| `gain` | Output | −48 to +12 dB | 0 dB |
| `play` | Play | on / off | off |
| `midiOnly` | MIDI Only | on / off | off |
| `bpm` | Internal BPM | 40 – 240 | 130 |

Everything else (loops, slicing, the pattern, the key map, effects, the guide, global Pitch) is project state: it is saved with the project but cannot be automated.

### What is saved where

#### In your DAW project

- All the parameters above.
- Each loop: its **audio** (embedded as 24-bit FLAC, so the project does not need the original file), name, file path, slicing settings and slice markers, tempo, key, pitch, gain, Timestretch, solo, mute and Drum.
- The pattern: bars, time signature, grid, swing, length lock, preset, cells and their slices.
- The key map, the effect chains, the guide settings, the global Pitch and the library folder.

**In the settings file:** interface size, theme, Animations.

**Only while the plugin stays loaded:** the last Settings tab, the Patterns panel's tab, Slices value and Sort, and *Stretch previews to project BPM*.

**Only while the window is open:** the passes count, whether the grid settings are shown, the Grid / Slice shift mode, the fade toggles in Rnd / Clear, whether the slice settings are folded, the zoom of the lane and the strip, and the keyboard octave.

### Clear All

**Clear All** in the footer resets the project: loops, pattern, key map, effects (back to the default Delay on Bus 1 and Reverb on Bus 2), guide and global Pitch. It does not ask first; Undo brings it back. Plugin parameters (the macros, Out, MIDI only, the tempo box) are not reset.

<div class="chapter"></div>

## 19. Shortcut and Mouse Reference

### Keys

| Key | Where | Action |
|---|---|---|
| Space | Window | Play / stop while the DAW is stopped |
| Delete, Backspace | Sequence | Delete the selected cell |
| Delete, Backspace | Slice strip | Remove the selected slice's marker |
| Enter / Esc | Slice start box | Apply / cancel |

### Any value

| Gesture | Action |
|---|---|
| Drag up or right | Increase |
| Shift + drag | Fine (4×) |
| Double-click | Default |
| Wheel | One step / 1 % |

### Circles

| Gesture | Action |
|---|---|
| Point at a dot | Slice name and length |
| Click a dot | Play the slice |
| Drag a dot | Put the slice on a cell, a gap or a key |
| Click a circle | Open Loop settings |
| Point at a circle | Tool strip: Replace, Solo, Mute, Delete, Settings |
| Drop a file on a circle | Replace that loop |

### Sequence lane

| Gesture | Action |
|---|---|
| Click a cell | Select and hear it |
| Drag a cell | Move; onto a cell: swap |
| Double-click a cell | Cut on the grid |
| Double-click a gap | New cell |
| Right-click | Lock / unlock (a gap: locked gap) |
| Drag an edge | Resize |
| Drag a fade / curve / gate handle | Edit it; **Ctrl**: every cell |
| Double-click a handle | Reset it; **Ctrl**: every cell |
| Drag the <> tab | Slide the audio; **Alt**: every cell; **Ctrl**: move the slice |
| Double-click the <> tab | Back in place; **Alt**: every cell |
| Wheel / Shift + wheel | Zoom / scroll |
| Ctrl + drag a value in the cell bar | Every cell |
| Ctrl + click BUS 1 / BUS 2 | Every cell |

### Slice strip

| Gesture | Action |
|---|---|
| Click a slice | Select and hear it |
| Drag a marker | Move the slice start |
| Drag ‹› | Slicing range (needs Apply) |
| Double-click | Add / remove a marker |
| Wheel / Shift + wheel | Zoom / scroll |

### Keyboard

| Gesture | Action |
|---|---|
| Click a key | Play |
| Right-click a key | Clear |
| Drop a slice on a key | Assign |
| Wheel | Octave up / down |
| Click the note bar | Jump there |

### Effects

| Gesture | Action |
|---|---|
| Click an empty slot | Add an effect |
| Click the name | Change or remove the effect |
| Drag the header | Move the card within its chain |
| Click / drag in the Filter graph | Cutoff (across), Res (up) |
| Drag in a Tone / Pre-EQ graph | The nearer cut |
| Shaper: click / drag / double-click | Add / move / remove a point |

<div class="chapter"></div>

## 20. Specifications and Limits

| | |
|---|---|
| Formats | VST3 instrument, Standalone (Windows, 64-bit) |
| Loops | 4 |
| Loop length | 512 samples to 120 s |
| Audio files | WAV, AIFF, FLAC, OGG, MP3 |
| Slices per loop | 288 |
| Cells | 256 |
| Pattern length | 1 – 8 bars |
| Voices | 28 at once |
| Effect chains | 3 (Bus 1, Bus 2, Master) × 4 slots |
| Undo | 60 steps |
| Sample rates | Any. Loops keep their own rate and are resampled. |
| Time-stretch | Signalsmith Stretch, ratio 0.25× to 4× |
| Tempo | Host tempo, or 40 – 240 BPM in the Standalone |
| Drag output | 32-bit float WAV, 1/2/4/8 passes + 2 s tail |
| MIDI | In: 128 notes, any channel. Out: none. |

**CPU and memory** (measured on the developer's machine; yours will differ):

- Stopped: about 0.05 % of one core. Playing with nothing on the buses: about 0.1 %.
- A full rack of effects: about 10 – 12 % of one core at 44.1 kHz.
- A Hall reverb: about 0.3 %. A 2.5 s Convolve: about 9 – 10 %, at any sample rate.
- Memory: about 43 MB per instance at 44.1 kHz, about 104 MB at 192 kHz.

<div class="chapter"></div>

## 21. FAQ and Troubleshooting

#### I hear nothing.

- Is **MIDI only** on? It silences the sequence.
- Is **Chance** turned down, or **Gate** at a low value with short cell gates?
- Is the loop **muted** (M), or another loop **soloed** (S)?
- Is **Out**, a chain **Level** or a cell's **Gain** turned down?
- In a DAW: is the DAW playing, or is internal Play on?

#### Space does not start playback.
Click inside the plugin window first, so it has the keyboard. While the DAW plays, Space belongs to the DAW. In a text box, Space types a space.

#### The slices are in the wrong places.
In Loop settings, move **Sensitivity** and press **Apply Slicing**. Use **Min Gap** to stop very short slices. For loops with soft attacks try **RMS**; for loops in strict time try **Grid**. Then fix single slices by hand in the slice strip.

#### The loop plays at double or half speed.
The tempo was detected at double or half. Press **÷2** or **×2** in Loop settings, or type the right tempo by dragging the **Tempo** box.

#### The loops sound out of tune with each other.
Check each loop's **Key** in Loop settings: all loops follow the first loop's key. Press **Auto** to go back to the detected key, or pick the right key yourself.

#### A file does not load.
The library footer tells you why for a few seconds. A loop must be an audio file between 512 samples and 120 seconds long.

#### The Sound Lib button does nothing.
Four loops are already loaded. Use **Replace** on a circle, or delete a loop first.

#### My bus sends disappeared.
The top-bar **Randomize** clears them. Lock the cells you want to keep, or use **Slices** (which keeps them).

#### CPU use is high.
Convolve reverbs cost the most. Use Hall or Plate where you can, and turn off **Animations** in Settings.

#### My DAW shows two plugins, or old projects open the wrong one.
Remove the old `ChopShop.vst3` or `Chopcorn.vst3` from your VST3 folder; it has the same ID as SampleSlicerX.

#### Where do the dragged WAV files go?
To `%TEMP%`, named `SampleSlicerX_...wav`. They stay there until you delete them.

#### I clicked Clear All by mistake.
Press **Undo** in the footer.

<div class="chapter"></div>

## 22. Bug Reports, Credits and Licences

### Bug reports

Report problems at <https://github.com/toshy197/SampleSlicerX/issues>. Please include:

- the SampleSlicerX version (Settings → About);
- your DAW and its version;
- what you did, what you expected, and what happened instead;
- if you can, the audio file or a screenshot.

### Credits and licences

- **JUCE** – the framework SampleSlicerX is built on, dual-licensed under the AGPLv3 or a commercial JUCE licence.
- **Signalsmith Stretch** and **Signalsmith Linear** – time-stretching, MIT licence.
- **Inter**, **Pixelify Sans** and **Departure Mono** – the interface fonts, SIL Open Font License 1.1. The licence files are in the VST3 bundle under `Contents/Resources`.
- VST is a trademark of Steinberg Media Technologies GmbH.
