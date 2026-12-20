#include "device_registry.h"
#include <Arduino.h>   // millis()

// "aa:bb:cc:dd:ee:ff" -> 48-bit number (no heap allocation per entry)
static uint64_t macToKey(const std::string& s) {
    uint64_t v = 0;
    for (char c : s) {
        if (c == ':') continue;
        v <<= 4;
        if      (c >= '0' && c <= '9') v |= (uint64_t)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (uint64_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (uint64_t)(c - 'A' + 10);
    }
    return v;
}

bool DeviceRegistry::isNewDevice(const std::string& addr) {
    const uint32_t now = millis();
    auto res = seenDevices.emplace(macToKey(addr), now);
    if (res.second) return true;                        // first sighting
    const bool expired = (now - res.first->second) > DEVICE_TTL_MS;
    res.first->second = now;                            // refresh "last seen"
    return expired;                                     // gone for a long time = new again
}

bool DeviceRegistry::isNewFingerprint(const SoftFingerprint& fp) {
    const uint32_t now = millis();
    auto res = seenFingerprints.emplace(fp, now);
    if (res.second) return true;
    const bool expired = (now - res.first->second) > FINGERPRINT_TTL_MS;
    res.first->second = now;
    return expired;
}

void DeviceRegistry::prune() {
    const uint32_t now = millis();
    for (auto it = seenDevices.begin(); it != seenDevices.end(); ) {
        if (now - it->second > DEVICE_TTL_MS) it = seenDevices.erase(it); else ++it;
    }
    for (auto it = seenFingerprints.begin(); it != seenFingerprints.end(); ) {
        if (now - it->second > FINGERPRINT_TTL_MS) it = seenFingerprints.erase(it); else ++it;
    }
}

size_t DeviceRegistry::size() const { return seenDevices.size(); }

void DeviceRegistry::clear() {
    seenDevices.clear();
    seenFingerprints.clear();
}