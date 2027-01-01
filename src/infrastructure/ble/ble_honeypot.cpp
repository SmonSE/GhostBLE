#include "ble_honeypot.h"
#include "honeypot/honeypot_manager.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <atomic>
#include <cstring>
#include <string>

#include "infrastructure/logging/logger.h"
#include "core/parsing/appearance_parser.h"
#include "app/interaction/nibbles_speech.h"
#include "app/context/ui_context.h"
#include "app/context/scan_context.h"
#include "ui/expression/show_expression.h"

#include "nimble/nimble/host/services/gap/include/services/gap/ble_svc_gap.h"


// NOTE: written against the NimBLE-Arduino 2.x API (NimBLEConnInfo callbacks).
// The advertising part is isolated in startAdvertising(): with
// -DCONFIG_BT_NIMBLE_EXT_ADV=1 the advertising class may differ, adapt only there.

namespace Honeypot {

// ── Configuration ──────────────────────────────────────────────────────────
static const char* SVC_UUID        = "47485354-0001-4000-8000-000000000001";  // "GHST"
static const char* CHR_MSG_UUID    = "47485354-0002-4000-8000-000000000001";
static const char* CHR_NOTE_UUID   = "47485354-0003-4000-8000-000000000001";
static const char* CHR_NOTIFY_UUID = "47485354-0004-4000-8000-000000000001";
static const char* MESSAGE_TEXT    = "You were logged by GhostBLE. This is a honeypot.";
static const char* NOTIFY_TEXT     = "Hello from GhostBLE";

static constexpr uint32_t MAX_VISIT_MS         = 30000;  // disconnect long visits
static constexpr size_t   MAX_WRITE_BYTES      = 20;     // what we keep of a written value
static constexpr int      MAX_EVENTS_PER_VISIT = 40;     // log flood guard
static constexpr uint16_t NO_CONN              = 0xFFFF;

// ── Events: NimBLE callbacks only enqueue, update() does logging/UI ────────
enum class EvType : uint8_t {
    Connect,
    Disconnect,
    Read,
    Write,
    Subscribe,
    ScanRequest
};

enum class ChrId : uint8_t {
    Other,
    DeviceInfo,
    Model,
    Message,
    Note,
    Notify,
    Battery,
    Control
};

struct Event {
    EvType   type;
    ChrId    chr;
    uint16_t connHandle;
    int      reason;
    uint8_t  len;           // Number of bytes actually stored
    uint16_t originalLen;   // Original write length
    uint8_t  data[MAX_WRITE_BYTES];
    bool     redacted = false;
    char     chrLabel[24] = {};
    char     addr[18];
    uint8_t  addrType;
    uint16_t mtu, interval, latency, timeout;
    uint32_t ms;
};

struct Profile {
    const char* name;
    const char* maker;
    uint16_t    appearance;
    uint8_t     battery;
};

// Reihenfolge muss mit ProfileType in honeypot_types.h übereinstimmen.
static const Profile PROFILES[] = {
    { "Smart Lock",       "GhostBLE Home",    0x0708, 81 },
    { "Fitness Tracker",  "GhostBLE Wear",    0x00C2, 92 },
    { "Smart Home",       "GhostBLE Living",  0x0000, 87 },
    { "IoT Gateway",      "GhostBLE Systems",0x0000, 76 },
    { "BLE Keyboard",     "GhostBLE Input",   0x03C1, 98 },
};

static HoneypotManager profileManager_;

struct Cover { const char* name; const char* maker; };
static const Cover COVERS[] = {
    { "SL-200",       "Homesec" },
    { "FitBand X5",   "Fitwell" },
    { "HomeHub Mini", "Domora" },
    { "GW-100",       "NetCore" },
    { "BT-KB01",      "Keyworks" },
};
static bool           stealth_     = true;
static bool           ghostHidden_ = true;
static NimBLEService* ghostSvc_    = nullptr;

static const char* devName()  { return stealth_ ? COVERS[static_cast<uint8_t>(profileManager_.activeType())].name  : PROFILES[static_cast<uint8_t>(profileManager_.activeType())].name;  }
static const char* devMaker() { return stealth_ ? COVERS[static_cast<uint8_t>(profileManager_.activeType())].maker : PROFILES[static_cast<uint8_t>(profileManager_.activeType())].maker; }

static QueueHandle_t         queue_      = nullptr;
static NimBLEServer*         server_     = nullptr;
static NimBLECharacteristic* disChr_     = nullptr;
static NimBLECharacteristic* msgChr_     = nullptr;
static NimBLECharacteristic* noteChr_    = nullptr;
static NimBLECharacteristic* notifyChr_  = nullptr;
static NimBLECharacteristic* modelChr_   = nullptr;
static NimBLECharacteristic* batteryChr_ = nullptr;
static NimBLECharacteristic* controlChr_ = nullptr;

static uint8_t     battery_ = 81;
static std::string oldName_;          // Gerätename vor dem Honeypot

static std::atomic<int> pairState_{-1};
static bool probed_                = true;
static bool advertisingConfigured_ = false;
static bool built_                 = false;
static std::atomic<bool>     running_{false};
static std::atomic<uint16_t> visitor_{NO_CONN};   // accepted visitor, NO_CONN = none
static std::atomic<int>      liveConns_{0};
static std::atomic<uint32_t> droppedEvents_{0};
static std::atomic<uint16_t> visitorMtu_{23};
static std::atomic<uint8_t>  uiEvents_{0};

uint8_t takeUiEvents() { return uiEvents_.exchange(0); }

// update()-side state (scan task only)
static uint32_t connectMs_    = 0;
static int      visitEvents_  = 0;
static bool     kicked_       = false;
static int      visitReads_ = 0, visitWrites_ = 0, visitSubs_ = 0;
static uint32_t visitStartMs_ = 0;
static int32_t  firstActionMs_ = -1;
static uint32_t lastActionMs_ = 0;
static int      slowGaps_     = 0;

static std::atomic<bool> restartAdvertising_{false};

static portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
static Stats        stats_;

// Scanner tracking
static constexpr uint8_t MAX_SCANNERS = 64;
static constexpr uint32_t ACTIVE_WINDOW_MS = 10000;

struct ScannerEntry {
    char addr[18] = {};
    uint32_t lastSeenMs = 0;
};

static ScannerEntry scanners_[MAX_SCANNERS] = {};
static uint8_t scannerAddrCount_ = 0;

// Five-second rolling scan-rate window
struct ScanRateBucket {
    uint32_t second = UINT32_MAX;
    uint32_t count = 0;
};

static ScanRateBucket scanRateBuckets_[5] = {};

static void push(Event ev) {
    ev.ms = millis();
    if (!queue_ || xQueueSend(queue_, &ev, 0) != pdTRUE) {
        droppedEvents_.fetch_add(1, std::memory_order_relaxed);
    }
}

static ChrId idOf(NimBLECharacteristic* c) {
    if (c == disChr_)     return ChrId::DeviceInfo;
    if (c == modelChr_)   return ChrId::Model;
    if (c == msgChr_)     return ChrId::Message;
    if (c == noteChr_)    return ChrId::Note;
    if (c == notifyChr_)  return ChrId::Notify;
    if (c == batteryChr_) return ChrId::Battery;
    if (c == controlChr_) return ChrId::Control;
    return ChrId::Other;
}

static const char* chrName(const Event& ev) {
    if (ev.chr == ChrId::Other && ev.chrLabel[0]) return ev.chrLabel;
    switch (ev.chr) {
        case ChrId::DeviceInfo:  return "manufacturer";
        case ChrId::Model:       return "model";
        case ChrId::Message:     return "message";
        case ChrId::Note:        return "note";
        case ChrId::Notify:      return "notify";
        case ChrId::Battery:     return "battery";
        case ChrId::Control:     return "control point";
        default:                 return "other";
    }
}

class AdvCb : public NimBLEExtAdvertisingCallbacks {
    void onScanRequest(
        NimBLEExtAdvertising* pAdv,
        uint8_t instId,
        NimBLEAddress addr
    ) override {
        // Only track discovery requests for instance 0
        // if (instId != 0) return;

        Event ev{};
        ev.type = EvType::ScanRequest;

        // Store scanner address
        const std::string address = addr.toString();
        strncpy(ev.addr, address.c_str(), sizeof(ev.addr) - 1);
        ev.addr[sizeof(ev.addr) - 1] = '\0';
        ev.addrType = addr.getType();
        push(ev);
    }
};

static AdvCb advCb_;

// ── NimBLE callbacks (host task!) ──────────────────────────────────────────
class ServerCb : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* server, NimBLEConnInfo& info) override {
        const uint16_t h = info.getConnHandle();
        uint16_t expected = NO_CONN;
        liveConns_.fetch_add(1);

        if (!visitor_.compare_exchange_strong(expected, h)) {
            server->disconnect(h);          // only one visitor at a time
            return;
        }
        visitorMtu_.store(info.getMTU());

        Event ev{};
        ev.type = EvType::Connect;
        ev.connHandle = h;
        ev.addrType = info.getAddress().getType();
        strncpy(ev.addr, info.getAddress().toString().c_str(), sizeof(ev.addr) - 1);
        push(ev);
    }

    void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int reason) override {
        liveConns_.fetch_sub(1);
        const uint16_t h = info.getConnHandle();
        if (visitor_.load() != h) return;   // a rejected extra connection

        Event ev{};
        ev.type = EvType::Disconnect;
        ev.connHandle = h;
        ev.reason = reason;
        strncpy(ev.addr, info.getAddress().toString().c_str(), sizeof(ev.addr) - 1);
        ev.mtu      = visitorMtu_.load();
        ev.interval = info.getConnInterval();
        ev.latency  = info.getConnLatency();
        ev.timeout  = info.getConnTimeout();
        push(ev);

        uint16_t expected = h;
        if (visitor_.compare_exchange_strong(expected, NO_CONN)) {
            restartAdvertising_.store(true, std::memory_order_relaxed);
        }
    }

    void onMTUChange(uint16_t mtu, NimBLEConnInfo& info) override {
        if (visitor_.load() == info.getConnHandle()) visitorMtu_.store(mtu);
    }

    void onAuthenticationComplete(NimBLEConnInfo& info) override {
        if (visitor_.load() == info.getConnHandle())
            pairState_.store(info.isEncrypted() ? 1 : 0);
    }
};

class ChrCb : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
        if (visitor_.load() != info.getConnHandle()) return;
        Event ev{};
        ev.type = EvType::Read;
        ev.chr  = idOf(c);
        if (const char* label = profileManager_.characteristicName(c))
            strlcpy(ev.chrLabel, label, sizeof(ev.chrLabel));
        ev.connHandle = info.getConnHandle();
        push(ev);
    }

    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
        if (visitor_.load() != info.getConnHandle()) return;
        Event ev{};
        ev.type = EvType::Write;
        ev.chr  = idOf(c);
        if (const char* label = profileManager_.characteristicName(c))
            strlcpy(ev.chrLabel, label, sizeof(ev.chrLabel));
        ev.connHandle = info.getConnHandle();

        // Confidential inputs (e.g. lock PIN/configuration) are never copied
        // into the event queue and therefore cannot reach the log.
        ev.redacted = profileManager_.redactWrite(c);
        if (ev.redacted) {
            // Read only the length, then clear NimBLE's characteristic value.
            // The PIN/configuration payload is never copied into our queue.
            const size_t valueLen = c->getValue().size();
            ev.originalLen = valueLen > 0xFFFF
                ? 0xFFFF : static_cast<uint16_t>(valueLen);
            c->setValue("");
        } else {
            const auto v = c->getValue();
            ev.originalLen = v.size() > 0xFFFF
                ? 0xFFFF : static_cast<uint16_t>(v.size());
            const size_t n = v.size() < MAX_WRITE_BYTES
                ? v.size() : MAX_WRITE_BYTES;
            if (n > 0) memcpy(ev.data, v.data(), n);
            ev.len = static_cast<uint8_t>(n);
        }
        push(ev);
    }

    void onSubscribe(NimBLECharacteristic* c, NimBLEConnInfo& info, uint16_t subValue) override {
        if (visitor_.load() != info.getConnHandle() || subValue == 0) return;
        Event ev{};
        ev.type = EvType::Subscribe;
        ev.chr  = idOf(c);
        if (const char* label = profileManager_.characteristicName(c))
            strlcpy(ev.chrLabel, label, sizeof(ev.chrLabel));
        ev.connHandle = info.getConnHandle();
        push(ev);
    }
};

static ServerCb serverCb_;
static ChrCb    chrCb_;

// ── Server setup (once) ────────────────────────────────────────────────────
static void buildServerOnce() {
    if (built_) return;

    queue_  = xQueueCreate(16, sizeof(Event));
    server_ = NimBLEDevice::createServer();
    server_->setCallbacks(&serverCb_, false);

    // Device Information Service (0x180A), values are set in applyProfile()
    NimBLEService* dis = server_->createService("180A");

    disChr_ = dis->createCharacteristic("2A29", NIMBLE_PROPERTY::READ);   // manufacturer name
    disChr_->setCallbacks(&chrCb_);

    modelChr_ = dis->createCharacteristic("2A24", NIMBLE_PROPERTY::READ);
    modelChr_->setCallbacks(&chrCb_);

    NimBLEService* bat = server_->createService("180F");
    batteryChr_ = bat->createCharacteristic("2A19", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    batteryChr_->setCallbacks(&chrCb_);

    // GhostBLE service
    NimBLEService* svc = server_->createService(SVC_UUID);
    ghostSvc_ = svc;

    msgChr_ = svc->createCharacteristic(CHR_MSG_UUID, NIMBLE_PROPERTY::READ);
    msgChr_->setValue(MESSAGE_TEXT);
    msgChr_->setCallbacks(&chrCb_);

    noteChr_ = svc->createCharacteristic(CHR_NOTE_UUID,
                                         NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE);
    noteChr_->setValue("Write a note, GhostBLE logs it.");
    noteChr_->setCallbacks(&chrCb_);

    notifyChr_ = svc->createCharacteristic(CHR_NOTIFY_UUID,
                                           NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    notifyChr_->setValue(NOTIFY_TEXT);
    notifyChr_->setCallbacks(&chrCb_);

    controlChr_ = svc->createCharacteristic("47485354-0005-4000-8000-000000000001",
                                            NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);

    controlChr_->setCallbacks(&chrCb_);

    built_ = true;
}

// Swap the profile service if needed and set all profile values
static bool applyProfile() {
    // Rebuild the selected profile service only while advertising is stopped.
    if (!profileManager_.begin(server_, &chrCb_)) {
        logForce(LOG_HONEYPOT, "[HP] profile manager initialization FAILED");
        return false;
    }

    const Profile& p = PROFILES[static_cast<uint8_t>(profileManager_.activeType())];

    battery_ = p.battery;
    batteryChr_->setValue(&battery_, 1);

    if (stealth_ != ghostHidden_) {
        if (stealth_) {
            if (!server_->start()) return false;   // erst registrieren, dann verstecken
            server_->removeService(ghostSvc_, false);
        } else {
            server_->addService(ghostSvc_);
        }
        ghostHidden_ = stealth_;
    }

    disChr_->setValue(devMaker());
    modelChr_->setValue(devName());

    if (!server_->start()) return false;     // baut die GATT-Tabelle bei Änderungen neu

    NimBLEDevice::setDeviceName(devName());

    ble_svc_gap_device_appearance_set(p.appearance);
    return true;
}

// Update the active profile and common battery characteristic.
static void updateProfileValues() {
    profileManager_.update(millis());

    static uint32_t lastBat = 0;
    if (millis() - lastBat > 180000 && battery_ > 5) {
        lastBat = millis();
        battery_--;
        batteryChr_->setValue(&battery_, 1);
        batteryChr_->notify();
    }
}

// Version-sensitive part (see note at the top)
static bool startAdvertising() {
    NimBLEExtAdvertising* adv = NimBLEDevice::getAdvertising();

    adv->setCallbacks(&advCb_);

    // Configure advertising instances only once.
    if (!advertisingConfigured_) {
        adv->removeInstance(0);
        adv->removeInstance(1);

        NimBLEExtAdvertisement discovery;
        discovery.setName("Unknown");
        discovery.setScannable(true);
        discovery.setConnectable(false);
        discovery.enableScanRequestCallback(true);

        NimBLEExtAdvertisement honeypot;
        honeypot.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
        honeypot.setName(devName());
        if (stealth_) {
            uint64_t mac = ((uint64_t)esp_random() << 32) | esp_random();
            mac = (mac & 0xFFFFFFFFFFFFULL) | 0xC00000000000ULL;   // random static
            honeypot.setAddress(NimBLEAddress(mac, BLE_ADDR_RANDOM));
        }
        honeypot.setAppearance(PROFILES[static_cast<uint8_t>(profileManager_.activeType())].appearance);
        honeypot.setLegacyAdvertising(true);
        honeypot.setConnectable(true);
        honeypot.setScannable(true);
        honeypot.enableScanRequestCallback(true);

        NimBLEExtAdvertisement honeypotScanResponse;
        honeypotScanResponse.setCompleteServices(NimBLEUUID(SVC_UUID));

        bool discoveryConfigured = 
            adv->setInstanceData(0, discovery);

        bool honeypotConfigured =
            adv->setInstanceData(1, honeypot);

        bool scanResponseConfigured = 
            adv->setScanResponseData(1, honeypotScanResponse);

        if (!discoveryConfigured ||
            !honeypotConfigured ||
            !scanResponseConfigured) {
            logForce(LOG_HONEYPOT, "[HP] Advertising configuration FAILED");
            return false;
        }
        advertisingConfigured_ = true;

        logForce(LOG_HONEYPOT, "[HP] Advertising configuration SUCCESS");
    }

    // Restart existing instances without clearing their configuration.
    bool discoveryStarted = adv->start(0);
    bool honeypotStarted = adv->start(1);

    logForce(LOG_HONEYPOT,
        String("[HP] Discovery: ") +
        (discoveryStarted ? "STARTED" : "FAILED"));

    logForce(LOG_HONEYPOT,
        String("[HP] Honeypot: ") +
        (honeypotStarted ? "STARTED" : "FAILED"));

    return discoveryStarted && honeypotStarted;
}

// ── Logging helpers ────────────────────────────────────────────────────────
static String ts() { return String(millis() / 1000) + "s"; }

static String printable(const uint8_t* d, size_t n) {
    String s;
    for (size_t i = 0; i < n; i++) s += (d[i] >= 32 && d[i] < 127) ? (char)d[i] : '.';
    return s;
}

static void logLine(const String& s) {
    logForce(LOG_HONEYPOT, "[HP] " + ts() + " " + s);
}

static const char* addrKind(const Event& ev) {
    if (ev.addrType == BLE_ADDR_PUBLIC || ev.addrType == BLE_ADDR_PUBLIC_ID) return "public";
    switch (strtol(ev.addr, nullptr, 16) >> 6) {   // oberste 2 Bit
        case 3:  return "random static";
        case 1:  return "private resolvable";
        case 0:  return "private non-resolvable";
        default: return "unknown";
    }
}

static void readDeviceInfo(
    NimBLEClient* client,
    const char* uuid,
    const char* label
) {
    NimBLERemoteService* service =
        client->getService("180A");

    if (!service) return;

    NimBLERemoteCharacteristic* chr =
        service->getCharacteristic(uuid);

    if (!chr) return;

    NimBLEAttValue value = chr->readValue();

    if (value.size() > 0) {
        logLine(
            String("DEVICE ") + label + ": " +
            String(value.c_str())
        );
    }
}

static void probeVisitor(uint16_t h) {
    NimBLEClient* client = server_->getClient(h);   // uses the existing connection
    if (!client) return;
    NimBLERemoteService* gap = client->getService("1800");
    if (!gap) {
        logLine("DEVICE GAP service: not available");
        return;
    }
    NimBLERemoteCharacteristic* nameChr = gap->getCharacteristic("2A00");
    if (nameChr) {
        NimBLEAttValue nameValue = nameChr->readValue();
        if (nameValue.size() > 0) {
            logLine("DEVICE name: " + String(nameValue.c_str()));
        }
    }
    NimBLERemoteCharacteristic* chr = gap->getCharacteristic("2A01");
    NimBLEAttValue v;
    if (chr) v = chr->readValue();
    if (v.size() < 2) { logLine("DEVICE category: not available"); return; }
    const uint16_t a = v.data()[0] | (v.data()[1] << 8);
    logLine("DEVICE category: " + getAppearanceName(a) + " (0x" + String(a, HEX) + ")");

    // Device Information Service (0x180A)
    readDeviceInfo(client, "2A29", "manufacturer");
    readDeviceInfo(client, "2A24", "model");
    readDeviceInfo(client, "2A25", "serial");
    readDeviceInfo(client, "2A26", "firmware");
    readDeviceInfo(client, "2A27", "hardware");
    readDeviceInfo(client, "2A28", "software");
}

static void handle(const Event& ev) {
    const uint32_t now = millis();

    switch (ev.type) {
        case EvType::Connect: {
            connectMs_   = now;
            visitEvents_ = 0;
            lastActionMs_ = ev.ms;
            slowGaps_     = 0;
            kicked_      = false;
            portENTER_CRITICAL(&mux_);
            stats_.connections++;
            stats_.connected        = true;
            stats_.connectedSinceMs = now;
            stats_.lastEventMs      = now;
            strncpy(stats_.lastAddr, ev.addr, sizeof(stats_.lastAddr) - 1);
            portEXIT_CRITICAL(&mux_);
            logLine(String("CONNECT ") + ev.addr + " (" + addrKind(ev) + ")");
            visitReads_ = visitWrites_ = visitSubs_ = 0;
            visitStartMs_  = ev.ms;
            firstActionMs_ = -1;
            probed_ = false;
            uiEvents_.fetch_or(UI_CONNECT);
            return;
        }
        case EvType::Disconnect: {
            const uint32_t dur = (now - connectMs_) / 1000;
            portENTER_CRITICAL(&mux_);
            stats_.connected   = false;
            stats_.lastEventMs = now;
            portEXIT_CRITICAL(&mux_);
            logLine(String("DISCONNECT ") + ev.addr + " reason=0x" + String(ev.reason, HEX) + " after " + String(dur) + "s");
            logLine("PARAMS mtu=" + String(ev.mtu) +
                    " interval=" + String(ev.interval * 1.25f) + "ms" +
                    " latency=" + String(ev.latency) +
                    " timeout=" + String(ev.timeout * 10) + "ms");

            const char* verdict = visitWrites_ ? "writer"
                                : visitSubs_   ? "subscriber"
                                : visitReads_  ? "reader"
                                :                "connect only";
            logLine(String("VERDICT ") + verdict +
                    " r=" + visitReads_ + " w=" + visitWrites_ + " s=" + visitSubs_ +
                    " first=" + (firstActionMs_ < 0 ? String("-") : String(firstActionMs_) + "ms"));
            if (noteChr_) noteChr_->setValue("Write a note, GhostBLE logs it.");

            if (firstActionMs_ >= 0)
                logLine(slowGaps_ > 0 ? "PACE manual steps likely" : "PACE burst only, likely automated");

            uiEvents_.fetch_or(UI_REFRESH);
            kicked_ = true;
            probed_ = true;
            return;
        }
        case EvType::ScanRequest: {
            bool isNew = false;
            const uint32_t currentSecond = now / 1000;
            const uint8_t bucketIndex = currentSecond % 5;

            portENTER_CRITICAL(&mux_);
            stats_.scanRequests++;

            if (scanRateBuckets_[bucketIndex].second != currentSecond) {
                scanRateBuckets_[bucketIndex].second = currentSecond;
                scanRateBuckets_[bucketIndex].count = 0;
            }
            scanRateBuckets_[bucketIndex].count++;

            int found = -1;
            for (uint8_t i = 0; i < scannerAddrCount_; i++) {
                if (strcmp(scanners_[i].addr, ev.addr) == 0) {
                    found = i;
                    break;
                }
            }

            if (found >= 0) {
                scanners_[found].lastSeenMs = now;
            } else if (scannerAddrCount_ < MAX_SCANNERS) {
                strlcpy(scanners_[scannerAddrCount_].addr, ev.addr,
                        sizeof(scanners_[0].addr));
                scanners_[scannerAddrCount_].lastSeenMs = now;
                scannerAddrCount_++;
                stats_.uniqueScanners = scannerAddrCount_;
                isNew = true;
            }

            stats_.lastEventMs = now;
            portEXIT_CRITICAL(&mux_);

            if (isNew) {
                logLine(String("NEW SCANNER ") + ev.addr + " (" + addrKind(ev) + ")");
                uiEvents_.fetch_or(UI_NEW);
            }
            uiEvents_.fetch_or(UI_REFRESH);
            return;
        }
        default:
            break;   // read / write / subscribe are handled below
    }

    // read / write / subscribe: count always, log only below the flood limit
    portENTER_CRITICAL(&mux_);
    if (ev.type == EvType::Read)           stats_.reads++;
    else if (ev.type == EvType::Write)     stats_.writes++;
    else if (ev.type == EvType::Subscribe) stats_.subscribes++;
    stats_.lastEventMs = now;
    portEXIT_CRITICAL(&mux_);

    if (firstActionMs_ < 0) firstActionMs_ = ev.ms - visitStartMs_;
    if (ev.ms - lastActionMs_ > 1500) slowGaps_++;
    lastActionMs_ = ev.ms;
    if (ev.type == EvType::Read)      visitReads_++;
    if (ev.type == EvType::Subscribe) visitSubs_++;
    if (ev.type == EvType::Write && ++visitWrites_ == 1) {
        uiEvents_.fetch_or(UI_WRITE);
    }
    uiEvents_.fetch_or(UI_REFRESH);

    if (++visitEvents_ > MAX_EVENTS_PER_VISIT) return;

    if (ev.type == EvType::Read) {
        logLine(String("READ ") + chrName(ev));
    } else if (ev.type == EvType::Write) {
        if (ev.redacted) {
            logLine(String("WRITE ") + chrName(ev) +
                    " len=" + String(ev.originalLen) + " [REDACTED]");
        } else {
            // The written bytes are untrusted data: log printable characters only.
            logLine(String("WRITE ") + chrName(ev) +
                    " len=" + String(ev.originalLen) +
                    " stored=" + String(ev.len) +
                    " \"" + printable(ev.data, ev.len) + "\"");
            String hex;
            for (uint8_t i = 0; i < ev.len; i++) {
                char b[4];
                snprintf(b, sizeof(b), "%02X ", ev.data[i]);
                hex += b;
            }
            logLine("HEX " + hex);
        }
    } else if (ev.type == EvType::Subscribe) {
        logLine(String("SUBSCRIBE ") + chrName(ev));
        if (ev.chr == ChrId::Notify && notifyChr_) {   // greet the subscriber once
            notifyChr_->setValue(NOTIFY_TEXT);
            notifyChr_->notify();
        }
    }
}

static void drain() {
    Event ev;
    while (queue_ && xQueueReceive(queue_, &ev, 0) == pdTRUE) handle(ev);
}

// ── Public API ─────────────────────────────────────────────────────────────
bool begin() {
    if (running_.load()) return true;
    advertisingConfigured_ = false; 
    restartAdvertising_.store(false, std::memory_order_relaxed);

    NimBLEDevice::getScan()->stop();         // the scanner must not run now
    buildServerOnce();
    if (!server_ || !queue_ || !built_) return false;

    oldName_ = ble_svc_gap_device_name();
    if (!applyProfile()) {
        logLine("GATT server failed to start");
        NimBLEDevice::setDeviceName(oldName_);
        return false;
    }

    xQueueReset(queue_);
    kicked_ = true;
    visitor_.store(NO_CONN);
    liveConns_.store(0);
    droppedEvents_.store(0, std::memory_order_relaxed);
    portENTER_CRITICAL(&mux_);
    stats_ = Stats{};
    scannerAddrCount_ = 0;
    memset(scanners_, 0, sizeof(scanners_));
    memset(scanRateBuckets_, 0xFF, sizeof(scanRateBuckets_));
    portEXIT_CRITICAL(&mux_);

    logForce(LOG_HONEYPOT, "\n");

    if (!startAdvertising()) {
        logLine("advertising failed to start");
        NimBLEDevice::setDeviceName(oldName_);
        return false;
    }
    running_.store(true);
    logLine(String("===== HONEYPOT START (") + profileManager_.activeName() + ") =====");

    return true;
}

void end() {
    if (!running_.exchange(false)) return;

    NimBLEDevice::getAdvertising()->stop(0);
    NimBLEDevice::getAdvertising()->stop(1);

    const uint16_t h = visitor_.load();
    if (h != NO_CONN && server_) server_->disconnect(h);

    // give the disconnect callback a moment, then flush the queue
    for (int i = 0; i < 10 && visitor_.load() != NO_CONN; i++) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    drain();

    const Stats s = getStats();

    logLine(String("===== HONEYPOT STOP: ") +
            String(s.connections) + " visit(s), " +
            String(s.reads) + " read(s), " +
            String(s.writes) + " write(s), " +
            String(s.subscribes) + " subscribe(s), " +
            String(s.droppedEvents) + " dropped event(s) =====");

    NimBLEDevice::setDeviceName(oldName_);
}

void update() {
    if (!running_.load()) return;
    drain();
    updateProfileValues();

    const int p = pairState_.exchange(-1);
    if (p >= 0) logLine(p ? "PAIRING completed (encrypted)" : "PAIRING failed");

    if (running_.load(std::memory_order_relaxed) &&
        restartAdvertising_.exchange(false, std::memory_order_relaxed)) {

        logLine("visitor disconnected - restarting advertising");

        if (!startAdvertising()) {
            logLine("WARNING: advertising restart failed");
        }
    }

    const uint16_t v = visitor_.load();
    if (v != NO_CONN && !probed_ && millis() - connectMs_ > 1000) {
        probed_ = true;
        int8_t rssi = 0;
        if (ble_gap_conn_rssi(v, &rssi) == 0) logLine("RSSI " + String(rssi) + " dBm");
        probeVisitor(v);
    }

    // Limit the length of a visit
    const uint16_t h = visitor_.load();
    if (h != NO_CONN && !kicked_ && (millis() - connectMs_) > MAX_VISIT_MS && server_) {
        kicked_ = true;
        logLine("visit limit reached, disconnecting");
        server_->disconnect(h);
    }
}

bool isRunning() { return running_.load(); }

const char* currentProfile() {
    return profileManager_.activeName();
}

const char* nextProfile() {
    if (!running_.load()) {
        profileManager_.next();
        advertisingConfigured_ = false; // Advertising beim nächsten Start neu aufbauen
    }
    return profileManager_.activeName();
}

Stats getStats() {
    Stats copy;
    const uint32_t now = millis();
    const uint32_t currentSecond = now / 1000;

    portENTER_CRITICAL(&mux_);

    copy = stats_;

    // Count scanners active within the last 10 seconds
    copy.activeScanners = 0;

    for (uint8_t i = 0; i < scannerAddrCount_; i++) {
        if (now - scanners_[i].lastSeenMs <= ACTIVE_WINDOW_MS) {
            copy.activeScanners++;
        }
    }

    // Calculate average scan requests per second over 5 seconds
    uint32_t requests = 0;

    for (uint8_t i = 0; i < 5; i++) {
        if (scanRateBuckets_[i].second != UINT32_MAX &&
            currentSecond - scanRateBuckets_[i].second < 5) {
            requests += scanRateBuckets_[i].count;
        }
    }

    copy.scanRate = requests / 5;

    portEXIT_CRITICAL(&mux_);

    copy.droppedEvents = droppedEvents_.load(std::memory_order_relaxed);

    return copy;
}

}  // namespace Honeypot
