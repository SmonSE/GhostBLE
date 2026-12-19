#include "device_registry.h"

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
    return seenDevices.insert(macToKey(addr)).second;   // true = newly inserted
}

bool DeviceRegistry::isNewFingerprint(const SoftFingerprint& fp) {
    return seenFingerprints.insert(fp).second;
}

size_t DeviceRegistry::size() const { return seenDevices.size(); }

void DeviceRegistry::clear() {
    seenDevices.clear();
    seenFingerprints.clear();
}