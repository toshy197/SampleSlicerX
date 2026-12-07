<p align="center">
  <img src="docs/images/main.png" alt="SampleSlicerX" width="90%">
</p>

<h1 align="center">SampleSlicerX</h1>

<p align="center">
  <b>Slice your loops, sequence the slices, drag the result into your DAW.</b>
</p>

<p align="center">
  <a href="https://github.com/toshy197/SampleSlicerX/releases/latest"><img src="https://img.shields.io/github/v/release/toshy197/SampleSlicerX?label=release" alt="Release"></a>
  <img src="https://img.shields.io/badge/platform-Windows-0078D6" alt="Windows">
  <img src="https://img.shields.io/badge/format-VST3%20%7C%20Standalone-6b6fd1" alt="VST3 and Standalone">
</p>

<p align="center">
  <a href="https://github.com/toshy197/SampleSlicerX/releases/latest"><b>Download</b></a> •
  <a href="docs/manual/SampleSlicerX-Manual.md"><b>User Manual</b></a> •
  <a href="docs/manual/SampleSlicerX-Manual-1.13.0.pdf"><b>Manual (PDF)</b></a>
</p>

---

## What it does

- Load up to **4 loops**. Tempo and key are detected; loops are stretched to the host tempo and shifted to one key.
- Slices each loop by **transient, RMS, fixed count, grid** or as **one shot**.
- Builds a **step sequence** from the slices: 31 rhythms, 40 slice patterns, and Randomize.
- Edit every cell: fades, gate, repeats, pitch, gain, bus sends, cut, slide, lock.
- **Effects** on two buses and the master: Delay, Reverb, Dynamics, Distortion, Filter, Glitch, Grains, Shaper.
- **Drag Audio to DAW** renders the sequence with its effects as a 32-bit float WAV.

No samples are included. Everything you hear comes from your own files, apart from the synthesised guide drums.

## Screenshots

<p align="center">
  <img src="docs/images/loop-settings.png" alt="Loop settings" width="32%">
  <img src="docs/images/keyboard.png" alt="Keyboard" width="32%">
  <img src="docs/images/effects.png" alt="Effects" width="32%">
</p>
<p align="center"><i>Loop settings and slicing · Slices on MIDI keys · Effect chains</i></p>

## Quick Start

**[Download the latest release](https://github.com/toshy197/SampleSlicerX/releases/latest)**

1. Unzip `SampleSlicerX-vX.Y.Z-Windows-VST3.zip`.
2. Copy `SampleSlicerX.vst3` to `C:\Program Files\Common Files\VST3`.
3. Rescan plugins in your DAW and open SampleSlicerX on an instrument track.
4. Drop a loop on the window (or open the Sound Lib), press Play, then Randomize until you like it.

Updating from Chopcorn or ChopShop: delete the old `.vst3` first (they share the plugin ID).

### Requirements

| | |
|---|---|
| OS | Windows 10 or 11, 64-bit |
| Host | Any VST3 host, or the Standalone app |
| Audio | 44.1 to 192 kHz |

## Features

**Loops and slicing**
- Tempo (÷2, ×2) and key can be corrected by hand. Each loop has its own pitch, gain, solo and mute.
- Up to 288 slices per loop; add or remove markers by double-clicking the waveform. *Drum* lets hits ring to the end of their slice.

**Sequence**
- 1 to 8 bars, grids from 1/4 to 1/32 with triplets, any time signature, swing.
- *Randomize*, *Slices* and *Samples* reshuffle the pattern, the slices or the loops; locked cells stay.
- Performance macros: Gate, Nudge, Chance, Tight and Rnd Pitch (13 scales).
- Guide drums in 8 styles, with a sidechain Duck. They are not included in the dragged WAV.

**Keyboard and MIDI**
- All 128 MIDI notes, named as in FL Studio (C5 is middle C). Drag a slice onto a key to assign it.
- *MIDI only* silences the sequence while you play slices from a MIDI clip.

**Workflow**
- Right-click any number box or knob to type a value. Double-click resets it.
- Undo and redo, 60 steps. The loops are saved inside the DAW project.
- 11 colour themes, interface size 50 to 300 %.

Every control is explained in the [User Manual](docs/manual/SampleSlicerX-Manual.md).

## Licences

Signalsmith Stretch and Linear: MIT (`third_party/*/LICENSE.txt`). Inter, Departure Mono and Pixelify Sans: SIL Open Font License 1.1 (`Resources/fonts`). JUCE: AGPLv3 or a commercial JUCE licence. VST is a trademark of Steinberg Media Technologies GmbH.
