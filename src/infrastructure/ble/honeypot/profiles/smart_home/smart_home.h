#pragma once
#include "../../honeypot_profile.h"

namespace Honeypot {

class SmartHomeProfile final : public HoneypotProfile {
public:
    ProfileType type() const override { return ProfileType::SmartHome; }
    const char* name() const override { return "Smart Home"; }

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
    NimBLECharacteristic* temperature_ = nullptr;
    NimBLECharacteristic* light_ = nullptr;
    NimBLECharacteristic* sensorStatus_ = nullptr;
    int16_t temperatureCenti_ = 2150;
    uint8_t lightLevel_ = 35;
    uint8_t sensorStatusValue_ = 1;
    uint32_t lastUpdateMs_ = 0;
};

} // namespace Honeypot
