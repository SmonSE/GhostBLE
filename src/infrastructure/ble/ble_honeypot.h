#pragma once
#include <cstdint>

// ---------------------------------------------------------------------------
//  GhostBLE honeypot mode
//
//  A connectable BLE peripheral. Scanner tools (nRF Connect, LightBlue, ...)
//  can see it, connect, read a message from GhostBLE and write a note.
//  Every visit is logged to /GhostBLE/honeypot.log.
//
//  Runs INSTEAD of the BLE scanner (ScannerSource::HONEYPOT), never in parallel.
//  Only passive logging: GhostBLE never connects back to a visitor.
// ---------------------------------------------------------------------------
namespace Honeypot {

enum UiEvent : uint8_t { UI_REFRESH = 1, UI_NEW = 2, UI_CONNECT = 4, UI_WRITE = 8 };
uint8_t takeUiEvents();

const char* currentProfile();
const char* nextProfile();

struct Stats {
    uint32_t connections      = 0;
    uint32_t reads            = 0;
    uint32_t writes           = 0;
    uint32_t subscribes       = 0;

    // BLE scanner statistics
    uint32_t scanRequests     = 0;
    uint32_t uniqueScanners   = 0;
    uint32_t activeScanners   = 0;
    uint32_t scanRate         = 0;

    uint32_t droppedEvents    = 0;
    bool     connected        = false;
    uint32_t connectedSinceMs = 0;
    uint32_t lastEventMs      = 0;
    char     lastAddr[18]     = {0};
};

bool  begin();      // build the GATT server (once) and start advertising
void  end();        // stop advertising, drop the current visitor
void  update();     // call every ~100 ms from the scan task: logs events, enforces limits
bool  isRunning();
Stats getStats();   // thread-safe copy for the UI

}  // namespace Honeypot
