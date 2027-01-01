#pragma once
#include <cstdint>

namespace Honeypot {

enum class ProfileType : uint8_t {
    SmartLock = 0,
    FitnessTracker,
    SmartHome,
    IotGateway,
    BleKeyboard,
    Count
};

constexpr uint8_t PROFILE_COUNT =
    static_cast<uint8_t>(ProfileType::Count);

} // namespace Honeypot
