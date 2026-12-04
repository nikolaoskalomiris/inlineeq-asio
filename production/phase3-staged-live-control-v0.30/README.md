# InlineEQ ASIO Phase 3 staged live-control client extraction v0.30

This snapshot is the second bounded Phase 3 step-6 successor. It preserves the
validated v0.29 live-preset client boundary, accepted editor/UI behavior and
realtime path while extracting the existing Phase 2 bypass mapping transport
into a reusable non-realtime C++ client library.

New v0.30 boundary:

- `InlineEqBypassClient` owns bypass shared-memory open/map/version validation,
  atomic requested-state writes, toggle compare/exchange and requested/applied
  state reads;
- `YamahaInlineEQControl.exe` delegates to that library rather than owning a
  private duplicate of the mapping/CAS logic;
- existing command-line success/usage/failure exit classes remain
  `0` / `2` / `3` / `4` / `5`;
- reusable client state exposes requested and callback-applied values separately,
  plus typed failure class, system error and error text for later GUI use;
- `InlineEqBypassClientProbe.exe` validates requested/applied divergence,
  callback convergence, idempotent ON, toggle, protocol rejection and unavailable
  mapping behavior with the proxy stream closed;
- the validated v0.29 `InlineEqLivePresetClient` boundary is unchanged;
- no GUI publication action or bypass widget is added yet;
- no proxy/realtime code is changed.

The remainder of this README describes inherited v0.29/v0.28 editor behavior.

It removes repaint churn observed during otherwise-correct graph dragging without
changing layout, colors, DSP, model semantics or runtime behavior:

- drag/wheel updates mutate only the affected filter-table row instead of
  deleting and rebuilding the complete list view on every interaction tick;
- the filter Type combo is only reselected when its value actually changes;
- static/edit text is only rewritten when the formatted string changes;
- intermediate drag frames update the response curve but defer full
  status/headroom text refresh until mouse release;
- Direct2D plot invalidation does not request a redundant background erase
  because the plot renderer already clears the entire render target.

It adds the missing roadmap-required local mouse-wheel Q interaction:

- wheel input is accepted only while the pointer is over a plot band handle;
- hovering a different handle selects that filter before applying Q;
- wheel up increases Q by a 5% multiplicative step and wheel down decreases Q
  by the reciprocal step;
- Q is canonicalized to 3 decimals after every wheel step and constrained to
  the schema-v1 range, with a minimum canonical Q of 0.001 and maximum 100;
- high-resolution/partial wheel deltas are accumulated until a standard
  `WHEEL_DELTA` step is reached;
- frequency, gain and filter type are preserved exactly;
- table, numeric editors, preset dirty state, response curve and headroom refresh
  immediately after each accepted Q step;
- this remains GUI-local and performs no live-preset publication or ASIO work.

It adds deterministic numeric editor normalization without changing the frozen
v0.25 visual design:

- Frequency is canonicalized to 1 decimal place;
- Gain is canonicalized to 1 decimal place;
- Q is canonicalized to 3 decimal places;
- Preamp is canonicalized to 1 decimal place;
- valid alternate spellings such as `-1`, `-0.70`, `2`, or scientific
  notation are reformatted on edit focus loss without committing the preset;
- Update band / Update preamp commit the same canonical numeric value that the
  editor displays, preventing hidden extra precision from being serialized;
- normalization rounds to the canonical precision but never silently clamps an
  out-of-range value;
- raw and normalized values must both satisfy the existing schema-v1 bounds.

It unifies selection presentation across the editor's data controls:

- remove Windows accent-blue selection from the filter table and combo popup lists;
- use the same inverse monochrome selection language as the EQ plot handle:
  near-white selection with dark text in dark mode, and charcoal selection with
  white text in light mode;
- apply that behavior consistently to the filter table, ASIO Device dropdown,
  EQ Preset dropdown and filter Type dropdown;
- keep collapsed combo surfaces, focus borders, button focus behavior and all
  editor semantics unchanged.

It adds a restrained light-mode interaction palette while preserving the
accepted dark-mode palette unchanged:

- introduce a muted slate-blue accent family only for light-mode interaction;
- custom-paint light-mode buttons so enabled buttons remain neutral at rest,
  while hover/focus/press states use a soft slate tint and muted slate border
  instead of the bright Windows accent-blue treatment;
- change selected filter-table/combo items from near-black to a pale slate-blue
  selection surface with dark text;
- change the light-mode response curve and selected EQ handle from near-black to
  the same muted slate-blue accent;
- keep the plot grid, axes, background, unselected handle fill and all dark-mode
  colors unchanged.

It closes the remaining control-metrics inconsistencies:

- custom-paint the collapsed surfaces of all three editor combo boxes in both
  light and dark modes so focus never falls back to the Windows accent-blue
  frame;
- subclass each combo's popup-list window and repaint its non-client frame with
  the neutral InlineEQ/system-shadow border instead of the Windows accent color;
- custom-paint the static text bands with DPI-scaled 6-DIP horizontal inset and
  true single-line vertical centering;
- preserve centered notices, path ellipsis and the existing light/dark surface
  colors while regularizing text metrics across title, labels, backend state,
  preset summary/path, plot label and preset status.

It also removes the last status/presentation clutter:

- suppress the native focused list-view selection state so the filter table never
  falls back to Windows accent blue after a click;
- remove the redundant textual plot-range strip under the response graph; the
  graph axes remain the authoritative range display;
- replace implementation-oriented status wording with audio-engineering terms:
  `Preset`, `Sample Rate`, `Headroom`, and `Recommended Preamp`;
- replace the previous "published to audio" notice with the direct operational
  statement: `Preset editing only - changes are not applied to playback.`

- dynamically follow the documented Windows app light/dark preference;
- keep the accepted v0.19 Common Controls v6 rendering unchanged in light mode;
- render the complete control-panel client area with a restrained neutral dark palette in dark mode;
- use documented `DWMWA_USE_IMMERSIVE_DARK_MODE` for the standard title bar;
- repaint Direct2D response geometry, static/edit/list surfaces, buttons, combos and the filter-table header without private `uxtheme.dll` dark-mode hooks;
- re-read the app color preference on `WM_SETTINGCHANGE` and `WM_THEMECHANGED` so an open panel follows Windows mode changes.

- center the numeric Nyquist label on the exact right-edge boundary line, matching the left-edge label geometry;
- use the normal arrow over inert plot background and the standard 2D move cursor only over draggable band handles / during drag;

- stock Win32 controls opt into Microsoft.Windows.Common-Controls v6 visual styles through the executable manifest dependency, so disabled captions use the themed renderer instead of the legacy classic/GDI disabled-text path;
- the right-edge Nyquist frequency label is numeric-only (for example `48k` at 96 kHz) and no longer appends the redundant `Nq` suffix;

- Direct2D response geometry is now computed in DIPs from the render target;
- Win32 physical-pixel mouse coordinates are converted to DIPs before plot
  hit-testing and dragging;
- plot labels/curve/handles therefore inherit the actual resized child surface
  on DPI-scaled Windows desktops;
- user-facing wording is updated to:
  `ASIO Device`, `Apply`, `EQ Preset`, `Open`, `Reset`, `Save`;
- EQ Preset controls are ordered:
  `[dropdown] [Open] [Reset] [Save]`;
- Save is a real local schema-v1 operation backed by the reusable preset
  service and a Windows Save dialog;
- successful Save reloads the file as the new clean baseline;
- Reset remains separate and restores the current baseline in memory.

The reusable preset service adds deterministic JSON serialization and an
atomic same-directory temporary-file replacement path.

The control-services self-test now emits:

```text
PRESET_JSON_WRITE_TESTS=PASS
```

This snapshot still does not add GUI live-preset publication, bypass UI or hardware control-panel launch.

The validated v0.12 ASIO proxy remains the registered runtime proxy during client
validation. Do not register the v0.30 proxy.
