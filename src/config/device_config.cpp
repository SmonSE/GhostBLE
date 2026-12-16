#include "device_config.h"
#include "infrastructure/logging/logger.h"
#include "app/context/ui_context.h"


void DeviceConfig::begin() {
    prefs.begin("ghostble", true);
    name = prefs.getString("name", "NibBLEs");
    face = prefs.getString("face", "(◕‿◕)");
    stealthMode = prefs.getBool("stealth", false);
    firstBootDone = prefs.getBool("firstBoot", false);
    prefs.end();
    LOG(LOG_SYSTEM, "Device name: " + name + "  face: " + face);
}

bool DeviceConfig::getFirstBootDone() const { return firstBootDone; }

void DeviceConfig::setFirstBootDone(bool v) {
    firstBootDone = v;
    prefs.begin("ghostble", false);
    prefs.putBool("firstBoot", v);
    prefs.end();
}

bool DeviceConfig::getStealthMode() const { return stealthMode; }

void DeviceConfig::setStealthMode(bool v) {
    stealthMode = v;
    prefs.begin("ghostble", false);
    prefs.putBool("stealth", v);
    prefs.end();
}

String DeviceConfig::getEffectiveBleName() const {
    if (!stealthMode) return name;

    // Generate a unique name based on the ESP32 chip ID (last 3 bytes of MAC address)
    uint32_t chipId = (uint32_t)(ESP.getEfuseMac() & 0xFFFFFF);
    char buf[24];
    snprintf(buf, sizeof(buf), "IOT_%06X", chipId);
    return String(buf);
}

String DeviceConfig::getName() const { return name; }
String DeviceConfig::getFace() const { return face; }

bool DeviceConfig::set(const String& key, const String& value) {
    if (key == "NAME" && value.length() <= 20) {
        name = value;
    } else if (key == "FACE" && value.length() <= 20) {
        face = value;
    } else {
        return false;
    }

    prefs.begin("ghostble", false);
    size_t written = 0;
    if (key == "NAME") written = prefs.putString("name", name);
    else if (key == "FACE") written = prefs.putString("face", face);
    prefs.end();

    if (written == 0) {
        LOG(LOG_CONTROL, "NVS write FAILED for " + key);
        return false;
    }

    LOG(LOG_CONTROL, key + " set: " + (key == "PASS" ? "***" : value));
    return true;
}

String DeviceConfig::handleMessage(const String& msg) {
    if (msg == "GET_CONFIG") {
        String json = "{\"type\":\"config\",\"data\":{";
        json += "\"name\":\"" + name + "\",";
        json += "\"face\":\"" + face + "\",";
        return json;
    }

    if (!msg.startsWith("SET_")) return "";

    int colonIdx = msg.indexOf(':');
    if (colonIdx < 0) return "";

    String key = msg.substring(4, colonIdx);
    String value = msg.substring(colonIdx + 1);
    value.trim();

    if (value.length() == 0 || !set(key, value)) return "";

    return key + "_SET:" + value;
}

