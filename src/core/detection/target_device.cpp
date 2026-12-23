#include "target_device.h"
#include <NimBLEDevice.h>
#include "app/context/globals.h"
#include "config/detection_config.h"
#include "infrastructure/logging/logger.h"

// ===========================================================================
//  Helpers
// ===========================================================================

// Normalizes a UUID string to lowercase. 16-bit UUIDs ("0x3081" or the
// 128-bit Bluetooth base form) become 4 hex digits ("3081").
// Everything else is returned lowercase and otherwise unchanged.
static String shortUuid(String u) {
  u.toLowerCase();
  if (u.startsWith("0x")) return u.substring(2);
  if (u.length() == 36 && u.startsWith("0000") &&
      u.endsWith("-0000-1000-8000-00805f9b34fb")) {
    return u.substring(4, 8);
  }
  return u;
}

// Case-insensitive comparison of a UUID with a constant from detection_config.h
static bool uuidEq(const String& a, String b) {
  String x = a;
  x.toLowerCase();
  b.toLowerCase();
  return x == b;
}

static String trimmed(String s) {
  s.trim();
  return s;
}

// "HC-05", "hc05", "HC_05" -> "HC05"
static String normName(const String& in) {
  String out;
  for (unsigned i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) out += c;
  }
  return out;
}

// Generic Bluetooth serial modules with factory-default names (normalized).
static bool isSkimmerModuleName(const String& name) {
  const String n = normName(name);
  if (n.isEmpty()) return false;

  static const char* const sigs[] = {
    "FREE2MOVE", "BTHC05", "BTHC06", "MLTBT05", "BT04A", "BTSPP", "CC41A", "SPPCA", "LINVOR",
    "HC03", "HC04", "HC05", "HC06", "HC08",
    "BT04", "BT05", "BT06", "BT08", "CC41",
    "HM10", "HM11", "HM19", "AT09",
    "JDY"                                    // JDY-08, -10, -16, -23, -31, ...
  };
  for (const char* s : sigs) {
    if (n.startsWith(s)) return true;
  }
  return false;
}

// ===========================================================================
//  Matchers. Order in isTargetDevice(): specific signatures first,
//  generic ESP32 names last, so a specific signature is never shadowed.
// ===========================================================================

// Specific signatures that need only a name or an address
static bool matchByName(const String& name, const String& address, String& outLabel) {

  if (name == "ChameleonUltra" || name == "ChameleonLite") {
    outLabel = "Chameleon RFID Tool";
    LOG(LOG_TARGET, devTag + "Chameleon RFID research device detected: " + name);
    return true;
  }

  if (name == "Xiao Biscuit") {
    outLabel = "XIAO BISCUIT";
    LOG(LOG_TARGET, devTag + "XIAO BISCUIT detected (name match)");
    return true;
  }

  if (name == "NibBLEs") {
    outLabel = "Found NibBLEs device";
    LOG(LOG_TARGET, devTag + "Found NibBLEs device (name match)");
    return true;
  }

  // Looki AI wearable
  String nameLower = name;
  nameLower.toLowerCase();
  if (nameLower.indexOf("looki") >= 0) {
    outLabel = "Looki L1 AI Wearable";
    LOG(LOG_TARGET, devTag + "Looki L1 detected: " + name);
    return true;
  }

  // Possible card skimmer: generic serial modules with factory-default names.
  // Only an indicator. These modules are also used in harmless DIY projects.
  if (isSkimmerModuleName(name)) {
    outLabel = "Possible Card Skimmer";
    LOG(LOG_TARGET, devTag + "CS: Possible card skimmer module detected: " + name);
    return true;
  }

  // RNBT-XXXX name prefix (Roving Networks default naming)
  if (normName(name).startsWith("RNBT")) {
    outLabel = "Possible Card Skimmer (RN module)";
    LOG(LOG_TARGET, devTag + "CS: Possible RN Bluetooth module detected: " + name);
    return true;
  }

  // Roving Networks OUI
  String macLower = address;
  macLower.toLowerCase();
  if (macLower.startsWith("00:06:66")) {
    outLabel = "Possible Card Skimmer (RN OUI)";
    LOG(LOG_TARGET, devTag + "CS: Possible Roving Networks MAC prefix detected: " + address);
    return true;
  }

  return false;
}

// Specific signatures by one service UUID (name only used for CATHACK)
static bool matchByUuid(const String& serviceUuid, const String& name, String& outLabel) {
  if (serviceUuid.isEmpty()) return false;

  if (uuidEq(serviceUuid, LIGHTBLUE_APP_SERVICE_UUID)) {
    outLabel = "LIGHT BLUE APP";
    LOG(LOG_TARGET, devTag + "Device with LIGHT BLUE APP detected");
    return true;
  }

  // CATHACK signature: UUID plus a generic ESP32 name
  if (uuidEq(serviceUuid, CATHACK_SERVICE_UUID_3) &&
      (name == "esp32" || name == "n/a" || name == "<no name>" || name == "Keyboard_a0")) {
    outLabel = "CATHACK Firmware";
    LOG(LOG_TARGET, devTag + "Device with CATHACK Firmware detected: " + name);
    return true;
  }

  // Flipper Zero: service UUIDs 0x3081 / 0x3082 / 0x3083
  const String s = shortUuid(serviceUuid);
  if (s == "3081") {
    outLabel = "FLIPPER ZERO (Black)";
    LOG(LOG_TARGET, devTag + "FLIPPER ZERO detected (Black)");
    return true;
  }
  if (s == "3082") {
    outLabel = "FLIPPER ZERO (White)";
    LOG(LOG_TARGET, devTag + "FLIPPER ZERO detected (White)");
    return true;
  }
  if (s == "3083") {
    outLabel = "FLIPPER ZERO (Transparent)";
    LOG(LOG_TARGET, devTag + "FLIPPER ZERO detected (Transparent)");
    return true;
  }

  if (uuidEq(serviceUuid, XIAO_BISCUIT_SERVICE_UUID) ||
      uuidEq(serviceUuid, XIAO_BISCUIT_SERVICE_UUID_2)) {
    outLabel = "XIAO BISCUIT";
    LOG(LOG_TARGET, devTag + "XIAO BISCUIT detected (service UUID match)");
    return true;
  }

  return false;
}

// Generic ESP32-style names (checked last)
static bool isGenericEspName(const String& s) {
  return s == "esp32" || s == "ESP32" || s == "n/a" || s == "<no name>" ||
         s == "Keyboard_a0" || s == "Keyboard_e9" || s == "BruceNet";
}

static bool matchGenericEsp32(const String& name, const String& deviceInfoService,
                              String& outLabel) {
  if (isGenericEspName(name)) {
    outLabel = "ESP32 Hardware";
    LOG(LOG_TARGET, devTag + "Device with ESP32 Hardware detected: " + name);
    return true;
  }
  // Note: only matches if the Device Information result is exactly one of these strings.
  if (!deviceInfoService.isEmpty() && isGenericEspName(trimmed(deviceInfoService))) {
    outLabel = "ESP32 Hardware";
    LOG(LOG_TARGET, devTag + "Device with ESP32 Hardware detected (device info): " + name);
    return true;
  }
  return false;
}

// ===========================================================================
//  Public API
// ===========================================================================

bool isTargetDevice(String name, String address, String serviceUuid,
                    String deviceInfoService, String& outLabel) {
  outLabel = "";

  if (matchByName(name, address, outLabel))       return true;
  if (matchByUuid(serviceUuid, name, outLabel))   return true;
  return matchGenericEsp32(name, deviceInfoService, outLabel);
}

// Advertisement-only check, independent of any GATT connection.
// Looks at ALL advertised UUIDs, service-data UUIDs and the company ID.
bool isTargetAdvertisement(const NimBLEAdvertisedDevice* d, const String& name,
                           const String& address, uint16_t companyId, String& outLabel) {
  outLabel = "";
  if (d == nullptr) return false;

  // 1) specific name / address signatures (once, not once per UUID)
  if (matchByName(name, address, outLabel)) return true;

  // 2) every advertised UUID, not just the first
  for (int i = 0; i < d->getServiceUUIDCount(); i++) {
    if (matchByUuid(String(d->getServiceUUID(i).toString().c_str()), name, outLabel)) return true;
  }
  for (int i = 0; i < d->getServiceDataCount(); i++) {
    if (matchByUuid(String(d->getServiceDataUUID(i).toString().c_str()), name, outLabel)) return true;
  }

  // 3) company ID signatures
  if (companyId == 0x0FBA) {
    outLabel = "FLIPPER ZERO (company ID)";
    LOG(LOG_TARGET, devTag + "FLIPPER ZERO detected (company ID 0x0FBA)");
    return true;
  }
  if (companyId == 0x09C8 &&
      (name.isEmpty() || name.startsWith("Penguin-") || name == "FS Ext Battery")) {
    // Weak signature: this chip vendor appears in other devices too.
    outLabel = "Possible Flock camera (signature)";
    LOG(LOG_TARGET, devTag + "Possible Flock camera signature (company ID 0x09C8)");
    return true;
  }

  // 4) generic ESP32 names last
  return matchGenericEsp32(name, "", outLabel);
}

// ===========================================================================
//  Tesla / Biscuit / Flipper helpers (used for speech bubbles after GATT)
// ===========================================================================

static bool isHexChar(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

bool isTeslaDevice(const String& name, const String& serviceUuid) {
  // Match by Tesla BLE GATT service UUID
  if (!serviceUuid.isEmpty() && uuidEq(serviceUuid, TESLA_BLE_SERVICE_UUID)) {
    return true;
  }

  // Legacy name format: S + 16 hex chars + [C/D/P/R], e.g. "Sc155040258896e2dC"
  if (name.length() == 18 && name[0] == 'S') {
    char suffix = name[17];
    if (suffix == 'C' || suffix == 'D' || suffix == 'P' || suffix == 'R') {
      bool allHex = true;
      for (int i = 1; i < 17; i++) {
        if (!isHexChar(name[i])) { allHex = false; break; }
      }
      if (allHex) return true;
    }
  }

  // New name format: "Tesla " + identifier
  if (name.startsWith("Tesla ") && name.length() > 6) {
    return true;
  }

  return false;
}

bool isXiaoBiscuitDevice(const String& name, const String& serviceUuid) {
  if (!serviceUuid.isEmpty() &&
      (uuidEq(serviceUuid, XIAO_BISCUIT_SERVICE_UUID) ||
       uuidEq(serviceUuid, XIAO_BISCUIT_SERVICE_UUID_2))) {
    return true;
  }
  return name == "Xiao Biscuit";
}

bool isFlipperDevice(const String& serviceUuid) {
  const String s = shortUuid(serviceUuid);
  return s == "3081" || s == "3082" || s == "3083";
}
