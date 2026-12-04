# Proxy lifecycle observer controlled swap / rollback v1

Date: 2026-12-04

Status: **DESIGN ONLY - NOT YET AUTHORIZED FOR EXECUTION**

## Purpose

Define the smallest reversible live diagnostic needed to observe the real

```text
Voicemeeter Potato
  -> InlineEQ proxy
  -> Yamaha Steinberg USB ASIO
```

callback/outputReady lifecycle with the v0.32 observer.

This procedure does not fix callback semantics. It only substitutes the
source-audited observer DLL for the validated v0.12 DLL long enough to collect
the v2 runtime-status counters, then restores v0.12.

## Evidence classification

### Confirmed

The currently validated production registration is:

```text
ASIO key:
HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1

CLSID:
{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}

validated v0.12 InprocServer32:
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll

validated v0.12 SHA256:
10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE
```

The v0.32 observer has:

```text
observer DLL:
production\phase3-proxy-lifecycle-observer-v0.32\build-x64\Release\InlineEqAsioProxyObserver.dll

size:
118784

SHA256:
DC0C3ADAE89FD2E8905D066890590A4BBE71201BED694C9715E6E2583F207CDB
```

Its binary isolation gate passed: it was not registered, was not loaded in
Potato, and its export table contains `DllGetClassObject`,
`DllCanUnloadNow`, `DllRegisterServer`, and `DllUnregisterServer`.

The source audit confirms that v0.32 keeps the same proxy CLSID and
`InlineEQ ASIO Phase1` registry/driver name as v0.12. Its
`DllRegisterServer` and `DllUnregisterServer` exports return
`E_ACCESSDENIED`.

The v0.12 registration source creates only these relevant identities:

- `HKCR\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}`;
- its `InprocServer32` default value pointing at the DLL;
- `ThreadingModel=Apartment`;
- `HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1` with the same CLSID and
  description.

Therefore the minimum diagnostic substitution is to alter only the existing
CLSID's `InprocServer32` default DLL path while the ASIO host is closed.

### Strongly supported

Keeping the ASIO key and CLSID unchanged should allow Potato to retain the same
A1 driver selection while loading the observer DLL on the next host start.
This is the intended diagnostic topology, but the actual loaded module must be
verified after startup rather than assumed.

### Unknown until the live observation

The real Voicemeeter lifecycle remains unknown:

- whether Potato calls the callback with `directProcess=false`;
- whether host callback entry overlaps or recurses;
- whether host `outputReady()` is called inside or outside the forwarded host
  callback;
- whether it is called on the callback thread or another thread;
- whether multiple inside-callback outputReady calls collapse into the existing
  single pending bit;
- whether backend outputReady is reached through the deferred or direct route;
- whether callback continuity or backend ASIO notifications change;
- whether pre-EQ output blocks continue to contain signal during the observation.

These are the questions the observer exists to answer.

## Non-negotiable safety invariants

1. Do not copy over or modify the validated v0.12 DLL.
2. Do not rename the observer to `InlineEqAsioProxy.dll`.
3. Do not call `regsvr32` on the observer.
4. Do not call the v0.12 unregister script for this diagnostic.
5. Do not change the `HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1` key.
6. Do not change the proxy CLSID.
7. Do not change the Yamaha backend selection.
8. Potato must be fully closed before either the diagnostic swap or rollback
   registry write.
9. The registry write is limited to the existing
   `HKCR\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}\InprocServer32`
   default value.
10. `ThreadingModel` must remain `Apartment`.
11. Record and verify exact file hashes before every swap.
12. If any precondition fails, do not perform the registry mutation.
13. If observer loading or runtime-status capture fails, close Potato and
    restore the validated v0.12 path before any further investigation.

## Pre-swap evidence gate

Run from an elevated 64-bit Windows PowerShell 5.1 session.

Before closing Potato, record:

- current repository HEAD;
- observer path, size and SHA256;
- current ASIO entry description and CLSID;
- current CLSID `InprocServer32` path and `ThreadingModel`;
- current registered DLL SHA256;
- confirmation that the observer is not already loaded in Potato.

The accepted binary identities are the values in the Confirmed section above.

Then close Potato normally. Do not force-kill it unless normal shutdown fails
and that failure is separately recorded.

After closure, verify `voicemeeter8x64` is absent before changing the registry.

## Registry backup

Before mutation, export both existing registry identities to a uniquely named
temporary directory:

```text
HKCR\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1
```

The exports are rollback evidence. The normal rollback remains an explicit
single-value restoration of `InprocServer32` to the validated v0.12 path.

## Diagnostic swap

With Potato closed:

1. Re-check the current `InprocServer32` path is the validated v0.12 path.
2. Re-check the v0.12 DLL hash.
3. Re-check the observer hash.
4. Set only the existing `InprocServer32` default value to the exact observer
   DLL path.
5. Do not alter `ThreadingModel`.
6. Re-read the ASIO key and prove it is unchanged.
7. Re-read the CLSID key and prove only the default DLL path changed.

This is a manual diagnostic substitution, not COM self-registration.

## Live observation

Start Potato normally with the existing A1 selection.

Immediately verify from the running `voicemeeter8x64` process that:

- `InlineEqAsioProxyObserver.dll` is loaded from the expected v0.32 path;
- the validated v0.12 `InlineEqAsioProxy.dll` is not loaded as the active
  proxy module.

If this identity check fails, stop and roll back.

Once the ASIO stream is allocated, run:

```text
InlineEqRuntimeStatusObserver.exe status
```

The v0.32 client uses the separate diagnostic runtime-status v2 namespace and
does not interrogate the v0.12 runtime-status mapping.

Take two snapshots separated by a bounded 10-second observation window. The
10-second duration is a test-procedure choice, not an ASIO requirement; it
matches the existing direct-Yamaha trace window and is long enough to prove
counter progression without turning this into an unbounded soak test.

Required capture fields include:

- `protocolVersion`, `streamActive`, backend identity, sample rate, buffer
  size, latency, output channels/entries and sample type;
- callback count/average/maximum/deadline/misses;
- observer callback entries;
- directProcess true/false counts;
- maximum concurrent callbacks, overlap entries, same-thread recursive entries,
  callback-thread changes;
- TimeInfo/legacy callback counts;
- non-alternating buffer transitions and sample-position delta mismatches;
- maximum callback-start gap;
- host callback entries/returns/depth;
- all host outputReady classification counters;
- deferred/direct backend outputReady calls and return classifications;
- overload/resync/reset/latency/buffer-size/sample-rate notifications;
- pre-EQ nonzero/all-zero block counts and last nonzero callback sequence.

The second snapshot must show callback counters advancing. No interpretation is
permitted from a single static snapshot if the stream is not active.

## Observation acceptance / stop conditions

The diagnostic run is valid only if all of these are confirmed:

- the observer module identity is exact;
- runtime status reports `streamActive=1`;
- sample rate remains 96000 Hz;
- buffer size remains 64 samples;
- the selected output pair and Int32 sample format remain the expected runtime
  configuration;
- callback counters advance across the observation window.

Any of the following ends the observation immediately and triggers rollback:

- observer hash/path mismatch;
- unexpected ASIO/CLSID registry mutation;
- v0.12 and observer proxy DLLs simultaneously active in Potato;
- observer runtime-status protocol unavailable after the stream is known to be
  allocated;
- stream setup failure;
- audible severe corruption or loss of output attributable to the diagnostic
  substitution;
- reset/resync/buffer-size/sample-rate-change behavior that makes the intended
  96 kHz / 64-sample observation invalid.

Observer counters that reveal the known bridge defect are evidence, not by
themselves a reason to modify the observer during the run.

## Mandatory rollback

Rollback occurs after the bounded capture whether the diagnostic succeeds or
fails.

1. Close Potato normally.
2. Verify `voicemeeter8x64` is absent.
3. Restore only the CLSID `InprocServer32` default value to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll
```

4. Verify `ThreadingModel=Apartment`.
5. Verify the `InlineEQ ASIO Phase1` ASIO key/CLSID/description remained
   unchanged.
6. Verify the restored DLL SHA256 is:

```text
10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE
```

7. Start Potato normally.
8. Verify the v0.12 DLL, not the observer, is loaded.
9. Confirm the normal 96 kHz / 64-sample A1 path is restored.

If the explicit path restoration fails, use the pre-swap registry export as the
fallback recovery source while Potato remains closed.

## Evidence to retain

Retain the complete PowerShell transcript containing:

- pre-swap identities and hashes;
- registry backup paths;
- post-swap registry verification;
- loaded-module verification;
- first observer runtime-status snapshot;
- second observer runtime-status snapshot;
- rollback registry verification;
- post-rollback loaded-module verification.

Do not infer generic ASIO behavior from Yamaha or Voicemeeter-specific results.
The purpose of this run is to establish the real lifecycle for the currently
validated target topology so the generic bridge redesign can be constrained by
measured host/backend behavior.
