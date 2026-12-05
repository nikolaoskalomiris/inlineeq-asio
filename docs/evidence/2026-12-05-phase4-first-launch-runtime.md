# Phase 4 installed first-launch runtime acceptance

Date: 2026-12-05

Status: in progress

## Pristine no-backend negative path

The first action after pristine fresh install was opening Voicemeeter before
configuring any InlineEQ backend.

Observed user state:

~~~text
BACKEND_CONFIG_PRESENT=False
~~~

The installed v0.39 runtime repeatedly logged:

~~~text
startup preset source=neutral
backend selection failed error=InlineEQ backend is not configured
~~~

This confirms two intended first-run behaviors:

1. absent CurrentPreset state falls back to the installed neutral factory preset;
2. absent backend configuration fails closed instead of silently choosing a
   third-party ASIO backend.

Voicemeeter displayed InlineEQ ASIO red during this state. Yamaha's own hardware
panel remained configured at 96 kHz / 64 samples, so Voicemeeter's temporary
96 kHz / 512 display during failed InlineEQ initialization is not accepted as
backend operating-state evidence.

## Backend configuration from installed control panel

The installed control panel was launched from:

~~~text
C:\Program Files\InlineEQ ASIO\InlineEqControlPanel.exe
~~~

The owner selected Yamaha Steinberg USB ASIO and used backend Apply only.

Persisted HKCU identity:

~~~text
BackendName  Yamaha Steinberg USB ASIO
BackendCLSID {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
~~~

Preset persistence remained absent:

~~~text
CURRENT_PRESET_PRESENT=False
~~~

Yamaha hardware-panel setting independently confirmed by the owner:

~~~text
sample rate 96000 Hz
buffer size 64 samples
~~~

## Active gate

Restart Voicemeeter from a clean closed-host state, select canonical InlineEQ
ASIO for A1, and validate that the installed Program Files proxy successfully
opens Yamaha at 96 kHz / 64 samples with neutral startup, filter count 0, clean
audio, zero callback deadline misses and no callback bridge faults. CurrentPreset
must remain absent until preset Apply is deliberately exercised.
