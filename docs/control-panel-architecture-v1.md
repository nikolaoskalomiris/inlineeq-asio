# Native control-panel architecture v1

Status: **Phase 3 canonical architecture contract**

This document defines the first production architecture for the native InlineEQ
control panel. It is intentionally limited to process boundaries, reusable
services and IPC ownership. It does not implement GUI widgets yet.

## Process boundary

The control panel is a separate Windows x64 process:

```text
InlineEqControlPanel.exe
```

It is not loaded into the ASIO host process and must not add GUI code,
window-message handling, rendering, filesystem browsing or user-interaction
work to the realtime callback.

The ASIO proxy remains responsible only for:

- backend ownership;
- buffer routing;
- realtime EQ/bypass;
- immutable bank publication;
- current runtime state/telemetry publication through non-realtime control
  surfaces.

## Phase 2 protocols remain stable

Phase 3 does not redefine the validated Phase 2 wire semantics.

### Live preset publication

Reuse the existing live-preset v1 transport and semantics:

- request/response through the existing Local-session control objects;
- path-based schema-v1 preset load;
- schema/current-stream/headroom validation off realtime;
- immutable bank publication;
- generation/FNV/preamp status.

The GUI should call the protocol directly from C++ rather than spawning
`InlineEqPresetControl.exe`.

For interactive filter edits, the first implementation may serialize the
current GUI model to an application-owned staging JSON file and issue the
existing path-based live-load request. This keeps the Phase 2 protocol stable.

### Bypass

Reuse:

```text
Local\YamahaA1InlineEQControl_v1
```

The GUI writes requested `enabled` state and reads callback-applied
`appliedEnabled`.

The Phase 2 block-boundary hard-bypass semantics remain unchanged.

## GUI-local non-realtime model

Preset editing, response plotting and import/export are control-panel concerns
and remain outside the ASIO process.

The control panel should reuse/refactor the existing project-authored modules:

- `PresetLoader`
- `EqApoText`
- `HeadroomAnalysis`
- schema-v1 definitions/validation

The GUI model owns:

- preset metadata;
- ordered output pair;
- preamp;
- filter table/order;
- calculated response plot;
- headroom analysis;
- dirty/saved state;
- JSON/EQAPO import/export.

Response plotting must use the same filter semantics as the production DSP.
No response calculation belongs in the audio callback.

## Backend selection

The existing configuration contract remains authoritative:

```text
installed ASIO catalog: HKLM\SOFTWARE\ASIO
selected backend:       HKCU\Software\InlineEQ ASIO
values:                  BackendCLSID, BackendName
```

The proxy remains fail-closed if the selected CLSID is missing, invalid,
self-referential or not installed.

The control panel may enumerate installed ASIO entries and write the selected
backend using the same validation rules as `configure-backend.ps1`.

Backend selection is **not a live stream mutation**. A changed backend applies
on the next proxy/backend initialization. The GUI must expose that restart
requirement explicitly rather than pretending that an active ASIO stream was
retargeted.

## Missing runtime-status surface

### Confirmed gap

Phase 2 provides runtime data in proxy process state and post-stop logs, but no
structured IPC surface for the Phase 3 requirements:

- active sample rate;
- active block size;
- backend input/output latency;
- selected output pair and resolved buffer entries;
- sample format;
- current bank generation/source identity/preamp;
- callback count/average/max/deadline/misses;
- bank-switch count;
- requested/applied bypass state;
- bypass transition/bypassed-block/state-reset counts.

The GUI must not parse the log file to obtain live status.

### Phase 3 runtime-status protocol requirement

Add a separate versioned non-realtime runtime-status request/response surface.

The Phase 2 live-preset and bypass wire contracts remain unchanged.

The runtime-status request handler may read existing in-process atomics and
stream metadata **off the realtime callback** and return a coherent snapshot.

The callback must not:

- format strings;
- signal GUI events;
- acquire IPC locks;
- wait;
- perform filesystem/registry work;
- allocate;
- perform extra polling for GUI refresh.

The initial status protocol should expose at least:

```text
protocol version
stream active
backend configured name / installed key / CLSID
sample rate
buffer size
input latency
output latency
ordered output channels
resolved output entries
sample type
active bank generation
active source FNV
active preamp dB
requested bypass state
callback-applied bypass state
callback count
average callback time
maximum callback time
deadline
deadline misses
bank switches
bypass transitions
bypassed blocks
state resets
```

A GUI refresh request must be safe while the stream is active and must never
mutate DSP state.

## Hardware control-panel launcher

Status: **Live-instance successor implemented; owner rebuild/Yamaha validation pending**

The first bounded implementation used a separate helper only when no InlineEQ
runtime was allocated. That safely avoided concurrent backend instances, but
owner validation showed that disabling the Hardware Panel button during active
audio is not acceptable product behavior.

The canonical design now uses the proxy-owned backend instance whenever one is
live. A message-only dispatcher is created on the same lifecycle thread that
initialized the backend; the standalone GUI sends a bounded local request to
that dispatcher and `backend_->controlPanel()` executes against the existing
driver instance. The existing backend `asioMessage()` and
`sampleRateDidChange()` forwarding remains responsible for propagating driver
reconfiguration notifications to the real host.

The standalone helper remains only as the no-runtime fallback, protected by the
cross-process backend ownership guard.

No live hardware-panel protocol operation occurs in the realtime audio callback.
The callback/EQ/host-buffer-forwarding bodies are unchanged.

Canonical contract:
`docs/backend-hardware-control-panel-launcher-v1.md`.
## Native GUI technology

The first implementation should use project-owned C++ with Windows-native UI
dependencies. A minimal dependency direction is:

- Win32 window/message lifecycle;
- Windows common controls for standard widgets;
- Direct2D/DirectWrite for the response plot and custom drawing.

This keeps the control panel native and avoids adding a managed runtime or
webview dependency to the ASIO product.

No UI framework decision may weaken the ASIO process/realtime isolation above.

## Phase 3 implementation order

1. **Complete:** define this control-panel/process architecture.
2. **Active:** add read-only runtime-status/telemetry IPC with no new callback
   I/O, waits, locks or allocation.
3. Refactor/reuse preset/EQAPO/headroom/backend-catalog services for a standalone
   control-panel executable.
4. Add native shell plus backend selector and explicit restart-required state.
5. Add preset browser, filter table and response plot.
6. Add staged live editing through the existing live-preset v1 protocol and
   bypass requested/applied controls.
7. Audit and implement hardware control-panel launch only after its lifecycle
   contract is established.
8. Validate the full control panel on the Yamaha 96 kHz / 64-sample reference
   path with realtime telemetry unchanged.

## Acceptance boundary

Phase 3 may change non-realtime control and UI code, but the validated Phase 2
callback contract remains a hard gate.

Any GUI feature that requires callback allocation, locking, waiting, file I/O,
registry I/O, logging or window/event dispatch is rejected and must be
redesigned off realtime.
