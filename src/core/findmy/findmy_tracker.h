#pragma once
// Reine C++-Logik für das Find-My-Tracking (ohne Arduino/NimBLE), testbar per `pio test -e native`.
// Ziel im Projekt: src/core/findmy/findmy_tracker.h
//
// Hintergrund: scanForDevices() verwirft jede bereits gesehene MAC schon in parseDeviceInfo()
// (registry.isNewDevice). Der RssiTracker bekam dadurch pro Tracker nur EINEN Messwert und konnte
// nie „nähert sich" melden. Diese Klasse wird VOR dem Dedup aufgerufen und führt Buch über Sichtungen.

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace ghostble {
namespace findmy {

// Offline-Finding-Advertisement (Apple Continuity Typ 0x12), Manufacturer Data inkl. Company-ID:
//   [0..1] 4C 00 | [2] 0x12 | [3] 0x19 (Länge) | [4] Status | [5..26] Public Key (22 Byte) | [27] Key-Bits | [28] Hint
// Das Status-Byte kann sich ändern und gehört deshalb NICHT zur Identität.
constexpr size_t kKeyOffset = 5;
constexpr size_t kKeyLen = 22;

inline bool extractKey(const std::string& mfg, std::string& keyOut) {
  if (mfg.size() < kKeyOffset + kKeyLen) return false;
  static const char* kHex = "0123456789ABCDEF";
  keyOut.clear();
  keyOut.reserve(kKeyLen * 2);
  for (size_t i = 0; i < kKeyLen; ++i) {
    const uint8_t b = static_cast<uint8_t>(mfg[kKeyOffset + i]);
    keyOut += kHex[b >> 4];
    keyOut += kHex[b & 0x0F];
  }
  return true;
}

struct Observation {
  bool known;        // dieser Schlüssel wurde schon früher gesehen
  uint16_t samples;  // Anzahl Sichtungen inkl. dieser
  uint32_t spanMs;   // Zeit seit der ersten Sichtung
};

class TrackBook {
 public:
  explicit TrackBook(size_t maxTracks = 32, uint16_t minSamples = 3,
                     uint32_t minSpanMs = 30000, uint32_t cooldownMs = 120000)
      : max_(maxTracks), minSamples_(minSamples), minSpanMs_(minSpanMs), cooldownMs_(cooldownMs) {}

  // Für jede Sichtung aufrufen (vor dem Dedup des Scanners). Zeitdifferenzen sind überlaufsicher (uint32).
  Observation observe(const std::string& key, uint32_t nowMs) {
    auto it = tracks_.find(key);
    if (it == tracks_.end()) {
      if (tracks_.size() >= max_) evictOldest();
      Track t;
      t.firstMs = t.lastMs = nowMs;
      t.samples = 1;
      tracks_.emplace(key, t);
      return {false, 1, 0};
    }
    Track& t = it->second;
    if (t.samples < 0xFFFF) ++t.samples;
    t.lastMs = nowMs;
    return {true, t.samples, static_cast<uint32_t>(nowMs - t.firstMs)};
  }

  // „Nähert sich"-Alarm erst nach genug Messpunkten über genug Zeit, und danach mit Pause.
  bool alertAllowed(const std::string& key, uint32_t nowMs) const {
    auto it = tracks_.find(key);
    if (it == tracks_.end()) return false;
    const Track& t = it->second;
    if (t.samples < minSamples_) return false;
    if (static_cast<uint32_t>(nowMs - t.firstMs) < minSpanMs_) return false;
    return !t.alerted || static_cast<uint32_t>(nowMs - t.lastAlertMs) >= cooldownMs_;
  }

  void markAlerted(const std::string& key, uint32_t nowMs) {
    auto it = tracks_.find(key);
    if (it == tracks_.end()) return;
    it->second.alerted = true;
    it->second.lastAlertMs = nowMs;
  }

  size_t size() const { return tracks_.size(); }
  void clear() { tracks_.clear(); }

 private:
  struct Track {
    uint32_t firstMs = 0;
    uint32_t lastMs = 0;
    uint32_t lastAlertMs = 0;
    uint16_t samples = 0;
    bool alerted = false;
  };

  // Verdrängt den am längsten nicht gesehenen Track (Speicher bleibt begrenzt).
  void evictOldest() {
    auto victim = tracks_.begin();
    for (auto it = tracks_.begin(); it != tracks_.end(); ++it) {
      if (it->second.lastMs < victim->second.lastMs) victim = it;  // einfache Näherung, ohne Wrap-Behandlung
    }
    if (victim != tracks_.end()) tracks_.erase(victim);
  }

  size_t max_;
  uint16_t minSamples_;
  uint32_t minSpanMs_;
  uint32_t cooldownMs_;
  std::unordered_map<std::string, Track> tracks_;
};

}  // namespace findmy
}  // namespace ghostble
