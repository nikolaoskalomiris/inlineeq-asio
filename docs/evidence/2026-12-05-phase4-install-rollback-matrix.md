# Phase 4 deterministic install rollback acceptance

Date: 2026-12-05
Status: PASS

Accepted stage manifest:

~~~text
SHA256 859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34
~~~

The accepted transaction helper was invoked directly against the installed
release with its developer-only `-TestFailPoint` parameter. The public setup
binary was not modified or rebuilt.

Baseline fingerprints included:

- complete installed file path/byte/SHA256 set;
- complete selected ARP metadata;
- shortcut target/working-directory/icon semantics;
- HKCU Yamaha backend identity;
- durable CurrentPreset byte/SHA256 identity;
- canonical Registry64 / empty Registry32 registration.

## AfterPayloadMove

~~~text
PHASE4_REPAIR_DRIFT_COUNT=0
AfterPayloadMove_EXIT=62
AfterPayloadMove_USER_STATE_RESTORED=True
AfterPayloadMove_FILES_RESTORED=True
AfterPayloadMove_ARP_RESTORED=True
AfterPayloadMove_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
AfterPayloadMove_RESIDUE_COUNT=0
~~~

Log:

~~~text
REGISTRATION_CLASSIFICATION=InstalledRelease
TEST_FAILURE_INJECTED=AfterPayloadMove
ROLLBACK_BEGIN reason=Deterministic installer rollback test failure: AfterPayloadMove
PHASE4_INSTALL_ROLLBACK=PASS
FINAL_FAILURE=Deterministic installer rollback test failure: AfterPayloadMove
~~~

## AfterRegistry

~~~text
PHASE4_REPAIR_DRIFT_COUNT=0
AfterRegistry_EXIT=62
AfterRegistry_USER_STATE_RESTORED=True
AfterRegistry_FILES_RESTORED=True
AfterRegistry_ARP_RESTORED=True
AfterRegistry_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
AfterRegistry_RESIDUE_COUNT=0
~~~

Log:

~~~text
REGISTRATION_CLASSIFICATION=InstalledRelease
TEST_FAILURE_INJECTED=AfterRegistry
ROLLBACK_BEGIN reason=Deterministic installer rollback test failure: AfterRegistry
PHASE4_INSTALL_ROLLBACK=PASS
FINAL_FAILURE=Deterministic installer rollback test failure: AfterRegistry
~~~

## AfterShortcut

~~~text
PHASE4_REPAIR_DRIFT_COUNT=0
AfterShortcut_EXIT=62
AfterShortcut_USER_STATE_RESTORED=True
AfterShortcut_FILES_RESTORED=True
AfterShortcut_ARP_RESTORED=True
AfterShortcut_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
AfterShortcut_RESIDUE_COUNT=0
~~~

Log:

~~~text
REGISTRATION_CLASSIFICATION=InstalledRelease
TEST_FAILURE_INJECTED=AfterShortcut
ROLLBACK_BEGIN reason=Deterministic installer rollback test failure: AfterShortcut
PHASE4_INSTALL_ROLLBACK=PASS
FINAL_FAILURE=Deterministic installer rollback test failure: AfterShortcut
~~~

## Final state

~~~text
FINAL_USER_STATE_RESTORED=True
FINAL_FILES_RESTORED=True
FINAL_ARP_RESTORED=True
FINAL_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

## Decision

All reviewed deterministic install rollback injection points are **PASS**.
The transaction restores the prior installed release after failure before
payload commit, after machine registration authoring, and after shortcut
creation while preserving external user state and leaving no transaction
residue.
