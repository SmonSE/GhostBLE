<h1 align="center">
  <img src="./logoConverter/GhostBLE_V2_banner.png" width="1000" valign="middle">
</h1>

**A BLE privacy scanner (and LoRa scanner) for M5Stack devices**

GhostBLE discovers nearby Bluetooth Low Energy devices, analyzes their privacy posture, and flags potential security concerns. Built for security researchers, ethical hackers, and reverse engineers exploring BLE protocols, as well as tinkerers and educators interested in device fingerprinting, GATT service analysis, and wireless reconnaissance. On a Cardputer ADV with a LoRa cap it can also switch to a LoRa scanner mode.

A friendly mascot named **NibBLEs** guides you through the scanning process on the built-in display.

![](logoConverter/rawConverter/anyone_here.png)    ![](logoConverter/rawConverter/thugLife.png)    ![](logoConverter/rawConverter/jbl_headphone.png)

> [!WARNING]
> GhostBLE is intended for legal and authorized security testing, education, and privacy research only. Use of this software for any malicious or unauthorized activities is strictly prohibited. The developers assume no liability for misuse. Use at your own risk.

---

## BLE Privacy Awareness — Do's & Don'ts

BLE advertising can be read by anyone nearby — no pairing, no authentication,
no permission needed. GhostBLE exists to find these leaks; here's how to fix
your own.

### BLE Don'ts
- Don't put your **real name**, **address**, or **function** in a device name
  (e.g. "Garage Door", "John's Front Door Lock").
- Don't leave **vehicle license plates** or **owner names** in your car's BLE
  name — during testing, a Tesla was found broadcasting its owner's full name
  *and* license plate in plain text.
- Don't keep factory-default names on smart home / IoT devices.
- Don't assume "nobody's scanning" — any phone with a free app (nRF Connect,
  LightBlue) sees exactly what GhostBLE sees.

### BLE Do's
- Use a **generic, non-identifying** device name ("Device 42", not "Anna's Car").
- Turn Bluetooth **off** when not in use.
- Change your phone's Bluetooth name manually:
  - **Android:** Settings → Bluetooth → Device name
  - **iOS:** Settings → General → About → Name
- **Scan your own environment** periodically — devices you own may be leaking
  more than you think.
- Keep IoT firmware updated and change default pairing PINs where possible.

### Why it matters
BLE advertising needs no connection to be read. A name is often the easiest,
most overlooked privacy leak in daily life.

---

## Quick Start

1. Flash the firmware (see [Building & Flashing](#building--flashing))
2. Insert a **microSD card** (required on Cardputer for logging and XP)
3. Power on — NibBLEs greets you on the display
4. **Long press BtnG0** (1 second) to start scanning
5. Watch devices appear on the display and in the logs
6. Press **M** (Cardputer) or long press **BtnB** (M5StickS3) to open the [settings menu](#settings-menu)

---

## Supported Hardware

| Device | Platform | Display | Keyboard | SD Card | LoRa scanner |
|--------|----------|---------|----------|---------|--------------|
| **M5Stack Cardputer ADV** | ESP32-S3 | 240×135 LCD | Yes | Yes | With LoRa cap |
| **M5Stack Cardputer** | ESP32-S3 | 240×135 LCD | Yes | Yes | — |
| **M5StickS3** | ESP32-S3 | 240×135 LCD | No (2 buttons) | External (see wiring) | — |

All devices support BLE scanning, GATT connections and GPS wardriving. The Cardputer adds keyboard controls, SD card logging, XP persistence, and screenshot capture. The LoRa scanner needs the LoRa cap.

### 3D printed Cardputer & M5Stick S3 cases
- [M5 Stack Cardputer ADV Hardcase LoRa Cap](https://makerworld.com/de/models/1810263)
- [M5 Cardputer Gaming Case – Gameboy Edition](https://makerworld.com/de/models/2417770)
- [M5Stick S3 SD-Card Expansion Case](https://makerworld.com/de/models/2834473)
- [M5Stick S3 - Minimalist Case](https://makerworld.com/de/models/2826069)
- [M5Stick S3 Backpack Case](https://makerworld.com/de/models/2905806)

---

## Features

### BLE Scanning & Analysis

- **Passive BLE scanning** — discovers nearby devices with signal strength (RSSI) and estimated distance
- **Scan modes** — cycle through **FOCUS / BAL / AGGR** (key `S`) to trade range against connect attempts and cycle time
- **Research mode** — switches to active scanning (scan requests) for more aggressive fingerprinting (key `R`)
- **Strongest first** — each scan cycle processes the devices with the best signal first, so nearby devices are not stuck behind distant ones
- **Duplicate suppression** — a registry of seen MACs plus soft fingerprints handles devices with rotating MAC addresses
- **Device info extraction** — retrieves names, service UUIDs, manufacturer data, appearance and TX power
- **GATT connections** — connects to devices and reads standard BLE services (Device Info, Battery, Heart Rate, Temperature, Generic Access, Current Time, TX Power, Immediate Alert, Link Loss). The reason for every failed connect (timeout, rejected, not connectable) is written to the log
- **Skip Apple GATT** — optional setting that skips connecting to Apple devices (see [Settings menu](#settings-menu))
- **Notification capture** — subscribes to notifiable characteristics and decodes live sensor data (Heart Rate, SpO2, Temperature, CSC, RSC, Glucose, Battery)
- **Advertisement interval fingerprinting** — measures time between advertisements for passive device-class identification
- **Apple model resolution** — maps model identifiers read via GATT (e.g. `iPhone17,3`) to marketing names

### Beacon Detection

- **iBeacon** — parses UUID, major, minor, TX power and estimates distance
- **Eddystone** — decodes all four frame types:
  - **UID** — 16-byte namespace + instance identifier
  - **URL** — leaks raw URLs (internal hostnames, asset tracker URLs)
  - **TLM** — telemetry data (battery voltage, temperature, uptime)
  - **EID** — ephemeral rotating ID (privacy-aware device)

### Privacy Heuristics

- **Rotating MAC detection** — flags devices using Resolvable Private Addresses (RPA)
- **Cleartext detection** — flags devices leaking unencrypted identifiers
- **Personal name detection** — recognizes owner names in device names ("iPhone von Anna", "Anna's iPhone", "S36 Ultra from Jens") for several languages
- **Exposure classification** — rates devices into tiers (None, Passive, Active, Consent) with a privacy score
- **Live sensor data streaming** — flags devices broadcasting sensor data without authentication

### Security Analysis

- Analyzes writable **BLE characteristics** and access permissions
- Enumerates **DFU** and **UART** services for protocol inspection and diagnostics
- Checks for **encryption** on sensitive services
- Builds **device fingerprints** from advertised UUIDs and GATT profiles
- **Pairing / bonding state detection** — distinguishes open from bonded devices via ATT error codes

### Tracker Detection

GhostBLE detects **Apple Find My** and **Google Find My Device** trackers and adds them to the **Suspicious Devices** list.

- **Apple Find My** — recognizes the Find My advertisement (including offline-finding mode) and decodes its payload. The partial public key is used as a stable identity across MAC rotation. GhostBLE cannot tell an AirTag from other Find My accessories (AirPods case, Chipolo, Pebblebee, ...), because Apple designs them to look identical in BLE advertising.
- **Google Find My Device Network (FMDN)** — recognizes trackers such as Moto Tag, Chipolo or Novoo by their Eddystone frame (`0xFEAA`). A tracker in *unwanted tracking mode* (separated from its owner) is flagged with a higher priority.
- **Approach detection** — the RSSI of each tracker is smoothed and compared over time. A tracker that keeps getting closer triggers an *APPROACHING — possible stalking pattern* alert with sound and speech bubble.

For supported trackers, GhostBLE provides a user-controlled **Safety Response**:

- **SEARCH** — locate the tracker using the live RSSI-based Finder Mode
- **SOUND** — attempt to trigger the tracker's built-in sound to help locate it
- **CANCEL** — return without interacting with the device

This feature is intended for **privacy research, anti-stalking research, and locating potentially unwanted tracking devices**. The implementation is unofficial and based on publicly available research and reverse-engineering of the relevant BLE protocols. GhostBLE is not affiliated with or endorsed by Apple or Google.

### Manufacturer & Device Identification

The **Manufacturer Parser** uses a large database of Bluetooth company identifiers, so scan results show meaningful names instead of generic `Unknown` entries. This improves device fingerprinting and makes logs and security analysis more useful when investigating unknown devices.

GhostBLE decodes manufacturer data for Apple, Google, Samsung, Epson, and more, and parses **iBeacon** advertisements (UUID, major, minor, TX power, distance).

### Parsers

- **Manufacturer parser** — expanded database of Bluetooth company identifiers and manufacturer information
- **Member Service parser** — 100+ member service UUIDs (Section 3.11): Apple, Google, Samsung, Tesla, Xiaomi, Huawei, Garmin, Polar, Bose, Sennheiser, Medtronic, Abbott, Dexcom and more
- **Appearance parser** — full subcategory decoding (190+ entries from Section 2.6): watches, medical devices, domestic appliances, vehicles, industrial tools, cookware and more
- **SDO Service parser** — Section 3.10 special services: Matter (0xFFF6), Zigbee Direct (0xFFF7), ASTM Drone Remote ID (0xFFFA), Thread (0xFFFB), AirFuel (0xFFFC), FIDO U2F (0xFFFD)

### Known Suspicious Device Detection

- **Flipper Zero** — detected by known service UUIDs
- **CatHack / Apple Juice** — BLE spam tool detection
- **Tesla** — detected via iBeacon UUID, GATT service, and name pattern matching
- **Meta Ray-Ban smart glasses** — detected from the advertisement and confirmed via their GATT service, with generation (Gen 1 / Gen 2) and model detection
- **LightBlue** — app-based BLE testing tool detected by known service UUIDs
- **Drones** — ASTM Remote ID detection via SDO service UUID 0xFFFA
- **XiaoBiscuit** — detected by known service UUIDs
- **Card Skimmer** — detected by known device names
- **Find My / FMDN trackers** — see [Tracker Detection](#tracker-detection)

Each detection plays its own alert sound (can be switched off per category) and NibBLEs reacts with an expression and a speech bubble.

### Locate Suspicious Devices

Found a Find My Tracker, skimmer, or other flagged device? GhostBLE doesn't
just detect it — it helps you find exactly where it is.

1. Open **Sus Devices** from the Main Menu to see everything GhostBLE has
   flagged (name, MAC, signal strength, time detected).
2. Select any entry with **ENTER** — the main scan pauses automatically, and
   its MAC address is handed off to **Finder Mode**.
3. Finder Mode scans specifically for that device, showing a live radar
   display and an accelerating beep as you get closer — walk around and
   home in on it, no more guessing.

Perfect for tracking down a hidden AirTag, a suspicious BLE module near a
card reader, or any device you've flagged as worth a closer look.

### Card Skimmer Detection

Bluetooth card skimmers are a growing threat — FICO reported a **700%+
increase** in skimming incidents in a single year, and researchers using
BLE scanners have found dozens of hidden skimmers at gas pumps and ATMs,
some undetected for months.

Many of these skimmers use cheap, off-the-shelf BLE serial modules
(HC-05, HC-06, HM-10, etc.) to transmit stolen card data wirelessly —
often left with their **factory-default name**, since changing it isn't
necessary for the skimmer to work.

GhostBLE flags these generic module names as a **possible indicator**,
not proof. These modules are also widely used in harmless DIY/Arduino
projects, so a match should raise suspicion — especially near a card
reader or ATM — not trigger alarm on its own.

**If GhostBLE flags a device near a payment terminal:** don't insert your
card, and report it to the location owner or authorities. Never open or
tamper with the terminal yourself.

### Drone Remote ID detection (ASTM F3411-22a)

When a drone broadcasting Remote ID is detected via BLE service `0xFFFA`:

```
[#3] SDO Match: ASTM Remote ID (ASTM Remote ID)
[#3] ASTM F3411 Remote ID (v2)
   Type:        Helicopter / Multirotor
   Serial:      1ZNDBK20D00089
   Operator ID: DEU-HH-123456
   Status:      Airborne
   Drone GPS:   48.123456, 8.654321
   Alt (geo):   87.5 m
   Alt (baro):  85.0 m
   Height:      42.0 m (above takeoff)
   Speed H:     3.5 m/s
   Speed V:     0.0 m/s
   Heading:     270 deg
   H-Acc:       <10 m
   Pilot GPS:   48.120000, 8.650000    ← pilot standing here
   Pilot Alt:   382.5 m
   EU Class:    C1
   Description: Delivery drone — authorized flight
```

> Remote ID is mandatory for drones >250g in the EU (2019/947) and US (FAA Part 89)
> since 2023. GhostBLE decodes all six ASTM F3411-22a message types: Basic ID,
> Location, Authentication, Self-ID, System (operator GPS), and Operator ID.

### GPS & Wardriving

- **Dual GPS support** — Grove UART and LoRa cap GPS (LoRa cap on Cardputer ADV only)
- **WiGLE CSV export** — log devices with location for mapping and analysis
- **GeoJSON export** — RSSI heat map for direct import into QGIS or Google Maps

#### Start Wardriving

1. Power on GhostBLE
2. Press `TAB`
3. Select GPS source with `DEL`
   - Grove GPS
   - LoRa GPS
4. Press `BtnG0` to start wardriving

The GPS source can only be changed while wardriving is enabled.

### LoRa Scanner

With a **LoRa cap on a Cardputer ADV**, GhostBLE can switch its scanner source from BLE to **LoRa** (key `L`). The LoRa radio is driven by [RadioLib](https://github.com/jgromes/RadioLib).

- **Separate mode** — BLE and LoRa scanning are exclusive. In LoRa mode the BLE-specific menu sections (connected devices, suspicious devices, device finder, privacy, BLE audio alerts and BLE log categories) are hidden.
- **GPS from the LoRa cap** — in LoRa mode the GPS source is the LoRa cap's GPS module.
- **Own log file** — LoRa events are written to `/GhostBLE/lora.log` (toggle **LoRaWan** in the Logging menu).
- **No GATT logging** — the deep GATT session logger is disabled while the LoRa scanner is active.

### BLE Honeypot Mode

GhostBLE can turn around and act as a **decoy BLE peripheral**: instead of scanning, it advertises a harmless-looking device and logs what visitors do on it.

**Start it**

- **Cardputer:** press `O` (or open the menu and select **Honeypot Mode**), then long press `BtnG0`
- **M5StickS3:** open the menu, select **Honeypot Mode**, close the menu, then long press `BtnA`

Scanning must be stopped before switching modes. While in honeypot mode, the menu only shows the relevant entries: **Switch Device**, **Back to BLE Mode**, help, log files and display settings.

**Decoy profiles** (cycle with **Switch Device** while the honeypot is stopped):

| Profile | Manufacturer | Appearance |
|---------|--------------|------------|
| BT Headphones | Generic Audio | Headphones (`0x0943`) |
| Smart Watch | Generic Wear | Smartwatch (`0x00C2`) |
| Smart Lock | Generic Home | Door Lock (`0x0708`) |
| Temp Sensor | Generic IoT | Temperature Sensor (`0x0543`) |

**Advertising:** two extended advertising instances run in parallel. One is a scannable, non-connectable beacon named `GhostBLE`, the other is the connectable decoy.

**GATT services**

| Service | Characteristic | Access |
|---------|----------------|--------|
| Device Information `0x180A` | Manufacturer `0x2A29`, Model `0x2A24` | Read |
| Battery `0x180F` | Battery Level `0x2A19` | Read, Notify |
| GhostBLE `47485354-0001-4000-8000-000000000001` | Message `...0002` (says it is a honeypot) | Read |
| | Note `...0003` | Read, Write |
| | Notify `...0004` | Read, Notify |
| | Control Point `...0005` | Write |

**Guard rails:** one visitor at a time, visits are limited to 30 seconds, only the first 20 bytes of a write are kept, at most 40 events per visit are logged, and the note is reset after each visit.

**What gets logged**

- New scanners (each address once per session) and their address type
- Connect / disconnect with reason, duration and connection parameters (MTU, interval, latency, timeout)
- Signal strength and the visitor's GAP Appearance (Phone, Computer, Watch, ...), if it offers one
- Every read, write and subscribe; written values as printable text and as hex
- A verdict (`writer`, `subscriber`, `reader`, `connect only`) and a rough pace estimate (manual or automated)

```
[HP] 9s ===== HONEYPOT START (BT Headphones) =====
[HP] 217s CONNECT xx:xx:xx:xx:xx:xx (private resolvable)
[HP] 218s READ manufacturer
[HP] 218s RSSI -38 dBm
[HP] 219s DEVICE category: Phone (0x40)
[HP] 233s WRITE note len=2 stored=2 ".:"
[HP] 233s HEX DA 3A
[HP] 244s VERDICT writer r=5 w=1 s=0 first=929ms
[HP] 244s PACE manual steps likely
```

**On the display:** visits (`Vis`), active scanners (`Act`), scan requests per second (`Rate`) and unique scanners (`Dev`). NibBLEs wears honeycomb glasses for new scanners and reacts to connects and writes.

**Good to know**

- The decoy does not appear in the iOS Bluetooth settings. Use nRF Connect or LightBlue to see it.
- Phones use rotating private addresses, so the number of addresses is not the number of devices.
- Appearance, verdict and pace are hints, not identification.

> [!IMPORTANT]
> The honeypot records data from other people's devices. MAC addresses and written values can be personal data (e.g. under the GDPR). Only run it where you are allowed to, keep logs no longer than needed and redact addresses before sharing.

---

### Logging

All findings are written to per-category log files on the SD card (Cardputer, or M5StickS3 with the external reader). Serial output (115200 baud) is available for debugging and disabled in the default configuration.

| File | Category | Content |
|------|----------|---------|
| `gatt.log` | GATT | Advertised services, connect results and reasons, raw GATT data, device summaries |
| `sniffed.log` | Sniffed | Decoded values read from connected devices, device info blocks |
| `suspicious.log` | Target | Suspicious devices, tracker alerts |
| `privacy.log` | Privacy | Exposure summaries |
| `security.log` | Security | Security findings |
| `beacon.log` | Beacon | iBeacon / Eddystone data |
| `scan.log` | Scan | Scan cycles, filtered devices |
| `notify.log` | Notify | Captured BLE notifications |
| `control.log` | Control | User actions (menu toggles, wardriving) |
| `gps.log` | GPS | GPS data |
| `system.log` | System | Boot, memory, errors |
| `lora.log` | LoRa | LoRa scanner events |
| `detailed.log` | — | Deep GATT session logs (only while a session runs) |

By default only **GATT**, **Suspicious** and **Sniffed** are enabled. Every category can be switched on or off in the Logging menu; the selection is stored permanently. Each device gets a **session ID** (`[#12]`) for cross-log correlation, and each file starts with a boot marker per boot.

## Device Deep-GATT-Logging

Beyond the normal scan cycle (Connect → Read → Disconnect), GhostBLE offers
a dedicated **Device-GATT-logging mode** for individual devices: the connection is
kept open and every interaction — services, characteristics,
notifications/indications, changing values — is continuously logged to the
SD card.

### Usage

1. Open **"View Connected Devices"** in the main menu.
2. Select a device → **"START LOG"**.
3. The main scan stops automatically, GhostBLE reconnects to the chosen
   device, and logging begins.
4. An info screen shows runtime, connection status, and event counts.
5. **Select** on the info screen stops the session manually (it also ends
   automatically if the device disconnects). The main scan resumes
   afterward.

### Log format

Written to `/GhostBLE/detailed.log`, **only while a session is running** (independent of the category toggles in the Logging menu):

- **Baseline dump** on connect: all services/characteristics with access
  flags (`R`/`W`/`N`/`I`) and initial values.
- **`[NOTIFY]` / `[INDICATE]`**: incoming pushed data, logged on change.
- **`[CHANGED]`**: polled readable characteristics, logged on change.
- **`Disconnected, reason = ...`**: HCI disconnect reason.

Chatty characteristics (e.g. motion sensors) are throttled to one log entry
per 200 ms.

---

## Settings Menu

Open the menu with **M** (Cardputer) or a long press on **BtnB** (M5StickS3). All settings are saved to flash when the menu is closed and restored on the next boot.

| Section | Entry | Description |
|---------|-------|-------------|
| Help | Show Help | Help overlay with the key bindings |
| File Manager | Manage Log Files | Browse and manage the files on the SD card |
| Honeypot | Honeypot Mode, Switch Device, Back to BLE Mode | Decoy peripheral, see [BLE Honeypot Mode](#ble-honeypot-mode) |
| Connected Devices | View Connected Devices | Devices GhostBLE connected to; start a deep GATT log (Cardputer) |
| Suspicious Devices | View Sus Device List | Everything flagged so far; hand a device over to Finder Mode |
| Device Finder | Find Device | RSSI radar for a single device |
| Scan | Research Mode | Active scanning for more aggressive fingerprinting |
| Scan | Skip Apple GATT | Do not connect to Apple devices (default: off) |
| Privacy | Stealth Mode | Applied after a reboot |
| Wardrive | Wardriving, GPS Source | Wardriving on/off and Grove GPS selection |
| LoRa Scanner | Lora Scanner, GPS Source | Replaces the Wardrive section in LoRa mode (GPS source: LoRa cap) |
| Audio Alerts | Audio + Suspicious, Flock camera, Drone, Flipper Zero | Master switch and per-category alert sounds |
| Alerts Volume | Volume | Volume of the alert sounds |
| Display | Display Sleep (M5StickS3), Brightness | Backlight handling |
| Logging | Raw GATT Data, Privacy, Security, Beacon, Sniffed Data, Suspicious (LoRaWan in LoRa mode) | Log categories written to the SD card |

**About Skip Apple GATT:** Apple devices rotate their MAC address and rarely expose useful data over GATT, but a connection attempt can block the scanner for seconds. With the option enabled, GhostBLE does not connect to them. Find My detection is based on the advertisement only and keeps working. Model names such as *iPhone 16* can only be resolved when GhostBLE connects, so leave the option off if you want them.

---

## Gamification

### XP System

GhostBLE gamifies the scanning process with experience points:

| Event | XP |
|-------|-----|
| Device discovered | +0.1 |
| GATT connection success | +0.5 |
| Characteristic subscription | +1.0 |
| Notify data (unknown char) | +1.5 |
| Manufacturer data decoded | +2.0 |
| Suspicious device found | +2.0 |
| Known characteristic decoded | +2.5 |
| iBeacon parsed | +3.0 |
| Find My / Google Find My tracker detected | +3.0 (+5.0 offline-finding / unwanted tracking) |
| Meta Ray-Ban glasses | +5.0 (+10.0 with GATT confirmation) |

XP is persisted to the SD card (Cardputer) and shown on the display with level progression.

### NibBLEs

NibBLEs is the on-screen mascot with context-sensitive expressions and speech bubbles:

- **Expressions** — happy, sad, angry, glasses (detective), thug life, sleeping, hearts, and more
- **Speech bubbles** — context-aware messages for idle, scan start, wardriving, suspicious finds, and level-ups; a suspicious find makes NibBLEs angry and swear in comic style
- **Screenshot capture** — press `I` on the Cardputer to save the current display to SD

---

## Controls

### Cardputer (Keyboard)

| Key | Action |
|-----|--------|
| **Long press BtnG0** (1s) | Toggle BLE scanning on/off |
| **TAB** | Toggle wardriving mode |
| **DEL** | Switch GPS source (Grove / LoRa) |
| **D** | Display sleep / wakeup |
| **F** | BLE device finder |
| **I** | Image / screenshot |
| **L** | Switch to the LoRa scanner (LoRa cap required) |
| **M** | Main Menu with all settings |
| **O** | Toggle honeypot mode (scan stopped) |
| **P** | Pointer in log file |
| **R** | Research mode |
| **S** | Scan mode (FOCUS / BAL / AGGR) |

### M5StickS3 (Buttons)

| Button | Action |
|--------|--------|
| **BtnA short press** | Navigate down in Main Menu |
| **BtnA long press** (3s) | Toggle BLE scanning on/off |
| **BtnB short press** | Select / toggle item in Main Menu |
| **BtnB long press** (3s) | Open / close Main Menu |

### M5StickS3 — External SD Card Wiring

The M5StickS3 has no built-in SD slot, so an external SPI Micro SD reader
module is wired directly to the available GPIOs.

| SD Reader Pin | M5StickS3 GPIO | Define             |
|----------------|----------------|---------------------|
| CS             | G8             | `SD_CS_PIN`         |
| MOSI           | G1             | `SD_MOSI_PIN`       |
| SCK            | G0             | `SD_CLK_PIN`        |
| MISO           | G4             | `SD_MISO_PIN`       |
| GND            | GND            | —                   |
| VCC            | 3V3            | —                   |

```cpp
#define SD_CS_PIN    8   // G8
#define SD_MOSI_PIN  1   // G1
#define SD_CLK_PIN   0   // G0
#define SD_MISO_PIN  4   // G4
```

> ⚠️ These GPIOs are shared with other peripherals on some board revisions
> (e.g. LoRa module). GhostBLE deselects the LoRa chip select pin before
> initializing the SD card to free the shared SPI bus — see `setup()`.

---

## Architecture

GhostBLE uses a layered architecture with namespaced context objects replacing global variables:

```
src/app/context/
├── scan_context.*       # BLE scan state, device dedup, counters, scanner source (thread-safe atomics)
├── ui_context.*         # NibBLEs animations, display state, FreeRTOS task handles
├── network_context.*    # Wardriving, GPS, WiGLE logger, display sleep
├── device_context.*     # DeviceConfig, XPManager, beacon counters
├── connected_device_context.*  # Connected devices list and GATT session state
├── sus_log_context.*    # Suspicious device list
└── device_finder.*      # Finder mode (RSSI radar)
```

Threading model: BLE scanning runs on Core 1 via FreeRTOS. Variables shared between cores use `std::atomic<>`. UI and network operations run on Core 0 (Arduino loop). Expression animations run as short-lived FreeRTOS tasks.

Logging goes through a single logger (`infrastructure/logging`) that owns all SD access with one mutex. The deep GATT logger is only a session recorder on top of it.

---

## Building & Flashing

### PlatformIO (Recommended)

```bash
# Cardputer / Cardputer ADV
pio run -e ghostble_cardputer -t upload

# M5StickS3
pio run -e ghostble_sticks3 -t upload

# Run unit tests (native / Google Test)
pio test -e native -v
```

Both firmware environments use the `pioarduino` ESP32 platform and set `-DCONFIG_BT_NIMBLE_EXT_ADV=1`. The flag enables the extended advertising API of NimBLE, which GhostBLE needs for PHY information (`setPhy`, `isLegacyAdvertisement`). Newer NimBLE-Arduino releases may change this API. If a build fails after a library update, pin `h2zero/NimBLE-Arduino` to a known-good version in `platformio.ini`.

### Arduino IDE

1. Install the **M5Stack board package** via Board Manager
2. Select the appropriate board for your device
3. Install required libraries via Library Manager:
   - `M5Cardputer` / `M5Unified` — hardware abstraction
   - `NimBLE-Arduino` — BLE stack
   - `TinyGPSPlus` — GPS parsing
   - `RadioLib` — LoRa radio (Cardputer ADV with LoRa cap)
4. Open `GhostBLE.ino`, compile, and upload

PlatformIO is recommended, because the required build flags are part of `platformio.ini`.

---

## Sample Output
### Printer Epson
```
[#17] Advertised Services (1):
     - fe78 (Member Service — Woan Technology)
[#17] Connected and discovered attributes: be:e9:2f:33:47:f1
[#17] Reading Generic Access Service (0x1800)
   Device Name: ENVY Photo 6200 series
   Appearance: Unknown (0x0)
[#17] Device info
   Address:  be:e9:2f:33:47:f1
   Name:     ENVY Photo 6200 series
   Manuf.:   HP, Inc.
   Raw GATT:
     - IPv4 Address = (192.168.178.53)
     - IPv6 Address = (2A02:8071:2287:5B20:BEE9:2FFF:FE33:C7F1)
     - Device UUID
   Distance: ~19.95 m
   RSSI:     -95 dBm
[#17] Exposure summary
   Device type:       Printer / IoT Device
   Identity exposure: HIGH — IP address leaked via GATT
   Tracking risk:     HIGH — static MAC + identity data
   Privacy level:     VERY POOR
```
### Garmin Venu2
```
[#3] Advertised services (1):
     - 180d (Heart Rate Service)
[#3] Connected and discovered attributes: 90:f1:57:f6:15:ac
[#3] Reading Generic Access Service (0x1800)
   Device found: Venu 2 [90:f1:57:f6:15:ac]
   Generic Access Service found (0x1800)
     Read value of generic access info
     Device Name: Venu 2
     Appearance: Sports Watch (0xc1)
     PPCP - Min: 24, Max: 36, Latency: 0, Timeout: 400
     Central Address Resolution: Not Supported
     Generic Attribute Service detected (0x1801)
     Service Changed: Supported (indicate)
   Heart Rate Service
     Heart Rate Service found (0x180D)
     Subscribed to Heart Rate notifications
     ❤️ Heart Rate: 73 bpm
     ❤️ Heart Rate: 72 bpm
     ❤️ Heart Rate: 71 bpm
     ❤️ Heart Rate: 71 bpm
     ❤️ Heart Rate: 69 bpm
     ❤️ Heart Rate: 69 bpm
     ❤️ Heart Rate: 66 bpm
     ❤️ Heart Rate: 66 bpm
     Unknown Service (0x6a4e8022-667b-11e3-949a-0800200c9a66)
       Char 6a4e4c80-667b-11e3-949a-0800200c9a66 []
       Char 6a4ecd28-667b-11e3-949a-0800200c9a66 [RN]
     Unknown Service (0x6a4e2800-667b-11e3-949a-0800200c9a66)
       Char 6a4e2803-667b-11e3-949a-0800200c9a66 [RW]
       Char 6a4e2810-667b-11e3-949a-0800200c9a66 [RWN]
       Char 6a4e2820-667b-11e3-949a-0800200c9a66 [W]
       Char 6a4e2811-667b-11e3-949a-0800200c9a66 [RWN]
       Char 6a4e2821-667b-11e3-949a-0800200c9a66 [W]
       Char 6a4e2812-667b-11e3-949a-0800200c9a66 [RWN]
       Char 6a4e2822-667b-11e3-949a-0800200c9a66 [W]
       Char 6a4e2813-667b-11e3-949a-0800200c9a66 [RWN]
       Char 6a4e2823-667b-11e3-949a-0800200c9a66 [W]
       Char 6a4e2814-667b-11e3-949a-0800200c9a66 [RWN]
       Char 6a4e2824-667b-11e3-949a-0800200c9a66 [W]
     Unknown Service (0x1814)
       Char 0x2a54 [R] (len=2) = 00 00 
       Char 0x2a53 [N]
[#3] No target detected via GATT: 90:f1:57:f6:15:ac
[#3] Device info
   Address:  90:f1:57:f6:15:ac
   Name:     Venu 2
   Manuf.:   
   Raw GATT:
     - Venu 2
   Distance: ~1.00 m
   RSSI:     -69 dBm
```
### Failed connect with reason
```
[#46] Device info (no GATT)
      Address:a0:28:84:c9:2b:0b
      Name:   
      Manuf.: Garmin International, Inc.
      Reason: Connect failed after 3001 ms, err=13
      Distance: ~19.78 m
      RSSI:     -94 dBm
```
---

## Project Structure

```
GhostBLE/
├── src/
│   ├── app/
│   │   ├── context/         # Scan, UI, Network, Device, Connected-device context
│   │   ├── features/        # Feature modules (e.g. Meta glasses detection)
│   │   ├── gamification/    # XP system
│   │   └── interaction/
│   ├── assets/              # NibBLEs sprite assets
│   ├── config/              # App, detection, scan, menu settings
│   ├── core/
│   │   ├── analyzer/        # Exposure, security, privacy analyzers
│   │   ├── detection/       # Known device detection
│   │   ├── findmy/          # Apple Find My payload parser and tracker book
│   │   ├── fingerprint/     # Device fingerprinting
│   │   ├── models/          # DeviceInfo, ExposureResult
│   │   ├── parsing/         # Appearance, service, SDO, Eddystone, FMDN parsers
│   │   ├── rssi/            # RSSI smoothing, distance estimate, approach detection
│   │   └── security/        # GATT fingerprint, security checks
│   ├── infrastructure/
│   │   ├── audio/           # Alert sounds
│   │   ├── ble/             # Scanner, GATT handlers, GATT session logger
│   │   ├── gps/             # GPS manager
│   │   ├── logging/         # Multi-target logger
│   │   ├── lora/            # LoRa scanner (RadioLib)
│   │   ├── platform/        # Hardware abstraction
│   │   └── wardriving/      # WiGLE logger
│   └── ui/
│       ├── conview/         # Connected devices and GATT console views
│       ├── expression/      # NibBLEs animations
│       ├── filemanager/     # SD card file manager
│       ├── finder/          # Device finder and approach views
│       ├── icons/           # Status icons
│       ├── menu/            # Settings menu
│       ├── overlay/         # Draw helpers
│       ├── susview/         # Suspicious devices view
│       └── tasks/           # Expression tasks
├── test/
│   ├── mocks/               # Arduino stubs for native builds
│   └── test_exposure/       # Google Test suite for exposure analyzer
└── platformio.ini
```

---

## Contributing

PRs and suggestions welcome. This is a learning-focused BLE privacy project — ideas, bug reports, and new device signatures are all appreciated.

## License

MIT License
