# Phase 4 recognized-manual v0.39 migration acceptance

Date: 2026-12-05
Status: PASS

The migration test used the authentic machine-state backup captured before the
first pristine installer test:

~~~text
.tools/installer-test-state/clean-baseline-20261205-190923
~~~

The original manually registered proxy remained present at:

~~~text
production/phase5-release-universal-v0.39/build-release-universal-x64/Release/InlineEqAsioProxyV039.dll
~~~

Identity:

~~~text
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
~~~

## Migration preparation

The current installer-owned release was normally uninstalled, leaving canonical
machine registration absent while preserving the exact current user state.

~~~text
MANUAL_MIGRATION_PREP_UNINSTALL_STUB_EXIT=0
INLINEEQ_REGISTRATION_AUDIT=PASS (ExpectAbsent)
MANUAL_MIGRATION_PREP_USER_STATE_UNCHANGED=True
~~~

Only the original backed-up HKLM64 ASIO and CLSID registration was restored.
The historical HKCU/LocalAppData backup was deliberately not restored.

Restored authentic manual state:

~~~text
INPROC_SERVER32=<original development v0.39 DLL>
THREADING_MODEL=Apartment
Registry32 empty
INLINEEQ_REGISTRATION_AUDIT=PASS
MANUAL_PROGRAM_FILES_ROOT_PRESENT=False
MANUAL_ARP_PRESENT=False
MANUAL_SHORTCUT_PRESENT=False
MANUAL_STATE_USER_STATE_UNCHANGED=True
~~~

## Accepted setup migration

Setup identity:

~~~text
bytes 520389
SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
~~~

Result:

~~~text
MANUAL_MIGRATION_EXIT=0
MANUAL_MIGRATION_USER_STATE_UNCHANGED=True
~~~

Exact user-state fingerprint after migration:

~~~text
BackendName   Yamaha Steinberg USB ASIO
BackendCLSID  {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
PresetPresent True
PresetBytes   1069
PresetSHA256  DE4626D9ABFE1EE8C8B0E48581DB8BDD365E5F0D212B5843473E188E80CE191C
~~~

Installed release after migration:

~~~text
INPROC_SERVER32=C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll
MANUAL_MIGRATION_INSTALLED_PROXY_SHA256=123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
MANUAL_MIGRATION_ARP_PRESENT=True
MANUAL_MIGRATION_SHORTCUT_PRESENT=True
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

Original development artifact remained untouched:

~~~text
MANUAL_SOURCE_DLL_STILL_PRESENT=True
MANUAL_SOURCE_DLL_SHA256_AFTER=123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
MANUAL_SOURCE_DLL_UNCHANGED=True
~~~

Transaction log:

~~~text
ACTIVE_RUNTIME_GUARD=ACQUIRED
PHASE4_STAGED_PAYLOAD=VERIFIED
REGISTRATION_CLASSIFICATION=RecognizedManualCanonical
CANONICAL_REGISTRATION_AUDIT=PASS
PHASE4_INSTALL_TRANSACTION=PASS
~~~

No transaction residue remained.

## Decision

Migration from the authentic recognized manual v0.39 registration to the
installer-owned release is **PASS**. The installer takes machine ownership
without altering the development DLL or user backend/preset state.
