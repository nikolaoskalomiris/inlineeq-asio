# C2 research — how Equalizer APO selects a placement

2026-12-19 · Issue #17 · [C1 native control](2026-12-19-apo-c1-native.md)

**Conclusion:** automatic adjustment is an installation-time compatibility
search, not an audio-thread decision or an audio-quality benchmark. A heuristic
chooses a starting point. The selector tests the actual installed configuration,
tries alternatives only for unresolved devices, and stops on the **first full
success**. It scores incomplete results when none works fully.

**Scope:** read-only source trace of the owner's local `C:\dev\mixomo`, branch
`v3-exp`, commit `b3c6ef3d801e24141435eb455fe1817aa5a1e351`, plus read-only
Windows inventory. Paths and line numbers below refer to that revision, not
all versions of Equalizer APO. No Mixomo installation, placement change, audio
service restart or new InlineEQ placement trial was performed for this note.

## 1. Starting point and retries — confirmed by source

`DeviceAPOInfo.cpp:318–339,421–502,518–585,628–684,697–699` and
`DeviceSelector/DeviceSelector.cpp:150–218,291–316,390–406`:

* A render install defaults to both pre- and post-mix stages, using originals
  where available, with automatic adjustment on. Capture defaults to pre only.
  The UI exposes stage enablement, original effects, placement and automatic
  adjustment as separate decisions. Choosing a mode is not the same as pinning
  it: turn off automatic adjustment to prevent fallback.
* `loadAllInfos` copies current state into selected state. For a recognized
  current-version install the selector reconstructs stages and mode from its
  associations and saved metadata, including `DisableAutomaticAdjustment`.
  It does **not** indiscriminately replace that mode with the fresh-device rule.
  Its inference can label an SFX-only association SFX/MFX; examine the actual
  enabled stages, not just the family name.
* The fresh-device tests below are **ordered**. They look at value presence,
  not measured latency, hardware format breadth, or a driver-provided ranking.

| Fresh device on Windows 10/11 | Initial family | Remaining candidates if automatic and unsuccessful |
|---|---|---|
| `FxProperties` key absent | LFX/GFX (initial default, marked experimental) | SFX/EFX, SFX/MFX |
| Key present, slot 1 or 2 and none of 5/6/7/13/14/15 | LFX/GFX | SFX/EFX, SFX/MFX |
| Otherwise, combined-device property present (`{b3f8fa53…},41`) | SFX/MFX | SFX/EFX, LFX/GFX |
| Otherwise, including an existing empty key | SFX/EFX | SFX/MFX, LFX/GFX |

A missing key and an empty key take different branches. The combined-device
check changes the **first** choice; it is not a categorical EFX exclusion from
the retry list. Legacy-only takes precedence over that marker. Modern modes
are offered starting with the Windows 8.1 version check.

## 2. What the test actually proves

`DeviceSelector/DeviceTestDialog.cpp:36–54,85–108`,
`DeviceSelector/DeviceTestThread.cpp:28–55,61–165,168–246`,
`DeviceAPOInfo.cpp:1005–1010,1107–1144`, `helpers/ServiceHelper.cpp:30–85`:

1. Device Selector runs the test dialog on `/i`, a device update or the
   `askForReboot` condition. It reloads installed `DeviceAPOInfo` objects.
   Not-present devices are excluded during load, disabled/unplugged devices
   skipped for testing. Synthetic Voicemeeter outputs are a different class.
2. Restart `AudioSrv` and its running dependents. For each unresolved endpoint
   remove the **selected** mode from the remaining list and test it first.
   The automatic list is SFX/EFX, SFX/MFX, LFX/GFX in that order. With auto
   off the list contains only the selection, so there is no alternate mode.
3. Set up a temporary named pipe. Obtain the device's mix format and call
   `IAudioClient::Initialize` in shared mode (100 ms buffer request). This
   path does not start a stream, submit a test tone or time `APOProcess`.
   The receive loop uses a common three-second deadline after the device
   calls, not a three-second playback test per endpoint.
4. Match messages by endpoint GUID, stage (`PreMix`/`PostMix`) and phase
   (`Initialize`/`ChildAPO`). Require the enabled stages and their requested,
   available originals. Capture need not pass post-mix. Remove complete
   devices immediately. Even a client error dialog is not a separate score;
   the completion predicate uses the reported stage/child flags.
5. For unresolved devices, remember a better partial result, take the next
   remaining family, recompute original-effect choices, reinstall and restart
   the service for the batch. Reinstall is uninstall → reload → install; an
   alternative is a real configuration change, not a read-only capability probe.

**If all fail:** `DeviceSelector/DeviceTestThread.h:55–75` scores +20 for pre
initialization, +10 for post, −2 for a missing expected pre child and −1 for
its post counterpart. Only a strictly better score replaces the saved result.
The saved score starts at zero with the selected mode as the initial fallback.
Ties keep the earlier choice. The exhausted path reinstalls that choice, counts
a non-working device and does not retest it as a new success. For example,
both stages with a missing pre child score 28, above pre-only success at 20.
Neither is a complete pass if both stages and that child were required.

**Important limitation:** `EqualizerAPO/EqualizerAPO.cpp:135–156,184–232,432–435`
sends `Initialize` during initialization, before child setup, and `ChildAPO`
after the child initializes. Neither proves successful lock, audio content,
child processing, offload coverage or absence of artifacts. The sender also
names offload stages separately; the ordinary success predicate is not a test
of those streams. A format or lock failure later can invalidate an apparent
initialization success. This is why C1 signal evidence is still necessary.

## 3. Placement, original effects and avoiding double EQ

**Confirmed by source** (`DeviceAPOInfo.cpp:702–761,795–953,956–1010`):

| Family | Original pre / post children | Fallback only if **both** corresponding values are absent |
|---|---|---|
| LFX/GFX | LFX / GFX | SFX / MFX on modern Windows |
| SFX/MFX | SFX / MFX | LFX / GFX |
| SFX/EFX | SFX / EFX | LFX / GFX |

This is not two independent searches for any nonempty GUID. The implementation
tracks missing keys separately from missing values, excludes its own classes
as originals, and keeps a foreign EFX alongside SFX/MFX or a foreign MFX
alongside SFX/EFX. Switching families can remove incompatible single slots.
The regular five-slot save list is not a license to rewrite composite chains.

* `DeviceAPOInfo.cpp:93–211,585–624,909–948`: build from saved driver lists,
  preserve slot-specific modes, add DEFAULT and recognized driver-declared
  modes from 5/6/7/11/12, not an unconditional MEDIA or RAW addition. Preserve
  original lists across reinstall. Use separate offload classes only for
  installed stages with a driver legacy offload effect; avoid inventing an
  offload slot next to a composite chain. This is a source description, not
  evidence that arbitrary EFX mode lists work on this hardware.
* `EqualizerAPO/EqualizerAPO.cpp:91–100,127–131,158–232,265–282,347–405,460–484`:
  the appropriate original is instantiated as a child. The wrapper obtains
  RT/configuration interfaces, initializes and negotiates, calls the child
  before its filter engine, and consults child latency. It can discard a
  failing child during initialization/format negotiation. Child lock success
  is not established by the selector message. Restoration on uninstall is
  not the same as preserving a running effect.
* `filters/StageFilterFactory.cpp:29–42,53–105`: by default the configuration
  applies on capture, on render post-mix, or on render pre-mix **only when
  post-mix is not installed**. Explicit `Stage` directives can override this.
  A two-stage attachment does not imply the same preset should run twice.

## 4. Owner-machine inventory — confirmed observations vs predictions

Read `MMDevices\Audio\Render` with read-only handles. Filter candidate states
by active bit, excluding not-present, disabled (including `0x10000000`) and
unplugged. Cross-check full IDs against `IMMDeviceEnumerator::EnumAudioEndpoints`
with `eRender` and `DEVICE_STATE_ACTIVE`. Inspect key presence, regular,
composite and offload slots, mode-list keys and the combined marker. Compare
JBL with the [pre-attachment snapshot identity](2026-12-19-apo-c0-offline.md)
and resolve the original two classes through the 64-bit machine registrations.

37 render keys → five registry candidates → **four active Core Audio endpoints**.
The extra registry entry was the JBL hands-free peer, not an independently
active render target in that enumeration.

| Endpoint | Observed state | Predicted fresh generic rule, **not** test results |
|---|---|---|
| JBL Charge 3 Speakers | Combined marker, slots 5 and 6, both DEFAULT, system effects disabled after rollback | SFX/MFX first, then SFX/EFX, then LFX/GFX |
| JBL hands-free peer | Combined, slot 7, not Core Audio active | Do not test as an active device |
| Voicemeeter Input, AUX Input, VAIO3 Input | Three active endpoints; each has an existing empty FX key, no combined marker | SFX/EFX first **if treated as ordinary render endpoints** |

`VoicemeeterAPOInfo.cpp:50–105` has a separate synthetic A-output path and a
case-sensitive device-name check. The observed `VB-Audio Voicemeeter VAIO`
spelling did not match its literal `VB-Audio VoiceMeeter` substring. Do not
infer a UI listing, native VAIO support, or a working Remote insert from the
registry prediction. Upstream input processing and A1 output insertion are
not equivalent.

The original slot 5 resolves to **WM audio LFX APO**, slot 6 to **WM audio GFX
APO**. They are different CLSIDs in the **same** `WMALFXGFXDSP.dll`. C1 displaced
the first and left the second registered. One loaded module cannot prove which
class ran. The historical seven-value driver snapshot and the eight-value
current rollback baseline have different purposes. Never chain InlineEQ to
itself by treating the current slot 5 as the original.

## 5. Recommendation for InlineEQ — not implemented or accepted yet

Keep manual selection and an explicit auto option. Determine the candidates
outside realtime; test the requested or previously verified placement first.
A complete pass needs the requested stages, successful shared playback,
correlated signal, verified required child execution, one EQ owner and exact
rollback. Stop on first full success. A partial score is useful diagnostics,
not permission to leave a degraded graph installed. If no candidate passes,
restore the pre-test state and report the failed requirement. Do not cycle
placements in a callback or on every application start.

**Next bounded gate:** retain C1 SFX-only as control. First exercise one
original pre-mix child with a deterministic test double: no recursion, exactly
one child call before InlineEQ, matched format/frame/flag handling, latency,
lock failure, release and rollback. Then verify the JBL's original slot-5
child with slot 6 untouched and existing DEFAULT declarations. Record child
identity and execution separately from wrapper counts. Only after that,
compare paired placements with distinct stage identity. A failure to preserve
an original is a failed preservation test, not a reason to silently omit it.
