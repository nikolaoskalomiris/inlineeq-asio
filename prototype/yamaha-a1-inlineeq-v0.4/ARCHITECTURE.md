# Architecture

Potato fills the Yamaha backend buffer through the ASIO proxy. The proxy then:

1. Reads one shared 32-bit EQ-enabled flag.
2. If OFF: returns without modifying the audio buffer.
3. If ON: applies -5.8 dB preamp + 10 DT770 biquads to output channels L/R.
4. Forwards any deferred Yamaha outputReady() after processing.

The ON/OFF control uses a small named memory mapping only for the control flag.
No audio crosses that mapping and no extra buffering is introduced.
