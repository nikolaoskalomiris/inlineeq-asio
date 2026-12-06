# v1.0.0 post-release installer UX findings

Date: 2026-12-05
Status: observed on owner Windows system; next-patch source work started

## Confirmed release/install state

The exact published v1.0.0 setup was installed. Canonical registration audit
passed with one Registry64 InlineEQ ASIO registration, the canonical CLSID
pointing to `C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll`,
Registry32 empty, no legacy key and zero stale registrations.

The owner then obtained working audio for the livestream.

## Preserved preset behavior

The machine still had InlineEQ LocalAppData state. The control panel persistence
contract loads `%LOCALAPPDATA%\InlineEQ\CurrentPreset.json` after initially
selecting the factory Neutral preset. Therefore an existing valid current
preset supersedes Neutral at startup.

The owner closed Voicemeeter and deleted the persisted current-preset file to
return to a clean startup path. A later successful DT770 Apply recreated
`CurrentPreset.json`, confirming that persistence is written by the control
panel Apply path rather than by NSIS installation.

This means the earlier clean-registration baseline must not be described as a
pristine user-state baseline.

## Post-livestream causal boundary

The owner later reproduced the Hardware Panel failure with a simple dependency:

1. Voicemeeter was already open with **Yamaha Steinberg USB ASIO** selected as
   A1, so the Yamaha ASIO driver was already loaded/owned by Voicemeeter.
2. v1.0.0 setup completed because its install guard only protected InlineEQ
   ownership; it did not inspect registered third-party ASIO modules loaded by
   other processes.
3. InlineEQ Control Panel could open, but Hardware Panel reported:

   ~~~text
   The selected ASIO backend could not initialize for its hardware panel.
   Device could not be opened.
   ~~~

4. Backend Apply/reopening the panel produced the same failure while
   Voicemeeter retained Yamaha.
5. Closing Voicemeeter released the Yamaha driver; reopening InlineEQ then
   allowed the hardware panel to open.

**Confirmed:** on this owner configuration, the observed Hardware Panel failure
was caused by the third-party Yamaha ASIO backend already being in use before
InlineEQ installation. The missing product behavior is installer preflight,
not a new Hardware Panel routing workaround.

## Uninstall residue observed

Revo Uninstaller found the following InlineEQ-owned state after v1.0.0
uninstall:

~~~text
HKCU\Software\InlineEQ ASIO
  BackendCLSID
  BackendName

%LOCALAPPDATA%\InlineEQ\CurrentPreset.json
%LOCALAPPDATA%\InlineEQ\Staging\
~~~

Source inspection confirms `CurrentPreset.json` is the application's durable
last-applied state and `Staging` is an internal live-preset workspace. Presets
saved through the UI use a normal user-selected path instead of being forced
into that LocalAppData root.

Revo also reported:

~~~text
HKCU\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Compatibility Assistant\Store
HKCU\Software\Microsoft\Windows\CurrentVersion\UFH\SHC
~~~

Those entries are Windows-maintained execution/shortcut history, not
InlineEQ-authored configuration. The product uninstaller must not delete broad
Windows history/cache keys merely to satisfy residue-scanner cosmetics.

## UX / ownership requirements accepted for next patch

- Before install mutation, enumerate registered 64-bit third-party ASIO
  backends, resolve their `InprocServer32` DLLs and scan running process
  modules. If a registered backend DLL is already loaded, fail closed with
  exit 30 and identify the owning process/backend.
- Setup text must also tell users to close Voicemeeter, DAWs, media players and
  other ASIO hosts before installation.
- After changing the configured backend, users must be told to fully restart
  the ASIO host.
- Setup must create an all-users Desktop shortcut in addition to the Start Menu
  shortcut.
- Successful uninstall must automatically remove the app-owned current user's
  `HKCU\Software\InlineEQ ASIO`,
  `%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`, and internal
  `%LOCALAPPDATA%\InlineEQ\Staging`.
- Uninstall must **not** recursively delete the whole InlineEQ LocalAppData root;
  unknown/user-added files there and presets saved/downloaded elsewhere remain
  outside installer ownership.
- Managed user-state deletion occurs only after the machine uninstall
  transaction has succeeded.
- Windows-owned AppCompat/PCA and UFH/SHC history is deliberately outside
  InlineEQ uninstall ownership.

## Validation boundary

The source implementation is staged on `installer-ux-v1.0.1`, but the new
active-backend scan and automatic cleanup have not yet been executed on the
owner Windows machine. Do not merge or publish the patch until the PowerShell
5.1/NSIS source/build gates and bounded lifecycle matrix pass.


## v1.0.1 source implementation status

The remediation branch is now versioned coherently as v1.0.1 rather than
reusing the published v1.0.0 identity.

Static source review observed:

~~~text
InlineEqAsioProxyV101.dll
Windows file/product target 1.0.1.0
releaseRuntime.version v1.0.1
installer/ARP version 1.0.1
REPAIR_OWNERSHIP_LEDGER=STAGED_V101
UNINSTALL_OWNERSHIP_LEDGER=EMBEDDED_V101
stage-tool Git blob 758ad8b3edf820b0874daee91135e353d40ee203
static coherence 58/58 PASS
~~~

No owner-machine v1.0.1 build or lifecycle result exists yet. Exact candidate
hashes remain unknown.
