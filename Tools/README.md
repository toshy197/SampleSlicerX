# SampleSlicerX Offline

This optional stdio MCP server analyzes local samples, exports raw slices and renders a single sequencer lane. A short-lived helper runs the same C++ detector, player, effects and WAV writer as the plugin. It makes a fresh project for each render. It has no access to open Cubase instances, unsaved edits, host automation or the audio device.

For automation inside Cubase, expose **Bus 1 Return** and **Bus 2 Return** on the instrument's automation lanes. They scale the levels set on the Effects tab. The MCP renderer takes a fixed value for each return.

## Build on Windows

Use a Developer PowerShell with the project's usual C++ toolchain and Python 3.10 or later. From the repository root, choose a new build folder.

```powershell
py -3 -m venv ..\ssx-venv
$python = (Resolve-Path ..\ssx-venv\Scripts\python.exe).Path
& $python -m pip install -r Tools\requirements.txt
cmake -S . -B ..\ssx-tools-build -DCHOPSHOP_BUILD_TOOLS=ON -DCHOPSHOP_BUILD_PLUGIN=OFF "-DPython3_EXECUTABLE=$python"
cmake --build ..\ssx-tools-build --config Release --target SampleSlicerXTool --parallel 4
ctest --test-dir ..\ssx-tools-build -C Release -R SampleSlicerXMcpTest --output-on-failure
```

Set `JUCE_DIR` as a CMake cache path to reuse an existing JUCE 8.0.4 checkout. The tools option defaults to off. An ordinary plugin build has no Python or MCP dependency.

## Connect a local client

Replace the example absolute paths. Use a trusted sample directory and a separate output directory. Keep the executable and Python environment outside directories other people can write to.

```json
{
  "mcpServers": {
    "sampleslicerx": {
      "command": "D:/Music/ssx-venv/Scripts/python.exe",
      "args": [
        "D:/Music/SampleSlicerX/Tools/sampleslicerx_mcp.py",
        "--helper", "D:/Music/ssx-tools-build/SampleSlicerXTool_artefacts/Release/SampleSlicerXTool.exe",
        "--library", "D:/Samples/Drums",
        "--output", "D:/Music/SSX-exports"
      ]
    }
  }
}
```

The client can process files under the configured library. Use relative names, including subfolders. Each export gets its own directory and a stereo 32-bit float `audio.wav` at the source rate. Exports stay on disk until you remove them. Import the returned WAV into the DAW. Check the linear peak before playback, especially after boosts or parallel sends. Values above 1 can clip at playback.

## Three tool calls

Analyze a two-bar 150 BPM loop with `ssx_analyze`. Supply `{}` for default transient detection at 120 BPM.

```json
{"source":"loop.wav","slicing":{"mode":"fixed","count":16,"bpm":150}}
```

The result contains frame boundaries including the exclusive end. Slice 0 starts at the first boundary. `estimated_bpm` is a whole-file length estimate. The supplied BPM drives grid spacing, note-based minimum gaps and the sequencer. Other modes are `transient`, `rms`, `grid` and `one_shot`. The input range is in seconds. Input length is 512 frames to 120 seconds at 8 to 192 kHz.

Extract the fifth slice with `ssx_export_slice`. The tool copies decoded frames without effects, fades or normalization.

```json
{"source":"loop.wav","slicing":{"mode":"fixed","count":16,"bpm":150},"slice_index":4}
```

Render one bar with `ssx_render_pattern`. Cells are in increasing step order and cannot overlap. At division 16, each 4/4 bar has 16 steps. The input stays at source speed. Pitch in semitones changes speed. The default sends are delay on Bus 1 and reverb on Bus 2. Returns range from 0 to 1. Set `tail_seconds` to keep the effects after the final bar.

```json
{
  "source": "loop.wav",
  "slicing": {"mode":"fixed","count":16,"bpm":150},
  "pattern": {
    "bars":1, "division":16, "tail_seconds":1,
    "bus1_return":0.35, "bus2_return":0.2,
    "cells":[
      {"step":0,"slice":4,"length":2,"pitch":-12},
      {"step":4,"slice":8,"bus1":true},
      {"step":8,"slice":6,"length":2,"bus2":true},
      {"step":14,"slice":12,"length":2,"repeats":3,"gate":0.7,"fade_out":0.2}
    ]
  }
}
```

To refine a detection, edit the returned boundaries and pass `{"mode":"manual","boundaries":[0,9600,19100,28800],"bpm":150}` as the slicing object. Use 2 to 289 absolute frame positions spaced at least 256 frames apart, within the source. The first and last positions define the range. Manual mode exists only in the tool. It adds no new saved slicing mode to the plugin.

The server reopens the source for each call. Keep the source file unchanged between analysis and rendering. It never asks the DAW to load a project or run a command.
