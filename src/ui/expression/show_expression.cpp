#include "show_expression.h"

#include "app/context/globals.h"
#include "app/context/device_context.h"
#include "app/context/scan_context.h"
#include "app/context/network_context.h"
#include "app/context/ui_context.h"
#include "app/interaction/nibbles_speech.h"

#include "config/version.h"
#include "config/ui_config.h"

#include "ui/finder/finder_list_view.h"
#include "ui/finder/approach_view.h"
#include "ui/filemanager/file_manager_view.h"
#include "ui/conview/connected_device_view.h"
#include "ui/conview/gatt_console_view.h"
#include "ui/overlay/draw_overlay.h"
#include "ui/icons/scan_icon.h"
#include "ui/menu/menu_controller.h"
#include "ui/susview/sus_device_view.h"
#include "ui/tasks/ui_expression_tasks.h"

#include "assets/nibblesFront.h"
#include "assets/nibblesGlasses.h"
#include "assets/nibblesAngry.h"
#include "assets/nibblesSad.h"
#include "assets/nibblesHappy.h"
#include "assets/nibblesHappyLeft.h"
#include "assets/nibblesThugLife.h"
#include "assets/nibblesSleep.h"
#include "assets/nibblesFunny.h"
#include "assets/nibblesBored.h"
#include "assets/nibblesBoredLeft.h"
#include "assets/nibblesMeshtastic.h"
#include "assets/nibblesHoneyGlasses.h"

#include "infrastructure/gps/gps_manager.h"
#include "infrastructure/platform/hardware_config.h"
#include "infrastructure/platform/hardware.h"
#include "infrastructure/lora/lora_scanner.h"
#include "infrastructure/ble/ble_honeypot.h"


static float         smoothedVoltage    = 0;
static int           displayedPercent   = -1;
static bool          lastChargingState  = false;
static unsigned long usbDisconnectTime  = 0;

static const struct { int mv; int percent; } batteryLevels[] = {
    {4200, 100}, {4100, 90}, {4000, 80}, {3900, 70},
    {3800, 60},  {3700, 50}, {3600, 30}, {3500, 20}, {3400, 10}
};

static int voltageToPercent(int mv) {
    for (const auto& level : batteryLevels) {
        if (mv >= level.mv) return level.percent;
    }
    return 5;
}

// "4s", "12m", "3h", or "--" if nothing happened yet
static void fmtAgo(uint32_t eventMs, char* out, size_t n) {
    if (eventMs == 0) { snprintf(out, n, "--"); return; }
    const uint32_t s = (millis() - eventMs) / 1000;
    if      (s < 60)   snprintf(out, n, "%us", (unsigned)s);
    else if (s < 3600) snprintf(out, n, "%um", (unsigned)(s / 60));
    else               snprintf(out, n, "%uh", (unsigned)(s / 3600));
}

// ----------------------------------------------------------------
//  Pointer
// ----------------------------------------------------------------
void drawPointer(int pointer) {
    int      x       = 5;
    int      y       = 55;
    uint16_t bgColor = 0x00C4;

    M5.Lcd.fillRect(x, y, 40, 10, bgColor);
    M5.Lcd.setTextColor(GREEN, bgColor);
    M5.Lcd.setCursor(x, y);
    M5.Lcd.printf("Pnt %-2d", pointer);
}

// ----------------------------------------------------------------
//  Icon drawing
// ----------------------------------------------------------------
void drawWifiIcon(int x, int y, bool active) {
    uint16_t color = active ? GREEN : 0x4208;
    M5.Lcd.fillRect(x - 1, y + 6, 3, 3, color);
    M5.Lcd.fillRect(x + 3, y + 3, 3, 6, color);
    M5.Lcd.fillRect(x + 7, y,     3, 9, color);
}

void drawScanIcon(int x, int y, ScanState state, int radius) {
    uint16_t color;
    switch (state) {
        case SCAN_RUNNING: {
            const auto src = ScanContext::scannerSource.load();
            color = (src == ScannerSource::LORA)     ? TFT_ORANGE
                  : (src == ScannerSource::HONEYPOT) ? TFT_MAGENTA
                  :                                    BLUE;
            break;
        }
        case SCAN_STOPPING: color = YELLOW; break;
        case SCAN_OFF:      color = 0x4208; break;
    }
    M5.Lcd.fillCircle(x + radius, y + radius, radius, color);
}

void drawGPSIcon(int x, int y, bool hasFix) {
    uint16_t color = hasFix ? GREEN : RED;
    M5.Lcd.drawCircle(x + 4, y + 4, 4, color);
    M5.Lcd.drawLine(x + 4, y,     x + 4, y + 8, color);
    M5.Lcd.drawLine(x,     y + 4, x + 8, y + 4, color);
    if (hasFix) M5.Lcd.fillCircle(x + 4, y + 4, 1, color);
}

void drawBatteryIcon(int x, int y, int percent, bool charging) {
    M5.Lcd.drawRect(x, y, 16, 8, WHITE);
    M5.Lcd.fillRect(x + 16, y + 2, 2, 4, WHITE);

    int fillW = 14 * percent / 100;

    if (charging) {
        // Dunkelgrüner Basis-Fill über die volle Prozent-Breite
        uint16_t dimGreen = 0x0320;   // gedämpftes Grün als Hintergrund
        if (fillW > 0)  M5.Lcd.fillRect(x + 1, y + 1, fillW, 6, dimGreen);
        if (fillW < 14) M5.Lcd.fillRect(x + 1 + fillW, y + 1, 14 - fillW, 6, BLACK);

        // Wandernder heller Streifen darüber, nur innerhalb des Fill-Bereichs
        if (fillW > 2) {
            const int segW = 3;
            const unsigned long cycleMs = 800;   // eine Wanderung alle 800ms
            int travelRange = fillW - segW;
            if (travelRange > 0) {
                int pos = (millis() % cycleMs) * travelRange / cycleMs;
                M5.Lcd.fillRect(x + 1 + pos, y + 1, segW, 6, GREEN);
            } else {
                M5.Lcd.fillRect(x + 1, y + 1, fillW, 6, GREEN);
            }
        }
    } else {
        uint16_t fillColor;
        if (percent < 25)      fillColor = RED;
        else if (percent < 75) fillColor = YELLOW;
        else                   fillColor = GREEN;

        if (fillW > 0)  M5.Lcd.fillRect(x + 1, y + 1, fillW, 6, fillColor);
        if (fillW < 14) M5.Lcd.fillRect(x + 1 + fillW, y + 1, 14 - fillW, 6, BLACK);
    }
}

static void logBatteryDebug(int rawVoltage, float smoothedVoltage, bool chargingNow,
                            bool usbConnected, int displayedPercent, int newPercent) {
    static unsigned long lastLogTime = 0;
    unsigned long now = millis();

    // Nur alle 3 Sekunden loggen, sonst wächst die Datei zu schnell
    if (now - lastLogTime < 3000) return;
    lastLogTime = now;

    File f = SD.open("/GhostBLE/battery_debug.log", FILE_APPEND);
    if (f) {
        f.printf("[%lu] raw=%d smoothed=%.1f isCharging=%d usbConnected=%d chargingNow=%d displayedPct=%d newPct=%d\n",
            now, rawVoltage, smoothedVoltage, M5.Power.isCharging(),
            usbConnected, chargingNow, displayedPercent, newPercent);
        f.close();
    }
}

// ----------------------------------------------------------------
//  Battery state — writes to UIContext
// ----------------------------------------------------------------
void updateBatteryState() {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen() ) return;

    int rawVoltage = M5.Power.getBatteryVoltage();

    // Cardputer/Cardputer-Adv: M5.Power.isCharging() liefert laut M5Stack-Doku
    // einen Sentinel-Wert (bei dir konstant "2"), der als bool IMMER true ergibt —
    // daher komplett entfernt, nur noch reine Spannungsheuristik.
    bool chargingNow = (rawVoltage > 4320);  // >4.320V = USB angeschlossen, <4.320V = USB abgezogen    

    if (smoothedVoltage == 0) smoothedVoltage = rawVoltage;
    smoothedVoltage = smoothedVoltage * 0.92f + rawVoltage * 0.08f;

    // Beim allerersten Aufruf direkt auf den echten Wert springen,
    // statt von einem falschen Default (100) minutenlang herunterzuzählen
    if (displayedPercent < 0) {
        displayedPercent = voltageToPercent((int)smoothedVoltage);
    }

    // ← DEBUG
    //logBatteryDebug(rawVoltage, smoothedVoltage, chargingNow, chargingNow,
    //                displayedPercent, voltageToPercent((int)smoothedVoltage));

    // Debounce USB disconnect
    if (UIContext::isChargingState.load() && !chargingNow) {
        usbDisconnectTime = millis();
    }

    UIContext::isChargingState.store(chargingNow);

    if (!chargingNow && (millis() - usbDisconnectTime < 2000)) {
        // keep current displayedPercent during debounce window
    } else {
        int newPercent = voltageToPercent((int)smoothedVoltage);
        if      (newPercent > displayedPercent) displayedPercent++;
        else if (newPercent < displayedPercent) displayedPercent--;
    }

    UIContext::batteryPercent.store(displayedPercent);
}

// ----------------------------------------------------------------
//  Heart helpers
// ----------------------------------------------------------------
void drawHeart(int x, int y, uint16_t color) {
    int s = 2;
    M5.Lcd.fillRect(x+2*s, y+0*s, s, s, color);
    M5.Lcd.fillRect(x+3*s, y+0*s, s, s, color);
    M5.Lcd.fillRect(x+6*s, y+0*s, s, s, color);
    M5.Lcd.fillRect(x+7*s, y+0*s, s, s, color);
    M5.Lcd.fillRect(x+1*s, y+1*s, s, s, color);
    M5.Lcd.fillRect(x+4*s, y+1*s, s, s, color);
    M5.Lcd.fillRect(x+5*s, y+1*s, s, s, color);
    M5.Lcd.fillRect(x+8*s, y+1*s, s, s, color);
    M5.Lcd.fillRect(x+0*s, y+2*s, s, s, color);
    M5.Lcd.fillRect(x+9*s, y+2*s, s, s, color);
    M5.Lcd.fillRect(x+1*s, y+3*s, s, s, color);
    M5.Lcd.fillRect(x+8*s, y+3*s, s, s, color);
    M5.Lcd.fillRect(x+2*s, y+4*s, s, s, color);
    M5.Lcd.fillRect(x+7*s, y+4*s, s, s, color);
    M5.Lcd.fillRect(x+3*s, y+5*s, s, s, color);
    M5.Lcd.fillRect(x+6*s, y+5*s, s, s, color);
    M5.Lcd.fillRect(x+4*s, y+6*s, s, s, color);
    M5.Lcd.fillRect(x+5*s, y+6*s, s, s, color);
}

void clearHearts() {
    M5.Lcd.fillRect(25, 24, 40, 30, 0x00C4);
}

// ----------------------------------------------------------------
//  Speech bubble
// ----------------------------------------------------------------
void clearSpeechBubble() {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen() ) return;
    int srcX    = BUBBLE_X - NIBBLES_FRONT_X;
    int srcY    = BUBBLE_RECT_Y - NIBBLES_FRONT_Y;
    int restoreH = BUBBLE_RECT_H + BUBBLE_TRI_H + 3;

    for (int row = 0; row < restoreH; row++) {
        M5.Lcd.pushImage(
            BUBBLE_X,
            BUBBLE_RECT_Y + row,
            BUBBLE_MAX_W,
            1,
            &nibblesFront[(srcY + row) * NIBBLESFRONT_WIDTH + srcX]
        );
    }

    if(UIContext::isResearchModeActive) 
    {
      int r = random(2);
      if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesBoredLeft, NIBBLESBOREDLEFT_WIDTH, NIBBLESBOREDLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
      } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesBored, NIBBLESBORED_WIDTH, NIBBLESBORED_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
      }
    } else {
      int r = random(2);
      if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappy, NIBBLESHAPPY_WIDTH, NIBBLESHAPPY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
      } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappyLeft, NIBBLESHAPPYLEFT_WIDTH, NIBBLESHAPPYLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
      } 

    }
    
    showScanIcon();

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );
}

// ----------------------------------------------------------------
//  Help overlay — reads/writes UIContext::helpOverlayVisible
// ----------------------------------------------------------------
void showHelpOverlay() {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen() ) return;
    UIContext::helpOverlayVisible = true;

    int y            = 18;
    const int lineH  = 11;

    M5.Lcd.fillScreen(0x00C4);
    M5.Lcd.setTextSize(1);

    M5.Lcd.setTextColor(GREEN, 0x00C4);
    M5.Lcd.setCursor(80, 3);
    M5.Lcd.print("-- CONTROLS --");

    // Build Date
    M5.Lcd.setTextColor(0x8C71, 0x00C4);
    M5.Lcd.setCursor(10, y); y += 15;
    M5.Lcd.print("Build Date   ");
    M5.Lcd.print(GHOSTBLE_BUILD_DATE);

    M5.Lcd.setTextColor(WHITE, 0x00C4);

    const auto source = ScanContext::scannerSource.load(std::memory_order_relaxed);

#if HAS_KEYBOARD
    if (source == ScannerSource::LORA){
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Hold BtnG0   LORA Scan"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn D        Display sleep"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn L        Switch LoRa/BLE "); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn M/Q      Main/Quick Menu"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn P        LoRa Profile"); y += lineH;
    } else {
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Hold BtnG0   BLE Scan"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn D        Display sleep"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn L        LoRaWan Scanner"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn M/Q      Main/Quick Menu"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn O        Honeypot Mode"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn P        Pointer in log"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn R        Research Mode"); y += lineH;
        M5.Lcd.setCursor(10, y); M5.Lcd.print("Btn S        Scan Mode"); y += lineH;
    }

#endif

#if HAS_TWO_BUTTONS
    M5.Lcd.setCursor(10, y); M5.Lcd.print("BtnA       Next / +"); y += lineH;
    M5.Lcd.setCursor(10, y); M5.Lcd.print("Hold BtnA  BLE Scan"); y += lineH;
    M5.Lcd.setCursor(10, y); M5.Lcd.print("BtnB       Select"); y += lineH;
    M5.Lcd.setCursor(10, y); M5.Lcd.print("Hold BtnB  Open/Back/Close"); y += lineH;
#endif

    M5.Lcd.setTextColor(0x7BEF, 0x00C4);
    M5.Lcd.setCursor(40, SCREEN_H - 12);
    M5.Lcd.print("press any key to close");
}

void dismissHelpOverlay() {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen() ) {
        return;
    }
    UIContext::helpOverlayVisible = false;

    M5.Lcd.fillScreen(0x00C4);
    drawOverlay(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLESFRONT_HEIGHT, NIBBLES_FRONT_X, NIBBLES_FRONT_Y);

    int r = esp_random() % 2;
    if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappyLeft, NIBBLESHAPPYLEFT_WIDTH, NIBBLESHAPPYLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappy, NIBBLESHAPPY_WIDTH, NIBBLESHAPPY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    }

    showScanIcon();

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );

    drawXPBar(LEVEL_TEXT_X, BOTTOM_BAR_Y, true);
}

// ----------------------------------------------------------------
//  Expression tasks — alle schreiben in UIContext::
// ----------------------------------------------------------------
void showGlassesExpressionTask(void* parameter) {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen()) {
        UIContext::isGlassesTaskRunning.store(false);
        UIContext::glassesTaskHandle = nullptr;
        vTaskDelete(NULL);
    }
    UIContext::isGlassesTaskRunning.store(true);
    
    if (ScanContext::scannerSource.load() == ScannerSource::HONEYPOT) {
    drawOverlay(nibblesHoneyGlasses, NIBBLESHONEYGLASSES_WIDTH, NIBBLESHONEYGLASSES_HEIGHT, 76, 52);
    } else {
        drawOverlay(nibblesGlasses, NIBBLESGLASSES_WIDTH, NIBBLESGLASSES_HEIGHT, 76, 52);
    }

    vTaskDelay(pdMS_TO_TICKS(2000));

    int r = esp_random() % 3;
    if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappyLeft, NIBBLESHAPPYLEFT_WIDTH, NIBBLESHAPPYLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else if (r == 1) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappy, NIBBLESHAPPY_WIDTH, NIBBLESHAPPY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesFunny, NIBBLESFUNNY_WIDTH, NIBBLESFUNNY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    }

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );

    String bubbleText = UIContext::glassesBubbleText;

    if (bubbleText.length() > 0 && !UIContext::isSpeechBubbleActive.load()) {
        clearSpeechBubble();
        if (bubbleText.length() > 16) bubbleText = bubbleText.substring(0, 13) + "...";
        drawBubble(bubbleText.c_str(), BUBBLE_X, BUBBLE_RECT_Y, WHITE, BUBBLE_BORDER_COLOR, BLACK);
        vTaskDelay(pdMS_TO_TICKS(3000));
    }

    clearSpeechBubble();
    UIContext::isGlassesTaskRunning.store(false);
    UIContext::glassesTaskHandle = nullptr;
    vTaskDelete(NULL);
}

void showHoneypotUi(uint8_t ev) {
    static uint8_t  pending = 0;
    static uint32_t busyUntil = 0, lastIdle = 0, lastDraw = 0;

    pending |= ev;                                   // nichts geht verloren
    const uint32_t now = millis();
    if ((int32_t)(now - busyUntil) < 0) return;      // Gesicht läuft noch

    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() ||
        ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible ||
        ConnectedDeviceView::isOpen() || GattConsoleView::isOpen()) return;

    if (pending & Honeypot::UI_WRITE) {
        pending &= ~Honeypot::UI_WRITE;
        busyUntil = now + 4500;
        UIExpressionTasks::showIfNotRunning(showAngryExpressionTask, "AngryFace",
            UIContext::isAngryTaskRunning, UIContext::angryTaskHandle, 4096, 5, 1);
    } else if (pending & Honeypot::UI_CONNECT) {
        pending &= ~Honeypot::UI_CONNECT;
        busyUntil = now + 2500;
        UIExpressionTasks::showIfNotRunning(showThugLifeExpressionTask, "HpThug",
            UIContext::isThugLifeTaskRunning, UIContext::thugLifeTaskHandle, 4096, 4, 1);
    } else if (pending & Honeypot::UI_NEW) {
        pending &= ~Honeypot::UI_NEW;
        busyUntil = now + 5500;
        strlcpy(UIContext::glassesBubbleText, "New scanner!",
                sizeof(UIContext::glassesBubbleText));
        UIExpressionTasks::showIfNotRunning(showGlassesExpressionTask, "BLEGlasses",
            UIContext::isGlassesTaskRunning, UIContext::glassesTaskHandle, 4096, 4, 1);
    } else if (now - lastIdle > 6000) {
        lastIdle = now;
        busyUntil = now + 1500;
        UIExpressionTasks::showIfNotRunning(showHappyExpressionTask, "HpHappy",
            UIContext::isHappyTaskRunning, UIContext::happyTaskHandle, 4096, 4, 1);
    } else if (pending && now - lastDraw >= 500) {
        pending = 0;
        lastDraw = now;
        showFindingCounter(ScanContext::targetConnects.load(),
                           ScanContext::susDevice.load(),
                           ScanContext::allSpottedDevice.load());
    }
}

void showGlassesMeshExpressionTask(void* parameter) {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen()) {
        UIContext::isGlassesMeshTaskRunning.store(false);
        UIContext::glassesMeshTaskHandle = nullptr;
        vTaskDelete(NULL);
    }
    UIContext::isGlassesMeshTaskRunning.store(true);
    drawOverlay(nibblesMesh, NIBBLESMESH_WIDTH, NIBBLESMESH_HEIGHT, 76, 52);

    vTaskDelay(pdMS_TO_TICKS(2000));

    int r = esp_random() % 3;
    if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappyLeft, NIBBLESHAPPYLEFT_WIDTH, NIBBLESHAPPYLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else if (r == 1) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappy, NIBBLESHAPPY_WIDTH, NIBBLESHAPPY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesFunny, NIBBLESFUNNY_WIDTH, NIBBLESFUNNY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    }

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );

    // Fallback chain: displayName → localName → deviceName → appearanceName
    // Note: these scan-time strings still come from globals until
    //       they are moved into ScanContext in a future refactor step.
    String bubbleText = displayName;
    if (bubbleText.length() == 0) bubbleText = localName;
    if (bubbleText.length() == 0) bubbleText = deviceName;
    if (bubbleText.length() == 0) bubbleText = appearanceName;

    if (bubbleText.length() > 0 && !UIContext::isSpeechBubbleActive.load()) {
        clearSpeechBubble();
        if (bubbleText.length() > 16) bubbleText = bubbleText.substring(0, 13) + "...";
        drawBubble(bubbleText.c_str(), BUBBLE_X, BUBBLE_RECT_Y, WHITE, BUBBLE_BORDER_COLOR, BLACK);
        vTaskDelay(pdMS_TO_TICKS(3000));

    } else if (appearanceName.length() > 0 &&
               !UIContext::isSpeechBubbleActive.load() &&
               localName.length() == 0) {
        clearSpeechBubble();
        if (appearanceName.length() > 14) appearanceName = appearanceName.substring(0, 11) + "...";
        drawBubble(appearanceName.c_str(), BUBBLE_X, BUBBLE_RECT_Y, WHITE, BUBBLE_BORDER_COLOR, BLACK);
        vTaskDelay(pdMS_TO_TICKS(3000));
    }

    clearSpeechBubble();
    UIContext::isGlassesMeshTaskRunning.store(false);
    UIContext::glassesMeshTaskHandle = nullptr;
    vTaskDelete(NULL);
}

void showAngryExpressionTask(void* parameter) {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen()) {
        UIContext::isAngryTaskRunning.store(false);
        UIContext::angryTaskHandle = nullptr;
        vTaskDelete(NULL);
    }
    UIContext::isAngryTaskRunning.store(true);
    drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                nibblesAngry, NIBBLESANGRY_WIDTH, NIBBLESANGRY_HEIGHT, 83, 60);

    drawBubble(nibblesSpeechRandomCurse(), BUBBLE_X, BUBBLE_RECT_Y, 0x2444, 0x07E0, 0x07E0);  

    vTaskDelay(pdMS_TO_TICKS(4000));

    int r = esp_random() % 2;
    if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappyLeft, NIBBLESHAPPYLEFT_WIDTH, NIBBLESHAPPYLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappy, NIBBLESHAPPY_WIDTH, NIBBLESHAPPY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    }

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );

    clearSpeechBubble();
    UIContext::isAngryTaskRunning.store(false);
    UIContext::angryTaskHandle = nullptr;
    vTaskDelete(NULL);
}

void showSadExpressionTask(void* parameter) {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen()) {
        UIContext::isSadTaskRunning.store(false);
        UIContext::sadTaskHandle = nullptr;
        vTaskDelete(NULL);
    }
    UIContext::isSadTaskRunning.store(true);
    drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                  nibblesSad, NIBBLESSAD_WIDTH, NIBBLESSAD_HEIGHT, 83, 56);

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );

    vTaskDelay(pdMS_TO_TICKS(2000));

    int r = esp_random() % 3;
    if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappyLeft, NIBBLESHAPPYLEFT_WIDTH, NIBBLESHAPPYLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else if (r == 1) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappy, NIBBLESHAPPY_WIDTH, NIBBLESHAPPY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesBored, NIBBLESBORED_WIDTH, NIBBLESBORED_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    }

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );

    clearSpeechBubble();

    UIContext::isSadTaskRunning.store(false);
    UIContext::sadTaskHandle = nullptr;
    vTaskDelete(NULL);
}

void showThugLifeExpressionTask(void* parameter) {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen()) {
        UIContext::isThugLifeTaskRunning.store(false);
        UIContext::thugLifeTaskHandle = nullptr;
        vTaskDelete(NULL);
    }
    UIContext::isThugLifeTaskRunning.store(true);
    drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                  nibblesThugLife, NIBBLESTHUGLIFE_WIDTH, NIBBLESTHUGLIFE_HEIGHT, 80, 52);

    vTaskDelay(pdMS_TO_TICKS(2000));

    int r = esp_random() % 2;
    if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappyLeft, NIBBLESHAPPYLEFT_WIDTH, NIBBLESHAPPYLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappy, NIBBLESHAPPY_WIDTH, NIBBLESHAPPY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    }

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );

    UIContext::isThugLifeTaskRunning.store(false);
    UIContext::thugLifeTaskHandle = nullptr;
    vTaskDelete(NULL);
}

void showHappyExpressionTask(void* parameter) {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen()) {
        UIContext::isHappyTaskRunning.store(false);
        UIContext::happyTaskHandle = nullptr;
        vTaskDelete(NULL);
    }
    UIContext::isHappyTaskRunning.store(true);
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    int r = esp_random() % 2;
    if (r == 0) {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappyLeft, NIBBLESHAPPYLEFT_WIDTH, NIBBLESHAPPYLEFT_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    } else {
        drawComposite(nibblesFront, NIBBLESFRONT_WIDTH, NIBBLES_FRONT_X, NIBBLES_FRONT_Y,
                      nibblesHappy, NIBBLESHAPPY_WIDTH, NIBBLESHAPPY_HEIGHT, NIBBLES_HAPPY_X, NIBBLES_HAPPY_Y);
    }

    showFindingCounter(
        ScanContext::targetConnects.load(),
        ScanContext::susDevice.load(),
        ScanContext::allSpottedDevice.load()
    );

    clearSpeechBubble();
    UIContext::isHappyTaskRunning.store(false);
    UIContext::happyTaskHandle = nullptr;
    vTaskDelete(NULL);
}

// ----------------------------------------------------------------
//  Status bar
// ----------------------------------------------------------------
void drawStatusIcons(int x, int y) {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen() ) return;

    if (ScanContext::bleScanEnabled.load()) {
        drawScanIcon(x + 15, y + 1, SCAN_RUNNING, 3);
    } else if (ScanContext::scanIsRunning.load()) {
        drawScanIcon(x + 15, y + 1, SCAN_STOPPING, 3);
    } else {
        drawScanIcon(x + 15, y + 1, SCAN_OFF, 3);
    }

    if (ScanContext::scannerSource.load() == ScannerSource::HONEYPOT) {
        const Honeypot::Stats hp = Honeypot::getStats();
        const int tx = 35, ty = 2;
        M5.Lcd.fillRect(tx, ty, 160, 10, 0x00C4);
        M5.Lcd.setTextColor(hp.connected ? RED : TFT_MAGENTA, 0x00C4);
        M5.Lcd.setCursor(tx, ty + 1);
        char line[27];
        if (hp.connected) {
            snprintf(line, sizeof(line), "HONEYPOT %s",
                    strlen(hp.lastAddr) >= 17 ? hp.lastAddr + 9 : hp.lastAddr);
        } else {
            snprintf(line, sizeof(line), "HONEYPOT %s",
                    ScanContext::bleScanEnabled.load() ? "waiting" : "off");
        }
        M5.Lcd.setCursor(tx, ty + 1);
        //M5.Lcd.printf("%-22s", line);   // Leerzeichen überschreiben alten Text
        return;
    }

    // LoRa marker (erased again in BLE mode)
    if (ScanContext::scannerSource.load() == ScannerSource::LORA) {
        if (NetworkContext::wardrivingEnabled.load()) {  // wardrivingEnabled → network_context later
            bool hasFix = NetworkContext::gpsManager.isValid();
            int  gpsX   = 35;
            int  gpsY   = 2;

            drawGPSIcon(gpsX, gpsY, hasFix);
            M5.Lcd.setTextColor(hasFix ? GREEN : RED, 0x00C4);
            M5.Lcd.fillRect(gpsX + 13, gpsY, 150, 10, 0x00C4);
            M5.Lcd.setCursor(gpsX + 13, gpsY + 1);
            if (hasFix) {
                M5.Lcd.printf("%-5s SAT:%-2u %-4s PFL:%c",
                            NetworkContext::gpsManager.getSourceName(),
                            NetworkContext::gpsManager.getSatellites(),
                            "FIX",
                            LoraScanner::profileLetter());
            } else {
                // breit auffüllen, damit "PFL:x" von vorher überschrieben wird
                M5.Lcd.printf("%-5s SAT:%-2u %-12s",
                            NetworkContext::gpsManager.getSourceName(),
                            NetworkContext::gpsManager.getSatellites(),
                            "NO FIX");
            }
        }
    } else {
        if (NetworkContext::wardrivingEnabled.load()) {  // wardrivingEnabled → network_context later
            bool hasFix = NetworkContext::gpsManager.isValid();
            int  gpsX   = 35;
            int  gpsY   = 2;

            drawGPSIcon(gpsX, gpsY, hasFix);
            M5.Lcd.setTextColor(hasFix ? GREEN : RED, 0x00C4);
            M5.Lcd.fillRect(gpsX + 13, gpsY, 150, 10, 0x00C4);
            M5.Lcd.setCursor(gpsX + 13, gpsY + 1);
            M5.Lcd.printf("%-5s SAT:%-2u %-12s",
                        NetworkContext::gpsManager.getSourceName(),
                        NetworkContext::gpsManager.getSatellites(),
                        hasFix ? "FIX" : "NO FIX");
        }
    }
}

void drawStats(int sniffed, int sus, int spotted, int x, int y) {

    if (ScanContext::scannerSource.load() == ScannerSource::HONEYPOT) {
        const Honeypot::Stats hp = Honeypot::getStats();

        M5.Lcd.setTextColor(WHITE, 0x00C4);

        M5.Lcd.setCursor(x, y);
        M5.Lcd.printf("Vis %-4u", (unsigned)hp.connections);

        M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT);
        M5.Lcd.printf("Act %-4u", (unsigned)hp.activeScanners);

        M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT * 2);
        M5.Lcd.printf("Rte %-3u", (unsigned)hp.scanRate);

        M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT * 3);
        M5.Lcd.printf("Dev %-4u", (unsigned)hp.uniqueScanners);

        return;
    }
    if (ScanContext::scannerSource.load() == ScannerSource::LORA) {
        size_t mes = 0, lwa = 0;
        LoraScanner::nodeCounts(mes, lwa);
 
        M5.Lcd.setTextColor(WHITE, 0x00C4);
        M5.Lcd.setCursor(x, y);
        M5.Lcd.printf("Nod %-4u", (unsigned)(mes + lwa));
        M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT);
        M5.Lcd.printf("Pkt %-4u", (unsigned)LoraScanner::packetCount());
 
        M5.Lcd.setTextColor(GREEN, 0x00C4);
        M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT * 2);
        M5.Lcd.printf("Mes %-4u", (unsigned)mes);
 
        M5.Lcd.setTextColor(TFT_ORANGE, 0x00C4);
        M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT * 3);
        M5.Lcd.printf("LWA %-4u", (unsigned)lwa);
        return;
    }

    M5.Lcd.setTextColor(WHITE, 0x00C4);
    M5.Lcd.setCursor(x, y);                         M5.Lcd.printf("Spt %-4d", spotted);
    M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT);     M5.Lcd.printf("Snf %-4d", sniffed);
    M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT * 2); M5.Lcd.printf("Bcn %-4d", ScanContext::beaconsFound.load());
    M5.Lcd.setTextColor(RED, 0x00C4);
    M5.Lcd.setCursor(x, y + STATS_LINE_HEIGHT * 3); M5.Lcd.printf("Sus %-4d", sus);
}

void drawXPBar(int x, int y, bool forceRedraw = false)
{
    static uint32_t lastLevel = UINT32_MAX;
    static int lastPercentStep = -1;
    static String lastTitle = "";

    uint32_t level = DeviceContext::xpManager.getLevel();

    int percentStep =
        DeviceContext::xpManager.getProgressPercent() / 10;

    String title = DeviceContext::xpManager.getTitle();

    bool levelChanged   = (level != lastLevel);
    bool percentChanged = (percentStep != lastPercentStep);
    bool titleChanged   = (title != lastTitle);

    if (!forceRedraw &&
        !levelChanged &&
        !percentChanged &&
        !titleChanged) {
        return;
    }

    lastLevel = level;
    lastPercentStep = percentStep;
    lastTitle = title;

    // REAL percent for drawing
    int realPercent =
        DeviceContext::xpManager.getProgressPercent();

    M5.Lcd.setTextColor(GREEN, 0x00C4);

    // --------------------------------------------------------
    // Level
    // --------------------------------------------------------
    if (levelChanged || forceRedraw) {
        M5.Lcd.fillRect(x, y, 50, 16, 0x00C4);
        M5.Lcd.setCursor(x, y);
        M5.Lcd.printf("LV%u", level);
    }

    // --------------------------------------------------------
    // XP Bar
    // --------------------------------------------------------
    if (percentChanged || levelChanged || forceRedraw) {

        M5.Lcd.drawRect(XP_BAR_X, y, XP_BAR_W, XP_BAR_H, GREEN);

        int fillW =
            (XP_BAR_W - 2) * realPercent / 100;

        if (fillW > 0) {
            M5.Lcd.fillRect(
                XP_BAR_X + 1,
                y + 1,
                fillW,
                XP_BAR_H - 2,
                GREEN
            );
        }

        if (fillW < XP_BAR_W - 2) {
            M5.Lcd.fillRect(
                XP_BAR_X + 1 + fillW,
                y + 1,
                XP_BAR_W - 2 - fillW,
                XP_BAR_H - 2,
                BLACK
            );
        }
    }

    // --------------------------------------------------------
    // Title
    // --------------------------------------------------------
    if (titleChanged || forceRedraw) {
        M5.Lcd.fillRect(
            TITLE_TEXT_X,
            y,
            140,
            16,
            0x00C4
        );
        M5.Lcd.setTextColor(GREEN);
        M5.Lcd.setCursor(TITLE_TEXT_X, y);
        M5.Lcd.print(title);
    }
}

void showResearchMode() {
    bool currentState = UIContext::isResearchModeActive.load();

    int cx = 7;
    int cy = 7;    

    uint16_t col = currentState ? 0x07FF : 0x4208;

    M5.Lcd.drawCircle(cx, cy, 4, col);
    M5.Lcd.drawLine(cx + 3, cy + 3, cx + 6, cy + 6, col);
}

void showFindingCounter(int sniffed, int sus, int spotted) {
    if (MenuController::isOpen() || SusDeviceView::isOpen() || FinderListView::isOpen() || ApproachView::isOpen() || FileManagerView::isOpen() || UIContext::helpOverlayVisible || ConnectedDeviceView::isOpen() || GattConsoleView::isOpen() ) return;
    updateBatteryState();

    M5.Lcd.setTextSize(1);
    drawStatusIcons(STATUS_ICON_X, STATUS_BAR_Y);
    drawBatteryIcon(215, STATUS_BAR_Y, displayedPercent, UIContext::isChargingState.load());
    drawStats(sniffed, sus, spotted, STATS_X, STATS_Y_START);
    drawXPBar(LEVEL_TEXT_X, BOTTOM_BAR_Y, false);
    showResearchMode();
}