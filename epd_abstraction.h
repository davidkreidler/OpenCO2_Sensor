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
  EXIT_DISPLAY,
  NUM_DISPLAY_OPTIONS
};
enum FUNMenuOptions {
  RAINBOW,
  SNAKE,
  DINO,
  BIRD,
  TICTACTOE,
  EXIT_FUN,
  NUM_FUN_OPTIONS
};

/* ENGLISH */
const char* EnglishMenuItems[NUM_OPTIONS] = {
  "LED",
  "Display",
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
  "English",
  "Font",
  "Exit"
};
const char* EnglishFUNmenuItems[NUM_FUN_OPTIONS] = {
  "Rainbow",
  "Snake",
  "Dino",
  "Bird",
  "TicTacToe",
  "Exit"
};

/* GERMAN */
const char* GermanMenuItems[NUM_OPTIONS] = {
  "LED",
  "Display",
  "Kalibrieren",
  "Historie",
  "WLAN",
  "Info",
  "Spass"
};
const char* GermanLEDmenuItems[NUM_LED_OPTIONS] = {
  "Batterie",
  "mit USB",
  "Farbe",
  "Hell",
  "Beenden"
};
const char* GermanOptionsMenuItems[NUM_DISPLAY_OPTIONS] = {
  "Battery",
  "Invert",
  "Einheit",
  "German",
  "Schrift",
  "Beenden"
};
const char* GermanFUNmenuItems[NUM_FUN_OPTIONS] = {
  "Regenbogen",
  "Schlange",
  "Dino",
  "Vogel",
  "TicTacToe",
  "Beenden"
};

/* WEB SETTINGS PAGE (/settings) - texts in both languages, HTML entities for umlauts */
enum WebTexts {
  WT_TITLE,
  WT_SAVED,
  WT_INVALID,
  WT_CURRENT_VALUE,
  WT_USER_CORRECTION,
  WT_SW_WARNING,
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
  NUM_WEB_TEXTS
};
const char* EnglishWebTexts[NUM_WEB_TEXTS] = {
  "Temperature correction",
  "Saved.",
  "Invalid value. Allowed:",
  "Current value displayed",
  "User correction",
  "Part of the correction is applied in software. Humidity is not compensated for this part.",
  "Correction of the displayed temperature in",
  "Negative lowers the displayed value (e.g. heat source nearby).<br>Positive raises the displayed value (e.g. cold window).",
  "Save",
  "When applying the new correction value with the save button, the temperature jumps up by up to ~{N} degrees and after about 5 minutes the value is stable.",
  "The relative humidity is corrected by the sensor together with the temperature offset set in the sensor.",
  "While in battery mode, applying a correction with positive temperature offset does not affect the sensor&#39;s humidity values unlike it would do in modes with USB-C plugged in.",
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
  "or install signed firmware from file (FIRMWARE_SIGNED.BIN):",
  "Checking GitHub for a new release...",
  "Download and install",
  "Firmware is up to date",
  "Could not check for updates",
  "Downloading",
  "Installing",
  ", do not unplug the sensor (about 1 minute)...",
  "Update failed:",
  "Back Mainpage",
  "Choose file"
};
const char* GermanWebTexts[NUM_WEB_TEXTS] = {
  "Temperaturkorrektur",
  "Gespeichert.",
  "Ung&uuml;ltiger Wert. Erlaubt:",
  "Aktuell angezeigter Wert",
  "Korrekturwert",
  "Ein Teil der Korrektur wird per Software angewendet. Die Luftfeuchte wird f&uuml;r diesen Teil nicht korrigiert.",
  "Korrektur der angezeigten Temperatur in",
  "Negativ senkt den angezeigten Wert (z.&nbsp;B. W&auml;rmequelle in der N&auml;he).<br>Positiv hebt den angezeigten Wert an (z.&nbsp;B. kaltes Fenster).",
  "Speichern",
  "Beim Speichern eines neuen Korrekturwerts springt die Temperatur um bis zu ca. {N} Grad nach oben; nach ca. 5&nbsp;Minuten ist der Wert stabil.",
  "Die relative Luftfeuchte wird vom Sensor zusammen mit dem im Sensor gesetzten Temperatur-Offset korrigiert.",
  "Im Akkubetrieb wirkt sich eine Korrektur mit positivem Temperatur-Offset nicht auf die Luftfeuchtewerte des Sensors aus, anders als bei eingestecktem USB-C.",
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
  "oder signierte Firmware aus Datei installieren (FIRMWARE_SIGNED.BIN):",
  "Suche auf GitHub nach einer neuen Version...",
  "Download und Installation von",
  "Firmware ist aktuell",
  "Update-Pr&uuml;fung fehlgeschlagen",
  "Download von",
  "Installiere",
  ", Sensor nicht abstecken (ca. 1 Minute)...",
  "Update fehlgeschlagen:",
  "Zur&uuml;ck Hauptseite",
  "Datei ausw&auml;hlen"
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
const char* webText(int id);
extern bool webEnglish;

#endif /* EPD_ABSTRACTION_H */
