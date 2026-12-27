# Architecture

`SSLCLIENT_ALL_NETWORK` owns one FreeRTOS task that creates and uses the selected TLS `Client`. Application calls enqueue bounded MQTT packets; they do not touch the TLS socket. Received PUBLISH packets are copied into a bounded receive queue and delivered to the global callback from the owner task.

Wi-Fi uses the library's built-in `WiFiClientSecure`. `enableWiFi()` reuses an application-managed Wi-Fi connection and does not disconnect it; `enableWiFi(ssid, password)` lets the library manage association. Ethernet and cellular use a caller-owned TLS `Client` such as `SSLClient` wrapping the board's Ethernet or modem `Client`. The matching connector callback brings up that network before the owner task calls TLS `connect()`. Select one transport before `begin()`; changing the network setup before `begin()` replaces the selection. Runtime automatic failover is not implemented. For external TLS clients, the application owns certificate configuration and must keep the TLS client alive for the full MQTT client's lifetime.

## Limits in this version

- MQTT 3.1.1 CONNECT, PUBLISH, PUBACK, PUBREC, PUBREL, PUBCOMP, SUBSCRIBE, UNSUBSCRIBE, PING, and inbound QoS 0/1/2 handshake paths are present.
- Outbound QoS 1/2 uses packet identifiers, acknowledgement tracking, and a four-entry in-flight table. Packets retry every five seconds up to five times before reconnecting. State is not persisted across reset.
- Inbound QoS 2 retains packets in a bounded in-memory table until PUBREL. It does not persist state across reconnect or suppress duplicates after a completed exchange.
- The packet parser accepts packets up to 1200 bytes and `Message` has a 1024 byte payload limit. Packets larger than the configured parser buffer are rejected.
- Global and topic-specific callbacks are supported, including MQTT `+` and `#` filter matching. LWT, session persistence, event groups, task watchdog registration, and static allocation are not implemented yet.
- Configuration setters are synchronized and reject changes after `begin()`. Publishing, receiving, connection controls, and callback registration use the client mutex and FreeRTOS queues. The socket remains owned by one FreeRTOS task.
- Ethernet and cellular drivers require board-level callbacks, a TLS `Client` wrapper, and hardware validation.
