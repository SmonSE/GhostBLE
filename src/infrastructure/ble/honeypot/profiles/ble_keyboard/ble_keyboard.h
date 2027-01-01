#pragma once
#include "../../honeypot_profile.h"

namespace Honeypot {

class BleKeyboardProfile final : public HoneypotProfile {
public:
    ProfileType type() const override { return ProfileType::BleKeyboard; }
    const char* name() const override { return "BLE Keyboard"; }

    NimBLEService* build(
        NimBLEServer* server,
        NimBLECharacteristicCallbacks* callbacks
    ) override;

    void reset() override;

    const char* characteristicName(
        const NimBLECharacteristic* characteristic
    ) const override;
    bool redactWrite(
        const NimBLECharacteristic* characteristic
    ) const override;

private:
    NimBLECharacteristic* hidInfo_ = nullptr;
    NimBLECharacteristic* reportMap_ = nullptr;
    NimBLECharacteristic* controlPoint_ = nullptr;
    NimBLECharacteristic* inputReport_ = nullptr;
    NimBLECharacteristic* protocolMode_ = nullptr;
};

} // namespace Honeypot
