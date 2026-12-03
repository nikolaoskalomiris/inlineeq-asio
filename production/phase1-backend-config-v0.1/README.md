# InlineEQ ASIO Phase 1 backend-config v0.1

This is the first production-development snapshot after the frozen Yamaha v0.4
prototype.

Scope is deliberately narrow: **backend identity only**.

Changed:
- the ASIO backend is no longer hard-coded to `Yamaha Steinberg USB ASIO`;
- selection is stored per-user under `HKCU\Software\InlineEQ ASIO`;
- both `BackendCLSID` and `BackendName` are stored;
- the DLL validates that the configured CLSID still exists under
  `HKLM\SOFTWARE\ASIO` before instantiating it;
- self-selection is rejected.

Unchanged from the validated realtime path:
- backend-owned ASIO buffers are exposed directly to the host;
- no FIFO/worker/audio transport;
- callback ordering;
- deferred `outputReady()`;
- fixed DT770 EQ;
- 96 kHz guard;
- `ASIOSTInt32LSB` guard;
- output L/R assumptions.

## Configure Yamaha for the first regression test

```powershell
.\configure-backend.ps1 -List
.\configure-backend.ps1 -AsioName "Yamaha Steinberg USB ASIO"
.\preflight.ps1
```

Configuration does not require administrator rights. ASIO COM registration does.

Do not uninstall the frozen v0.4 fallback until this snapshot passes the same
96 kHz / 64-sample / Low Latency validation.
