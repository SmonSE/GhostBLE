#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include "soft_fingerprint_hash.h"

class DeviceRegistry {
public:
    // A device counts as "new" again after it was not seen for this long.
    // The fingerprint TTL is longer on purpose: it is only refreshed when a
    // new (rotated) MAC shows up, so it must outlive the ~15 min Apple rotation.
    static constexpr uint32_t DEVICE_TTL_MS      = 10UL * 60UL * 1000UL;
    static constexpr uint32_t FINGERPRINT_TTL_MS = 30UL * 60UL * 1000UL;

    bool isNewDevice(const std::string& addr);
    bool isNewFingerprint(const SoftFingerprint& fp);

    void   prune();               // drop entries that exceeded their TTL
    size_t size() const;
    void   clear();               // emergency reset

private:
    std::unordered_map<uint64_t, uint32_t> seenDevices;   // MAC -> last seen (ms)
    std::unordered_map<SoftFingerprint, uint32_t, SoftFingerprintHash> seenFingerprints;
};