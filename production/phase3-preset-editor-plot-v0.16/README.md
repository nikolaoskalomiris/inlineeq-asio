# InlineEQ ASIO Phase 3 response-plot surface v0.16

This snapshot is a **plot-surface successor** to the validated v0.15 responsive
editor layout.

It addresses the remaining pre-behavior plot blocker:

- response display spans 5 Hz through the active/reference Nyquist boundary;
- filter-center dragging remains strictly below Nyquist;
- 1-2-5 engineering frequency grid labels are drawn with DirectWrite;
- Nyquist is explicitly labeled at the right edge;
- +18 / +12 / +6 / 0 / -6 / -12 / -18 dB labels are visible in the graph;
- plot redraw follows the resized child client area.

The reusable response service now permits the response display endpoint to equal
Nyquist while continuing to reject any filter whose center frequency is at or
above Nyquist.

The preset-editor model separates:

```text
maximumFrequencyHz          = display boundary
maximumEditableFrequencyHz  = strict filter-center boundary
```

The build retains all prior gates and the editor-model probe additionally emits:

```text
PLOT_RANGE_TESTS=PASS
```

This snapshot does not add dynamic theming, mouse-wheel Q, live publication,
bypass UI or hardware control-panel launch.

The validated v0.12 ASIO proxy remains the registered runtime proxy during GUI
validation. Do not register the v0.16 proxy.
