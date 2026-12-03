# Output-pair routing contract

Status: **Phase 2 step 3 canonical contract**

Schema-v1 `channels` names the ordered pair of zero-based backend ASIO output
channel numbers that InlineEQ processes.

## Transparent-proxy semantics

InlineEQ continues to expose the backend ASIO topology transparently:

- `getChannels()` is forwarded to the backend;
- `getChannelInfo()` is forwarded to the backend;
- the host supplies its requested channel list to `createBuffers()`;
- InlineEQ passes the same requested channel identities to the backend.

Therefore `channels: [L, R]` means:

> process the host-requested backend output whose `channelNum == L` as the
> left EQ stream and the host-requested backend output whose
> `channelNum == R` as the right EQ stream.

It does **not** mean "take host outputs 0/1 and remap them to backend L/R".
That would require ASIO topology virtualization and a different buffer-routing
architecture, which is outside this roadmap step.

## Resolution rules

Before backend buffers are created:

1. both requested indices must already satisfy schema-v1: distinct and
   non-negative;
2. input buffer entries are ignored;
3. exactly one output entry must match the left channel number;
4. exactly one output entry must match the right channel number;
5. missing or duplicate matches fail closed;
6. each requested backend channel must pass `getChannelInfo()`;
7. the current runtime still requires both selected channels to use
   `ASIOSTInt32LSB`;
8. the current runtime still requires 96 kHz and exactly 10 filters.

Left/right orientation follows the order in schema `channels`, not numeric
channel order or host buffer-entry order.

## Realtime behavior

Resolution happens in `createBuffers()` / preset preparation, not in the audio
callback. The callback continues to use the two pre-resolved buffer-entry
indices and otherwise keeps the validated processing path unchanged.

No FIFO, block remapping, allocation, lock, wait or I/O is added to the
realtime path.

## Validation boundary

Synthetic buffer-list tests can confirm routing logic for arbitrary channel
numbers without claiming a particular multi-output hardware backend has been
validated.

The Yamaha/UR22mkII reference device exposes only the already validated
two-output [0,1] state. Runtime acceptance on that device therefore proves
non-regression of the routing generalization, while actual non-[0,1] hardware
validation remains a later per-backend task under Phase 5.
