#include "SSLCLIENT_ALL_NETWORK.h"
#include <WiFi.h>
#include <string.h>

namespace sslclient {
namespace {
class SemaphoreGuard {
public:
    explicit SemaphoreGuard(SemaphoreHandle_t handle) : _handle(handle) { if (_handle) xSemaphoreTake(_handle, portMAX_DELAY); }
    ~SemaphoreGuard() { if (_handle) xSemaphoreGive(_handle); }
    SemaphoreGuard(const SemaphoreGuard&) = delete;
    SemaphoreGuard& operator=(const SemaphoreGuard&) = delete;
private: SemaphoreHandle_t _handle;
};
static size_t putString(uint8_t* out, const char* value) {
    const size_t n = strlen(value);
    out[0] = uint8_t(n >> 8); out[1] = uint8_t(n);
    memcpy(out + 2, value, n);
    return n + 2;
}
static size_t putRemaining(uint8_t* out, size_t value) {
    size_t n = 0;
    do {
        uint8_t digit = uint8_t(value % 128); value /= 128;
        if (value) digit |= 0x80;
        out[n++] = digit;
    } while (value && n < 4);
    return n;
}
static bool topicMatches(const char* filter, const char* topic) {
    const char* f = filter; const char* t = topic;
    while (*f) {
        if (*f == '#') return f[1] == '\0';
        if (*f == '+') {
            if (*t == '\0') return false;
            while (*t && *t != '/') ++t;
            ++f;
        } else {
            if (*f != *t) return false;
            ++f; if (*t) ++t;
        }
        if (*f == '\0' || *t == '\0') break;
        if (*f == '/' && *t == '/') { ++f; ++t; }
        else if (*f == '/' || *t == '/') return false;
    }
    return *f == '\0' && *t == '\0';
}
}

SSLCLIENT_ALL_NETWORK::SSLCLIENT_ALL_NETWORK() : network(this), security(this) {
    _stateMutex = xSemaphoreCreateMutex();
    _lifecycleMutex = xSemaphoreCreateMutex();
    strncpy(_clientId, "SSLCLIENT_ALL_NETWORK", sizeof(_clientId) - 1);
}

SSLCLIENT_ALL_NETWORK::~SSLCLIENT_ALL_NETWORK() { end(); if (_lifecycleMutex) vSemaphoreDelete(_lifecycleMutex); if (_stateMutex) vSemaphoreDelete(_stateMutex); }

bool SSLCLIENT_ALL_NETWORK::setServer(const char* host, uint16_t port) {
    SemaphoreGuard lock(_stateMutex);
    if (!host || !*host || strlen(host) >= sizeof(_host) || _running) return false;
    strlcpy(_host, host, sizeof(_host)); _port = port; return true;
}
bool SSLCLIENT_ALL_NETWORK::setClientId(const char* id) {
    SemaphoreGuard lock(_stateMutex);
    if (!id || !*id || strlen(id) >= sizeof(_clientId) || _running) return false;
    strlcpy(_clientId, id, sizeof(_clientId)); return true;
}
bool SSLCLIENT_ALL_NETWORK::setCredentials(const char* user, const char* pass) {
    SemaphoreGuard lock(_stateMutex);
    if (_running || (user && strlen(user) >= sizeof(_username)) || (pass && strlen(pass) >= sizeof(_password))) return false;
    strlcpy(_username, user ? user : "", sizeof(_username)); strlcpy(_password, pass ? pass : "", sizeof(_password)); return true;
}
bool SSLCLIENT_ALL_NETWORK::setKeepAlive(uint16_t seconds) { SemaphoreGuard lock(_stateMutex); if (_running || seconds == 0) return false; _keepAlive = seconds; return true; }
bool SSLCLIENT_ALL_NETWORK::setCleanSession(bool clean) { SemaphoreGuard lock(_stateMutex); if (_running) return false; _cleanSession = clean; return true; }
bool SSLCLIENT_ALL_NETWORK::setQoS(QoS qos) { SemaphoreGuard lock(_stateMutex); if (_running || uint8_t(qos) > 2) return false; _defaultQoS = qos; return true; }
bool SSLCLIENT_ALL_NETWORK::setRootCA(const char* pem) { SemaphoreGuard lock(_stateMutex); if (_running || !pem || _activeTls != &_tls) return false; _tls.setCACert(pem); _insecure = false; return true; }
bool SSLCLIENT_ALL_NETWORK::setCertificate(const char* pem) { SemaphoreGuard lock(_stateMutex); if (_running || !pem || _activeTls != &_tls) return false; _tls.setCertificate(pem); return true; }
bool SSLCLIENT_ALL_NETWORK::setPrivateKey(const char* pem) { SemaphoreGuard lock(_stateMutex); if (_running || !pem || _activeTls != &_tls) return false; _tls.setPrivateKey(pem); return true; }
bool SSLCLIENT_ALL_NETWORK::setInsecure(bool enabled) { SemaphoreGuard lock(_stateMutex); if (_running || _activeTls != &_tls) return false; _insecure = enabled; if (enabled) _tls.setInsecure(); return true; }

bool SSLCLIENT_ALL_NETWORK::networkSetConnector(NetworkConnect c, NetworkDisconnect d, void* ctx) {
    SemaphoreGuard lock(_stateMutex);
    if (_running) return false;
    _networkConnect = c; _networkDisconnect = d; _networkContext = ctx;
    return c != nullptr;
}
bool SSLCLIENT_ALL_NETWORK::setSecureClient(Client& tlsClient) {
    SemaphoreGuard lock(_stateMutex);
    if (_running || &tlsClient == &_tls) return false;
    _activeTls = &tlsClient;
    return true;
}
bool SSLCLIENT_ALL_NETWORK::enableWiFi() {
    SemaphoreGuard lock(_stateMutex);
    if (_running) return false;
    _activeTls = &_tls;
    _networkConnect = [](void*) { return WiFi.status() == WL_CONNECTED; };
    _networkDisconnect = nullptr;
    _networkContext = nullptr;
    return true;
}
bool SSLCLIENT_ALL_NETWORK::enableWiFi(const char* ssid, const char* pass, uint32_t timeout) {
    SemaphoreGuard lock(_stateMutex);
    if (_running || !ssid || strlen(ssid) >= sizeof(_ssid) || (pass && strlen(pass) >= sizeof(_wifiPassword))) return false;
    _activeTls = &_tls;
    strlcpy(_ssid, ssid, sizeof(_ssid)); strlcpy(_wifiPassword, pass ? pass : "", sizeof(_wifiPassword)); _wifiTimeoutMs = timeout;
    _networkConnect = [](void* p) {
        auto* self = static_cast<SSLCLIENT_ALL_NETWORK*>(p);
        WiFi.mode(WIFI_STA); WiFi.begin(self->_ssid, self->_wifiPassword);
        const uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && uint32_t(millis() - start) < self->_wifiTimeoutMs) vTaskDelay(pdMS_TO_TICKS(100));
        return WiFi.status() == WL_CONNECTED;
    };
    _networkDisconnect = [](void*) { WiFi.disconnect(false, false); };
    _networkContext = this; return true;
}

bool SSLCLIENT_ALL_NETWORK::begin() {
    if (!_stateMutex || !_lifecycleMutex) return false;
    xSemaphoreTake(_lifecycleMutex, portMAX_DELAY);
    xSemaphoreTake(_stateMutex, portMAX_DELAY);
    if (_running || !_host[0] || !_networkConnect) { xSemaphoreGive(_stateMutex); xSemaphoreGive(_lifecycleMutex); return false; }
    _txQueue = xQueueCreate(8, sizeof(TxItem)); _rxQueue = xQueueCreate(6, sizeof(Message));
    _stoppedSem = xSemaphoreCreateBinary();
    if (!_txQueue || !_rxQueue || !_stoppedSem) {
        if (_txQueue) vQueueDelete(_txQueue); if (_rxQueue) vQueueDelete(_rxQueue); if (_stoppedSem) vSemaphoreDelete(_stoppedSem);
        _txQueue = _rxQueue = nullptr; _stoppedSem = nullptr; xSemaphoreGive(_stateMutex); xSemaphoreGive(_lifecycleMutex); return false;
    }
    _running = true;
    _desiredConnected = true;
    if (xTaskCreate(taskEntry, "sslclient", 6144, this, 2, &_task) != pdPASS) {
        _running = false; vQueueDelete(_txQueue); vQueueDelete(_rxQueue); vSemaphoreDelete(_stoppedSem);
        _txQueue = _rxQueue = nullptr; _stoppedSem = nullptr; _task = nullptr; xSemaphoreGive(_stateMutex); xSemaphoreGive(_lifecycleMutex); return false;
    }
    xSemaphoreGive(_stateMutex); xSemaphoreGive(_lifecycleMutex); return true;
}
void SSLCLIENT_ALL_NETWORK::end() {
    if (!_stateMutex || !_lifecycleMutex) return;
    xSemaphoreTake(_lifecycleMutex, portMAX_DELAY);
    xSemaphoreTake(_stateMutex, portMAX_DELAY);
    const bool wasRunning = _running.exchange(false);
    TaskHandle_t task = _task;
    SemaphoreHandle_t stopped = _stoppedSem;
    xSemaphoreGive(_stateMutex);
    if (wasRunning && task && task != xTaskGetCurrentTaskHandle() && stopped) xSemaphoreTake(stopped, portMAX_DELAY);
    if (task == xTaskGetCurrentTaskHandle()) { xSemaphoreGive(_lifecycleMutex); return; }
    _activeTls->stop(); _mqttConnected = false;
    xSemaphoreTake(_stateMutex, portMAX_DELAY);
    if (_txQueue) vQueueDelete(_txQueue); if (_rxQueue) vQueueDelete(_rxQueue);
    if (_stoppedSem) vSemaphoreDelete(_stoppedSem);
    _txQueue = _rxQueue = nullptr; _stoppedSem = nullptr; _task = nullptr;
    xSemaphoreGive(_stateMutex);
    xSemaphoreGive(_lifecycleMutex);
}
bool SSLCLIENT_ALL_NETWORK::connect(uint32_t) { if (!_running) return false; _desiredConnected = true; return true; }
bool SSLCLIENT_ALL_NETWORK::disconnect() { if (!_running) return false; _desiredConnected = false; return true; }
bool SSLCLIENT_ALL_NETWORK::connected() const { return _mqttConnected; }

void SSLCLIENT_ALL_NETWORK::taskEntry(void* p) { static_cast<SSLCLIENT_ALL_NETWORK*>(p)->taskLoop(); }
void SSLCLIENT_ALL_NETWORK::taskLoop() {
    bool wasConnected = false;
    while (_running) {
        if (!_desiredConnected) {
            if (_mqttConnected || _activeTls->connected()) {
                if (_mqttConnected) { const uint8_t packet[] = {0xE0, 0}; _activeTls->write(packet, sizeof(packet)); }
                _mqttConnected = false; _activeTls->stop(); if (_networkDisconnect) _networkDisconnect(_networkContext);
                if (wasConnected) { EventCallback callback; void* context; { SemaphoreGuard lock(_stateMutex); callback = _disconnectCallback; context = _disconnectContext; } if (callback) callback(context); }
                wasConnected = false;
            }
            vTaskDelay(pdMS_TO_TICKS(10)); continue;
        }
        if (!_mqttConnected) {
            if (int32_t(millis() - _retryAtMs) < 0) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
            if (!_networkConnect(_networkContext)) { fail(Error::Network); goto retry; }
            
            if (!_activeTls->connect(_host, _port)) { fail(Error::TLS); if (_networkDisconnect) _networkDisconnect(_networkContext); goto retry; }
            if (!sendConnectPacket()) { _activeTls->stop(); fail(Error::MQTT); goto retry; }
            {
                const uint32_t started = millis();
                while (_running && _activeTls->connected() && uint32_t(millis() - started) < 10000) {
                    if (processIncoming()) break;
                    vTaskDelay(pdMS_TO_TICKS(10));
                }
            }
            if (!_mqttConnected) { _activeTls->stop(); fail(Error::Timeout); goto retry; }
            _retryDelayMs = 1000; wasConnected = true; _lastIoMs = millis();
            EventCallback callback; void* context;
            { SemaphoreGuard lock(_stateMutex); callback = _connectCallback; context = _connectContext; }
            if (callback) callback(context);
        }
        if (!_activeTls->connected()) {
            _mqttConnected = false;
            if (wasConnected) { EventCallback callback; void* context; { SemaphoreGuard lock(_stateMutex); callback = _disconnectCallback; context = _disconnectContext; } if (callback) callback(context); }
            wasConnected = false; goto retry;
        }
        TxItem item;
        if (xQueueReceive(_txQueue, &item, pdMS_TO_TICKS(10)) == pdTRUE) {
            size_t off = 0;
            while (off < item.length && _activeTls->connected()) { int n = _activeTls->write(item.bytes + off, item.length - off); if (n <= 0) { vTaskDelay(pdMS_TO_TICKS(2)); continue; } off += size_t(n); }
            if (off != item.length) { _mqttConnected = false; goto retry; }
            if (item.packetId) markPacketSent(item.packetId);
            _lastIoMs = millis();
        }
        if (_activeTls->available() > 0) { processIncoming(); _lastIoMs = millis(); }
        if (uint32_t(millis() - _lastPingMs) >= uint32_t(_keepAlive) * 500) {
            if (uint32_t(millis() - _lastIoMs) >= uint32_t(_keepAlive) * 500) { const uint8_t ping[] = {0xC0, 0}; _activeTls->write(ping, sizeof(ping)); _lastPingMs = millis(); }
            if (uint32_t(millis() - _lastIoMs) > uint32_t(_keepAlive) * 1500) { _mqttConnected = false; goto retry; }
        }
        if (!serviceRetries()) { fail(Error::Timeout); _mqttConnected = false; goto retry; }
        continue;
retry:
        _mqttConnected = false; _activeTls->stop(); if (_networkDisconnect) _networkDisconnect(_networkContext);
        _retryAtMs = millis() + _retryDelayMs; _retryDelayMs = min<uint32_t>(_retryDelayMs * 2, 60000);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    _activeTls->stop(); if (_networkDisconnect) _networkDisconnect(_networkContext);
    if (wasConnected) { EventCallback callback; void* context; { SemaphoreGuard lock(_stateMutex); callback = _disconnectCallback; context = _disconnectContext; } if (callback) callback(context); }
    if (_stoppedSem) xSemaphoreGive(_stoppedSem);
    vTaskDelete(nullptr);
}

bool SSLCLIENT_ALL_NETWORK::sendConnectPacket() {
    uint8_t p[256]{}; size_t n = 0; n += putString(p + n, "MQTT"); p[n++] = 4;
    uint8_t flags = _cleanSession ? 0x02 : 0;
    if (_username[0]) flags |= 0x80;
    if (_password[0]) flags |= 0x40;
    p[n++] = flags; p[n++] = uint8_t(_keepAlive >> 8); p[n++] = uint8_t(_keepAlive);
    n += putString(p + n, _clientId); if (_username[0]) n += putString(p + n, _username); if (_password[0]) n += putString(p + n, _password);
    uint8_t packet[264]; packet[0] = 0x10; size_t rn = putRemaining(packet + 1, n); memcpy(packet + 1 + rn, p, n);
    return _activeTls->write(packet, n + rn + 1) == n + rn + 1;
}
bool SSLCLIENT_ALL_NETWORK::enqueuePacket(const uint8_t* p, size_t n, uint32_t timeout, uint16_t packetId, uint8_t qos) {
    if (!p || n > sizeof(TxItem{}.bytes)) return false;
    SemaphoreGuard lock(_stateMutex);
    if (!_running || !_txQueue) return false;
    TxItem item{}; item.length = uint16_t(n); item.packetId = packetId; item.qos = qos; memcpy(item.bytes, p, n);
    return xQueueSend(_txQueue, &item, pdMS_TO_TICKS(timeout)) == pdTRUE;
}
uint16_t SSLCLIENT_ALL_NETWORK::allocatePacketId() {
    if (_stateMutex) xSemaphoreTake(_stateMutex, portMAX_DELAY);
    uint16_t id = _nextPacketId++;
    if (_nextPacketId == 0) _nextPacketId = 1;
    if (id == 0) id = _nextPacketId++;
    if (_stateMutex) xSemaphoreGive(_stateMutex);
    return id;
}

bool SSLCLIENT_ALL_NETWORK::enqueuePublish(const char* topic, const uint8_t* data, size_t len, QoS qos, bool retained, uint32_t timeout) {
    if (!topic || !*topic || strlen(topic) > 120 || (!data && len) || len > 1024 || uint8_t(qos) > 2) return false;
    uint8_t p[1200]; size_t n = 0; n += putString(p + n, topic);
    const uint16_t id = qos == QoS::AtMostOnce ? 0 : allocatePacketId();
    if (id) { p[n++] = uint8_t(id >> 8); p[n++] = uint8_t(id); }
    if (len) memcpy(p + n, data, len);
    n += len;
    uint8_t packet[1200]; packet[0] = uint8_t(0x30 | (uint8_t(qos) << 1) | (retained ? 1 : 0));
    size_t rn = putRemaining(packet + 1, n); memcpy(packet + 1 + rn, p, n);
    const size_t total = 1 + rn + n;
    if (qos == QoS::AtMostOnce) return enqueuePacket(packet, total, timeout);
    xSemaphoreTake(_stateMutex, portMAX_DELAY);
    PendingPublish* slot = nullptr;
    for (auto& pending : _outgoing) if (pending.stage == PendingStage::Free) { slot = &pending; break; }
    if (!slot) { xSemaphoreGive(_stateMutex); return false; }
    *slot = PendingPublish{}; slot->id = id; slot->qos = uint8_t(qos);
    slot->stage = qos == QoS::AtLeastOnce ? PendingStage::PubAck : PendingStage::PubRec;
    slot->packet.length = uint16_t(total); slot->packet.packetId = id; slot->packet.qos = uint8_t(qos);
    memcpy(slot->packet.bytes, packet, total);
    const bool queued = xQueueSend(_txQueue, &slot->packet, pdMS_TO_TICKS(timeout)) == pdTRUE;
    if (!queued) *slot = PendingPublish{};
    xSemaphoreGive(_stateMutex);
    return queued;
}
void SSLCLIENT_ALL_NETWORK::markPacketSent(uint16_t id) {
    xSemaphoreTake(_stateMutex, portMAX_DELAY);
    for (auto& pending : _outgoing) if (pending.stage != PendingStage::Free && pending.id == id) { pending.sentAt = millis(); break; }
    xSemaphoreGive(_stateMutex);
}
bool SSLCLIENT_ALL_NETWORK::serviceRetries() {
    const uint32_t now = millis();
    for (uint8_t i = 0; i < 4; ++i) {
        TxItem retry{}; bool due = false;
        xSemaphoreTake(_stateMutex, portMAX_DELAY);
        PendingPublish& pending = _outgoing[i];
        if (pending.stage != PendingStage::Free && pending.sentAt != 0 && uint32_t(now - pending.sentAt) >= 5000) {
            if (pending.retries >= 5) { xSemaphoreGive(_stateMutex); return false; }
            ++pending.retries; pending.sentAt = now; retry = pending.packet; retry.bytes[0] |= 0x08; due = true;
        }
        xSemaphoreGive(_stateMutex);
        if (due && !enqueuePacket(retry.bytes, retry.length, 0, retry.packetId, retry.qos)) {
            xSemaphoreTake(_stateMutex, portMAX_DELAY);
            if (_outgoing[i].stage != PendingStage::Free && _outgoing[i].id == retry.packetId) _outgoing[i].sentAt = now - 5000;
            xSemaphoreGive(_stateMutex);
        }
    }
    return true;
}
bool SSLCLIENT_ALL_NETWORK::publish(const char* t, const uint8_t* p, size_t n, QoS q, bool r, uint32_t timeout) {
    { SemaphoreGuard lock(_stateMutex); if (q == QoS::UseDefault) q = _defaultQoS; }
    return _mqttConnected && enqueuePublish(t, p, n, q, r, timeout);
}
bool SSLCLIENT_ALL_NETWORK::publish(const char* t, const char* p, QoS q, bool r) { return p && publish(t, reinterpret_cast<const uint8_t*>(p), strlen(p), q, r, 0); }

bool SSLCLIENT_ALL_NETWORK::sendSubscribePacket(const char* filter, QoS qos, bool unsub) {
    if (!filter || !*filter || strlen(filter) > 120 || uint8_t(qos) > 2) return false;
    uint8_t body[160]; size_t n = 0; const uint16_t id = allocatePacketId();
    body[n++] = uint8_t(id >> 8); body[n++] = uint8_t(id); n += putString(body + n, filter); if (!unsub) body[n++] = uint8_t(qos);
    uint8_t packet[180]; packet[0] = unsub ? 0xA2 : 0x82; size_t rn = putRemaining(packet + 1, n); memcpy(packet + 1 + rn, body, n);
    return enqueuePacket(packet, 1 + rn + n, 0);
}
bool SSLCLIENT_ALL_NETWORK::subscribe(const char* f, QoS q) { { SemaphoreGuard lock(_stateMutex); if (q == QoS::UseDefault) q = _defaultQoS; } return _mqttConnected && sendSubscribePacket(f, q, false); }
bool SSLCLIENT_ALL_NETWORK::unsubscribe(const char* f) { return _mqttConnected && sendSubscribePacket(f, QoS::AtMostOnce, true); }

bool SSLCLIENT_ALL_NETWORK::readPacket(uint8_t* p, size_t cap, size_t& len, uint8_t& header) {
    if (_activeTls->available() < 2) return false;
    int first = _activeTls->read(); if (first < 0) return false; header = uint8_t(first);
    size_t rem = 0, mult = 1; uint8_t digit = 0; uint8_t count = 0;
    do { const uint32_t start = millis(); while (!_activeTls->available()) { if (!_activeTls->connected() || millis() - start > 2000) return false; vTaskDelay(pdMS_TO_TICKS(1)); }
        digit = uint8_t(_activeTls->read()); rem += (digit & 127) * mult; mult *= 128; if (++count > 4) return false;
    } while (digit & 128);
    if (rem > cap || rem > 4096) return false;
    size_t got = 0; while (got < rem) { int n = _activeTls->read(p + got, rem - got); if (n > 0) got += size_t(n); else { if (!_activeTls->connected()) return false; vTaskDelay(pdMS_TO_TICKS(1)); } }
    len = rem; return true;
}
bool SSLCLIENT_ALL_NETWORK::processIncoming() {
    if (_activeTls->available() < 2) return false;
    uint8_t packet[1200]; size_t len = 0; uint8_t header = 0; if (!readPacket(packet, sizeof(packet), len, header)) return false;
    const uint8_t type = header >> 4;
    if (type == 2 && len >= 2) {
        if (packet[1] != 0) { fail(Error::MQTT, packet[1]); return false; }
        _mqttConnected = true; _lastIoMs = millis();
        xSemaphoreTake(_stateMutex, portMAX_DELAY);
        for (auto& pending : _outgoing) if (pending.stage != PendingStage::Free) { pending.retries = 0; pending.sentAt = millis() - 5000; }
        xSemaphoreGive(_stateMutex);
        return true;
    }
    if (type == 13) return true;
    if ((type == 4 || type == 5 || type == 7) && len == 2) {
        const uint16_t id = uint16_t(packet[0] << 8 | packet[1]);
        if (type == 4 || type == 7) {
            xSemaphoreTake(_stateMutex, portMAX_DELAY);
            for (auto& pending : _outgoing) {
                if (pending.stage == PendingStage::Free || pending.id != id) continue;
                if ((type == 4 && pending.stage == PendingStage::PubAck) || (type == 7 && pending.stage == PendingStage::PubComp)) pending = PendingPublish{};
                break;
            }
            xSemaphoreGive(_stateMutex);
            return true;
        }
        TxItem pubrel{}; bool shouldSend = false;
        xSemaphoreTake(_stateMutex, portMAX_DELAY);
        for (auto& pending : _outgoing) {
            if (pending.stage == PendingStage::Free || pending.id != id || pending.qos != 2) continue;
            const bool duplicatePubRec = pending.stage == PendingStage::PubComp;
            pending.stage = PendingStage::PubComp; pending.retries = 0; pending.sentAt = 0;
            pending.packet.length = 4; pending.packet.packetId = id; pending.packet.qos = 2;
            pending.packet.bytes[0] = duplicatePubRec ? 0x6A : 0x62; pending.packet.bytes[1] = 2; pending.packet.bytes[2] = uint8_t(id >> 8); pending.packet.bytes[3] = uint8_t(id);
            pubrel = pending.packet; shouldSend = true; break;
        }
        xSemaphoreGive(_stateMutex);
        if (shouldSend && !enqueuePacket(pubrel.bytes, pubrel.length, 0, pubrel.packetId, pubrel.qos)) {
            xSemaphoreTake(_stateMutex, portMAX_DELAY);
            for (auto& pending : _outgoing) if (pending.stage == PendingStage::PubComp && pending.id == id) pending.sentAt = millis() - 5000;
            xSemaphoreGive(_stateMutex);
        }
        return true;
    }
    if (type == 3 && len >= 2) {
        const size_t topicLen = (size_t(packet[0]) << 8) | packet[1]; if (topicLen + 2 > len || topicLen >= sizeof(Message{}.topic)) return false;
        const uint8_t q = (header >> 1) & 3; if (q == 3) return false; size_t off = 2 + topicLen; uint16_t id = 0;
        if (q) { if (off + 2 > len) return false; id = uint16_t(packet[off] << 8 | packet[off + 1]); off += 2; }
        Message msg{}; memcpy(msg.topic, packet + 2, topicLen); msg.topicLength = uint16_t(topicLen); msg.payloadLength = uint16_t(min(len - off, sizeof(msg.payload)));
        memcpy(msg.payload, packet + off, msg.payloadLength); msg.qos = QoS(q); msg.retained = header & 1; msg.duplicate = header & 8; msg.receivedAt = millis();
        if (q == 2) {
            QoS2Item* slot = nullptr;
            for (auto& entry : _incomingQoS2) { if (entry.used && entry.id == id) { slot = &entry; break; } if (!entry.used && !slot) slot = &entry; }
            if (!slot) { fail(Error::QueueFull, id); return false; }
            if (!slot->used) { slot->used = true; slot->id = id; slot->message = msg; }
        } else dispatchMessage(msg);
        if (q == 1) { const uint8_t ack[] = {0x40, 2, uint8_t(id >> 8), uint8_t(id)}; enqueuePacket(ack, sizeof(ack), 0); }
        if (q == 2) { const uint8_t ack[] = {0x50, 2, uint8_t(id >> 8), uint8_t(id)}; enqueuePacket(ack, sizeof(ack), 0); }
        return true;
    }
    if (type == 6 && len == 2) {
        const uint16_t id = uint16_t(packet[0] << 8 | packet[1]);
        for (auto& entry : _incomingQoS2) if (entry.used && entry.id == id) { dispatchMessage(entry.message); entry.used = false; break; }
        const uint8_t ack[] = {0x70, 2, packet[0], packet[1]}; enqueuePacket(ack, sizeof(ack), 0); return true;
    }
    return true;
}

void SSLCLIENT_ALL_NETWORK::dispatchMessage(const Message& msg) {
    if (_rxQueue && xQueueSend(_rxQueue, &msg, 0) != pdTRUE) fail(Error::QueueFull);
    MessageCallback globalCallback; void* globalContext; TopicSubscriber subscribers[6]{};
    { SemaphoreGuard lock(_stateMutex); globalCallback = _messageCallback; globalContext = _messageContext; memcpy(subscribers, _topicSubscribers, sizeof(subscribers)); }
    if (globalCallback) globalCallback(msg, globalContext);
    for (auto& subscriber : subscribers)
        if (subscriber.used && subscriber.callback && topicMatches(subscriber.filter, msg.topic)) subscriber.callback(msg, subscriber.context);
}

void SSLCLIENT_ALL_NETWORK::fail(Error e, int d) {
    ErrorCallback callback; void* context;
    { SemaphoreGuard lock(_stateMutex); callback = _errorCallback; context = _errorContext; }
    if (callback) callback(e, d, context);
}
void SSLCLIENT_ALL_NETWORK::onMessage(MessageCallback cb, void* c) { SemaphoreGuard lock(_stateMutex); _messageCallback = cb; _messageContext = c; }
bool SSLCLIENT_ALL_NETWORK::onTopic(const char* filter, MessageCallback cb, void* context) {
    SemaphoreGuard lock(_stateMutex);
    if (!filter || !*filter || strlen(filter) >= sizeof(TopicSubscriber{}.filter) || !cb) return false;
    TopicSubscriber* slot = nullptr;
    for (auto& subscriber : _topicSubscribers) {
        if (subscriber.used && strcmp(subscriber.filter, filter) == 0) { slot = &subscriber; break; }
        if (!subscriber.used && !slot) slot = &subscriber;
    }
    if (!slot) return false;
    slot->used = true; strlcpy(slot->filter, filter, sizeof(slot->filter)); slot->callback = cb; slot->context = context;
    return true;
}
bool SSLCLIENT_ALL_NETWORK::receive(Message* out, uint32_t timeout) {
    if (!out) return false;
    const uint32_t started = millis();
    for (;;) {
        SemaphoreGuard lock(_stateMutex);
        if (!_rxQueue) return false;
        uint32_t waitMs = 0;
        if (timeout == portMAX_DELAY) waitMs = 20;
        else { const uint32_t elapsed = uint32_t(millis() - started); if (elapsed >= timeout) return false; waitMs = min<uint32_t>(20, timeout - elapsed); }
        QueueHandle_t queue = _rxQueue;
        const BaseType_t result = xQueueReceive(queue, out, pdMS_TO_TICKS(waitMs));
        if (result == pdTRUE) return true;
        if (timeout == 0 || !_running) return false;
    }
}
void SSLCLIENT_ALL_NETWORK::onConnect(EventCallback cb, void* c) { SemaphoreGuard lock(_stateMutex); _connectCallback = cb; _connectContext = c; }
void SSLCLIENT_ALL_NETWORK::onDisconnect(EventCallback cb, void* c) { SemaphoreGuard lock(_stateMutex); _disconnectCallback = cb; _disconnectContext = c; }
void SSLCLIENT_ALL_NETWORK::onError(ErrorCallback cb, void* c) { SemaphoreGuard lock(_stateMutex); _errorCallback = cb; _errorContext = c; }
} // namespace sslclient
