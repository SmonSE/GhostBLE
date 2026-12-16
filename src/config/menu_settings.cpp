#include "menu_settings.h"
#include "ui/menu/menu_controller.h"
#include "infrastructure/logging/logger.h"
#include "app/context/scan_context.h"

MenuSettings menuSettings;

static constexpr uint8_t LOG_MASK_VERSION = 1;
static const char* NS = "ghostble_menu";

void MenuSettings::begin() {
    prefs.begin(NS, true);

    MenuController::setAudioEnabled   (prefs.getBool("audioEn",   true));
    MenuController::setAudioSuspicious(prefs.getBool("audioSusp", true));
    MenuController::setAudioFlock     (prefs.getBool("audioFlock",true));
    MenuController::setAudioDrone     (prefs.getBool("audioDrone",true));
    MenuController::setAudioFlipper   (prefs.getBool("audioFlip", true));

    uint8_t alarmVol = prefs.getUChar("alarmVol", 150);
    MenuController::setAlarmVolumeSilent(alarmVol);

    uint8_t brightness = prefs.getUChar("brightness", 128);
    MenuController::setBrightness(brightness);

    bool research   = prefs.getBool("research",  false);
    bool wardriving = prefs.getBool("wardrive",  false);
    bool skipApple = prefs.getBool("skipApple", true);

    uint16_t logMask = logGetEnabledCategories();   // Default aus logger.cpp
    if (prefs.getUChar("logMaskVer", 0) == LOG_MASK_VERSION) {
        logMask = prefs.getUShort("logMask", logMask);
    }

    prefs.end();

    logSetEnabledCategories(logMask);

    MenuController::setSkipAppleGatt(skipApple);
    MenuController::setResearchMode(research);
    MenuController::setWardriving(wardriving);

    LOG(LOG_SYSTEM, "Menu settings loaded");
}

void MenuSettings::save() {
    prefs.begin(NS, false);

    prefs.putBool("audioEn",   MenuController::getAudioEnabled());
    prefs.putBool("audioSusp", MenuController::getAudioSuspicious());
    prefs.putBool("audioFlock",MenuController::getAudioFlock());
    prefs.putBool("audioDrone",MenuController::getAudioDrone());
    prefs.putBool("audioFlip", MenuController::getAudioFlipper());
    prefs.putUChar("brightness", MenuController::getBrightness());
    prefs.putUChar("alarmVol", MenuController::getAlarmVolume());

    prefs.putBool("research",  MenuController::getResearchMode());
    prefs.putBool("wardrive",  MenuController::getWardriving());

    prefs.putUShort("logMask", logGetEnabledCategories());
    prefs.putUChar("logMaskVer", LOG_MASK_VERSION);

    prefs.putBool("skipApple", MenuController::getSkipAppleGatt());

    prefs.end();
    LOG(LOG_CONTROL, "Menu settings saved to NVS");
}
