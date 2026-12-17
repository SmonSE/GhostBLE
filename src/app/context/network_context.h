#pragma once

#include <Arduino.h>
#include <atomic>

#include "infrastructure/gps/gps_manager.h"
#include "infrastructure/wardriving/wigle_logger.h"


// ============================================================
//
//  Thread-safety:
//    - std::atomic<bool>  → loop() and ScanTask read/write
//    - plain bool         → only called from loop() / setup(),
//    - gpsManager         → only called from loop() (update(),
//                           switchSource()) — no task access
//    - wigleLogger        → only called from loop().
// ============================================================

namespace NetworkContext {

// ------------------------------------------------------------
//  Wardriving
//  atomic: ScanTask read wardrivingEnabled for decission
//  if GPS-Koordinates should be logged.
// ------------------------------------------------------------
extern std::atomic<bool> wardrivingEnabled;

// ------------------------------------------------------------
//  StickS3 Display Sleep
// ------------------------------------------------------------
extern std::atomic<bool> displaySleepEnabled;
extern std::atomic<bool> displayEnabled;

// ------------------------------------------------------------
//  GPS  (only loop() have access)
// ------------------------------------------------------------
extern GPSManager gpsManager;

// ------------------------------------------------------------
//  WiGLE-Logger  (only loop() have access)
// ------------------------------------------------------------
extern WigleLogger wigleLogger;

// ------------------------------------------------------------
//  Lifecycle-Helpers
// ------------------------------------------------------------

// Change GPS-Source (GROVE ↔ LORA_CAP).
// Return false if Wardriving isn't active.
bool switchGPSSource();
bool isGPSSourceGrove();
bool isGPSSourceLora();
void setGPSSourceGrove();
void setGPSSourceLora();

} // namespace NetworkContext
