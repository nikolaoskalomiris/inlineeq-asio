# Phase 4 final feasible v0.39 lifecycle rows

Date: 2026-12-05

Status: **Accepted for the v0.39-testable owner-machine lifecycle matrix.**

This record closes the last first-release lifecycle rows that can be exercised
meaningfully against the accepted v0.39 installer without fabricating a future
release or modifying third-party ASIO driver registrations.

## Exact accepted identities

Setup candidate:

~~~text
InlineEQ-ASIO-Setup-0.39.0-x64.exe
bytes 520389
SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
Publisher InlineEQ Audio
NSIS 3.13
signed NO
~~~

Accepted proxy:

~~~text
InlineEqAsioProxy.dll
bytes 273920
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
~~~

Accepted installer-source build head:

~~~text
05ca3c6b4d448b6a7ad1fcddbc1b0bf5283c0da1
~~~

The tests below did not rebuild the public setup.

## 1. Successful uninstall with missing installed manifest

The installed manifest initially matched the accepted identity:

~~~text
UNINSTALL_MANIFEST_INITIAL_SHA256=859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34
~~~

The manifest was then deliberately removed before invoking the normal silent
uninstaller.

Observed result:

~~~text
UNINSTALL_MANIFEST_MISSING=True
UNINSTALL_MISSING_MANIFEST_STUB_EXIT=0
UNINSTALL_MISSING_MANIFEST_ROOT_REMOVED=True
UNINSTALL_MISSING_MANIFEST_USER_STATE_UNCHANGED=True

REGISTRATION_CLASSIFICATION=InstalledRelease
UNINSTALL_OWNERSHIP_LEDGER=PINNED_V039
UNINSTALL_MANIFEST_OWNERSHIP_MOVE=MISSING_REPAIRABLE
CANONICAL_REGISTRATION_AUDIT=PASS
PHASE4_UNINSTALL_TRANSACTION=PASS

INLINEEQ_REGISTRATION_AUDIT=PASS
UNINSTALL_MISSING_MANIFEST_RESIDUE_COUNT=0
~~~

The outer NSIS stub exit of 0 is expected for a successful normal uninstall;
the transaction log is the authoritative worker record.

**Confirmed:** missing installed-manifest state does not prevent safe uninstall
of the fixed reviewed v0.39 ownership set. User state is preserved and no
transaction residue remains.

## 2. Controlled recognized-legacy Phase1 migration

The legacy topology was constructed only after verifying that the source DLL
was the exact reviewed v0.39 proxy:

~~~text
LEGACY_SOURCE_DLL_SHA256=123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
LEGACY_PROGRAM_FILES_ROOT_PRESENT=False
LEGACY_ARP_PRESENT=False
LEGACY_SHORTCUT_PRESENT=False
LEGACY_USER_STATE_UNCHANGED_BEFORE_MIGRATION=True
~~~

The Registry64 ASIO entry used the legacy public-development name
`InlineEQ ASIO Phase1`, the canonical project CLSID and Apartment COM
threading. Registry32 remained absent.

Observed result:

~~~text
LEGACY_MIGRATION_EXIT=0
LEGACY_MIGRATION_USER_STATE_UNCHANGED=True
LEGACY_SOURCE_DLL_STILL_PRESENT=True
LEGACY_SOURCE_DLL_UNCHANGED=True
LEGACY_PHASE1_KEY_PRESENT_AFTER=False

REGISTRATION_CLASSIFICATION=RecognizedLegacy
REGISTERED_PROXY_FILE_GUARD=ACQUIRED
CANONICAL_REGISTRATION_AUDIT=PASS
PHASE4_INSTALL_TRANSACTION=PASS

INLINEEQ_REGISTRATION_AUDIT=PASS
LEGACY_MIGRATION_RESIDUE_COUNT=0
~~~

**Confirmed:** the `RecognizedLegacy` classification/migration transaction
path creates the canonical Program Files registration, removes the legacy ASIO
key, preserves the registered development DLL and user state, and leaves no
transaction residue.

**Evidence boundary:** this controlled test uses the reviewed v0.39 proxy under
the recognized legacy registration topology, not a recovered historical Phase1
binary. Historical Phase1 hashes are separately pinned in installer source; the
tested migration behavior after classification is shared.

## 3. Synthetic downgrade-policy rejection

Starting from the accepted installed v0.39 release, both version authorities
used by the installer were temporarily changed consistently to 0.40.0:

~~~text
DOWNGRADE_SYNTHETIC_MANIFEST_VERSION=0.40.0
DOWNGRADE_SYNTHETIC_ARP_VERSION=0.40.0
~~~

Re-running the accepted v0.39 setup produced:

~~~text
DOWNGRADE_ATTEMPT_EXIT=41
DOWNGRADE_SYNTHETIC_VERSION_PRESERVED=True
DOWNGRADE_USER_STATE_UNCHANGED=True

FAIL code=41 message=Downgrade is blocked: installed=0.40.0 requested=0.39.0
FINAL_FAILURE=Downgrade is blocked: installed=0.40.0 requested=0.39.0
~~~

The synthetic version state was then restored:

~~~text
DOWNGRADE_RESTORE_MANIFEST_SHA256=859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34
DOWNGRADE_RESTORE_ARP_VERSION=0.39.0
DOWNGRADE_FINAL_USER_STATE_RESTORED=True
DOWNGRADE_FINAL_FILES_RESTORED=True
DOWNGRADE_FINAL_ARP_RESTORED=True
DOWNGRADE_FINAL_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
DOWNGRADE_RESIDUE_COUNT=0
~~~

**Confirmed:** downgrade policy rejects a consistently newer installed semantic
version with exit 41 before replacing the installed release, and the test
restoration returned the machine to its exact accepted baseline.

## Deferred rows

Two literal matrix rows are intentionally deferred rather than marked failed:

1. **Real upgrade success / cross-version rollback.** This requires the first
   genuine post-v0.39 release. Fabricating a 0.40 binary would not validate the
   real successor's payload, migration or rollback behavior.
2. **No third-party ASIO backend warning.** The owner machine has third-party
   ASIO registrations. This warning path must be tested on a clean environment
   or VM rather than by deleting or renaming Yamaha/other vendor registrations.

## Disposition

All v0.39-testable installer lifecycle rows are closed.

The next repository gate is a final source/evidence review. If that remains
clean, merge PR #1 into `main`, verify the merged head, then remove the
temporary `phase4-nsis-installer-v1` branch.
