# Phase 4 pristine clean-baseline acceptance

Date: 2026-12-05

## Source gate

Owner Windows PowerShell 5.1 validation at:

~~~text
cf20e0f295cc6259becbac840f9dec6d75a0ff05
~~~

reported:

~~~text
PHASE4_CLEAN_BASELINE_PREP_PARSE=PASS
PHASE4_CLEAN_BASELINE_PREP_SOURCE=PASS
PHASE4_INSTALLER_SOURCE_GATES=PASS
~~~

## Pre-clean state

The exact accepted manual v0.39 proxy remained canonical before cleanup:

~~~text
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
Registry64 ASIO match count 1
Registry32 ASIO match count 0
legacy Phase1 absent
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

The helper acquired all destructive-operation guards:

~~~text
CLEAN_BASELINE_BACKEND_GUARD=ACQUIRED
CLEAN_BASELINE_PROXY_MODULE_SCAN=PASS
CLEAN_BASELINE_PROXY_FILE_GUARD=ACQUIRED
~~~

## Pristine user-state preparation

The helper was invoked with `-PristineUserState`.

Observed:

~~~text
CLEAN_BASELINE_USER_STATE=REMOVED_AND_BACKED_UP
~~~

Backup directory:

~~~text
C:\Users\SoR\Downloads\inlineeq-asio\.tools\installer-test-state\clean-baseline-20261205-190923
~~~

## Post-clean state

Both registry views were absent and the legacy key was absent:

~~~text
REGISTRATION_AUDIT_EXPECTATION=ABSENT
Registry64 ASIO match count 0
Registry64 CLSID present false
Registry32 ASIO match count 0
Registry32 CLSID present false
legacy Phase1 absent
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

Final helper evidence:

~~~text
CLEAN_BASELINE_REGISTERED_PROXY_SHA256=123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
CLEAN_BASELINE_REGISTRATION_AUDIT=PASS
CLEAN_BASELINE=PASS
~~~

## Decision

The backed-up pristine InlineEQ-only baseline gate is **PASS**.

Yamaha/Steinberg and Voicemeeter are intentionally outside the helper deletion
surface and remain the third-party environment for the first fresh-install
acceptance.

Next gate: silent fresh installation of the accepted setup candidate
`A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF`,
followed by complete payload, Registry64/Registry32, ARP, shortcut, transaction
residue, user-state and backend-detection verification before launching the
control panel.
