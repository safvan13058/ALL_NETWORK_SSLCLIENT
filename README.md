# SSLCLIENT_ALL_NETWORK

`SSLCLIENT_ALL_NETWORK` is an ESP32 C++ client library for MQTT 3.1.1 over TLS. It is designed around a single FreeRTOS owner task for socket I/O, bounded message queues, and interchangeable network connection providers.

## Current implementation

The implementation provides the MQTT packet codec, FreeRTOS client task, bounded TX/RX queues, global and topic-filter callbacks, reconnect backoff, and selectable Wi-Fi, Ethernet, or cellular/SIM transports. Wi-Fi uses the built-in ESP32 secure client. Ethernet and cellular/SIM use a caller-provided TLS `Client` plus connector callbacks, so the MQTT engine does not depend on one board's pinout or modem command set.

QoS 0, 1, and 2 publish handshakes are implemented with packet identifiers, acknowledgement tracking, and bounded retransmission of four in-flight publishes. Inbound QoS 2 messages are held until PUBREL. In-flight state is RAM-only and does not survive reset. TLS uses the ESP32 Arduino `NetworkClientSecure` implementation, so its certificate/key formats and TLS features follow the installed Arduino-ESP32 core.

The target RAM use depends on TLS buffers, task stack, configured queue depth, and message size. This project does not claim a 32 KB total subsystem budget or measured performance figures; those require target builds and hardware measurements.

## Build

Install PlatformIO, then run:

```sh
pio run -e esp32s3
pio run -e esp32c3
```

This workspace is a library repository. Add it as a PlatformIO `lib_deps` source or copy `src/` into an Arduino library folder. Hardware examples are under `examples/`.

## Basic use

See [`examples/WiFiTLS/WiFiTLS.ino`](examples/WiFiTLS/WiFiTLS.ino). Configure a trusted CA and, for AWS IoT Core, the device certificate and private key. Certificate validation remains enabled.

The `begin()` call starts the background task. Configure network and security settings before calling it. Public calls use FreeRTOS synchronization. Callbacks execute on the client task; avoid long blocking work inside callbacks.

## Use it in an application

Add this repository as a PlatformIO library dependency, or install/copy it as an Arduino library. Include `SSLCLIENT_ALL_NETWORK.h`, create one `sslclient::SSLCLIENT_ALL_NETWORK` instance, and configure the network, broker, TLS credentials, and callbacks before calling `begin()`.

```cpp
#include <SSLCLIENT_ALL_NETWORK.h>

sslclient::SSLCLIENT_ALL_NETWORK mqtt;

void setup() {
    Serial.begin(115200);
    mqtt.network.enableWiFi(WIFI_SSID, WIFI_PASSWORD);
    mqtt.setServer("your-endpoint.example", 8883);
    mqtt.setClientId("esp32-device-01");
    mqtt.security.setRootCA(ROOT_CA_PEM);
    mqtt.security.setCertificate(DEVICE_CERT_PEM); // mutual TLS, when required
    mqtt.security.setPrivateKey(DEVICE_KEY_PEM);   // mutual TLS, when required
    mqtt.onMessage([](const sslclient::Message& message, void*) {
        Serial.printf("%.*s\n", message.topicLength, message.topic);
    });
    mqtt.begin();
}

void loop() {
    if (mqtt.connected()) {
        mqtt.publish("devices/esp32-01/status", "online");
    }
    delay(10000);
}
```

Store credentials outside tracked source files. The `secrets.example.h` file shows the expected format. Keep certificate validation enabled in deployed devices. `setInsecure(true)` disables server certificate validation and is intended only for temporary development tests.

## How it works

`begin()` starts a FreeRTOS task that owns the TLS socket and MQTT network I/O. Application calls enqueue outgoing work, while incoming messages are delivered through `onMessage()`, topic callbacks, or `receive()`. The task handles MQTT keepalive, reconnect backoff, and QoS acknowledgement/retry flows. Configure settings before `begin()`. Callbacks run on the networking task, so keep them brief and move lengthy work to the application's own task or queue.

The library uses ESP32 Arduino `WiFiClientSecure` for TLS. Certificate formats and TLS capabilities come from the installed Arduino-ESP32 core. `setRootCA()` configures server validation. For brokers that require client authentication, also configure the device certificate and private key.

## Select Wi-Fi, Ethernet, or cellular

One instance uses one selected transport at a time. Call one network setup method before `begin()`; calling a different method before `begin()` changes the selection. Reconnect attempts use that selected transport. The library does not automatically fail over between interfaces.

Wi-Fi uses the built-in ESP32 `WiFiClientSecure`. If the application already manages Wi-Fi, call the no-argument overload; the library waits for `WL_CONNECTED` and does not start or disconnect Wi-Fi:

```cpp
mqtt.network.enableWiFi();
mqtt.security.setRootCA(ROOT_CA_PEM);
mqtt.security.setCertificate(DEVICE_CERT_PEM);
mqtt.security.setPrivateKey(DEVICE_KEY_PEM);
```

Use `mqtt.network.enableWiFi(WIFI_SSID, WIFI_PASSWORD)` only when you want the library to start and stop Wi-Fi itself.

For Ethernet and SIM, wrap the hardware's TCP `Client` in a TLS `Client` (for example, the `SSLClient` used in the firmware), configure that TLS client with the certificates, then give it and the network startup callbacks to the library. The callbacks must bring up the chosen IP interface before returning `true`.

```cpp
// ethTcp and simTcp are provided by the board's Ethernet and modem libraries.
// ethTls and simTls are TLS Client wrappers around those TCP clients.
// Configure each TLS wrapper with the broker CA and device certificate/key.
bool startEthernet(void* context);
void stopEthernet(void* context);
bool startSim(void* context);
void stopSim(void* context);

// Select exactly one before mqtt.begin():
mqtt.network.enableEthernet(ethTls, startEthernet, stopEthernet, &ethernetConfig);
// or:
mqtt.network.enableSIM(simTls, startSim, stopSim, &simConfig);
```

The external TLS client must remain alive as long as the MQTT instance uses it. `mqtt.security.setRootCA()`, `setCertificate()`, `setPrivateKey()`, and `setInsecure()` configure the built-in Wi-Fi TLS client; configure an external `SSLClient` directly with its own certificate API. Wi-Fi credentials are used only for Wi-Fi association and are never sent as MQTT credentials. See [`docs/Architecture.md`](docs/Architecture.md) and [`docs/API.md`](docs/API.md) for details.

## Benefits

- A consistent MQTT/TLS, publish, subscribe, and callback API across supported transports.
- Background socket work keeps routine application code focused on device behavior.
- Bounded queues and message buffers make resource limits explicit.
- QoS acknowledgement and retry handling supports delivery workflows beyond QoS 0.
- Applications can implement transport selection using their own Ethernet or modem drivers without coupling the MQTT core to a specific board.

## Scope and validation

The library supplies the Wi-Fi integration and the common selection API. W5500, LAN8720, IP101, SIM7600, A767x, and EC200U setup still needs application-specific network callbacks and compatible TLS `Client` wrappers. No AWS account, modem, or ESP32 hardware validation has been run here.
