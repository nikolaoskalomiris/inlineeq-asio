# C2.7 — disposable interruption and recovery rehearsal

2026-12-26 local, Issue #17, base `ef0b5c1` on `research/apo-c0-offline`.
[Trial constraints](2026-12-22-apo-c2-pair-design.md) · [factory preflight](2026-12-22-apo-c2-factory-async.md) · [roadmap §24](../windows-apo-roadmap-v1.md).

**Confirmed on synthetic state only:** interrupted setup and rollback can be
reconciled at each modeled boundary, including the interval after a resource
changes but before its completion is recorded. No production recovery tool,
installation, registration, audio graph, service or permission changes. The
private-host results and native C2.2 JBL control have not changed.

## Why a separate test

An aggregated object releasing every child does not prove a machine can be
restored after an installer exits. The existing ASIO installer has its own
ownership checks and deterministic failure points. Do not invoke that installer
or reuse C2.2's old one-shot scripts. The new [test](../../production/phase6-windows-apo-v0.40/tests/PairRecovery.cpp)
and [CTest runner](../../production/phase6-windows-apo-v0.40/tests/PairRecovery.cmake)
are opt-in pair-host build artifacts, not linked to any APO. They have no live
backend. Each run retains only synthetic fixture files in a new ignored build
subdirectory; creation is exclusive, not replacement.

The 14 fields are opaque tokens. Nine represent candidate file, two pairs of
COM/APO registrations, engine state, SFX/MFX assignments and Disable_SysFx.
Five guard the mode lists, owner/DACL, installed file, external references and
policy. Absent is not a present DWORD zero. The restoration target is the
**existing** InlineEQ SFX plus original WM post and effects disabled, not the
historical all-driver state. No real paths, CLSIDs or audio are serialized.

Modeled order: stage a separate file, both sets of registrations, stop engine,
change SFX, MFX and flag, restart. Reverse the order for recovery. No running
image can expose a half-switched pair. Never retire referenced metadata,
classes or files. Compare the whole current image before each transition.
An idle journal permits only the committed image. A pending intent permits
only its immediately adjacent before/after images. If setup intent precedes
an unperformed write, discard the intent rather than finish installing. A
completed write with a pending intent is accounted for before undo. Reject
unknown versions, stale runs and out-of-scope drift rather than overwrite.

## Procedure and results

Each of the ten forward and ten reverse edits has an intent, resource change
and completion boundary. Including initial and sealed states gives 62 cut
points. The runner starts one process per cut. Each builds that prefix,
writes and flushes **separate** journal and current-image files, closes both
and uses `std::_Exit(27)` without unwinding. Another process reads those
files to recover; a third checks cut depth and phase coverage, compares each
terminal image to the hard-coded baseline and verifies recovery on a sealed
record is a no-op. No original fixture is overwritten. This is a process
restart **at a saved boundary**, not an interrupted physical registry write.

Each cut also exercises 21 in-memory rejection cases: each of the 14 fields
changed to a foreign value, a changed baseline, wrong run, invalid depth,
wrong version, absent flag, wrong case number and a valid image from a
non-adjacent point. Neither affected state nor the pending intent may advance.

```text
PAIR_RECOVERY=PASS cuts=62 rejected_conflicts=1302
PAIR_RECOVERY_AUDIT=PASS exact=62 idempotent=62 WINDOWS_STATE=NOT_TESTED
```

Trace-enabled x64 Release, Debug and ASan Release each passed 7/7 CTests;
nontrace pair Release 6/6 and ordinary Release 2/2 (no recovery executable).
**29/29 CTests** in this five-configuration check. No reported ASan error;
ASan runtime dependency verified. Separate PowerShell readback, independent
of the C++ state comparator, checked the latest trace-tree (Debug), ASan and
nontrace fixtures. `cut-30.image` differed from `cut-0.image` and 62/62
`result-*.image` files in each matched the original by SHA256. These are
repeated executions of the same scenarios, not additional device coverage.
The preceding C2.7 host binaries also re-passed their original 31/31 CTests
before this test was added; the six recorded host/control artifact hashes
matched. No live stream was needed to exercise a test-only recovery model.

### Reproduction

Fresh phase 6 build directory; VS 17 2022 x64, MSVC 19.44.35230, SDK 10.0.26100.0:

```powershell
cmake -S . -B .\build-c27-rehearsal -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_REGISTER=OFF -DINLINEEQ_APO_C2_PAIR_HOST=ON -DINLINEEQ_APO_C2_PAIR_TRACE=ON
if ($LASTEXITCODE) { throw 'configure' }
foreach ($cfg in 'Release','Debug') {
    cmake --build .\build-c27-rehearsal --config $cfg --parallel 1
    if ($LASTEXITCODE) { throw 'build' }
    ctest --test-dir .\build-c27-rehearsal -C $cfg --no-tests=error --timeout 90 -V
    if ($LASTEXITCODE) { throw 'ctest' }
}
```

ASan used the [C2.5 flags](2026-12-22-apo-c2-pair-design.md) and x64 runtime
on process PATH. Exact `InlineEqPairRecoveryTests.exe` identities (bytes,
SHA256; relinks vary):

```text
Trace tree Release 38912 A92640852D9C360F2D7B43B0E8FCFD8CA18978C74E6A3299F67DB956026FF25F
Trace tree Debug 162304 91EF3408731E6D0A72AB4A94131393D3BCDDB83544AC60A8FB578CDBA81A03C2
ASan Release 122880 FEA384959BC6F0AE724BAD408EA110DD6E557A1B1036C8B3E3C5D1F7779C16B9
Nontrace pair Release 38912 75D27F4EA75D1F859C9553C6A49CDB22E8EFAD81391881DBBAFEA612432DF68E
```

## What remains unproved

The fixture's complete-record files are local test data, not a deployment
journal format. Real ownership, registry types/raw bytes, per-value partial
registration, torn journal writes, power loss, identical third-party writes,
changes racing a write, unload/service timeouts, ACLs and route recovery
remain untested. Do not promote token equality into a Windows rollback claim.

Next proposal: test a separate reader against a non-deploying host with an
independently pinned manifest, process lifetime, run and capture identities.
Exercise late attachment, partial graph, extra sessions and missing terminal
events rather than assuming exactly 45 records. Keep real journal and native
trial review separate. No live change without new authorization and baseline.
