#pragma once
#include "../../honeypot_profile.h"

namespace Honeypot {

class SmartLockProfile final : public HoneypotProfile {
public:
    ProfileType type() const override { return ProfileType::SmartLock; }
    const char* name() const override { return "Smart Lock"; }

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
    NimBLECharacteristic* lockState_ = nullptr;
    NimBLECharacteristic* battery_ = nullptr;
    NimBLECharacteristic* pin_ = nullptr;
    NimBLECharacteristic* command_ = nullptr;
    uint32_t lastUpdateMs_ = 0;
    uint8_t batteryValue_ = 81;
};

} // namespace Honeypot
