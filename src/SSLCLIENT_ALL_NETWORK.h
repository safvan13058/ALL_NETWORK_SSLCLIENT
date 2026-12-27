#pragma once

#include <Arduino.h>
#include <Client.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

namespace sslclient {

enum class QoS : uint8_t { AtMostOnce = 0, AtLeastOnce = 1, ExactlyOnce = 2, UseDefault = 255, AT_MOST_ONCE = 0, AT_LEAST_ONCE = 1, EXACTLY_ONCE = 2 };
enum class Error : uint8_t { None, InvalidArgument, QueueFull, Network, TLS, MQTT, NotConnected, Timeout };

struct Message {
    char topic[128]{};
    uint16_t topicLength = 0;
    uint16_t payloadLength = 0;
    uint8_t payload[1024]{};
    QoS qos = QoS::AtMostOnce;
    bool retained = false;
    bool duplicate = false;
    uint32_t receivedAt = 0;
};

class SSLCLIENT_ALL_NETWORK {
public:
    using MessageCallback = void (*)(const Message&, void*);
    using EventCallback = void (*)(void*);
    using ErrorCallback = void (*)(Error, int, void*);
    using NetworkConnect = bool (*)(void*);
    using NetworkDisconnect = void (*)(void*);

    class NetworkAPI {
    public:
        explicit NetworkAPI(SSLCLIENT_ALL_NETWORK* owner) : _owner(owner) {}
        bool enableWiFi() { return _owner->enableWiFi(); }
        bool enableWiFi(const char* ssid, const char* password, uint32_t timeoutMs = 20000) { return _owner->enableWiFi(ssid, password, timeoutMs); }
        bool setConnector(NetworkConnect c, NetworkDisconnect d = nullptr, void* context = nullptr) { return _owner->networkSetConnector(c, d, context); }
        bool setSecureClient(Client& tlsClient) { return _owner->setSecureClient(tlsClient); }
        bool enableEthernet(Client& tlsClient, NetworkConnect c, NetworkDisconnect d = nullptr, void* context = nullptr) {
            return _owner->setSecureClient(tlsClient) && _owner->networkSetConnector(c, d, context);
        }
        bool enableCellular(Client& tlsClient, NetworkConnect c, NetworkDisconnect d = nullptr, void* context = nullptr) {
            return _owner->setSecureClient(tlsClient) && _owner->networkSetConnector(c, d, context);
        }
        bool enableSIM(Client& tlsClient, NetworkConnect c, NetworkDisconnect d = nullptr, void* context = nullptr) {
            return enableCellular(tlsClient, c, d, context);
        }
    private: SSLCLIENT_ALL_NETWORK* _owner;
    };
    class SecurityAPI {
    public:
        explicit SecurityAPI(SSLCLIENT_ALL_NETWORK* owner) : _owner(owner) {}
        bool setRootCA(const char* pem) { return _owner->setRootCA(pem); }
        bool setCertificate(const char* pem) { return _owner->setCertificate(pem); }
        bool setPrivateKey(const char* pem) { return _owner->setPrivateKey(pem); }
    private: SSLCLIENT_ALL_NETWORK* _owner;
    };

    NetworkAPI network;
    SecurityAPI security;

    SSLCLIENT_ALL_NETWORK();
    ~SSLCLIENT_ALL_NETWORK();
    SSLCLIENT_ALL_NETWORK(const SSLCLIENT_ALL_NETWORK&) = delete;
    SSLCLIENT_ALL_NETWORK& operator=(const SSLCLIENT_ALL_NETWORK&) = delete;

    bool begin();
    void end();
    bool connect(uint32_t timeoutMs = 15000);
    bool disconnect();
    bool connected() const;

    bool setServer(const char* host, uint16_t port = 8883);
    bool setClientId(const char* clientId);
    bool setCredentials(const char* username, const char* password = nullptr);
    bool setKeepAlive(uint16_t seconds);
    bool setCleanSession(bool clean);
    bool setQoS(QoS qos);
    bool setRootCA(const char* pem);
    bool setCertificate(const char* pem);
    bool setPrivateKey(const char* pem);
    bool setInsecure(bool enabled); // For development only; false is the production default.

    bool networkSetConnector(NetworkConnect connectFn, NetworkDisconnect disconnectFn = nullptr, void* context = nullptr);
    bool enableWiFi();
    bool enableWiFi(const char* ssid, const char* password, uint32_t timeoutMs = 20000);
    bool setSecureClient(Client& tlsClient);

    bool publish(const char* topic, const uint8_t* payload, size_t length,
                 QoS qos = QoS::UseDefault, bool retained = false, uint32_t timeoutMs = 0);
    bool publish(const char* topic, const char* payload, QoS qos = QoS::UseDefault, bool retained = false);
    bool subscribe(const char* filter, QoS qos = QoS::UseDefault);
    bool unsubscribe(const char* filter);

    void onMessage(MessageCallback cb, void* context = nullptr);
    bool onTopic(const char* filter, MessageCallback cb, void* context = nullptr);
    bool receive(Message* out, uint32_t timeoutMs = portMAX_DELAY);
    void onConnect(EventCallback cb, void* context = nullptr);
    void onDisconnect(EventCallback cb, void* context = nullptr);
    void onError(ErrorCallback cb, void* context = nullptr);

private:
    struct TxItem { uint16_t length = 0; uint16_t packetId = 0; uint8_t qos = 0; uint8_t bytes[1200]{}; };
    struct QoS2Item { bool used = false; uint16_t id = 0; Message message{}; };
    struct TopicSubscriber { bool used = false; char filter[128]{}; MessageCallback callback = nullptr; void* context = nullptr; };
    enum class PendingStage : uint8_t { Free, PubAck, PubRec, PubComp };
    struct PendingPublish { PendingStage stage = PendingStage::Free; uint16_t id = 0; uint8_t qos = 0; uint8_t retries = 0; uint32_t sentAt = 0; TxItem packet{}; };
    static void taskEntry(void* self);
    void taskLoop();
    bool enqueuePacket(const uint8_t* packet, size_t length, uint32_t timeoutMs, uint16_t packetId = 0, uint8_t qos = 0);
    uint16_t allocatePacketId();
    bool serviceRetries();
    void markPacketSent(uint16_t packetId);
    bool sendConnectPacket();
    bool sendSubscribePacket(const char* filter, QoS qos, bool unsubscribe);
    bool processIncoming();
    void dispatchMessage(const Message& message);
    bool readPacket(uint8_t* packet, size_t capacity, size_t& length, uint8_t& header);
    void fail(Error error, int detail = 0);
    bool enqueuePublish(const char* topic, const uint8_t* payload, size_t length, QoS qos, bool retained, uint32_t timeoutMs);

    WiFiClientSecure _tls;
    Client* _activeTls = &_tls;
    char _host[128]{};
    char _clientId[64]{};
    char _username[64]{};
    char _password[96]{};
    uint16_t _port = 8883;
    uint16_t _keepAlive = 60;
    QoS _defaultQoS = QoS::AtMostOnce;
    bool _cleanSession = true;
    bool _insecure = false;
    std::atomic<bool> _running{false};
    std::atomic<bool> _mqttConnected{false};
    std::atomic<bool> _desiredConnected{true};
    TaskHandle_t _task = nullptr;
    QueueHandle_t _txQueue = nullptr;
    QueueHandle_t _rxQueue = nullptr;
    SemaphoreHandle_t _stoppedSem = nullptr;
    SemaphoreHandle_t _stateMutex = nullptr;
    SemaphoreHandle_t _lifecycleMutex = nullptr;
    NetworkConnect _networkConnect = nullptr;
    NetworkDisconnect _networkDisconnect = nullptr;
    void* _networkContext = nullptr;
    char _ssid[64]{};
    char _wifiPassword[64]{};
    uint32_t _wifiTimeoutMs = 20000;
    MessageCallback _messageCallback = nullptr;
    void* _messageContext = nullptr;
    TopicSubscriber _topicSubscribers[6]{};
    EventCallback _connectCallback = nullptr;
    void* _connectContext = nullptr;
    EventCallback _disconnectCallback = nullptr;
    void* _disconnectContext = nullptr;
    ErrorCallback _errorCallback = nullptr;
    void* _errorContext = nullptr;
    uint16_t _nextPacketId = 1;
    QoS2Item _incomingQoS2[4]{};
    PendingPublish _outgoing[4]{};
    uint32_t _lastIoMs = 0;
    uint32_t _lastPingMs = 0;
    uint32_t _retryAtMs = 0;
    uint32_t _retryDelayMs = 1000;
};

} // namespace sslclient

using SSLCLIENT_ALL_NETWORK = sslclient::SSLCLIENT_ALL_NETWORK;
using QoS = sslclient::QoS;
