# InlineEQ ASIO Phase 2 output-pair routing v0.7

This snapshot implements **Phase 2 step 3 only**: schema-v1 `channels` now
selects the stereo backend output pair that receives InlineEQ processing.

## Routing semantics

The proxy remains transparent with respect to the backend ASIO channel
topology. It does not invent a virtual stereo device or remap host output
channel numbers.

For a preset with:

```json
"channels": [2, 3]
```

the runtime searches the host's `createBuffers()` request for exactly one
output entry whose backend `channelNum` is 2 and exactly one whose
`channelNum` is 3. Those two entries become the left/right EQ targets.

Input entries with the same channel numbers are ignored.

The runtime fails closed if either requested output is absent or duplicated.

After resolution, both requested backend channels must still pass
`getChannelInfo()` and be `ASIOSTInt32LSB`.

## What this step does not do

- no ASIO channel-topology virtualization;
- no copying/remapping host channel 0/1 into a different backend pair;
- no variable filter-count DSP;
- no live routing changes;
- no callback allocation, locking, I/O, logging or new buffering.

A host must request the backend output channels named by the preset. If it does
not, `createBuffers()` is rejected.

## Validation

The offline routing probe covers:

- canonical [0,1] selection in a mixed input/output buffer list;
- arbitrary [2,3] selection;
- reversed [3,2] orientation;
- missing channel rejection;
- duplicate channel rejection;
- equal-channel request rejection;
- proof that input entries do not satisfy an output request.

The build must report:

```text
OUTPUT_PAIR_ROUTING_TESTS=PASS
```

After build identity is recorded, v0.7 must be registered and revalidated on
the existing Yamaha [0,1] reference path before step 3 closes.
