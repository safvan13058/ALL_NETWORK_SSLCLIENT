# API notes

Configure server, network, certificates, and callbacks before `begin()`. Choose one network: `network.enableWiFi()` reuses an application-managed Wi-Fi connection without taking ownership; `network.enableWiFi(ssid, password)` lets the library manage Wi-Fi association. `network.enableEthernet(tlsClient, connectFn, disconnectFn, context)` and `network.enableSIM(...)` use a caller-supplied TLS `Client` (`enableCellular()` is an alias). The connector callback must bring up that interface and return whether it is ready. `begin()` creates the background owner task; it reconnects automatically over the selected interface with exponential backoff. `connect()` is retained as a compatibility call and currently only reports whether the task is running.

The external TLS `Client` must outlive the MQTT object. Configure its CA and client certificate/key directly with that TLS implementation before `begin()`. The `security` methods configure only the built-in Wi-Fi TLS client. Wi-Fi SSID/password are for network association; MQTT username/password, if used, are configured separately with `setCredentials()`.

`publish()` accepts binary payloads up to 1024 bytes and queues the packet. It returns false if the client is disconnected, the input is invalid, the TX queue is full, or all four QoS in-flight slots are occupied. The string overload is for null-terminated text. QoS 1 waits for PUBACK and QoS 2 completes PUBREC/PUBREL/PUBCOMP with retransmission. In-flight state is RAM-only and is not saved through a reset.

`receive()` copies a message from the bounded receive queue. The callback receives a temporary `Message` reference valid only for the duration of that callback. `onError()` details are the MQTT CONNACK return code for broker refusals and a small library error enum for local failures.

For the built-in Wi-Fi TLS client, `setInsecure(true)` disables certificate validation and is for development only. Production applications should call `setRootCA()` and should not enable insecure mode. External TLS clients must be configured directly with their own secure certificate settings.
