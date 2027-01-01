#include "fitness_tracker.h"
#include <Arduino.h>
#include <esp_system.h>

namespace Honeypot {
namespace {
constexpr char STEPS_SERVICE_UUID[] = "47485354-0300-4000-8000-000000000001";
constexpr char STEPS_UUID[]         = "47485354-0301-4000-8000-000000000001";
}

NimBLEService* FitnessTrackerProfile::build(
    NimBLEServer* server,
    NimBLECharacteristicCallbacks* callbacks
) {
    if (!server) return nullptr;

    // Standard Heart Rate Service (0x180D).
    service_ = server->createService("180D");
    heartRate_ = service_->createCharacteristic(
        "2A37", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    const uint8_t hr[] = {0x00, bpm_}; // UINT8 heart-rate format
    heartRate_->setValue(hr, sizeof(hr));
    heartRate_->setCallbacks(callbacks);

    bodyLocation_ = service_->createCharacteristic(
        "2A38", NIMBLE_PROPERTY::READ);
    const uint8_t wrist = 2;
    bodyLocation_->setValue(&wrist, 1);
    bodyLocation_->setCallbacks(callbacks);

    // Step count is a clearly vendor-specific characteristic in the same
    // profile service, so the manager only has to replace one service.
    steps_ = service_->createCharacteristic(
        STEPS_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    uint8_t value[4] = {
        static_cast<uint8_t>(stepCount_),
        static_cast<uint8_t>(stepCount_ >> 8),
        static_cast<uint8_t>(stepCount_ >> 16),
        static_cast<uint8_t>(stepCount_ >> 24)
    };
    steps_->setValue(value, sizeof(value));
    steps_->setCallbacks(callbacks);

    return service_;
}

void FitnessTrackerProfile::update(uint32_t nowMs) {
    if (!heartRate_ || nowMs - lastUpdateMs_ < 1000) return;
    lastUpdateMs_ = nowMs;

    const int delta = static_cast<int>(esp_random() % 5) - 2;
    bpm_ = static_cast<uint8_t>(constrain(static_cast<int>(bpm_) + delta, 62, 96));
    const uint8_t hr[] = {0x00, bpm_};
    heartRate_->setValue(hr, sizeof(hr));
    heartRate_->notify();

    stepCount_ += static_cast<uint32_t>(esp_random() % 4);
    if (steps_) {
        uint8_t value[4] = {
            static_cast<uint8_t>(stepCount_),
            static_cast<uint8_t>(stepCount_ >> 8),
            static_cast<uint8_t>(stepCount_ >> 16),
            static_cast<uint8_t>(stepCount_ >> 24)
        };
        steps_->setValue(value, sizeof(value));
        steps_->notify();
    }
}

void FitnessTrackerProfile::reset() {
    lastUpdateMs_ = 0;
    stepCount_ = 4832;
    bpm_ = 72;
}

const char* FitnessTrackerProfile::characteristicName(
    const NimBLECharacteristic* c
) const {
    if (c == heartRate_) return "heart rate";
    if (c == bodyLocation_) return "sensor location";
    if (c == steps_) return "step count";
    return nullptr;
}

bool FitnessTrackerProfile::redactWrite(
    const NimBLECharacteristic*
) const {
    return false;
}

} // namespace Honeypot
