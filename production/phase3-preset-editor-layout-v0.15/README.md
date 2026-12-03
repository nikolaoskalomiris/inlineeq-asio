# InlineEQ ASIO Phase 3 preset-editor layout v0.15

This snapshot is a **layout-only successor** to the validated v0.14 preset
editor.

It addresses the first live-editor screenshot defects before any additional
table-edit/drag behavior acceptance:

- resizable top-level window;
- explicit minimum client size;
- initial client-area sizing rather than fixed outer-window sizing;
- responsive two-column editor layout;
- filter table and response plot expand with the client;
- band/preamp/status/local-only controls anchor to the lower client edge;
- selected first filter is forced visible after preset reload;
- text/control heights and spacing are increased to prevent clipping.

Canonical functional contract remains:

- `docs/preset-editor-v1.md`

This snapshot intentionally does **not** add:

- live preset publication;
- bypass UI;
- dynamic light/dark theming;
- mouse-wheel Q editing;
- hardware control-panel launch.

Those remain separate bounded tasks after the layout gate.

The validated v0.12 ASIO proxy remains the registered runtime proxy during GUI
validation. Do not register the v0.15 proxy.
