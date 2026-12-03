# InlineEQ ASIO Phase 3 native control-panel shell v0.13

This snapshot implements **Phase 3 step 4 only**: a standalone native Win32
control-panel shell with installed-ASIO backend selection and explicit
restart-required state.

Canonical contract:

- `docs/control-panel-shell-v1.md`

## New executable

```text
InlineEqControlPanel.exe
```

The shell:

- enumerates installed backends through `InlineEqControlServices`;
- selects the currently persisted backend on launch;
- enables Apply only for an unsaved backend change;
- writes configuration only through the validated backend service;
- compares saved configuration with runtime-status v1;
- explicitly reports when a host restart is required;
- reports next-start application when no InlineEQ stream is allocated.

It does not instantiate ASIO drivers, call a backend `controlPanel()`, edit
presets, publish live parameters, control bypass or draw a response plot.

## Shared runtime-status client

The GUI and existing `InlineEqRuntimeStatus.exe` share
`InlineEqRuntimeStatusClient.lib`.

This is a client-side refactor only; runtime-status v1 protocol/server layout
is unchanged.

## State model

`InlineEqControlPanelModel.lib` contains pure backend-selection/restart state
logic. The build gate requires:

```text
CONTROL_PANEL_STATE_TESTS=PASS
```

## Audio proxy

The proxy source is retained for the full regression build, but step 4 does
not require retargeting the already validated v0.12 ASIO registration merely
to add a separate GUI process.

Do not add preset/filter/plot/live-edit/bypass/hardware-panel UI in this
snapshot.
