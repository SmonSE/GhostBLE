#include "smart_home.h"
#include <Arduino.h>
#include <esp_system.h>

namespace Honeypot {
namespace {
constexpr char CONTROL_SERVICE_UUID[] = "47485354-0400-4000-8000-000000000001";
constexpr char LIGHT_UUID[]           = "47485354-0401-4000-8000-000000000001";
constexpr char SENSOR_UUID[]          = "47485354-0402-4000-8000-000000000001";
}

NimBLEService* SmartHomeProfile::build(
    NimBLEServer* server,
    NimBLECharacteristicCallbacks* callbacks
) {
    if (!server) return nullptr;

    // Environmental Sensing Service; temperature is signed 0.01 °C.
    service_ = server->createService("181A");
    temperature_ = service_->createCharacteristic(
        "2A6E", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    const uint8_t temp[2] = {
        static_cast<uint8_t>(temperatureCenti_),
        static_cast<uint8_t>(temperatureCenti_ >> 8)
    };
    temperature_->setValue(temp, sizeof(temp));
    temperature_->setCallbacks(callbacks);

    // Custom controls live in the same service so profile teardown remains
    // a single removeService() operation.
    light_ = service_->createCharacteristic(
        LIGHT_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE |
                    NIMBLE_PROPERTY::NOTIFY);
    light_->setValue(&lightLevel_, 1);
    light_->setCallbacks(callbacks);

    sensorStatus_ = service_->createCharacteristic(
        SENSOR_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    sensorStatus_->setValue(&sensorStatusValue_, 1);
    sensorStatus_->setCallbacks(callbacks);

    return service_;
}

void SmartHomeProfile::update(uint32_t nowMs) {
    if (!temperature_ || nowMs - lastUpdateMs_ < 2000) return;
    lastUpdateMs_ = nowMs;

    const int delta = static_cast<int>(esp_random() % 7) - 3;
    temperatureCenti_ = static_cast<int16_t>(
        constrain(static_cast<int>(temperatureCenti_) + delta, 1850, 2450));

    const uint8_t temp[2] = {
        static_cast<uint8_t>(temperatureCenti_),
        static_cast<uint8_t>(temperatureCenti_ >> 8)
    };
    temperature_->setValue(temp, sizeof(temp));
    temperature_->notify();
}

void SmartHomeProfile::reset() {
    lastUpdateMs_ = 0;
    temperatureCenti_ = 2150;
    lightLevel_ = 35;
    sensorStatusValue_ = 1;
}

const char* SmartHomeProfile::characteristicName(
    const NimBLECharacteristic* c
) const {
    if (c == temperature_) return "temperature";
    if (c == light_) return "light level";
    if (c == sensorStatus_) return "sensor status";
    return nullptr;
}

bool SmartHomeProfile::redactWrite(
    const NimBLECharacteristic*
) const {
    return false;
}

} // namespace Honeypot
