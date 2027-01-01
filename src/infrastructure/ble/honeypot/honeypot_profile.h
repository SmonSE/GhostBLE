#pragma once

#include <NimBLEDevice.h>
#include "honeypot_types.h"

namespace Honeypot {

// One instance represents one simulated peripheral profile.
// The central honeypot owns the BLE server and callback/event queue.
class HoneypotProfile {
public:
    virtual ~HoneypotProfile() = default;

    virtual ProfileType type() const = 0;
    virtual const char* name() const = 0;

    // Creates this profile's GATT service(s). Common DIS/Battery/GhostBLE
    // services remain owned by ble_honeypot.cpp.
    virtual NimBLEService* build(
        NimBLEServer* server,
        NimBLECharacteristicCallbacks* callbacks
    ) = 0;

    virtual void update(uint32_t nowMs) { (void)nowMs; }
    virtual void reset() {}

    // Used by the central ChrCb to keep the existing event logger generic.
    virtual const char* characteristicName(
        const NimBLECharacteristic* characteristic
    ) const = 0;

    // Sensitive values (PINs/configuration) must never be copied into the
    // central event payload or written to the log.
    virtual bool redactWrite(
        const NimBLECharacteristic* characteristic
    ) const = 0;

    NimBLEService* service() const { return service_; }

protected:
    NimBLEService* service_ = nullptr;
};

} // namespace Honeypot
