# InlineEQ ASIO Phase 3 editor UI / DPI v0.17

This snapshot is a bounded successor to the v0.16 full-range response plot.

It addresses the remaining pre-behavior editor blockers:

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

This snapshot still does not add dynamic light/dark theming, mouse-wheel Q,
live preset publication, bypass UI or hardware control-panel launch.

The validated v0.12 ASIO proxy remains the registered runtime proxy during GUI
validation. Do not register the v0.17 proxy.
