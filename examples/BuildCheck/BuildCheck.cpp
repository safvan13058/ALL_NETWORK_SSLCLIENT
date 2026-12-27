#include <SSLCLIENT_ALL_NETWORK.h>

void setup() {
    sslclient::SSLCLIENT_ALL_NETWORK client;
    client.setQoS(sslclient::QoS::AT_LEAST_ONCE);
}

void loop() {}
