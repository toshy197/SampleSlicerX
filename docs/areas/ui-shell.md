# UI shell: window, themes, fonts, scale, top bar, settings, shared widgets

## What the user sees

One window at a fixed design size (layout in `docs/ui-layout.md`), scaled 50 % to 300 % from
Settings. Themes (Original and others; some light) switch at once, also across two open windows.
The top bar: drag to DAW (with passes), Settings, library, Play with the tempo under it, Randomize,
Samples, Slices, guide, pitch, output level, MIDI only. Tabs in the lower panel: the keyboard and the
effects. Popovers (settings, guide, scales, Rnd / Clear, presets) open over the screen. Space
toggles the internal Play when the DAW is not playing.

## Code map

| File | Symbols |
|---|---|
| `UI/Theme.h` | `Theme` (colours, `light`), `makeTheme`, `themes()`, `setTheme`, `activeTheme`; `col::` colours (references into `activeTheme`); fonts `pt (size, Weight, tracking)` and `drawLabel`; `LookAndFeel` (popup menus and tooltips in theme colours); widgets `Btn`, `Toggle`, `Drag` (value box or ring: `style`, `pixels`, `steps`, `def`, `get` / `set` / `show`, `begin` / `end` gestures; wheel moves one step; since 1.13 `typed` / `typable` / `canType`: right-click opens `entry`, a `juce::TextEditor`, and `finishTyping` applies it as a Shift drag; the field is deleted later through `retired`), `Overlay`, `Popover`; `Context` |
| `UI/Icons.h` | Icon names for `Resources/icons/*.svg` and the loader |
| `UI/Editor.h/.cpp` | `Backdrop` (stars, or a theme's halftone field cached at the pixel scale), `LoopInfo`, `AddSample`, `TabBtn`, `Root` (layout, file drops, drag container), `ChopShopEditor` (scale from settings, 30 Hz timer, `keyPressed` for Space, and since 1.13.3 Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z) |
| `UI/TopBar.h` | `DragAudioButton`, `ThemeChip`, `SettingsPanel` (display, theme, about; sizes 50–300 %; Animations), `GuidePanel`, `Switch`, `TopBar` (the tempo box `tempo` shown while `tempoFromHost()` is false, `bpmArea()`) |
| `Resources/fonts/` | Inter, Pixelify Sans (titles, 17 pt and up), Departure Mono (wordmark and values) |

`Context` carries `view` (a copy of the project for drawing), `selectedLoop`, `selectedCell`,
`sync()`, `edit()`, `gestureEdit()` (many edits, one undo step), `setParam()`, `param()`.

## How it flows

Every edit goes `ctx.edit` -> `SharedProject::edit` -> `ctx.sync()` copies the project into `ctx.view` -> `changed` tells views to re-read.
The editor's 30 Hz timer reads the processor's atomics (playhead, sounding slice, tempo, effect displays) and repaints only what moved.

## Rules

- Widgets keep pointers to `col::` colours, never copies, so a theme switch shows on the next repaint.
- The UI never touches the audio thread's data directly; it reads atomics or `ctx.view`, and writes through `ctx.edit` or parameters.
- Repaint only what changed: the playhead, the sounding dot, knobs the host moved; graphs when the project changes.
- No SuperSlicer or Virtual Riot names, logos, screenshots or sounds anywhere in the UI.
- Popups and async callbacks must check that their component still exists.
- `ctx.view` is not refreshed while a mouse button is down, and the DAW may load a state meanwhile: an edit made during a drag checks its index against the project it is given, not against `ctx.view`.
- JUCE sends a double click as `mouseDown`, `mouseUp`, `mouseDoubleClick`, in that order: the second press is already over when `mouseDoubleClick` runs.

## Tests

- `UiTest` (one long `main`): builds the editor headless, clicks through every screen, checks behaviour, and with a folder argument writes a PNG per screen (`01_empty` ... `16_design_state`) and `00_icons.png`. Settings (`01a`–`01c`), scaled 75 % (`15_scaled_75`), the design-file state (`16_design_state`), the tempo box checks (1.12), a knob's gesture pairs, a menu open while the window closes. `SSX_SHOT_THEME` / `SSX_SHOT_SCALE` pick the snapshots' theme and pixel scale for the user manual (`docs/manual/build-manual.ps1`); a UI change means new manual pictures and text.

## Open

- Review 1.5 (left by the owner): a drag to the DAW stretches and renders on the message thread inside `mouseDrag`; the window freezes for long renders.
- Not checked on a real screen: themes and fonts at 50–300 % with Windows display scaling, popup menus and tooltips in theme fonts, two windows switching theme together, the Standalone tempo box, Space inside a DAW.

- Typing (1.13) is checked by calling the text field's `onReturnKey` / `onEscapeKey` in the UI test; real keyboard focus in a DAW window is not checked.

## Past bugs

- Fixed in 1.13.5 (E-2, E-3, F-2 of `docs/review-antigravity.md`): closing the window left an open menu behind; the lower
  panel stayed short when Clear All, undo or the DAW closed the loop settings; the wheel on a knob being dragged opened a
  second gesture inside the first. The double-click half of F-2 was not a bug (see the order above).
- Ctrl+Z during a drag could crash, because the drag held on to a marker that undo took away: fixed in 1.13.4. The undo keys
  wait while a mouse button is down, and `WaveStrip::dragLost` ends a marker drag when the loop changed under it.
- Popup menus used JUCE's grey-blue in every theme until 1.4.1.
- The rule "the DAW took over, Play goes off" lived in the editor timer, so it failed with the window closed (review 4.1): moved to the processor in 1.5.
