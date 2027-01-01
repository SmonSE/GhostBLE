#include "smart_lock.h"

namespace Honeypot {
namespace {
constexpr char SERVICE_UUID[] = "47485354-0200-4000-8000-000000000001";
constexpr char STATE_UUID[]   = "47485354-0201-4000-8000-000000000001";
constexpr char BATTERY_UUID[] = "47485354-0202-4000-8000-000000000001";
constexpr char PIN_UUID[]     = "47485354-0203-4000-8000-000000000001";
constexpr char COMMAND_UUID[] = "47485354-0204-4000-8000-000000000001";
}

NimBLEService* SmartLockProfile::build(
    NimBLEServer* server,
    NimBLECharacteristicCallbacks* callbacks
) {
    if (!server) return nullptr;

    service_ = server->createService(SERVICE_UUID);

    lockState_ = service_->createCharacteristic(
        STATE_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    const uint8_t locked = 1;
    lockState_->setValue(&locked, 1);
    lockState_->setCallbacks(callbacks);

    battery_ = service_->createCharacteristic(
        BATTERY_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    battery_->setValue(&batteryValue_, 1);
    battery_->setCallbacks(callbacks);

    // Honeypot input only. Never controls a physical lock.
    pin_ = service_->createCharacteristic(
        PIN_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    pin_->setCallbacks(callbacks);

    command_ = service_->createCharacteristic(
        COMMAND_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    command_->setCallbacks(callbacks);

    return service_;
}

void SmartLockProfile::update(uint32_t nowMs) {
    if (!battery_ || nowMs - lastUpdateMs_ < 180000) return;
    lastUpdateMs_ = nowMs;
    if (batteryValue_ > 5) --batteryValue_;
    battery_->setValue(&batteryValue_, 1);
    battery_->notify();
}

void SmartLockProfile::reset() {
    lastUpdateMs_ = 0;
    batteryValue_ = 81;
}

const char* SmartLockProfile::characteristicName(
    const NimBLECharacteristic* c
) const {
    if (c == lockState_) return "lock state";
    if (c == battery_) return "lock battery";
    if (c == pin_) return "PIN input";
    if (c == command_) return "lock command";
    return nullptr;
}

bool SmartLockProfile::redactWrite(
    const NimBLECharacteristic* c
) const {
    return c == pin_ || c == command_;
}

} // namespace Honeypot
