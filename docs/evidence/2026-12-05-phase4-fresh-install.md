# Phase 4 fresh-install acceptance

Date: 2026-12-05

## Candidate

~~~text
InlineEQ-ASIO-Setup-0.39.0-x64.exe
bytes 520389
SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
Publisher InlineEQ Audio
NSIS 3.13
signed NO
~~~

The test started from the previously accepted pristine InlineEQ-only baseline:
no InlineEQ machine registration in either registry view, no installer-owned
Program Files root, and no HKCU/LocalAppData InlineEQ user state.

## Silent fresh install

Observed:

~~~text
PRE_HKCU_INLINEEQ=False
PRE_LOCALAPPDATA_INLINEEQ=False
FRESH_INSTALL_EXIT=0
~~~

## Registration

Post-install canonical audit:

~~~text
Registry64 ASIO match count 1
ASIO key InlineEQ ASIO
Description InlineEQ ASIO
CLSID {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
InprocServer32 C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll
ThreadingModel Apartment
legacy Phase1 absent

Registry32 ASIO match count 0
Registry32 CLSID absent

STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

## Installed immutable payload

All reviewed installed immutable files matched exact expected bytes/SHA256:

~~~text
InlineEqAsioProxy.dll
273920
123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0

InlineEqControlPanel.exe
475136
24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41

InlineEqBackendPanelLauncher.exe
28672
E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6

InlineEqReleaseManifest.json
3233
859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34

LICENSE.txt
35150
E57F1C320B8CF8798A7D2FF83A6F9E06A33A03585F6E065FEA97F1D86DB84052

THIRD_PARTY_NOTICES.txt
2258
140546CB3F046B7817E9D1279103B4D693A657FB904E207480A47CB77BC3DC11

presets\InlineEQ-Neutral.json
197
779DACFC53957501F6F8345E432C9792729909B81B59836AC1C5AC3A8BAB7653

presets\DT770-Oratory1990.json
1131
614EC32FC7FB79C555C38D8459E0A8F389AF8C407B09356D0B8DE782DA4021CA

FRESH_INSTALL_IMMUTABLE_PAYLOAD_PASS=True
~~~

## ARP / generated uninstaller

Observed ARP metadata:

~~~text
DisplayName InlineEQ ASIO
DisplayVersion 0.39.0
Publisher InlineEQ Audio
InstallLocation C:\Program Files\InlineEQ ASIO
DisplayIcon C:\Program Files\InlineEQ ASIO\InlineEqControlPanel.exe
UninstallString "C:\Program Files\InlineEQ ASIO\uninstall.exe"
QuietUninstallString "C:\Program Files\InlineEQ ASIO\uninstall.exe" /S
InlineEqUninstallerBytes 179612
InlineEqUninstallerSha256 B2B6C5136D8EE363EE3FAA0B06F9046318DC48F47B37B760A3A850A5FD74261E
~~~

Independent generated-uninstaller checks:

~~~text
UNINSTALLER_BYTES_MATCH=True
UNINSTALLER_SHA256_MATCH=True
~~~

## Filesystem / user state

Observed:

~~~text
FRESH_INSTALL_ROOT_PRESENT=True
FRESH_INSTALL_SHORTCUT_PRESENT=True
POST_HKCU_INLINEEQ=False
POST_LOCALAPPDATA_INLINEEQ=False
~~~

No `C:\Program Files\InlineEQ ASIO.__*` transaction residue remained.

## Installer transaction log

~~~text
THIRD_PARTY_ASIO_BACKEND_COUNT=7 CORRUPT_COUNT=0
PHASE4_STAGED_PAYLOAD=VERIFIED
REGISTRATION_CLASSIFICATION=Clean
CANONICAL_REGISTRATION_AUDIT=PASS
PHASE4_INSTALL_TRANSACTION=PASS
~~~

The Git working tree remained clean.

## Decision

The Phase 4 pristine silent fresh-install gate is **PASS** for the exact setup
candidate above.

The next gate is the first launch from the installed Program Files payload:
select the Yamaha Steinberg USB ASIO backend from genuinely absent HKCU state,
confirm neutral startup on absent LocalAppData current preset, then validate
Voicemeeter playback through the installed canonical proxy.
