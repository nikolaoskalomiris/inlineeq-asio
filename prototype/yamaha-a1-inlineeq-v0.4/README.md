# Yamaha A1 Inline EQ Proxy v0.4

v0.4 adds an instantaneous A/B bypass control to the v0.3 fixed DT770
96 kHz inline EQ.

The audio architecture is unchanged:
- no FIFO,
- no worker thread,
- no shared audio transport,
- no additional audio block,
- Yamaha remains the hardware clock.

The control mapping contains only one 32-bit ON/OFF flag. The real-time callback
performs one aligned read of that flag. No OS synchronization call is made from
the callback.

## Build

```powershell
.\build.ps1 `
  -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
```

## Runtime A/B

With the proxy running:

```powershell
.\build-x64\Release\YamahaInlineEQControl.exe status
.\build-x64\Release\YamahaInlineEQControl.exe off
.\build-x64\Release\YamahaInlineEQControl.exe on
.\build-x64\Release\YamahaInlineEQControl.exe toggle
```

`off` is a true processing bypass: the completed Yamaha Int32 output buffer is
left untouched. `on` applies the fixed DT770 profile.

When switching from OFF back to ON, the biquad states are reset to zero to
avoid reviving stale filter history.
