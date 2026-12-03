# Control-panel reusable services v1

Status: **Phase 3 step 3 canonical contract — runtime validated**

This contract packages the already validated non-realtime preset/control-model
code into a reusable Windows-native C++ library for the standalone control
panel.

## Library boundary

The reusable target is:

```text
InlineEqControlServices
```

It is a static C++17 library and has **no ASIO SDK dependency**.

It contains:

- schema-v1 preset model/validation/file loading;
- Equalizer APO text import/export;
- headroom/response analysis;
- installed-ASIO backend catalog/configuration.

The ASIO proxy and future control-panel executable link the same services
rather than maintaining separate implementations.

## Preset / EQAPO / headroom

The existing validated implementations remain authoritative:

- `PresetLoader`
- `EqApoText`
- `HeadroomAnalysis`

Their schema and transfer semantics do not change in this refactor.

Existing reference/self-test gates must continue to pass while linking through
the shared service library.

## Backend catalog/configuration

`BackendCatalog` owns the Windows registry contract:

```text
installed ASIO catalog:
HKLM\SOFTWARE\ASIO

selected InlineEQ backend:
HKCU\Software\InlineEQ ASIO
BackendCLSID
BackendName
```

The catalog:

- enumerates valid installed ASIO entries;
- excludes the InlineEQ proxy CLSID from selectable backends;
- reads the existing per-user selection;
- writes a selected installed backend for future stream initialization;
- resolves the configured CLSID against the installed catalog;
- fails closed for self-selection, invalid configuration or missing backend.

Changing backend configuration remains restart-bound. This service does not
retarget an active ASIO stream.

The proxy's existing `BackendSelection` API remains as a thin adapter so
runtime behavior and error semantics are preserved while the GUI receives a
reusable catalog surface.

## GUI ownership

The future control panel may use the library to:

- enumerate/select a backend;
- load and validate JSON presets;
- import/export Equalizer APO text;
- calculate headroom/response information.

These operations are non-realtime and never execute in the ASIO callback.

Live publication and bypass remain separate Phase 2 protocols; runtime
telemetry remains the Phase 3 runtime-status protocol.

## Validation

Step-3 acceptance requires:

1. `InlineEqControlServices` builds without ASIO SDK include paths;
2. existing preset/schema/EQAPO/headroom gates remain green while using the
   library;
3. a synthetic backend-catalog/service self-test reports
   `CONTROL_SERVICES_TESTS=PASS`;
4. the proxy's `processOutputBuffer()` and host callback-forwarding bodies
   remain byte-for-byte identical to v0.11;
5. the proxy still resolves the currently configured Yamaha backend through the
   same HKCU/HKLM contract;
6. Yamaha 96 kHz / 64-sample runtime remains clean after the refactor.

No GUI widgets are part of step 3.
