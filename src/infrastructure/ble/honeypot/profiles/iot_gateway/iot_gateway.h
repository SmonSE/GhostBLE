#pragma once
#include "../../honeypot_profile.h"

namespace Honeypot {

class IotGatewayProfile final : public HoneypotProfile {
public:
    ProfileType type() const override { return ProfileType::IotGateway; }
    const char* name() const override { return "IoT Gateway"; }

    NimBLEService* build(
        NimBLEServer* server,
        NimBLECharacteristicCallbacks* callbacks
    ) override;

    void update(uint32_t nowMs) override;
    void reset() override;

    const char* characteristicName(
        const NimBLECharacteristic* characteristic
    ) const override;
    bool redactWrite(
        const NimBLECharacteristic* characteristic
    ) const override;

private:
    NimBLECharacteristic* networkStatus_ = nullptr;
    NimBLECharacteristic* config_ = nullptr;
    NimBLECharacteristic* uptime_ = nullptr;
    uint32_t startedAtMs_ = 0;
};

} // namespace Honeypot
