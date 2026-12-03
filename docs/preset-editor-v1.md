# Preset editor / response plot v1

Status: **Phase 3 step 5 canonical contract**

This contract implements only the GUI-local preset browser, filter table,
response plot and draggable bands inside the standalone native control panel.

Live publication, bypass controls and backend hardware-control-panel launching
remain later roadmap steps.

## Ownership boundary

All preset browsing, parsing, editing, response calculation and drawing occur
inside `InlineEqControlPanel.exe` or the reusable non-realtime control-service
library.

Step 5 does **not**:

- send a live-preset request;
- write a staging preset for the proxy;
- mutate the active parameter bank;
- change bypass;
- instantiate an ASIO backend;
- change backend configuration except through the already validated step-4
  backend selector.

The realtime callback remains unchanged.

## Control wording and preset browser

The step-5 shell uses the following user-facing wording:

```text
Audio backend  -> ASIO Device
Apply backend  -> Apply
Preset         -> EQ Preset
Open...        -> Open
Reset edits    -> Reset
```

The `EQ Preset` row order is:

```text
[preset dropdown] [Open] [Reset] [Save]
```

The control panel scans a `presets` directory beside the executable for
schema-v1 `.json` files.

The browser:

- lists discovered preset files in stable case-insensitive filename order;
- loads the selected file through `InlineEqPreset::loadPresetFile()`;
- provides an Open action for a schema-v1 JSON file outside the local preset
  directory;
- provides a Save action backed by the reusable preset service rather than GUI
  ad-hoc JSON generation;
- Save validates the working schema-v1 model, writes a user-selected JSON path
  through a normal Windows Save dialog with overwrite confirmation, then
  reloads that file as the new clean baseline;
- Reset remains an in-memory restoration to the last loaded/saved baseline and
  is separate from Save;
- reports parse/schema/save errors without replacing the current valid editor
  model.

The loaded model preserves schema-v1 metadata, ordered output pair, preamp and
filter order.

## Editor model

Step 5 introduces a pure GUI-local `PresetEditorModel`.

It owns:

- the loaded immutable baseline preset;
- a working preset;
- selected filter index;
- dirty state;
- plot frequency/gain range;
- deterministic drag mapping.

Edits are accepted only if the resulting working preset remains schema-v1
valid.

After the first local edit, `sourcePath` and `sourceFnv1a64` in the working
copy are cleared because the edited in-memory model is no longer byte-identical
to the loaded source file.

Dirty state compares semantic preset fields; selecting a row does not make the
preset dirty.

## Filter table and editor

The table exposes every filter in order with:

```text
index
type
frequency Hz
gain dB
Q
```

Selecting a row synchronizes the band-edit controls.

The editable band parameters are:

- type: PK / LSC / HSC;
- frequency Hz;
- gain dB;
- Q.

Preamp is editable separately.

Numeric edit fields have a canonical editor precision:

```text
Frequency Hz : 1 decimal place
Gain dB      : 1 decimal place
Q            : 3 decimal places
Preamp dB    : 1 decimal place
```

A syntactically valid, in-range value is reformatted to that canonical precision
when the edit loses focus, but focus loss does not commit or dirty the working
preset. Update band / Update preamp perform the commit. The numeric-editor
commit path rounds the value to the same canonical precision before passing it
to the generic preset model, so the displayed, analyzed and serialized values
cannot disagree through hidden extra decimals. Generic model operations such as
plot dragging remain precision-preserving for parameters they do not edit.

Normalization is not clamping. Inputs outside the existing schema-v1 range are
rejected rather than silently moved to the nearest boundary, and a value whose
canonical rounded representation would itself violate the range is also
rejected.

Step 5 does not add/remove/reorder filters; those operations are outside the
minimum roadmap requirement and can be added later without changing the schema.

## Response calculation

`HeadroomAnalysis` remains the single project-owned source of production
filter-response math.

The reusable service is extended with deterministic logarithmic response-curve
evaluation using the exact same biquad design/evaluation functions already used
by `analyzePreset()`.

A response point contains:

```text
frequencyHz
filterDb
totalDb = filterDb + preampDb
```

The plot displays `totalDb`.

The response API:

- validates the schema-v1 working preset;
- rejects a non-positive/non-finite sample rate;
- rejects filters at or above Nyquist;
- accepts a response display endpoint up to and including Nyquist;
- uses a logarithmic frequency grid;
- performs no registry, IPC or audio work.

## Plot sample rate

If runtime-status v1 is available and reports a positive sample rate, the plot
uses that runtime sample rate.

If no InlineEQ stream is allocated, the editor uses the currently validated
reference rate:

```text
96000 Hz
```

The UI labels the source as runtime or reference. This fallback is an editor
visualization choice, not a claim that every backend runs at 96 kHz.

## Plot range

The visible engineering range is:

```text
frequency: 5 Hz through Nyquist
gain:      -18 dB through +18 dB
```

Frequency is logarithmic; gain is linear.

The 5 Hz lower bound is used because a logarithmic axis cannot include 0 Hz.
The right edge is the exact Nyquist boundary for the active/reference sample
rate.

The response curve is evaluated through Nyquist. Filter-center editing remains
strictly below Nyquist; the highest draggable integer-Hz center is the greatest
integer Hz below the Nyquist boundary.

The graph provides an engineer-oriented frequency scale:

- labeled 1-2-5 logarithmic ticks where they fit, beginning at 5 Hz;
- a right-edge numeric frequency label at the Nyquist boundary, without a redundant `Nq` suffix;
- horizontal labels at +18, +12, +6, 0, -6, -12 and -18 dB.

Axis labels must remain inside the plot client area and scale with the resized
plot surface.

Win32 child-window/mouse coordinates are physical pixels while Direct2D drawing
coordinates are DIPs. The plot implementation must convert those coordinate
systems explicitly (or derive drawing layout from the render target's DIP
size); it must never use physical `GetClientRect` dimensions directly as
Direct2D drawing coordinates on a scaled desktop.

## Draggable bands

Each filter is represented by a plot handle at:

```text
x = filter frequency
y = filter gain
```

The plot cursor must communicate the actual interaction boundary: ordinary arrow
over non-actionable plot background, and a standard two-dimensional move cursor
over a draggable band handle / while that handle is being dragged.

Dragging a handle changes only frequency and gain:

- x maps logarithmically to frequency;
- y maps linearly to gain;
- frequency is rounded to the nearest 1 Hz;
- gain is rounded to the nearest 0.1 dB;
- Q and type are unchanged;
- values remain clamped to schema-v1 limits and the visible plot range;
- the right-edge display can represent Nyquist while the draggable filter center
  is capped strictly below Nyquist.

A drag is rejected if the resulting working preset fails schema validation.

Dragging is GUI-local in step 5. It does not publish to audio.

The high-frequency drag repaint path must not rebuild unrelated controls on each
mouse-move event. During drag, only the affected filter-table row and changed
numeric editor text are updated; unchanged Type/preset-summary text is not
rewritten. Response-curve rendering remains live, while full headroom/status
text is refreshed on the final mouse-release update. The list-view header and
other static editor chrome must remain stable during continuous drag.

For richer native EQ interaction, mouse-wheel input over a hovered band handle
selects that band and adjusts Q locally while preserving frequency, gain and
type. One standard wheel step uses a 5% multiplicative Q change: wheel up
multiplies Q by 1.05 and wheel down divides Q by 1.05. Each step is formatted
to the canonical 3-decimal Q precision. Interactive wheel adjustment saturates
at Q 0.001 and Q 100 rather than producing an invalid preset. High-resolution
wheel deltas are accumulated until a standard `WHEEL_DELTA` step is reached.

The table, Q editor, dirty state, response curve and headroom analysis refresh
after an accepted wheel step. This remains GUI-local until step 6 and does not
publish to the active runtime bank.

## Window/layout and presentation

Step 5 must be usable as an editor, not merely functionally correct.

The window must:

- open at a size that exposes all required step-5 information without clipped
  text or controls at the validated Windows desktop DPI;
- be resizable with a defined minimum client size;
- reflow/resize the filter table and response plot as the client area grows;
- keep the selected filter row visible;
- keep labels, edit fields, status text and the local-only disclosure fully
  readable rather than overlapping or being cut by the client edge.

The final step-5 presentation uses a restrained neutral-grey palette and follows
the Windows light/dark application preference dynamically. Theme work is
control-panel-only and must not add dependencies/work to the ASIO process.

The accepted v0.19 light-mode surface remains the light presentation baseline.
Dark presentation must cover the complete client area, including static/status
bands, edits, combos, pushbuttons, the filter table/header and Direct2D response
plot. The standard title bar uses the documented
`DWMWA_USE_IMMERSIVE_DARK_MODE` attribute. Runtime mode changes are detected by
reloading the app theme preference when Windows sends setting/theme change
notifications. Private/ordinal `uxtheme.dll` dark-mode APIs and undocumented
theme-class strings are out of scope.

Dark combo-box keyboard focus must remain visible without using the XOR
`DrawFocusRect` primitive; use the neutral theme focus border instead. The
section separator is an explicitly painted single line rather than a native
`SS_ETCHEDHORZ` edge so the light-mode highlight cannot leak into dark mode.

Data selection uses one theme-relative monochrome visual language rather than
the Windows accent-blue fill: the selected filter-table row and selected combo
popup item use near-white with dark text in dark mode and charcoal with white
text in light mode. This mirrors the selected EQ-plot handle in each theme and
keeps selection visible against both dark and light backgrounds. The filter
table suppresses native focused-selection/focus painting so clicking a row
cannot reintroduce the Windows accent-blue fill. The rule applies to ASIO
Device, EQ Preset and filter Type popup lists.

Stock Win32 controls must opt into the supported Windows visual-style path through
Microsoft.Windows.Common-Controls v6. Disabled button captions should therefore
use the system/themed renderer rather than a custom owner-draw workaround solely
for anti-aliased disabled text. Custom rendering remains reserved for the later
light/dark presentation work where the native theme surface is insufficient.

## Headroom display

After every accepted local edit, the control panel reruns the existing
`analyzePreset()` at the plot sample rate and displays:

- modeled headroom;
- recommended preamp.

A local model that is schema-valid but incompatible with the current plot
sample-rate/Nyquist is shown as a response/headroom error; the audio process is
not involved.

## Editor status / playback boundary

The editor status line uses audio-engineering terminology:

```text
Preset: Clean | Modified
Sample Rate: <rate> kHz [(reference)]
Headroom: <dB>
Recommended Preamp: <dB>
```

The graph axes are the authoritative frequency/gain range display; no duplicate
textual range strip is shown beneath the graph.

The step-5 playback boundary remains explicit with the concise notice:

```text
Preset editing only - changes are not applied to playback.
```

This notice remains visible whenever the preset editor is present.

Static text bands use one consistent metric contract: single-line vertical
centering plus a 6-DIP left/right text inset for left-aligned text. Centered
notices remain centered, and path text retains path ellipsis. Combo boxes and
their popup lists use neutral theme/system-shadow frames in both light and dark
modes; Windows accent-blue focus/popup borders are not part of the InlineEQ
editor visual language.

Light mode uses a restrained slate-blue interaction accent rather than mixing
bright Windows accent-blue buttons with near-black data selection/plot geometry.
Normal controls remain neutral at rest. The slate accent family is limited to
button hover/focus/press state, selected table/combo items, the response curve
and the selected EQ handle. Dark mode retains the accepted neutral monochrome
palette unchanged.

## Deterministic validation

Offline gates add:

```text
RESPONSE_CURVE_TESTS=PASS
MOUSE_WHEEL_Q_TESTS=PASS
EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
```

The response test proves:

- flat filter cascade + preamp produces the preamp value across the curve;
- a +6 dB PK at its center evaluates to +6 dB within numerical tolerance;
- an exact Nyquist response endpoint is evaluable;
- Nyquist-invalid filter centers are rejected.

The editor-model tests prove:

- loading establishes a clean baseline;
- row selection does not dirty the model;
- parameter edit dirties it and clears source identity;
- equivalent restoration clears dirty state;
- drag x is logarithmic;
- drag y is linear;
- drag preserves type/Q;
- wheel-Q changes only Q, supports deterministic restoration and honors the
  canonical schema bounds;
- the display endpoint maps to Nyquist while a right-edge drag clamps the
  filter center to the configured strict sub-Nyquist limit.

## Acceptance

Phase 3 step 5 closes only after:

1. all prior build/semantic gates remain green;
2. `RESPONSE_CURVE_TESTS=PASS`;
3. `PRESET_EDITOR_MODEL_TESTS=PASS`;
4. callback and host-forwarding bodies remain byte-for-byte identical to v0.12;
5. the browser loads the canonical DT770 preset and shows exactly ten filters,
   channels 0/1 and preamp -5.8 dB;
6. table selection and editor controls stay synchronized;
7. a table edit updates the response/headroom locally and marks the model dirty;
8. dragging a band updates frequency/gain, table and response locally without
   changing the active runtime bank;
9. backend configuration remains Yamaha throughout the step-5 UI validation;
10. playback remains clean while the editor/plot is active;
11. the initial window shows all required controls/status text without clipping,
    the selected row is visible and the window resizes without control overlap;
12. the response plot grows with its pane, spans 5 Hz through the active/reference
    Nyquist boundary, labels the 1-2-5 engineering frequency grid/Nyquist and
    shows the +18 through -18 dB vertical scale;
13. light/dark presentation follows the Windows application preference with a
    neutral-grey palette;
14. preset Save writes a schema-v1 JSON file through the reusable preset
    service, reloads it as the clean baseline, and remains local-only;
15. mouse-wheel Q adjustment updates the selected local band/table/response while
    leaving the active runtime bank unchanged.

No live publication/bypass/hardware-panel behavior belongs to step 5.
