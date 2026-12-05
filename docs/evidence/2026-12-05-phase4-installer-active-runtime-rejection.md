# Phase 4 installer active-runtime rejection acceptance

Date: 2026-12-05

## Candidate identity

Installer source HEAD:

~~~text
05ca3c6b4d448b6a7ad1fcddbc1b0bf5283c0da1
~~~

Built setup:

~~~text
InlineEQ-ASIO-Setup-0.39.0-x64.exe
bytes 520389
SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
Publisher InlineEQ Audio
NSIS 3.13
signed NO
~~~

The accepted v0.39 release stage remained:

~~~text
PHASE4_STAGE_MANIFEST_SHA256=859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34
PHASE4_PAYLOAD_MANIFEST=PASS
PHASE4_PAYLOAD_HASHES=PASS
~~~

The source/build gates included:

~~~text
PHASE4_TRANSACTION_CLEANUP_CWD_SOURCE=PASS
PHASE4_INSTALLER_SOURCE_GATES=PASS
PHASE4_INSTALLER_BUILD=PASS
~~~

## Pre-test manual runtime state

The exact accepted manual v0.39 proxy remained the sole canonical 64-bit
InlineEQ registration:

~~~text
InlineEqAsioProxyV039.dll
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0

Registry64 ASIO match count 1
Registry32 ASIO match count 0
legacy Phase1 absent
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

No installer-owned Program Files root, Start Menu shortcut or ARP entry existed.

## Active-runtime rejection

While the accepted v0.39 runtime was actively streaming, the setup was invoked
silently.

Observed result:

~~~text
ACTIVE_RUNTIME_INSTALL_EXIT=30
~~~

Exit code 30 is the reviewed active-backend guard failure.

Post-test registration was unchanged:

~~~text
Registry64 ASIO match count 1
InprocServer32 = accepted manual v0.39 development DLL
Registry32 ASIO match count 0
legacy Phase1 absent
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

No installer-owned Program Files root, Start Menu shortcut or ARP entry was
created.

After the NSIS current-working-directory cleanup fix, the final search for:

~~~text
C:\Program Files\InlineEQ ASIO.__*
~~~

returned no entries.

## Decision

The Phase 4 active-runtime install-rejection gate is **PASS** for this exact
setup candidate.

The installer correctly refuses installation while InlineEQ owns an active
backend, returns the dedicated nonzero code, preserves the existing canonical
manual registration, creates no persistent installed state, and cleans its
temporary Program Files transaction directories.

Next gate: prepare a backed-up InlineEQ-only clean baseline, leaving
Yamaha/Steinberg and Voicemeeter untouched, then perform the first fresh
installation.
