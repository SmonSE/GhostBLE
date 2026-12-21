#include "meta_glasses.h"
#include "infrastructure/logging/logger.h"

namespace MetaGlasses {

// ── Stats instance ─────────────────────────────────────────────
MetaStats stats;

// ── Known name keywords (defined once here, not in every TU) ──
static const char* META_KEYWORDS[] = {
    "meta",
    "ray-ban",
    "rayban",
    "stories",      // Gen 1: "Ray-Ban Stories"
    "wayfarer",
    "headliner",
    "skyler",       // Model name
    "ferrari",      // Limited edition model
};
static constexpr size_t META_KEYWORD_COUNT =
    sizeof(META_KEYWORDS) / sizeof(META_KEYWORDS[0]);

// ── Additional identifiers ─────────────────────────────────────
// Taken from a third-party signature list. Verify them against the
// Bluetooth SIG assigned numbers before relying on them.
static constexpr uint16_t COMPANY_LUXOTTICA   = 0x0D53;  // frame maker (glasses)
static constexpr uint16_t COMPANY_META_PLAT_T = 0x058E;  // Meta Platforms Technologies,
                                                         // also used by non-glasses (e.g. headsets)

// ── Helpers ────────────────────────────────────────────────────

// Normalizes a UUID to lowercase; 16-bit UUIDs ("0xfd5f" or the 128-bit
// Bluetooth base form) become 4 hex digits ("fd5f").
static String shortUuidOf(const NimBLEUUID& u) {
    String s = u.toString().c_str();
    s.toLowerCase();
    if (s.startsWith("0x")) return s.substring(2);
    if (s.length() == 36 && s.startsWith("0000") &&
        s.endsWith("-0000-1000-8000-00805f9b34fb")) {
        return s.substring(4, 8);
    }
    return s;
}

// True if the 16-bit UUID is advertised, either as service UUID or as service data UUID.
static bool advertisesUuid16(const NimBLEAdvertisedDevice* device, const char* uuid16) {
    if (!device) return false;

    for (int i = 0; i < device->getServiceUUIDCount(); i++) {
        if (shortUuidOf(device->getServiceUUID(i)) == uuid16) return true;
    }
    for (int i = 0; i < device->getServiceDataCount(); i++) {
        if (shortUuidOf(device->getServiceDataUUID(i)) == uuid16) return true;
    }
    return false;
}

// ── Detection ──────────────────────────────────────────────────

bool hasMetaGlassesName(const String& name) {
    if (name.isEmpty()) return false;

    String lower = name;
    lower.toLowerCase();

    for (size_t i = 0; i < META_KEYWORD_COUNT; i++) {
        if (lower.indexOf(META_KEYWORDS[i]) != -1) return true;
    }
    return false;
}

bool hasMetaManufacturerId(uint16_t manufacturerId) {
    return manufacturerId == META_MANUFACTURER_ID ||
           manufacturerId == COMPANY_LUXOTTICA;
}

bool hasMetaServiceUUID(const NimBLEAdvertisedDevice* device) {
    if (!device) return false;

    // Full 128-bit form as before (NimBLE treats the 16-bit base form as equal)
    for (int i = 0; i < device->getServiceUUIDCount(); i++) {
        if (device->getServiceUUID(i).equals(NimBLEUUID(META_SERVICE_UUID_FULL))) return true;
    }

    // Exact 16-bit match in the service UUID list or in the service data
    return advertisesUuid16(device, "fd5f");
}

bool hasMetaGATTService(NimBLEClient* pClient) {
    if (!pClient || !pClient->isConnected()) return false;
    return pClient->getService(META_SERVICE_UUID_FULL) != nullptr;
}

uint8_t detectMetaGlasses(const NimBLEAdvertisedDevice* device,
                           const String& name,
                           uint16_t manufacturerId) {
    // Level 3 — definitive: Meta service UUID 0xFD5F in the advertisement
    if (hasMetaServiceUUID(device)) return 3;

    // Level 2 — high: Meta / Luxottica company ID, or a Meta (Facebook) member service UUID
    if (hasMetaManufacturerId(manufacturerId) ||
        advertisesUuid16(device, "feb7") ||
        advertisesUuid16(device, "feb8")) return 2;

    // Level 1 — moderate: name keyword, or the Meta Platforms Technologies ID,
    // which is shared with non-glasses devices
    if (manufacturerId == COMPANY_META_PLAT_T || hasMetaGlassesName(name)) return 1;

    return 0;
}

// ── Classification ─────────────────────────────────────────────

String detectGeneration(const String& name, bool hasServiceUUID) {
    // Gen 2 (Meta Ray-Ban, 2023+) uses 0xFD5F service UUID
    if (hasServiceUUID) return "Gen 2";

    // Gen 1 (Ray-Ban Stories, 2021) did not advertise this UUID
    String lower = name;
    lower.toLowerCase();
    if (lower.indexOf("stories") != -1) return "Gen 1";

    return "Unknown";
}

String extractModelName(const String& name) {
    if (name.isEmpty()) return "Unknown Model";

    String lower = name;
    lower.toLowerCase();

    if (lower.indexOf("wayfarer")  != -1) return "Wayfarer";
    if (lower.indexOf("headliner") != -1) return "Headliner";
    if (lower.indexOf("skyler")    != -1) return "Skyler";
    if (lower.indexOf("ferrari")   != -1) return "Ferrari Edition";
    if (lower.indexOf("stories")   != -1) return "Stories (Gen 1)";

    return name;  // fallback: return full name
}

bool isHighValueTarget(uint8_t confidence) {
    // Only flag as high-value if a manufacturer ID or service UUID confirmed it —
    // name-only matches are too weak to treat as a recording device warning.
    return confidence >= 2;
}

// ── Reporting ──────────────────────────────────────────────────

void logDetection(const String& devTag,
                  const String& address,
                  const String& name,
                  uint8_t       confidence,
                  const String& generation,
                  const String& model) {
    const char* confidenceStr;
    switch (confidence) {
        case 3:  confidenceStr = "DEFINITIVE (Service UUID 0xFD5F)";                 break;
        case 2:  confidenceStr = "HIGH (Meta/Luxottica company ID or Meta service)"; break;
        case 1:  confidenceStr = "MODERATE (name or shared Meta company ID)";        break;
        default: confidenceStr = "NONE";                                             break;
    }

    LOG(LOG_TARGET,
        devTag + "Meta Ray-Ban Glasses detected!\n"
        "   Address:    " + address    + "\n"
        "   Name:       " + name       + "\n"
        "   Model:      " + model      + "\n"
        "   Generation: " + generation + "\n"
        "   Confidence: " + String(confidenceStr));

    // Update stats
    stats.glassesFound++;
    stats.lastDetectionTime = millis();
    stats.lastModelDetected = model;

    if (generation == "Gen 2")      stats.gen2Detected++;
    else if (generation == "Gen 1") stats.gen1Detected++;
}

void processMetaGlasses(const NimBLEAdvertisedDevice* device,
                        const String& devTag,
                        const String& address,
                        const String& name,
                        uint16_t      manufacturerId) {
    uint8_t confidence = detectMetaGlasses(device, name, manufacturerId);
    if (confidence == 0) return;

    bool    hasUUID    = hasMetaServiceUUID(device);
    String  generation = detectGeneration(name, hasUUID);
    String  model      = extractModelName(name);

    logDetection(devTag, address, name, confidence, generation, model);
}

// ── Stats ──────────────────────────────────────────────────────

String getStatsString() {
    String s = "Meta Ray-Ban Stats:\n";
    s += "   Total found: " + String(stats.glassesFound)  + "\n";
    s += "   Gen 2:       " + String(stats.gen2Detected)  + "\n";
    s += "   Gen 1:       " + String(stats.gen1Detected)  + "\n";

    if (!stats.lastModelDetected.isEmpty())
        s += "   Last model:  " + stats.lastModelDetected + "\n";

    if (stats.lastDetectionTime > 0)
        s += "   Last seen:   "
           + String((millis() - stats.lastDetectionTime) / 1000) + "s ago";

    return s;
}

void resetStats() {
    stats = MetaStats{};
}

} // namespace MetaGlasses
