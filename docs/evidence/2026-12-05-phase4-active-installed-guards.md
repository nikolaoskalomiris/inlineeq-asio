# Phase 4 active installed-release guards

Date: 2026-12-05
Status: PASS

## Persisted user-state baseline

~~~text
BackendName   Yamaha Steinberg USB ASIO
BackendCLSID  {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
PresetPresent True
PresetBytes   1069
PresetSHA256  DE4626D9ABFE1EE8C8B0E48581DB8BDD365E5F0D212B5843473E188E80CE191C
~~~

## Active installed-release install attempt

While the installed proxy was active:

~~~text
ACTIVE_INSTALLED_INSTALL_EXIT=30
INSTALL_REJECT_USER_STATE_UNCHANGED=True
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
transaction residue none
~~~

Decision: **PASS**.

## Active installed-release uninstall attempt

The normal installed uninstaller was invoked as:

~~~text
uninstall.exe /S
~~~

The directly waited process reported:

~~~text
ACTIVE_UNINSTALL_EXIT=0
~~~

Post-attempt evidence:

~~~text
UNINSTALL_REJECT_USER_STATE_UNCHANGED=True
INSTALL_ROOT_STILL_PRESENT=True
UNINSTALLER_STILL_PRESENT=True
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
transaction residue none
~~~

This confirms the machine/user-state guard behavior: no uninstall mutation
occurred while the proxy was active.

The observed `0` is consistent with documented NSIS uninstaller self-copy
semantics: the originally launched installed uninstaller is a stub which starts
a temporary worker, and the worker's `SetErrorLevel` is not propagated to that
outer process.

Worker log evidence:

~~~text
FAIL code=30 message=InlineEQ backend is active. Close ASIO hosts and the hardware panel before continuing.
FINAL_FAILURE=InlineEQ backend is active. Close ASIO hosts and the hardware panel before continuing.
~~~

Deterministic worker invocation:

~~~text
uninstall.exe /S _?=C:\Program Files\InlineEQ ASIO
ACTIVE_UNINSTALL_WORKER_EXIT=30
UNINSTALL_WORKER_REJECT_USER_STATE_UNCHANGED=True
INSTALL_ROOT_STILL_PRESENT=True
UNINSTALLER_STILL_PRESENT=True
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
transaction residue none
~~~

Decision: **PASS**.

Both active installed-release guards are now closed. The next lifecycle gate is
idle repair with deliberate installer-owned drift and exact user-state
preservation.
