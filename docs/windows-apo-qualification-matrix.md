# Windows Audio qualification matrix — Step C through release

2026-12-22, Issue #17. [Roadmap](windows-apo-roadmap-v1.md) §§5, 18, 23.
Owner scope: preserve manual **and** automatic placement, test the actual A1
output when Voicemeeter is detected, qualify UR22mkII and Lexicon Alpha, and
measure audio quality and low latency as well as functional compatibility.
This is a research ledger, not the public compatibility list.

## Native placement ledger

A row means one endpoint, direction, transport, driver/firmware and Windows
build. Record the active format, enhancements, original slots/children and mode
lists. Never generalize from a different row. Each untested cell is **unknown**,
not failed. Split the row for every changed stack. Repeat on each supported
Windows version; a Windows 11 v3 success or requirement here says nothing about
Windows 10. Offload and composite slots require separate observations.

| Required route | LFX/GFX | SFX/MFX | SFX/EFX | Current evidence / next live question |
|---|---|---|---|---|
| JBL Charge 3 Bluetooth, Win11 26300.10251, BthA2dp 10.0.26100.1 | Unknown | Unknown as a pair | Unknown | SFX-only native control passed. Can both original children and one shared MFX be attributed simultaneously? |
| Voicemeeter selected A1 → UR22mkII shared Windows render | Unknown | Unknown | Unknown | Require active destination and verified shared Voicemeeter session, not just WDM label. A1 mute/route and unrelated-client controls. |
| UR22mkII Windows render, direct shared client | Unknown | Unknown | Unknown | Establish driver baseline and original effects separately from A1. No active Yamaha render endpoint in this survey. |
| Lexicon Alpha USB, inbox Microsoft usbaudio | Unknown | Unknown | Unknown | Step G on class driver, no vendor ASIO substitution. Verify actual FX keys, including absent keys. [Older ASIO dossier](device-support/lexicon-alpha.md) is not APO evidence. |
| Voicemeeter VAIO, AUX and VAIO3 virtual render inputs | Unknown | Unknown | Unknown | Separate each in future endpoint tests. Upstream of the A-bus mix, never a substitute for the A1 test. |

**A1 detection and double processing.** Detect Voicemeeter and identify its
actual selected A1 device and transport. Report the identified output and the
reason for the proposed processing point. Require an explicit selection when
ambiguous. For shared renders test the APO on the **destination** after the
Voicemeeter mix. Consider that MFX affects a Windows mode mix and EFX can also
affect other clients. Do not silently attach to a virtual input, reroute A1,
or insert a second EQ. Verify mute, solo, mixed sources, independent Windows
client, endpoint change, restart and exactly one correction where intended.

For A1 → InlineEQ ASIO → Yamaha/UR22mkII, retain the synchronous proxy as
single owner. Test this route as a separate regression, including its validated
96 kHz / 64-sample case. Direct ASIO bypassing the proxy, direct KS or exclusive
output cannot be covered by a normal shared software APO. Report that limitation;
do not claim a native A1 pass. A process, loaded module or endpoint name alone
does not identify routing. No Remote output-insert transport or capture/replay.

## Mode and offload evidence

* [C1](evidence/2026-12-19-apo-c1-native.md) and [C2.2](evidence/2026-12-20-apo-c2-jbl-native.md):
  on this JBL stack, Chrome and separate Other/Media controls ran through SFX
  in **DEFAULT** with DEFAULT-only lists. No MEDIA declaration or offload slot
  edit was needed for that result. The application category is not an observed
  MEDIA-processing-mode browser stream. The requirement for **actual MEDIA**
  and the consequence of an unsupported declaration are still **unknown**.
* [C2.4](evidence/2026-12-20-apo-c2-wm-pair-host.md), [C2.5](evidence/2026-12-22-apo-c2-pair-design.md)
  and [C2.6](evidence/2026-12-22-apo-c2-pair-trace.md) qualify controls and
  diagnostics only. WM **class names** LFX/GFX do not prove native slots 1/2.
  A private host with live browser input is still not a Windows engine test.

Read-only `InlineEqWasapiProbe.exe --render-capabilities`, 2026-12-22 on
Windows 11 x64 26300.10251. Four active Core Audio render endpoints, zero scan
errors. Columns are frames at the listed mix rate (stereo, 32-bit containers).
`IAudioClient2::IsOffloadCapable` returned S_OK and FALSE for **both** queried
categories on all four. `IAudioClient3` periods are for this unmodified client
configuration. No stream initialized, period requested or mode list changed.

| Endpoint (GUID prefix) | Driver | Hz | Current / default | Fundamental / min / max | Media / Other offload capability |
|---|---|---:|---:|---:|---|
| JBL Charge 3 `a241e400` | BthA2dp 10.0.26100.1 | 44100 | 441 / 441 | 441 / 441 / 441 | no / no |
| Voicemeeter Input `04688b97` | VB-Audio 3.4.1.7 | 96000 | 960 / 960 | 1 / 192 / 960 | no / no |
| Voicemeeter AUX `7c5b5d94` | VB-Audio 3.4.1.7 | 96000 | 960 / 960 | 1 / 192 / 960 | no / no |
| Voicemeeter VAIO3 `6006a426` | VB-Audio 3.4.1.7 | 96000 | 960 / 960 | 1 / 192 / 960 | no / no |

Current 10 ms for all. Advertised minima 10 ms JBL and 2 ms virtual inputs,
**not** end-to-end delay, negotiated minimum stability or a bound on A1 ASIO.
Unknown HRESULTs are not negative capabilities. Ordinary JBL and three virtual
inputs are not enough to qualify offload-capable hardware. Chrome was the only
observed active Core Audio render session, directly on JBL. Voicemeeter was
running with InlineEqAsioProxy 1.0.3 and Yamaha 2.1.12.0 loaded. No inference
of the active A1 selection from that. No active Lexicon render endpoint in this
scan. Inventory alone is not placement evidence.

### Required per-row trials before a placement verdict

1. Baseline with original effects and user state, then a neutral instrumented
   candidate and verified restoration, one placement at a time. Include failure
   and rollback findings. Test normal browser playback, explicit Other/Media
   controls and actual reported mode. Log requested category and observed
   processing GUID separately. Include RAW/bypass behavior where applicable.
2. Compare untouched driver lists with the minimal supported declaration,
   including actual MEDIA when available. A deliberately unsupported mode is a
   **separate reversible negative trial** with explicit approval on a suitable
   target, not a discovery heuristic. Capture exact HRESULT, graph fallback or
   rejection, child/effect state, endpoint availability, playback and recovery.
   Never add every mode by default. LFX/GFX have no corresponding mode lists.
3. For offload-capable devices, distinguish capability, request and actual
   engine/hardware path. Compare ordinary versus verified offloaded playback
   and, when supported, the original versus paired offload slots 11/12. Record
   whether extra slots were necessary, whether the change prevents offload,
   and original hardware effects and rollback. Preserve original composite
   entries/order. Do not assume process/module presence proves a signal path.
4. Exercise manual LFX/GFX, SFX/MFX and SFX/EFX selection. No silent override.
   Auto candidates are bounded, per-stack, outside the audio thread, with exact
   rollback between trials. Use the [selection research](evidence/2026-12-19-apo-c2-placement.md):
   stop at first full verified success, explain partial outcomes, never label
   incomplete evidence supported. Report requested/selected pair, reasons,
   observed mode, offload, saved originals, fallback and evidence status.
   Revalidate on endpoint, route, driver or Windows change.

## Quality and latency release criteria

* Use actual streams on every required route. Owner-provided ongoing browser
  playback may be tested without repeated prompts, with no stored audio. Do
  not conflate this with authorization to interrupt audio, change endpoint state
  or reconfigure hardware. Require a live native test and owner listening;
  synthetic/loopback evidence alone cannot close a native stability gate.
* Against a matched driver-original control check neutral and bypass sample
  differences where observable, real program material, quiet passages, digital
  silence, low-level tones, transitions, clipping, channel isolation, pops and
  discontinuities. Measure residual peak and RMS with rate, units, bandwidth,
  capture point and gain reported. Check analog noise separately with appropriate
  hardware and the same gain/load. No noise gate, muting or dither to hide a
  difference. No added noise or unintended signal alteration is the target.
* Sweep supported engine periods down to the smallest stable one; record the
  **actual** negotiated rate, quantum, route, power/load and duration. Compare
  native control vs candidate under sustained playback, multiple streams,
  idle/resume and transitions. Report misses, glitches, callback time distribution
  and tails separately from scheduling jitter, added algorithmic frames and
  measured physical round-trip/end-to-end latency. No extra FIFO, buffering
  thread or callback blocking. A minimum advertised period or a 64-frame host
  calculation is not a low-latency acceptance result. Publish only verified
  stable combinations and identify route-specific limits.
