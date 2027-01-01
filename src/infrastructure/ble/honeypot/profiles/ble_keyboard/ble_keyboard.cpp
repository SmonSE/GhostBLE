#include "ble_keyboard.h"

namespace Honeypot {

NimBLEService* BleKeyboardProfile::build(
    NimBLEServer* server,
    NimBLECharacteristicCallbacks* callbacks
) {
    if (!server) return nullptr;

    // HID over GATT (0x1812). This is a passive profile: no key reports
    // are ever notified or sent to the connected central.
    service_ = server->createService("1812");

    hidInfo_ = service_->createCharacteristic(
        "2A4A", NIMBLE_PROPERTY::READ);
    const uint8_t hidInfo[4] = {0x11, 0x01, 0x00, 0x02};
    hidInfo_->setValue(hidInfo, sizeof(hidInfo));
    hidInfo_->setCallbacks(callbacks);

    reportMap_ = service_->createCharacteristic(
        "2A4B", NIMBLE_PROPERTY::READ);
    // Generic keyboard report descriptor: 8 modifier bits, reserved byte,
    // six key slots. Descriptor is exposed for inspection only.
    static const uint8_t reportDescriptor[] = {
        0x05, 0x01,       // Usage Page (Generic Desktop)
        0x09, 0x06,       // Usage (Keyboard)
        0xA1, 0x01,       // Collection (Application)
        0x05, 0x07,       // Usage Page (Keyboard)
        0x19, 0xE0,       // Usage Minimum (224)
        0x29, 0xE7,       // Usage Maximum (231)
        0x15, 0x00,       // Logical Minimum (0)
        0x25, 0x01,       // Logical Maximum (1)
        0x75, 0x01,       // Report Size (1)
        0x95, 0x08,       // Report Count (8)
        0x81, 0x02,       // Input (Data, Variable, Absolute)
        0x95, 0x01,
        0x75, 0x08,
        0x81, 0x01,       // Input (Constant)
        0x95, 0x06,
        0x75, 0x08,
        0x15, 0x00,
        0x25, 0x65,
        0x19, 0x00,
        0x29, 0x65,
        0x81, 0x00,       // Input (Data, Array)
        0xC0              // End Collection
    };
    reportMap_->setValue(reportDescriptor, sizeof(reportDescriptor));
    reportMap_->setCallbacks(callbacks);

    controlPoint_ = service_->createCharacteristic(
        "2A4C", NIMBLE_PROPERTY::WRITE_NR);
    controlPoint_->setCallbacks(callbacks);

    inputReport_ = service_->createCharacteristic(
        "2A4D", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    const uint8_t emptyReport[8] = {0};
    inputReport_->setValue(emptyReport, sizeof(emptyReport));
    inputReport_->setCallbacks(callbacks);

    protocolMode_ = service_->createCharacteristic(
        "2A4E", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE_NR);
    const uint8_t reportProtocol = 1;
    protocolMode_->setValue(&reportProtocol, 1);
    protocolMode_->setCallbacks(callbacks);

    return service_;
}

void BleKeyboardProfile::reset() {
    // Deliberately do not emit or notify any keyboard input report.
}

const char* BleKeyboardProfile::characteristicName(
    const NimBLECharacteristic* c
) const {
    if (c == hidInfo_) return "HID information";
    if (c == reportMap_) return "HID report map";
    if (c == controlPoint_) return "HID control point";
    if (c == inputReport_) return "HID input report";
    if (c == protocolMode_) return "HID protocol mode";
    return nullptr;
}

bool BleKeyboardProfile::redactWrite(
    const NimBLECharacteristic*
) const {
    return false;
}

} // namespace Honeypot
