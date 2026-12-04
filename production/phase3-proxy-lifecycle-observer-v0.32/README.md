# InlineEQ ASIO proxy lifecycle observer v0.32

**BUILD-ONLY DIAGNOSTIC. DO NOT REGISTER THIS DLL.**

Derived from validated registered v0.12 solely to implement
`docs/proxy-lifecycle-observer-v1.md`.

Audio semantics remain v0.12: same backend buffers, zero FIFO, same EQ and the
same semantic `insideHostCallback_` / `pendingOutputReady_` behavior.

Diagnostic isolation:
- DLL output: `InlineEqAsioProxyObserver.dll`
- runtime client: `InlineEqRuntimeStatusObserver.exe`
- separate runtime-status v2 mapping/events/mutex names
- no register/unregister scripts
- DllRegisterServer and DllUnregisterServer return E_ACCESSDENIED

No callback-path I/O, allocation, waits, locks, recovery behavior or audio
buffering is added. The existing EQ sample loop adds only an integer OR
accumulator over samples it already reads for pre-EQ signal-progress telemetry.

Build with the same `build.ps1 -AsioSdkDir <sdk>` contract. A successful build
does not authorize registration or loading this DLL into Potato.
