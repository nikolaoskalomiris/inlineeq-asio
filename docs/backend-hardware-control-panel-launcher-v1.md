# Backend hardware control-panel launcher v1

Status: **Phase 3 step 7 live-instance Yamaha validation PASS**

## Product requirement

The selected ASIO device's hardware panel must remain available while InlineEQ
owns and streams through that backend. Requiring the user to close the stream
first is rejected product behavior.

The initial helper-only implementation proved safe second-instance exclusion,
but its active-stream UI policy was intentionally superseded after owner
validation showed that it disabled the Hardware Panel button during otherwise
clean Yamaha playback.

## ASIO lifecycle contract

An ASIO driver's control panel is part of the driver/host reconfiguration
contract. A settings change may cause the driver to notify the host through the
registered callbacks, including reset/buffer-size/sample-rate notifications.
The host performs any required reset at a safe point.

InlineEQ already forwards backend `asioMessage()` and
`sampleRateDidChange()` callbacks to the real host. The hardware-panel path
therefore must operate on the backend instance already owned by InlineEQ rather
than creating a competing instance while audio is live.

## Primary live-instance path

When an InlineEQ backend instance is allocated:

1. the proxy creates a hidden message-only dispatch window on the same thread
   that initialized the selected ASIO backend;
2. the proxy publishes a small local shared-memory control block containing the
   live backend CLSID and dispatcher identity;
3. the standalone InlineEQ panel confirms that the selected combo-box backend
   matches the live backend;
4. clicking `Hardware Panel` posts a registered Windows message to that live
   dispatcher;
5. the dispatcher calls `backend_->controlPanel()` on the backend-owning
   lifecycle thread;
6. the GUI waits only for bounded request acceptance, not for the vendor panel
   to close;
7. backend reset/sample-rate/buffer notifications continue through the existing
   ASIO callback forwarding path.

The audio callback never reads or waits on this protocol.

If the host lifecycle thread does not pump the dispatch message, the client
times out after a bounded interval and fails closed. It must not fall back to a
second live backend instance.

## No-runtime fallback

When no InlineEQ backend is allocated, `InlineEqBackendPanelLauncher.exe`
remains available as a convenience fallback.

The helper:

- validates the selected installed 64-bit ASIO backend CLSID;
- acquires `Local\InlineEQBackendInstanceOwner_v1`;
- creates and initializes one temporary backend instance;
- calls `IASIO::controlPanel()`;
- keeps the backend alive while an observed modeless same-process vendor panel
  remains visible;
- releases the backend and exits when the panel lifecycle is complete.

The proxy and helper share the ownership guard so two InlineEQ-owned backend
instances cannot coexist.

## GUI routing policy

The `Hardware Panel` button has three states:

- **LiveBackend:** enabled when a live InlineEQ backend control endpoint exists
  and the selected backend matches it;
- **StandaloneHelper:** enabled when no InlineEQ runtime is allocated;
- **Disabled:** no backend selected, runtime state unknown, selected backend does
  not match the live backend, or an allocated runtime lacks the live-control
  endpoint.

The old message `close the allocated InlineEQ stream first` is no longer an
accepted policy.

## Realtime boundary

The validated bodies of:

- `processOutputBuffer()`;
- `forwardBufferSwitch()`;
- `forwardBufferSwitchTimeInfo()`

remain unchanged by the live-instance control-panel successor.

The new mapping, events, Windows-message dispatch and vendor
`controlPanel()` invocation are lifecycle/UI operations only.

## Current capability boundary

The current DSP runtime still fail-closes unless the sample rate is exactly
96 kHz. Buffer size is not hard-coded to 64 samples, but 64 samples is the
validated target.

Therefore Phase 3 step 7 validates only opening/closing the Yamaha panel during
the existing 96 kHz / 64-sample stream. Do **not** change sample rate or buffer
size during this gate.

Supporting all backend-exposed rates/buffer sizes, and preserving audible
playback across supported driver reconfiguration, remains a later runtime
generalization task.

## Build acceptance for the live-instance successor

The clean owner rebuild must retain every inherited gate and additionally
report:

```text
BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
```

The Release artifact set must additionally contain:

```text
InlineEqBackendPanelClient.lib
InlineEqBackendPanelControlProbe.exe
```

alongside the existing helper/lifetime/guard artifacts.

## Yamaha owner validation

After build/registration review of the successor:

1. start the validated Yamaha 96 kHz / 64-sample topology;
2. confirm clean audio and zero callback deadline misses;
3. open `InlineEqControlPanel.exe`;
4. require `Hardware Panel` to be enabled with live-access status;
5. click it while audio continues;
6. require the Yamaha panel to open from the existing live backend instance;
7. do not alter Yamaha sample rate or buffer size during this Phase 3 gate;
8. close/reopen the Yamaha panel at least once;
9. capture runtime telemetry after panel use and require the same backend,
   96 kHz / 64-sample stream and zero callback deadline misses.

Only after that sequence passes may Phase 3 step 7 be marked complete.


## Live-instance owner build result

Clean x64 Release build of
`493a383f39a9bd7499bf5ff56d4271919a00da63` passed:

```text
BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
PROXY_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

The proxy is 252928 bytes. Registration and Yamaha live-instance validation
remain pending.


## Live-instance canonical registration result

```text
REGISTERED_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
CANONICAL_ASIO_NAME=InlineEQ ASIO
LEGACY_PHASE1_KEY_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

Yamaha live-instance hardware-panel validation is now the only remaining
Phase 3 step-7 gate.


## Yamaha live-instance validation result

The exact registered live-instance successor

```text
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

passed the owner Yamaha validation at 96 kHz / 64 samples.

Observed UI:

```text
Hardware Panel: enabled
status: Hardware panel: access available
```

The Yamaha vendor panel opened successfully on every attempt made while the
InlineEQ stream remained active. Owner report: audio remained clean throughout.

Runtime counters advanced continuously from 76236 callbacks at baseline to
187001 while the vendor panel was open and 224222 after repeated close/reopen.
Across all captures:

```text
callbackMaximumUs=391.900
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackStateResets=0
previewActive=0
```

**Result:** Phase 3 step 7 **PASS**.

Sample-rate/buffer changes were deliberately not exercised. Broader live
reconfiguration remains a later runtime-generalization task.
