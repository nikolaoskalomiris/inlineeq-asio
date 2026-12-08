# InlineEQ branding/resources contract v1

Status: **completed historical branding contract; canonical artwork is present and used by stable v1.x releases**

Date: 2026-12-05

This document records the original v0.39 branding acceptance path. The current
release-facing repository resources also include:

~~~text
resources/InlineEQ-master.png
resources/InlineEQ-readme-header-dark.png
resources/InlineEQ-readme-header-light.png
resources/InlineEQ-readme-panel.png
~~~

The README assets are documentation/presentation resources and do not redefine
the binary identity of an already published release.

## Goal

Use one original project-owned visual identity across the release-facing
InlineEQ surfaces without deriving from any audio-driver/vendor mark.

Canonical source:

~~~text
resources/InlineEQ.ico
bytes 113737
SHA256 5F0BE466D25ABB56656CCC2277271FFF28D311B4C96F9966965A08D332A5B5CD
~~~

Accepted balanced production master:

~~~text
InlineEQ-master-balanced.png
bytes 1342256
SHA256 995FE23A85F55783FB829FE8DCD82B77FB4B47F543781B2163263782362EC6DE
~~~

The first accepted v0.39 build was required to contain this exact ICO. The build
fails before configuration when it is absent or its byte count/SHA256 differs
from the accepted identity above.

## Visual direction

The icon should read as an audio equalizer at small Windows icon sizes without
using text.

Preferred concept:

- one clean frequency-response curve;
- three circular EQ control nodes on the curve;
- a compact rounded-square/circular containment shape only if it improves
  legibility;
- strong silhouette at 16/20/24 px;
- restrained geometry rather than a detailed mixer/equipment illustration;
- neutral enough to work in Windows light and dark environments.

Do not use:

- Yamaha/Steinberg tuning-fork or brand shapes;
- Voicemeeter meter/banana marks;
- Equalizer APO branding;
- third-party equalizer/product visual assets;
- headphone silhouettes copied from a manufacturer;
- tiny EQ/IEQ text that becomes unreadable at small sizes.

The icon is a product identity, not a DT770/headphone-specific mark.

## Windows ICO requirements

The final ICO should contain reviewed raster representations for at least:

~~~text
16 x 16
20 x 20
24 x 24
32 x 32
48 x 48
64 x 64
128 x 128
256 x 256
~~~

Transparent background is preferred where appropriate.

The 16/20/24/32-pixel images must be inspected directly; relying only on
automatic downsampling of a 1024-pixel source is not sufficient for release
acceptance.

## v0.39 control-panel integration

v0.39 defines:

~~~text
IDI_INLINEEQ_APP_ICON = 101
~~~

in:

~~~text
production/phase5-release-universal-v0.39/src/InlineEqResource.h
~~~

The resource template:

~~~text
production/phase5-release-universal-v0.39/src/InlineEqControlPanelResources.rc.in
~~~

embeds:

- the application icon;
- FileVersion 0.39.0;
- ProductVersion 0.39.0;
- ProductName InlineEQ ASIO;
- FileDescription InlineEQ ASIO Control Panel;
- OriginalFilename InlineEqControlPanel.exe.

The Win32 window class loads resource 101 and falls back to IDI_APPLICATION
only if Windows unexpectedly cannot load the embedded resource.

## Build evidence

The v0.39 build emits:

~~~text
BRANDING_ICON_PATH=...
BRANDING_ICON_BYTES=113737
BRANDING_ICON_SHA256=5F0BE466D25ABB56656CCC2277271FFF28D311B4C96F9966965A08D332A5B5CD
BRANDING_ICON_IDENTITY=PASS
BRANDING_ICON_SOURCE=PASS
~~~

CMake independently fails configuration if the icon is missing.

The accepted v0.39 control-panel hash was not pinned until this branding gate was
satisfied.

## Installer integration

The same canonical icon is used later by NSIS for:

- setup executable icon;
- uninstaller icon;
- Start Menu shortcut/display icon where appropriate.

Do not create a second unrelated installer logo for release v1.

Modern UI 2 header/welcome artwork is optional and must be derived from the
same project-owned visual system if added.

## Change policy

Once a release artifact/hash is accepted, changing InlineEQ.ico requires a
new reviewed build identity.

Do not modify the icon in place and continue to claim the previous executable
hash.
