# Performance and memory

The PlatformIO build-check firmware for `esp32s3` linked successfully with the installed ESP32 Arduino 4.0.0 framework. PlatformIO reported 30,176 bytes static RAM and 556,053 bytes flash for that smoke image. This is not a measured connected-client footprint: it does not include runtime TLS handshake buffers, task high-water usage, queue pressure, or power measurements.

The configured client task stack is 6,144 bytes. The implementation also allocates a TX queue of eight packet records, an RX queue of six `Message` records, four retained QoS 2 inbound records, four outbound QoS in-flight records, plus TLS and task control structures. Therefore a 32 KB communication-subsystem budget is not established. Runtime heap and stack measurements on each target are still required.

ESP32-C3 compilation could not complete because PlatformIO's framework package mirrors failed during installation. No device, latency, current draw, memory high-water, failover, or long-duration measurements are available.
