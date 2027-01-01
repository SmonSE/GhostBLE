#include "honeypot_manager.h"

#include "profiles/smart_lock/smart_lock.h"
#include "profiles/fitness_tracker/fitness_tracker.h"
#include "profiles/smart_home/smart_home.h"
#include "profiles/iot_gateway/iot_gateway.h"
#include "profiles/ble_keyboard/ble_keyboard.h"

namespace Honeypot {

HoneypotManager::HoneypotManager() {
    profiles_[0] = new SmartLockProfile();
    profiles_[1] = new FitnessTrackerProfile();
    profiles_[2] = new SmartHomeProfile();
    profiles_[3] = new IotGatewayProfile();
    profiles_[4] = new BleKeyboardProfile();
}

bool HoneypotManager::begin(
    NimBLEServer* server,
    NimBLECharacteristicCallbacks* callbacks
) {
    if (!server || !callbacks) return false;

    server_ = server;
    callbacks_ = callbacks;
    initialized_ = true;
    return rebuild(static_cast<ProfileType>(activeIndex_));
}

bool HoneypotManager::rebuild(ProfileType type) {
    if (!initialized_ || !server_ || !callbacks_) return false;

    const uint8_t index = static_cast<uint8_t>(type);
    if (index >= PROFILE_COUNT || !profiles_[index]) return false;

    // Remove only the previous profile service. The central Device
    // Information, Battery and GhostBLE services are not touched.
    if (profiles_[activeIndex_] && profiles_[activeIndex_]->service()) {
        server_->removeService(profiles_[activeIndex_]->service(), true);
    }

    activeIndex_ = index;
    profiles_[activeIndex_]->reset();

    NimBLEService* service =
        profiles_[activeIndex_]->build(server_, callbacks_);

    if (!service) return false;

    // Re-register the changed GATT table. The caller should have stopped
    // advertising before switching profiles.
    return server_->start();
}

bool HoneypotManager::select(ProfileType type) {
    if (!initialized_) {
        activeIndex_ = static_cast<uint8_t>(type);
        return activeIndex_ < PROFILE_COUNT;
    }
    if (static_cast<uint8_t>(type) == activeIndex_) return true;
    return rebuild(type);
}

bool HoneypotManager::next() {
    const uint8_t nextIndex = (activeIndex_ + 1) % PROFILE_COUNT;
    return select(static_cast<ProfileType>(nextIndex));
}

void HoneypotManager::update(uint32_t nowMs) {
    if (initialized_ && profiles_[activeIndex_]) {
        profiles_[activeIndex_]->update(nowMs);
    }
}

void HoneypotManager::reset() {
    if (initialized_ && profiles_[activeIndex_]) {
        profiles_[activeIndex_]->reset();
    }
}

ProfileType HoneypotManager::activeType() const {
    return static_cast<ProfileType>(activeIndex_);
}

const char* HoneypotManager::activeName() const {
    return profiles_[activeIndex_] ? profiles_[activeIndex_]->name() : "Unknown";
}

const char* HoneypotManager::characteristicName(
    const NimBLECharacteristic* characteristic
) const {
    if (!initialized_ || !profiles_[activeIndex_]) return nullptr;
    return profiles_[activeIndex_]->characteristicName(characteristic);
}

bool HoneypotManager::redactWrite(
    const NimBLECharacteristic* characteristic
) const {
    if (!initialized_ || !profiles_[activeIndex_]) return false;
    return profiles_[activeIndex_]->redactWrite(characteristic);
}

} // namespace Honeypot
