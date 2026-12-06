# Status

## Verification (2026-12-06, v1.9.0)

| Check | Result |
|---|---|
| Windows build (MSVC 19.44) | 1.9.0: all six test programs pass in Release, the UI test 10 times in a row, and the Debug run passes all six with no JUCE assertion and no leak report. 1.8.0: all six test programs pass in Release, the UI test 15 times in a row, and the Debug run passes all six with no JUCE assertion and no leak report (the UI test's 1 ms paint budget is checked in Release only). 1.7.2, 1.7.1 and 1.7.0: all six test programs pass in Release, and the Debug run passes all six with no JUCE assertion and no leak report. 1.6.0: all six test programs pass in Release, and the Debug run (`debug-test.ps1`) passes all six with no JUCE assertion and no leak report. 1.5.0: all six test programs pass in Release. A Debug build (JUCE assertions and the leak detector on, `E:\chopshop-build-debug`) also passes all six, with JUCE's debug output captured (`debug-test.ps1`): no assertion and no leak report. That run first showed two, both fixed in 1.5.0 and neither a fault in use: the UI test grabbed the keyboard focus for components that are never on screen, and the icon cache outlived JUCE's path counter. The Debug run of the effects test is too slow for its CPU check when the machine is busy; that check means something only in Release. |
| pluginval, strictness 10, on the Windows VST3 | 1.9.0, 1.8.0, 1.7.2, 1.7.1, 1.7.0 (`Chopcorn.vst3`) and 1.6.0 pass (pluginval 1.0.4). Steinberg's own validator was not run. |
| CI | Since 1.5.0 the workflow also runs pluginval 1.0.4 at strictness 10 before packing. Its first run (tag `v1.7.1`, run 47409134127) stopped at the tests: one pattern name did not fit the chooser, fixed in 1.7.2. The pluginval step has not run in CI yet. |
| Code review fixes (1.5) | Each fix from `review-2026-12.md` that went in has a test that failed before the fix and passes now; the list is at the end of that file. |
| Interface against the design file | Every screen of the design file compared by eye with the test program's snapshots; the differences left on purpose are in `decisions.md` |
| Real DAW on Windows | 1.0 was loaded and used. The owner ran 1.4.0 in FL Studio 26.2 and found a crash choosing a Conv reverb mode (a null knob name compared as text), fixed in 1.4.1; the UI test now switches every effect between all its modes |
| Themes | Each theme snapshotted on six screens by the UI test and looked at; contrast checked by numbers. The default theme draws the same pixels as 1.3.1 (compared on every fixed screen). 1.6: the four new themes looked at in the snapshots; the halftone field checked by the UI test (dots only on the stage, none on the lower panel with or without loop settings, text and labels readable over the strongest dot, the cached picture redrawn only for a new size), and "Add a sample" checked for its label fitting under the circle. 1.7: the footer wordmark, the pixel titles and Fuji morning looked at in the snapshots; the UI test checks the wordmark's C is open where the O is closed, which face each size gets, the default theme, and that a cell's waveform is whole and mirrored round one line. 1.7.1: the UI test measures every label it draws against its box, on every screen it visits, and fails if one does not fit; JUCE's own widgets (menus, text boxes) are not measured, only looked at in the snapshots. 1.7.2: the test also draws every pattern's name in the pattern chooser, since the pattern it picks is random |
| CPU (development machine, 44.1 kHz, 1.0) | Full effects rack: about 10 % of one core. Stopped, default effects: 0.06 %. Playing with nothing sent to the buses: 0.1 %. |
| Effects 1.8 | The effects test checks each new parameter by numbers: free delay time, Noise, Drop's dips (repeatable by song position), the reverb network's RT60 against Decay and Size, the Pre-EQ cuts, Duck, Bits down to 1 bit (the level count), Jitter, the shaper's Retrig and bent segments, and the loading of projects saved before 1.8. The UI test drives every card: header, rings, sliders, the Tone and Pre-EQ handles (also at 75 % and 300 %), Curve and Tone tabs, the Bitcrush staircase counted in pixels, the impulse list, editing a preset into Custom with one undo, the Curve knob, the playhead and its gating (no repaint with Animations off or another tab showing), Tight's drawn fade against the player's. Paint per card 0.34-0.70 ms in Release, graph 0.04-0.13 ms. CPU (development machine, 44.1 kHz): full rack 11.1 % of one core (1.7: about 10 %); Hall 0.34 % (`juce::Reverb` measured 0.42-0.45 %); stopped 0.053 %, playing without sends 0.107 %. |
| Effects 1.9 | The effects test checks by numbers: the filter's free Rate (2 Hz: a flip of the square LFO every 11026 samples, 11025 wanted) and LFO sync at 120 and 60 BPM; the drawn response against what plays (sines at a quarter, one and four times the cutoff, three Morph values: within 0.3 dB); the compressor's curve against what plays (a square at -6 dBFS, each Style: 9.32 dB against 9.33 dB); Style's attack; OTT's Up and Down each off and on; Limit at +18 dB Makeup (peak 1.0000) and Clip; Auto (+12 dB on a compressed sine); the displays; a sleeping chain clearing its displays; and the loading of 1.8 filters and dynamics (a migrated Punch gives 10.50 dB at -6 dBFS, as before). The UI test drives both cards: OTT, Auto and Clip in the header (Auto, Clip and Makeup kept through OTT on and off), OTT's six rings in one row, the filter point (also at 75 % and 300 %, inside the graph at the extremes), the moving curve, the gain-reduction history and OTT's bands, and the repaint gating. Paint in Release: Filter card 0.58 ms, Dynamics 0.77 ms, OTT 0.66 ms, graphs 0.07-0.10 ms. CPU: full rack 10.4-10.7 % of one core. |

Not checked yet:
- The 1.9 Filter and Dynamics by ear: the free LFO, the compressor's three styles, Compress, Auto, Limit and Clip, OTT's Up and Down; and old projects' Filter and Dynamics after the move to 1.9 (OTT band gains are gone).
- The 1.9 cards on a real screen and in FL Studio: the filter point's drag, the moving curve's smoothness, the gain-reduction history and OTT's meters, at 50 % to 300 %.
- The 1.8 effects by ear: the new Hall, Plate and Shimmer (the feedback network), Tape's Noise and Drop, Bitcrush's Jitter and 1 bit, the shaper's bends and Retrig; and old projects' effects after the move to 1.8.
- The 1.8 cards on a real screen and in FL Studio: rings, sliders and graphs at 50 % to 300 % and with Windows display scaling, the playhead's smoothness, and the CPU of the Effects tab while the shaper plays.
- The 1.7 rename in a host: that FL Studio opens a project saved with ChopShop using Chopcorn (the plugin's IDs are unchanged), and that the settings move from `%APPDATA%\ChopShop` on the first start on the owner's machine (checked only on temp folders by the processor test).
- Pop-up menus and tooltips in their fonts (Departure Mono, Inter) on screen: the snapshots cannot show them.
- Pixelify Sans titles, Departure Mono and the pixel wordmark on a real screen at 50 % to 300 % and with Windows display scaling.
- The 1.6 themes on a real screen and in FL Studio, at 100 % to 300 % and with Windows display scaling: whether the halftone dots look sharp, and how long the first paint after a theme switch takes on a large window.
- The 1.5 changes by ear and in a DAW: the guide in 3/4, 5/4 and 7/8; Glitch and Grains in two slots at once; the new Grains spawn timing; dragging from a later bar; Play staying off after the DAW stops with the plugin window closed; the library's notice for a file that fails to load.
- Whether every DAW reports its play head while stopped. The drag starts at the pass the play head is on; a DAW that reports nothing while stopped gives a drag from the top.
- How it sounds by ear, including cutting cells, sliding a cell's audio and Drum in a DAW.
- Space inside a DAW (FL Studio and others): whether the plugin window gets the key, and whether the DAW still gets Space while it plays.
- Interface sizes above 200 % on a real screen.
- The themes on a real screen and inside a DAW, including tooltips in the light themes, and two ChopShop windows switching together.
- Pop-up menus (effect type and mode, key, scale, Sort, Drag passes) in the theme's colours: until 1.4.1 they used JUCE's default grey-blue in every theme. Not yet seen on screen; the snapshots cannot show them.
- The 1.1 interface in a DAW window, at other scales and on other screens.
- The new presets and triplet grids by ear, and pop-up menus (effect type, key, Sort) inside a DAW.
- Slicing and key detection on a wide range of real loops.
- Dragging a file out to every DAW.
- File and folder choosers and dropping files from Explorer.
- CPU use at 96 and 192 kHz.

## Not implemented

- Library tags.
- A tempo control in the editor. The plugin follows the host tempo; the Standalone runs at the *Internal BPM* parameter, 130 by default.
- AU, CLAP, an installer, macOS and Linux.
