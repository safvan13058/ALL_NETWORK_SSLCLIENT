# AWS IoT Core setup

Create an AWS IoT Thing, attach an active X.509 device certificate, and attach a policy that permits the required `iot:Connect`, `iot:Publish`, `iot:Subscribe`, and `iot:Receive` resources. Use the account's ATS endpoint with port 8883. Install the Amazon Root CA and the device certificate and private key using `security.setRootCA()`, `security.setCertificate()`, and `security.setPrivateKey()`.

Keep private keys out of source control. Do not enable `setInsecure(true)` for AWS or production brokers. AWS IoT supports MQTT QoS 0 and 1; do not publish QoS 2 to AWS IoT.

This guide describes configuration only. An AWS account connection test has not been performed.
