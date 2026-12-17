#include "network_context.h"

#include <M5Unified.h>

#include "infrastructure/logging/logger.h"
#include "app/context/globals.h"
#include "config/device_config.h"
#include "infrastructure/platform/hardware_config.h"
#include "app/context/ui_context.h"

namespace NetworkContext {

// Wardriving
std::atomic<bool> wardrivingEnabled{false};

// StickS3 Display Sleep
std::atomic<bool> displaySleepEnabled{false};

std::atomic<bool> displayEnabled{false};

// GPS + WiGLE-Logger (einzige Instanzen im Projekt)
GPSManager  gpsManager;
WigleLogger wigleLogger;

bool isGPSSourceGrove() {
    return gpsManager.getSource() == GPSSource::GROVE;
}

bool isGPSSourceLora() {
    return gpsManager.getSource() == GPSSource::LORA_CAP;
}

void setGPSSourceGrove() {
    if (!wardrivingEnabled.load()) {
        LOG(LOG_CONTROL, "Enable wardriving first.");
        return;
    }
    gpsManager.switchSource(GPSSource::GROVE);
    LOG(LOG_CONTROL, "GPS source: " + String(gpsManager.getSourceName()));
}

void setGPSSourceLora() {
#if defined(LORA_CS_PIN)
    if (!wardrivingEnabled.load()) {
        LOG(LOG_CONTROL, "Enable wardriving first.");
        return;
    }
    gpsManager.switchSource(GPSSource::LORA_CAP);
    LOG(LOG_CONTROL, "GPS source: " + String(gpsManager.getSourceName()));
#else
    LOG(LOG_CONTROL, "LoRa GPS not available on this device.");
#endif
}

bool switchGPSSource() {
    if (!wardrivingEnabled.load()) {
        LOG(LOG_CONTROL, "Enable wardriving first.");
        printf("Enable wardriving first.\n");
        return false;
    }

#if defined(LORA_CS_PIN)
    GPSSource next = (gpsManager.getSource() == GPSSource::GROVE)
                     ? GPSSource::LORA_CAP
                     : GPSSource::GROVE;
    gpsManager.switchSource(next);
    LOG(LOG_CONTROL, "GPS source: " + String(gpsManager.getSourceName()));
#else
    LOG(LOG_CONTROL, "Only Grove GPS available on this device.");
    printf("Only Grove GPS available on this device.\n");
#endif

    return true;
}

} // namespace NetworkContext
