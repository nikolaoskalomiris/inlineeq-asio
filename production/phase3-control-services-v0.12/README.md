# InlineEQ ASIO Phase 3 reusable control services v0.12

This snapshot implements **Phase 3 step 3 only**: package the validated
non-realtime preset/model/backend code as reusable services for the future
native control panel.

Canonical contract:

- `docs/control-services-v1.md`

## Reusable library

```text
InlineEqControlServices.lib
```

contains:

- schema-v1 preset loading/validation;
- Equalizer APO import/export;
- headroom/response analysis;
- installed-ASIO backend catalog and per-user backend configuration.

The library has no ASIO SDK dependency. The ASIO proxy and validation probes
link the same service implementation.

## Backend catalog

`BackendCatalog` owns the existing registry contract:

```text
HKLM\SOFTWARE\ASIO
HKCU\Software\InlineEQ ASIO
```

The proxy's previous `BackendSelection` surface remains a thin adapter over
the shared catalog.

Backend selection remains restart-bound and does not retarget an active stream.

## Validation

All prior gates remain, plus:

```text
CONTROL_SERVICES_TESTS=PASS
```

The service probe also supports:

```text
InlineEqControlServicesProbe.exe --list
```

to enumerate the installed ASIO catalog without using the ASIO SDK.

Do not register v0.12 until exact build identities and the callback-isolation
audit are recorded.
