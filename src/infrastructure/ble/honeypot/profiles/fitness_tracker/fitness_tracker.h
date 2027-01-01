#pragma once
#include "../../honeypot_profile.h"

namespace Honeypot {

class FitnessTrackerProfile final : public HoneypotProfile {
public:
    ProfileType type() const override { return ProfileType::FitnessTracker; }
    const char* name() const override { return "Fitness Tracker"; }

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
    NimBLECharacteristic* heartRate_ = nullptr;
    NimBLECharacteristic* bodyLocation_ = nullptr;
    NimBLECharacteristic* steps_ = nullptr;
    uint32_t stepCount_ = 4832;
    uint8_t bpm_ = 72;
    uint32_t lastUpdateMs_ = 0;
};

} // namespace Honeypot
