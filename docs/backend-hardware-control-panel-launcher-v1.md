# Backend hardware control-panel launcher v1

Status: **Phase 3 step 7 clean owner build passed; Yamaha live validation pending**

## Decision

InlineEQ does not call a selected backend's ASIO `controlPanel()` from the
standalone GUI process and does not invoke the live proxy-owned backend object
from an arbitrary IPC worker thread.

The selected backend hardware panel is instead opened by a short-lived helper:

```text
InlineEqBackendPanelLauncher.exe
```

The helper is spawned by `InlineEqControlPanel.exe` only when no allocated
InlineEQ runtime-status server is observable.

## Lifecycle rationale

The existing production proxy loads a selected ASIO backend by resolving the
installed backend CLSID, creating that COM class, calling `IASIO::init(sysRef)`
and retaining the object for the backend lifetime.

The project has no validated portable contract for either:

- creating a second instance while the same backend is already owned by an
  active/allocated InlineEQ proxy; or
- invoking the live proxy-owned backend's `controlPanel()` from an unrelated
  control-worker thread.

Both paths are therefore rejected.

## Helper lifecycle

The helper:

1. receives one backend CLSID from the GUI;
2. re-enumerates the 64-bit installed ASIO catalog and rejects a missing,
   stale or InlineEQ-self CLSID;
3. acquires the shared InlineEQ backend-instance ownership guard;
4. initializes COM as an STA;
5. creates a hidden same-process top-level owner window;
6. instantiates the selected backend COM server using the same CLSID
   class/interface convention as the audited proxy;
7. calls `IASIO::init(ownerWindow)`;
8. calls `IASIO::controlPanel()`;
9. if the call returns while a same-process vendor top-level panel remains
   visible, keeps the backend alive and pumps the helper STA message queue until
   that panel closes;
10. releases the backend, COM apartment and ownership guard only after the
    modal call has returned and any observed modeless vendor panel has closed.

The helper never creates ASIO buffers and never starts an audio stream.

The modeless-panel hold is required because `IASIO::controlPanel()` is not a
portable modal-dialog contract. A driver may return from the call while its
control-panel window remains open. The helper therefore keeps the COM object
alive and services the STA queue for same-process visible top-level vendor
windows. A short initial grace interval catches panels created immediately
after the call returns.

## Cross-process backend ownership

Both the production proxy backend lifetime and the helper use:

```text
Local\InlineEQBackendInstanceOwner_v1
```

The proxy acquires the guard before backend COM initialization and releases it
after backend teardown. The helper holds it for its entire vendor-panel backend
lifetime.

This closes the race where an audio host begins InlineEQ initialization while
the hardware-panel helper is opening, or vice versa. The losing path fails
closed rather than allowing two InlineEQ-owned instances of the selected
backend.

The guard is acquired only during non-realtime lifecycle work. It is not read,
waited on or modified by `processOutputBuffer()`, buffer-switch forwarding,
`outputReady()`, or any realtime callback.

## GUI policy

The standalone UI exposes a `Hardware Panel` button next to the ASIO Device
selector.

Launch is allowed only when:

- an installed backend is selected; and
- runtime-status reports no allocated InlineEQ runtime.

If an InlineEQ backend instance is allocated, even with `streamActive=0`,
launch is blocked because the backend object still exists.

If runtime-status itself is in an error state, launch is fail-closed.

The selected combo-box backend is used. It does not have to be written as the
saved InlineEQ backend before its hardware panel can be inspected.

## Build acceptance

The clean owner build must retain every inherited gate and additionally report:

```text
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
```

The Release artifact set must include:

```text
InlineEqBackendPanelLauncher.exe
InlineEqBackendPanelLifetimeProbe.exe
InlineEqBackendPanelLifetime.lib
InlineEqBackendInstanceGuardProbe.exe
InlineEqBackendInstanceGuard.lib
```

## Yamaha owner validation

After the clean build has been reviewed and the successor proxy has been
registered:

1. start the validated InlineEQ/Yamaha topology and confirm the GUI blocks
   `Hardware Panel` while an InlineEQ backend instance is allocated;
2. dispose/close the InlineEQ stream and refresh the GUI runtime state;
3. select Yamaha Steinberg USB ASIO and open `Hardware Panel`;
4. require the Yamaha hardware panel to open and close normally;
5. while the vendor panel is open, an attempted InlineEQ backend start must
   fail closed rather than create a second InlineEQ-owned backend instance;
6. after closing the vendor panel, restart the validated Yamaha
   96 kHz / 64-sample topology;
7. confirm baseline runtime identity and zero callback deadline misses.

Only after that acceptance may Phase 3 step 7 be marked complete.


## Owner build result

Clean x64 Release build on 2026-12-04 passed.

```text
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
PROXY_SHA256=9AE92DF0813228AC8EFEBC8D2F7CEA239C3A3A87D75D193AA294CAC433292820
```

The helper and both new probe executables are present in the Release artifacts.

This closes build acceptance only. Yamaha live validation remains required.


## Canonical registration result

The clean-built successor proxy was registered and independently audited:

```text
REGISTERED_SHA256=9AE92DF0813228AC8EFEBC8D2F7CEA239C3A3A87D75D193AA294CAC433292820
CANONICAL_ASIO_NAME=InlineEQ ASIO
LEGACY_PHASE1_KEY_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

Live Yamaha lifecycle validation remains pending.
