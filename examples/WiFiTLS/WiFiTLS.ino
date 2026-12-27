#include <SSLCLIENT_ALL_NETWORK.h>

// Supply credentials through a local, untracked header or your build system.
#include "secrets.h"

sslclient::SSLCLIENT_ALL_NETWORK client;

static void onMessage(const sslclient::Message& message, void*) {
    Serial.printf("%.*s (%u bytes)\n", message.topicLength, message.topic, message.payloadLength);
}
static void onConnect(void*) { Serial.println("MQTT connected"); }
static void onError(sslclient::Error error, int detail, void*) {
    Serial.printf("SSLCLIENT_ALL_NETWORK error=%u detail=%d\n", unsigned(error), detail);
}

void setup() {
    Serial.begin(115200);
    client.enableWiFi(WIFI_SSID, WIFI_PASSWORD);
    client.setRootCA(AWS_ROOT_CA_PEM);
    client.setCertificate(DEVICE_CERTIFICATE_PEM);
    client.setPrivateKey(DEVICE_PRIVATE_KEY_PEM);
    client.setClientId(THING_NAME);
    client.setServer(AWS_ENDPOINT, 8883);
    client.setKeepAlive(60);
    client.onMessage(onMessage);
    client.onConnect(onConnect);
    client.onError(onError);
    if (!client.begin()) Serial.println("Could not start SSLCLIENT_ALL_NETWORK");
}

void loop() {
    static uint32_t last = 0;
    if (client.connected() && millis() - last > 10000) {
        last = millis();
        const char payload[] = "{\"online\":true}";
        client.publish("aizo/device/status", payload, sslclient::QoS::AtLeastOnce);
    }
    delay(100);
}
