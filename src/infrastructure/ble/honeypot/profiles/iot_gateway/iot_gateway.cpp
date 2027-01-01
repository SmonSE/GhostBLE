#include "iot_gateway.h"
#include <Arduino.h>

namespace Honeypot {
namespace {
constexpr char SERVICE_UUID[] = "47485354-0500-4000-8000-000000000001";
constexpr char NETWORK_UUID[] = "47485354-0501-4000-8000-000000000001";
constexpr char CONFIG_UUID[]  = "47485354-0502-4000-8000-000000000001";
constexpr char UPTIME_UUID[]  = "47485354-0503-4000-8000-000000000001";
}

NimBLEService* IotGatewayProfile::build(
    NimBLEServer* server,
    NimBLECharacteristicCallbacks* callbacks
) {
    if (!server) return nullptr;

    service_ = server->createService(SERVICE_UUID);

    networkStatus_ = service_->createCharacteristic(
        NETWORK_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    const uint8_t online = 1; // simulated status only
    networkStatus_->setValue(&online, 1);
    networkStatus_->setCallbacks(callbacks);

    // Writable decoy configuration. Do not apply it to a real network.
    config_ = service_->createCharacteristic(
        CONFIG_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE |
                     NIMBLE_PROPERTY::WRITE_NR);
    config_->setValue("gateway=ghostble;mode=demo");
    config_->setCallbacks(callbacks);

    uptime_ = service_->createCharacteristic(
        UPTIME_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    const uint8_t zero[4] = {0, 0, 0, 0};
    uptime_->setValue(zero, sizeof(zero));
    uptime_->setCallbacks(callbacks);

    startedAtMs_ = millis();
    return service_;
}

void IotGatewayProfile::update(uint32_t nowMs) {
    if (!uptime_) return;
    const uint32_t seconds = (nowMs - startedAtMs_) / 1000;
    const uint8_t value[4] = {
        static_cast<uint8_t>(seconds),
        static_cast<uint8_t>(seconds >> 8),
        static_cast<uint8_t>(seconds >> 16),
        static_cast<uint8_t>(seconds >> 24)
    };
    uptime_->setValue(value, sizeof(value));
}

void IotGatewayProfile::reset() {
    startedAtMs_ = millis();
}

const char* IotGatewayProfile::characteristicName(
    const NimBLECharacteristic* c
) const {
    if (c == networkStatus_) return "network status";
    if (c == config_) return "gateway configuration";
    if (c == uptime_) return "gateway uptime";
    return nullptr;
}

bool IotGatewayProfile::redactWrite(
    const NimBLECharacteristic* c
) const {
    // Treat all gateway configuration writes as potentially credential-like.
    return c == config_;
}

} // namespace Honeypot
