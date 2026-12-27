# MASTER DEVELOPMENT PROMPT: SSLCLIENT_ALL_NETWORK – FULL PRODUCTION IMPLEMENTATION

## 1. Project Objective

Develop a complete, production-grade, reusable C++ networking library named **SSLCLIENT_ALL_NETWORK** for ESP32 platforms.

This must be the full-featured implementation, NOT a Lite version, demonstration-only module, or simplified MQTT wrapper.

The library must provide secure, fast, reliable, multithreaded communication with:

- Wi-Fi
- Ethernet LAN
- Cellular SIM / 4G / LTE
- AWS IoT Core certificate-based authentication
- Standard MQTT brokers
- FreeRTOS native task management
- Thread-safe publishing and receiving
- MQTT QoS support
- Automatic connection recovery
- Network failover
- Message buffering and routing

Primary target: ESP32-S3.

Secondary targets: ESP32-C3 and ESP32 classic.

## 2. Performance Requirements

Prioritize:

1. Fast connection establishment.
2. Low message transmission latency.
3. Efficient RAM usage.
4. Balanced power consumption.
5. Reliable concurrent message processing.
6. Stable long-running operation.
7. Predictable memory allocation.

Target RAM budget: 32 KB for the AIZO communication subsystem where feasible.

Do not sacrifice TLS security, MQTT correctness or connection reliability to meet memory targets.

Provide measured memory reports and explain when the full TLS stack exceeds the subsystem budget.

## 3. Network Layer

Implement an independent network abstraction supporting:

### Wi-Fi
- Station mode.
- DHCP and static IP.
- Connection monitoring.
- RSSI monitoring.
- Automatic reconnection.

### Ethernet
- W5500 SPI Ethernet.
- LAN8720 PHY.
- IP101 PHY.
- DHCP and static IP.
- Link monitoring.
- Automatic reconnection.

### Cellular
- SIM7600.
- A7670 / A7672.
- Quectel EC200U.
- UART modem communication.
- APN configuration.
- Signal quality monitoring.
- PDP context management.
- TCP connectivity.
- Cellular reconnection.

Support configurable network priority and automatic failover/failback.

Example priority:
1. Ethernet
2. Wi-Fi
3. Cellular

Network switching must safely recreate TCP, TLS and MQTT connections.

## 4. TLS / SSL Engine

Implement a reusable TLS transport layer using ESP-IDF mbedTLS or a suitable SSLClient adapter.

Requirements:
- TLS 1.2 or newer where supported.
- Server certificate verification.
- CA certificate management.
- Client certificate authentication.
- Mutual TLS.
- Private key support.
- TLS session resumption where supported.
- Configurable handshake timeout.
- Secure shutdown.
- Certificate rotation.
- Certificate expiration reporting.
- Secure key storage integration.

Never disable certificate validation in production.

## 5. AWS IoT Core Integration

Support AWS IoT Core using X.509 mutual TLS authentication.

Required credentials:
- Device certificate.
- Device private key.
- Amazon Root CA.

Support:
- MQTT over TLS port 8883.
- AWS IoT policies.
- Device Thing identity.
- MQTT CONNECT / CONNACK.
- Device Shadow topics.
- AWS IoT Jobs topics.
- Last Will and Testament.
- Subscription restoration.
- Automatic reconnection.

Important: AWS IoT Core supports MQTT QoS 0 and QoS 1, not QoS 2. Enforce broker-specific QoS capabilities.

## 6. MQTT Engine

Implement MQTT 3.1.1 completely.

Support:
- CONNECT.
- CONNACK.
- PUBLISH.
- PUBACK.
- PUBREC.
- PUBREL.
- PUBCOMP.
- SUBSCRIBE.
- SUBACK.
- UNSUBSCRIBE.
- UNSUBACK.
- PINGREQ.
- PINGRESP.
- DISCONNECT.

QoS:
- QoS 0.
- QoS 1.
- QoS 2.

Implement:
- Packet identifier management.
- Acknowledgement tracking.
- Retransmission.
- Duplicate detection.
- Retained messages.
- Persistent sessions.
- Wildcard subscriptions.
- Subscription restoration.
- Last Will.
- Configurable keepalive.
- MQTT packet-size limits.

Support MQTT 5.0 through an extensible protocol layer if feasible, without compromising the MQTT 3.1.1 implementation.

## 7. FreeRTOS Multithreading

Use native ESP-IDF FreeRTOS.

Implement dedicated, configurable tasks for:

- Network management.
- TLS and MQTT socket ownership.
- TX processing.
- RX processing.
- Message dispatch.
- Reconnection management.
- Diagnostics.

Avoid unnecessary tasks and allow a compact task configuration.

Implement:
- Mutexes.
- Recursive mutexes where required.
- Binary semaphores.
- Counting semaphores.
- Event groups.
- Task notifications.
- Static and dynamic allocation options.
- Task watchdog integration.
- Safe task shutdown.

Use a single network-owner task for TLS socket operations unless the selected TLS transport explicitly supports safe concurrent access.

All public application APIs must be thread-safe.

## 8. Message Sending and Receiving

Provide three simultaneous receiving interfaces:

### Global callback
```cpp
client.onMessage(onMessage);
```

### FreeRTOS queue
```cpp
client.receive(&message, portMAX_DELAY);
```

### Topic-specific callback
```cpp
client.onTopic(
    "aizo/charger/command",
    onChargerCommand
);
```

Support:
- Multiple subscribers.
- MQTT wildcard topics.
- Binary payloads.
- JSON payloads.
- Configurable message sizes.
- Message timestamps.
- QoS metadata.
- Retained flag.
- Duplicate flag.
- Message overflow reporting.
- Callback context pointers.
- Safe message ownership and lifetime.

Sending API:

```cpp
client.publish(
    "aizo/device/status",
    payload,
    QoS::AT_LEAST_ONCE
);
```

Implement nonblocking and timeout-configurable publishing.

## 9. Connection and Disconnection Reporting

Provide independent events:

```cpp
client.onNetworkConnected(...);
client.onNetworkDisconnected(...);

client.onTLSConnected(...);
client.onTLSDisconnected(...);

client.onConnect(...);
client.onDisconnect(...);

client.onReconnecting(...);
client.onReconnect(...);

client.onNetworkChanged(...);
client.onError(...);
```

Report:
- Disconnect reason.
- Previous network.
- Current network.
- Reconnection attempts.
- Connection duration.
- Downtime.
- TLS errors.
- MQTT errors.
- Certificate failures.

Implement exponential backoff with configurable retry limits.

## 10. Memory Optimization

Use:
- Fixed-size buffer pools.
- Static FreeRTOS allocation.
- Configurable dynamic allocation.
- Bounded TX/RX queues.
- Reference-counted message buffers or safe zero-copy message ownership.
- Reduced memory copying.
- Efficient MQTT packet parsing.
- TLS buffer configuration.
- Memory fragmentation monitoring.
- Heap and minimum-free-heap monitoring.

Do not allocate a full-size payload copy for every message delivery method.

Provide configurable memory profiles:
- Low RAM.
- Balanced.
- High performance.

Target a 32 KB communication-subsystem RAM budget where feasible and provide actual compiled memory measurements.

## 11. Power Optimization

Implement:
- Event-driven task wakeups.
- Blocking queues rather than polling.
- Configurable MQTT keepalive.
- Wi-Fi modem sleep compatibility.
- Cellular PSM/eDRX integration where supported.
- TLS session reuse where supported.
- Reconnection throttling.
- Configurable network monitoring intervals.

Offer balanced and always-connected operating profiles.

## 12. Public API Design

The application should be simple:

```cpp
#include <SSLCLIENT_ALL_NETWORK.h>

sslclient::SSLCLIENT_ALL_NETWORK client;

void setup() {

    client.begin();

    client.network.enableWiFi(
        "AIZO_WIFI",
        "PASSWORD"
    );

    client.network.enableEthernet();

    client.network.enableCellular(
        CellularModem::SIM7600
    );

    client.security.setRootCA(AmazonRootCA1);
    client.security.setCertificate(DeviceCertificate);
    client.security.setPrivateKey(DevicePrivateKey);

    client.setServer(
        "AWS_ENDPOINT",
        8883
    );

    client.setQoS(QoS::AT_LEAST_ONCE);

    client.onConnect(onConnected);
    client.onDisconnect(onDisconnected);
    client.onMessage(onMessage);

    client.begin();
    client.connect();
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
```

Treat this as the desired public API. Implement and validate all methods rather than leaving placeholders.

## 13. Project Structure

```text
AIZO_SSLClient/
│
├── src/
│   ├── SSLCLIENT_ALL_NETWORK.h
│   ├── SSLCLIENT_ALL_NETWORK.cpp
│   │
│   ├── core/
│   │   ├── ClientManager
│   │   ├── ConnectionManager
│   │   ├── TaskManager
│   │   ├── QueueManager
│   │   ├── MutexManager
│   │   ├── EventManager
│   │   └── MemoryManager
│   │
│   ├── network/
│   │   ├── NetworkInterface
│   │   ├── WiFiAdapter
│   │   ├── EthernetAdapter
│   │   ├── CellularAdapter
│   │   └── FailoverManager
│   │
│   ├── transport/
│   │   ├── TCPTransport
│   │   ├── TLSTransport
│   │   └── CertificateManager
│   │
│   ├── mqtt/
│   │   ├── MQTTClient
│   │   ├── MQTTParser
│   │   ├── MQTTPacket
│   │   ├── MQTTQoS
│   │   ├── MQTTSession
│   │   └── MQTTMessageRouter
│   │
│   └── config/
│       ├── SSLConfig
│       ├── MQTTConfig
│       └── NetworkConfig
│
├── examples/
│   ├── WiFiAWS/
│   ├── EthernetAWS/
│   ├── CellularAWS/
│   ├── MultiNetworkFailover/
│   ├── FreeRTOSMultithreading/
│   ├── QoS/
│   └── MessageReceiving/
│
├── tests/
│   ├── MQTTParserTests/
│   ├── QoSTests/
│   ├── ReconnectionTests/
│   ├── MemoryTests/
│   └── ThreadSafetyTests/
│
└── docs/
    ├── Architecture.md
    ├── API.md
    ├── AWSSetup.md
    └── Performance.md
```

## 14. Testing and Validation

Provide:
- ESP32-S3 compilation.
- ESP32-C3 compilation.
- AWS IoT Core certificate connection tests.
- MQTT QoS tests.
- Multiple concurrent publisher tests.
- Message reception tests.
- Network disconnection tests.
- Network failover tests.
- Long-duration stability tests.
- Memory leak tests.
- FreeRTOS stack high-water measurements.
- Power consumption benchmarks.

Measure:
- Cold connection time.
- TLS handshake time.
- MQTT connection time.
- Message transmission latency.
- Message reception latency.
- Peak RAM usage.
- Minimum free heap.
- Reconnection time.
- Current consumption.

## 15. Development Rules

1. Implement actual working source code, not pseudocode.
2. Do not leave core functions as TODO placeholders.
3. Avoid unnecessary external dependencies.
4. Keep the networking and protocol layers independent.
5. Use proper FreeRTOS synchronization.
6. Never perform concurrent unsafe operations on an SSL context.
7. Avoid memory leaks and buffer overflows.
8. Handle partial TCP reads and writes correctly.
9. Validate MQTT packet lengths before accessing payloads.
10. Document all configuration parameters.
11. Provide complete build instructions.
12. Report honestly which hardware tests have and have not been completed.

## Final Deliverable

Deliver the complete SSLCLIENT_ALL_NETWORK source repository with:

- Full C++ implementation.
- ESP32-S3 and ESP32-C3 support.
- FreeRTOS multithreading.
- Wi-Fi, Ethernet and cellular support.
- AWS IoT Core mutual TLS.
- Complete MQTT 3.1.1 engine.
- QoS 0, 1 and 2 where supported by the broker.
- Full message sending and receiving.
- Automatic reconnection and failover.
- Connection event reporting.
- Memory and power optimization.
- Working examples.
- Build configuration.
- Testing and performance documentation.

**This is the full SSLCLIENT_ALL_NETWORK project. Do not replace it with SSLCLIENT_ALL_NETWORK Lite or implement only the message receiver.**