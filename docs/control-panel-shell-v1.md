# Native control-panel shell / backend selection v1

Status: **Phase 3 step 4 canonical contract — runtime validated**

This contract implements only the native control-panel shell, installed-ASIO
backend selector and explicit restart-required state.

Preset browsing/editing, response plotting, live parameter publication, bypass
controls and backend hardware-control-panel launching remain later roadmap
steps.

## Process boundary

The executable is:

```text
InlineEqControlPanel.exe
```

It is a standalone Windows x64 Win32 GUI process. It is not loaded into the
ASIO host and does not add GUI/message/rendering work to the proxy callback.

The shell uses:

- Win32 window/message lifecycle;
- standard Windows controls;
- the validated `InlineEqControlServices` backend catalog/configuration API;
- the validated runtime-status v1 request/response transport through a reusable
  non-realtime client helper.

No ASIO SDK headers or backend COM instance are required by the control-panel
target.

## Backend selector

The selector enumerates the installed backend catalog through
`InlineEqBackendCatalog::enumerateInstalledBackends()`.

The production InlineEQ proxy CLSID is excluded exactly as in the validated
v0.12 catalog.

The persisted selection remains:

```text
HKCU\Software\InlineEQ ASIO
BackendCLSID
BackendName
```

Apply uses `InlineEqBackendCatalog::writeConfiguration()`; therefore a
selection is written only if the selected registry-key/CLSID pair still exists
in the installed ASIO catalog and is not the InlineEQ proxy.

The GUI does not instantiate the selected ASIO backend and does not call
`controlPanel()`.

## Dirty state

The Apply button is enabled only when the selected catalog CLSID differs from
the persisted configured CLSID.

Changing the combo without pressing Apply never writes the registry.

Refresh discards an unsaved combo change and reloads:

- installed catalog;
- persisted backend configuration;
- runtime backend observation.

## Restart-required semantics

Backend configuration is restart-bound and never retargets an already
allocated backend instance.

The UI compares the persisted configured backend CLSID with runtime-status v1:

### Runtime status available

If the saved CLSID equals the currently allocated runtime backend CLSID:

```text
Active backend matches saved configuration.
```

If they differ:

```text
RESTART REQUIRED - saved backend differs from the active backend.
```

This comparison remains valid when `streamActive=0` because the
runtime-status server exists while buffers are allocated and therefore the
backend instance is still established.

### Runtime status unavailable

If the runtime-status mapping is unavailable, no allocated InlineEQ stream is
observable. The shell reports:

```text
No allocated InlineEQ stream. Saved backend will apply on next start.
```

This is not displayed as a restart-required condition.

### Runtime-status error

Protocol/time-out/system errors are distinct from normal unavailability. The
shell reports that runtime state is unknown and conservatively tells the user
to restart the audio host after changing the backend.

## Runtime-status client reuse

The command-line `InlineEqRuntimeStatus.exe` and the control panel share a
new non-realtime `RuntimeStatusClient` implementation.

This is a client-side refactor only. Runtime-status v1 named objects, snapshot
layout and proxy server are unchanged.

## State model

A pure `ControlPanelState` evaluator owns the shell decision logic:

- whether Apply is enabled;
- whether a persisted-vs-runtime mismatch requires restart;
- the user-visible backend state message.

It performs no registry, IPC or GUI work and is covered by a deterministic
probe.

## Acceptance

Phase 3 step 4 closes only after:

1. `InlineEqControlPanel.exe` builds as a separate Win32 x64 process without
   ASIO SDK include paths;
2. all retained Phase 2/Phase 3 offline gates remain green;
3. `CONTROL_PANEL_STATE_TESTS=PASS`;
4. callback and host-forwarding bodies remain byte-for-byte identical to v0.12;
5. the GUI enumerates the validated installed catalog and selects the persisted
   Yamaha configuration on launch;
6. selecting a different backend without Apply changes only GUI dirty state;
7. Apply persists through the validated backend service and never retargets an
   active stream;
8. saved/runtime mismatch is displayed explicitly as restart required, while
   no allocated stream is displayed as next-start application;
9. restoring Yamaha leaves the production configuration at the canonical
   Yamaha CLSID.

No preset/filter/plot/live-edit/bypass/hardware-panel widgets belong to step 4.
