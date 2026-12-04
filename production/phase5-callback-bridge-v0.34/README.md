# InlineEQ ASIO v0.34 callback-completion successor

Status: **unregistered build-only successor; not accepted for live use yet**

This directory is an exact successor snapshot of the accepted Phase 3 source,
with the generic ASIO callback-completion bridge being hardened before broader
sample-rate/backend claims or installer packaging.

Accepted rollback runtime remains:

```text
production/phase3-listen-bypass-v0.33
InlineEqAsioProxy.dll
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

v0.34 safety isolation:

- output DLL name is `InlineEqAsioProxyV034.dll`;
- `DllRegisterServer` and `DllUnregisterServer` are source-disabled and
  return `E_ACCESSDENIED`;
- build output uses `build-successor-x64`;
- do not edit the live registry to point to this DLL until the source/build
  gate is reviewed and a controlled rollback procedure is specified.

Canonical bridge design:
`../../docs/callback-completion-bridge-v1.md`.

Build:

```powershell
.\build.ps1 -AsioSdkDir "<ASIO SDK root>"
```

The build must pass every inherited deterministic gate plus:

```text
CALLBACK_COMPLETION_BRIDGE_MODEL=PASS
CALLBACK_COMPLETION_STATE_TESTS=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
```

No registration action is part of this build.
