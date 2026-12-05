# v1.0.0 clean baseline and build frontier

Date: 2026-12-05

## Owner machine baseline

The owner performed a complete uninstall with Revo Uninstaller, rebooted, then
created a fresh clone of the public default branch.

The fresh clone initially resolved to:

~~~text
646d9cc9104c3efd537303ea1b5c58e863c00f69
~~~

Before any new InlineEQ build or install, the owner ran:

~~~powershell
.\tools\Audit-InlineEqRegistration.ps1 -ExpectAbsent
~~~

Observed evidence:

~~~text
REGISTRATION_AUDIT_EXPECTATION=ABSENT
=== REGISTRY VIEW Registry64 ===
ASIO_INLINEEQ_MATCH_COUNT=0
CLSID_PRESENT=False
CLSID_DESCRIPTION=
INPROC_SERVER32=
THREADING_MODEL=
LEGACY_PHASE1_KEY_PRESENT=False
=== REGISTRY VIEW Registry32 ===
ASIO_INLINEEQ_MATCH_COUNT=0
CLSID_PRESENT=False
CLSID_DESCRIPTION=
INPROC_SERVER32=
THREADING_MODEL=
LEGACY_PHASE1_KEY_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

**Confirmed:** canonical InlineEQ ASIO/COM registration is absent from both
registry views after uninstall/reboot, and the historical Phase1 ASIO key is
absent.

## Versioning decision made before build

The owner explicitly agreed that the first public v1.0.0 should not be merely
an installer/version-label wrapper around binaries whose own metadata still
reported 0.39.0.

The repository was therefore changed before the owner build so the candidate
binary identity is coherently v1.0.0:

- CMake project version 1.0.0;
- proxy build artifact `InlineEqAsioProxyV100.dll`;
- proxy, control panel and backend launcher carry Windows file/product version
  1.0.0.0;
- setup and ARP product version 1.0.0;
- v0.39 remains the validated behavior baseline only.

The old v0.39 byte identities remain historical evidence and are not reused as
v1.0.0 candidate identities.

## Installer ownership model

Because the first v1.0.0 binary hashes do not exist until the clean build,
staging records the actual fresh identities in the release manifest. Packaging
requires the stage and installer source to resolve to the same clean Git
commit. The exact manifest is embedded into install/uninstall transaction
sources as `InlineEqPayloadLedger.json`.

This keeps destructive uninstall ownership hash-pinned even if the installed
manifest is missing or corrupt. Unknown paths remain outside installer
ownership.

## Current frontier

The clean machine state is established. Repository source has advanced after
the initial fresh clone, so the owner must pull latest `main` before building.

The next evidence is the complete root-build transcript. Required terminal
success includes:

~~~text
V100_BINARY_VERSION_GATE=PASS
INLINEEQ_V100_CANDIDATE_BUILD=PASS
INLINEEQ_ROOT_BUILD=PASS
~~~

Then freeze exact v1.0.0 proxy/control-panel/backend-launcher/setup byte counts
and SHA256 values before release publication or installation.
