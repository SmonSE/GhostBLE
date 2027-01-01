#pragma once

#include <array>
#include <cstdint>
#include <NimBLEDevice.h>

#include "honeypot_types.h"
#include "honeypot_profile.h"

namespace Honeypot {

class HoneypotManager {
public:
    HoneypotManager();

    bool begin(
        NimBLEServer* server,
        NimBLECharacteristicCallbacks* callbacks
    );

    // Selects the next profile. Call only while advertising is stopped and
    // no visitor is connected. Rebuilds the profile GATT service.
    bool next();
    bool select(ProfileType type);

    void update(uint32_t nowMs);
    void reset();

    ProfileType activeType() const;
    const char* activeName() const;

    const char* characteristicName(
        const NimBLECharacteristic* characteristic
    ) const;

    bool redactWrite(
        const NimBLECharacteristic* characteristic
    ) const;

private:
    bool rebuild(ProfileType type);

    NimBLEServer* server_ = nullptr;
    NimBLECharacteristicCallbacks* callbacks_ = nullptr;
    std::array<HoneypotProfile*, PROFILE_COUNT> profiles_{};
    uint8_t activeIndex_ = 0;
    bool initialized_ = false;
};

} // namespace Honeypot
