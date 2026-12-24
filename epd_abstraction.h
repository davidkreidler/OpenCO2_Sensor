#ifndef EPD_ABSTRACTION_H
#define EPD_ABSTRACTION_H

#include <stdlib.h>

enum MenuOptions {
  LED,
  DISPLAY_MENU,
  CALIBRATE,
  HISTORY,
  WLAN,
  INFO,
  FUN,
  NUM_OPTIONS
};
enum LEDMenuOptions {
  onBATTERY,
  onUSB,
  COLOR,
  BRIGHTNESS,
  EXIT_LED,
  NUM_LED_OPTIONS
};
enum DisplayMenuOptions {
  MAX_BATTERY,
  INVERT,
  TEMP_UNIT,
  LANGUAGE,
  FONT,
  ALTITUDE,
  EXIT_DISPLAY,
  NUM_DISPLAY_OPTIONS
};
enum FUNMenuOptions {
  RAINBOW,
  SNAKE,
  DINO,
  BIRD,
  TICTACTOE,
  REACTION,
  EXIT_FUN,
  NUM_FUN_OPTIONS
};

/* ENGLISH */
const char* EnglishMenuItems[NUM_OPTIONS] = {
  "LED",
  "Settings",
  "Calibrate",
  "History",
  "Wi-Fi",
  "Info",
  "Fun"
};
const char* EnglishLEDmenuItems[NUM_LED_OPTIONS] = {
  "Battery",
  "on USB",
  "Color",
  "Bright",
  "Exit"
};
const char* EnglishOptionsMenuItems[NUM_DISPLAY_OPTIONS] = {
  "Battery",
  "Invert",
  "Unit",
  "Language",
  "Font",
  "Height",
  "Exit"
};
const char* EnglishFUNmenuItems[NUM_FUN_OPTIONS] = {
  "Rainbow",
  "Snake",
  "Dino",
  "Bird",
  "TicTacToe",
  "Tipsy Test",
  "Exit"
};

/* GERMAN */
const char* GermanMenuItems[NUM_OPTIONS] = {
  "LED",
  "Einstellung",
  "Kalibrieren",
  "Historie",
  "WLAN",
  "Info",
  "Spass"
};
const char* GermanLEDmenuItems[NUM_LED_OPTIONS] = {
  "Akku",
  "mit USB",
  "Farbe",
  "Hell",
  "Beenden"
};
const char* GermanOptionsMenuItems[NUM_DISPLAY_OPTIONS] = {
  "Akku",
  "Invert",
  "Einheit",
  "Sprache",
  "Schrift",
  "Höhe",
  "Beenden"
};
const char* GermanFUNmenuItems[NUM_FUN_OPTIONS] = {
  "Regenbogen",
  "Schlange",
  "Dino",
  "Vogel",
  "TicTacToe",
  "Promille",
  "Beenden"
};

/* WEB SETTINGS PAGE (/settings) - texts in both languages, HTML entities for umlauts */
enum WebTexts {
  WT_TITLE,
  WT_SAVED,
  WT_INVALID,
  WT_NOTE,
  WT_CORR_LABEL,
  WT_CORR_HINT,
  WT_SAVE,
  WT_JUMP,
  WT_HUMIDITY,
  WT_BATTERY_NOTE,
  WT_DEVICE_SETTINGS,
  WT_TEMP_UNIT,
  WT_LANGUAGE,
  WT_LANGUAGE_VALUE,
  WT_INVERT,
  WT_ON,
  WT_OFF,
  WT_TOGGLE,
  WT_MAIN_TEMPERATURE,
  WT_MAIN_HUMIDITY,
  WT_MAIN_HISTORY,
  WT_MAIN_VERSION,
  WT_TILE_TOOLTIP,
  WT_FONT,
  WT_OTA_CHECK,
  WT_OTA_FILE,
  WT_OTA_CHECKING,
  WT_OTA_INSTALL,
  WT_OTA_UPTODATE,
  WT_OTA_NOCHECK,
  WT_OTA_DOWNLOADING,
  WT_OTA_INSTALLING,
  WT_OTA_NOUNPLUG,
  WT_OTA_FAILED,
  WT_BACK_MAIN,
  WT_OTA_CHOOSE,
  WT_LED,
  WT_ALTITUDE,
  WT_BATTERY,
  WT_OTA_DONE,
  WT_OTA_SIGNATURE,
  WT_OTA_SIGNED_ONLY,
  NUM_WEB_TEXTS
};
const char* EnglishWebTexts[NUM_WEB_TEXTS] = {
  "Temp. correction",
  "Saved.",
  "Invalid value. Allowed:",
  "Note",
  "Correction of the displayed temperature in",
  "Negative: lower (e.g. heat source nearby).<br>Positive: higher (e.g. cold window).",
  "Save",
  "After saving, the temperature first jumps by up to ~{N} degrees, stable after about 5 minutes.",
  "The sensor corrects the humidity as well.",
  "On battery, a positive offset does not change the humidity.",
  "Device settings",
  "Temperature unit",
  "Display language",
  "English",
  "Invert display",
  "On",
  "Off",
  "Toggle",
  "Temperature",
  "Humidity",
  "History",
  "Installed Version:",
  "Settings and temperature correction",
  "Font",
  "Check for firmware update",
  "or install signed file (FIRMWARE_SIGNED.BIN):",
  "Checking GitHub...",
  "Download and install",
  "Firmware is up to date",
  "Could not check for updates",
  "Downloading",
  "Installing",
  ", do not unplug the sensor (about 1 minute)...",
  "Update failed:",
  "Back Mainpage",
  "Choose file",
  "LED (USB power)",
  "Height above sea level (m)",
  "Charge battery to",
  "Done, the sensor restarts now.",
  "invalid signature",
  "Only signed releases can be installed here, unsigned firmware can be copied to the sensor's USB drive."
};
const char* GermanWebTexts[NUM_WEB_TEXTS] = {
  "Temp-Korrektur",
  "Gespeichert.",
  "Ung&uuml;ltiger Wert. Erlaubt:",
  "Hinweis",
  "Korrektur der angz. Temperatur in",
  "Negativ: niedriger (z.B. W&auml;rmequelle in der N&auml;he).<br>Positiv: h&ouml;her (z.B. kaltes Fenster).",
  "Speichern",
  "Nach dem Speichern springt die Temperatur zuerst um bis zu ca. {N} Grad, stabil nach ca. 5 Minuten.",
  "Der Sensor korrigiert die Luftfeuchte mit.",
  "Im Akkubetrieb &auml;ndert ein positiver Offset die Luftfeuchte nicht.",
  "Ger&auml;teeinstellungen",
  "Temperatur-Einheit",
  "Sprache Display",
  "Deutsch",
  "Display invertieren",
  "An",
  "Aus",
  "Umschalten",
  "Temperatur",
  "Luftfeuchte",
  "Historie",
  "Installierte Version:",
  "Einstellungen und Temperaturkorrektur",
  "Schrift",
  "Nach Firmware-Update suchen",
  "oder signierte Datei installieren (FIRMWARE_SIGNED.BIN):",
  "Suche auf GitHub...",
  "Download und Installation von",
  "Firmware ist aktuell",
  "Update-Pr&uuml;fung fehlgeschlagen",
  "Download von",
  "Installiere",
  ", Sensor nicht abstecken (ca. 1 Minute)...",
  "Update fehlgeschlagen:",
  "Zur&uuml;ck Hauptseite",
  "Datei ausw&auml;hlen",
  "LED (USB-Betrieb)",
  "H&ouml;he &uuml;. Meer (m)",
  "Akku laden bis",
  "Fertig, der Sensor startet jetzt neu.",
  "ung&uuml;ltige Signatur",
  "Hier lassen sich nur signierte Versionen installieren. Eigene Firmware auf das USB-Laufwerk des Sensors kopieren."
};

typedef struct {
    uint8_t humidity : 7;      // 7 bits (range 0 to 100)
    uint16_t temperature : 9;  // 9 bits (/10= range 0 to 51.1°C )
} tempHumData;

void handleButtonPress();
void changeFont(int font);
void displayWelcome();
void initEpdOnce();
void displayInitTestMode();
void displayInit();
void displayLowBattery();
void displayWriteError(char errorMessage[256]);
void displayWriteMeasuerments(uint16_t co2, uint16_t temperature, uint16_t humidity);
void displayWriteTestResults(float voltage, uint16_t sensorStatus);
void displayBattery(uint8_t percentage);
void updateDisplay();
void displayImage(const unsigned char* image_buffer);
void displayCalibrationWarning();
void DisplayCalibrationFail();
void DisplayCalibrationResult(int correction);
void displayWiFi(bool useWiFi);
void displayWiFiStrengh();
void toggleInvertDisplay();
void toggleTempUnit();
void toggleLanguage();
void toggleFont();
void toggleLEDonUSB();
void setAltitude(uint16_t meters);
const char* webText(int id);
extern bool webEnglish;

#endif /* EPD_ABSTRACTION_H */
