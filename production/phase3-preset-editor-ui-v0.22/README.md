# InlineEQ ASIO Phase 3 monochrome selection polish v0.22

This snapshot is a bounded successor to the visually accepted v0.21 light/dark surface.

It unifies selection presentation across the editor's data controls:

- remove Windows accent-blue selection from the filter table and combo popup lists;
- use the same inverse monochrome selection language as the EQ plot handle:
  near-white selection with dark text in dark mode, and charcoal selection with
  white text in light mode;
- apply that behavior consistently to the filter table, ASIO Device dropdown,
  EQ Preset dropdown and filter Type dropdown;
- keep collapsed combo surfaces, focus borders, button focus behavior and all
  editor semantics unchanged.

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

This snapshot still does not add mouse-wheel Q, live preset publication, bypass UI or hardware control-panel launch.

The validated v0.12 ASIO proxy remains the registered runtime proxy during GUI
validation. Do not register the v0.22 proxy.
