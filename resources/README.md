# InlineEQ application resources

This directory contains project-owned release-facing visual resources.

Required before the first v0.39 owner build:

~~~text
InlineEQ.ico
~~~

The icon is the canonical InlineEQ application identity and is reused for:

- InlineEqControlPanel.exe;
- the control-panel Win32 window/taskbar icon;
- Start Menu shortcuts;
- the NSIS installer/uninstaller.

Requirements:

- original InlineEQ artwork;
- no Yamaha, Steinberg, Voicemeeter, Equalizer APO, FabFilter or other
  third-party logo derivation;
- legible at 16, 20, 24, 32, 48, 64, 128 and 256 px;
- Windows ICO with multiple raster sizes, including 256 px;
- transparent background where appropriate;
- no tiny text that disappears at small sizes.

The release build deliberately fails when InlineEQ.ico is absent so the first
accepted v0.39 control-panel hash already contains final branding.

Do not replace an accepted icon file in place after a release identity has
been pinned. A branding change produces a new reviewed release artifact/hash.
