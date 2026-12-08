# InlineEQ application resources

This directory contains project-owned release-facing visual resources.

## Current assets

- `InlineEQ.ico` - canonical Windows application identity used by the Control
  Panel, installer/uninstaller and installer-owned shortcuts.
- `InlineEQ-master.png` - project-owned master branding artwork.
- `InlineEQ-readme-header-dark.png` - README header for GitHub dark themes.
- `InlineEQ-readme-header-light.png` - README header for GitHub light themes.
- `InlineEQ-readme-panel.png` - README Control Panel preview.

The README header variants are selected with GitHub's
`#gh-dark-mode-only` / `#gh-light-mode-only` image fragments. The Control
Panel preview is intentionally the same image in both themes.

Current README raster sources are:

~~~text
InlineEQ-readme-header-dark.png   1776 x 400
InlineEQ-readme-header-light.png  1776 x 400
InlineEQ-readme-panel.png         1774 x 1187
~~~

## Branding requirements

Release-facing artwork must:

- be original InlineEQ project-owned artwork;
- avoid derivation from third-party product or vendor marks;
- remain legible at its intended display size;
- use transparency where appropriate;
- avoid tiny text that disappears at small icon sizes.

The canonical Windows ICO contains multiple reviewed raster sizes, including
the high-resolution representation used by Windows. The release build fails
closed if the required `InlineEQ.ico` resource is absent.

A change to branding embedded in shipping binaries requires a new reviewed
build identity and hashes. README-only visual updates do not redefine the
identity of an already published release artifact.
