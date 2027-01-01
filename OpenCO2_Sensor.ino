/*
   OpenCO2 Sensor using ESP32 and SCD4x

   Arduino board: ESP32S2 Dev Module
   Required Arduino libraries:
   - esp32 waveshare epd
   - FastLED
   - Sensirion Core
   - Sensirion I2C SCD4x: https://github.com/Sensirion/arduino-i2c-scd4x
   - WiFiManager: https://github.com/tzapu/WiFiManager
   - ArduinoMqttClient (if MQTT is defined)
*/
#define VERSION "v7.1"

#define HEIGHT_ABOVE_SEA_LEVEL 50             // Berlin
#define TZ_DATA "CET-1CEST,M3.5.0,M10.5.0/3"  // Europe/Berlin time zone from https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
#define LIGHT_SLEEP_TIME 500
#define DEEP_SLEEP_TIME 29124             // 30 sec
#define DEEP_SLEEP_TIME_NO_DISPLAY_UPDATE DEEP_SLEEP_TIME + 965 // offset for no display update
static unsigned long lastMeasurementTimeMs = 0;
#define TEMP_SETTLE_TIME (3 * 60 * 1000)  // 3 min, temperature and humidity are not reported this long after the SCD4x (re)started
static unsigned long scd4xStartTimeMs = 0;
static bool tempSettled = false;

/* Includes display */
#include "DEV_Config.h"
#include "epd_abstraction.h"
#define DISPLAY_POWER   GPIO_NUM_45
#define LED_POWER       GPIO_NUM_9
#define LED_PIN         GPIO_NUM_39
#define USB_PRESENT     GPIO_NUM_4
#define BATTERY_VOLTAGE GPIO_NUM_5
#define BUTTON          GPIO_NUM_0
#define DISABLE_CHARGING GPIO_NUM_10

/* welcome */
#include <EEPROM.h>
#include <Preferences.h>
Preferences preferences;

/* WIFI */
#include <WiFi.h>
#include <WiFiManager.h>
WiFiManager wifiManager;

#define airgradient
#ifdef airgradient
/* use https://github.com/geerlingguy/internet-pi to store values */
#include <WebServer.h>
const int port = 9925;
WebServer server(port);

/* OTA update: the browser checks version.txt, downloads FIRMWARE.BIN from GitHub Pages and
   uploads it to the sensor (the ESP32-S2 has too little RAM for HTTPS itself).
   Uploads must be signed with the release key (needs -DUPDATE_SIGN in build_opt.h). */
#include <Update.h>
#define OTA_VERSION_URL "https://davidkreidler.github.io/OpenCO2_Sensor/version.txt"
#define OTA_FIRMWARE_URL "https://davidkreidler.github.io/OpenCO2_Sensor/FIRMWARE.BIN"
static const char otaPublicKey[] =  // ECDSA P-256, the private key is the OTA_SIGNING_KEY secret of the GitHub repo
  "-----BEGIN PUBLIC KEY-----\n"
  "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEl+3nUg98U5c6yUCOERCdNMRWd5jH\n"
  "STSw6ukmVuX9mfyewjDflyci085fphwUeqnP9YCTqI9AD1Exi593Assx0Q==\n"
  "-----END PUBLIC KEY-----\n";
bool restartForUpdate;  // set after a successful upload, restart from loop() after the response is sent
UpdateClass signedUpdate;  // own instance: the signature check must not affect the setup portal update (WiFiManager uses the global Update)
#endif /* airgradient */

// #define MQTT
#ifdef MQTT
#ifdef airgradient
#error only activate one: MQTT or airgradient
#endif /* airgradient */
#include <ArduinoMqttClient.h>
WiFiClient wifiClient;
MqttClient mqttClient(wifiClient);
char mqtt_server[40];
char mqtt_port[6];
char api_token[34];

WiFiManagerParameter custom_mqtt_server("server", "mqtt server", mqtt_server, 40);
WiFiManagerParameter custom_mqtt_port("port", "mqtt port", mqtt_port, 6);
WiFiManagerParameter custom_api_token("apikey", "API token", api_token, 32);
#endif /* MQTT */

/* led */
#include <FastLED.h>
CRGB leds[1];
#include "driver/rtc_io.h"

/* scd4x */
#include <Arduino.h>
#include <SensirionI2cScd4x.h>
#include <Wire.h>
SensirionI2cScd4x scd4x;

#include "USB.h"
#include "FirmwareMSC.h"
FirmwareMSC MSC_Update;

RTC_DATA_ATTR bool USB_ACTIVE = false, initDone = false, BatteryMode = false, comingFromDeepSleep = false;
RTC_DATA_ATTR bool LEDonBattery, LEDonUSB, useSmoothLEDcolor, invertDisplay, useFahrenheit, useWiFi, english, limitMaxBattery;
RTC_DATA_ATTR uint8_t ledbrightness, HWSubRev, font, skipMeasurement = 10;

/* TEST_MODE */
RTC_DATA_ATTR bool TEST_MODE;
RTC_DATA_ATTR uint16_t sensorStatus;
RTC_DATA_ATTR uint64_t serialNumber;

RTC_DATA_ATTR uint16_t co2 = 420;
RTC_DATA_ATTR float temperature = 0.0f, humidity = 0.0f;

RTC_DATA_ATTR uint16_t currentIndex = 0;
RTC_DATA_ATTR bool overflow = false;
#define NUM_MEASUREMENTS (24*120)
RTC_DATA_ATTR uint16_t co2measurements[NUM_MEASUREMENTS];             // every 30 sec
RTC_DATA_ATTR tempHumData tempHumMeasurements[NUM_MEASUREMENTS / 4];  // every 2 minutes

/* WIFI */
bool shouldSaveConfig = false;
void saveConfigCallback() {
  shouldSaveConfig = true;
}

#ifdef airgradient
const static byte tblFavicon[] PROGMEM = {
  0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
  0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x30, 0x08, 0x03, 0x00, 0x00, 0x00, 0x60, 0xDC, 0x09,
  0xB5, 0x00, 0x00, 0x00, 0x19, 0x74, 0x45, 0x58, 0x74, 0x53, 0x6F, 0x66, 0x74, 0x77, 0x61, 0x72,
  0x65, 0x00, 0x41, 0x64, 0x6F, 0x62, 0x65, 0x20, 0x49, 0x6D, 0x61, 0x67, 0x65, 0x52, 0x65, 0x61,
  0x64, 0x79, 0x71, 0xC9, 0x65, 0x3C, 0x00, 0x00, 0x00, 0x06, 0x50, 0x4C, 0x54, 0x45, 0x4D, 0x93,
  0x51, 0xFF, 0xFF, 0xFF, 0xF3, 0x08, 0xB3, 0x68, 0x00, 0x00, 0x00, 0x02, 0x74, 0x52, 0x4E, 0x53,
  0xFF, 0x00, 0xE5, 0xB7, 0x30, 0x4A, 0x00, 0x00, 0x00, 0x8B, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA,
  0xDC, 0xD6, 0x3B, 0x12, 0x80, 0x20, 0x0C, 0x45, 0xD1, 0x9B, 0xFD, 0x6F, 0xDA, 0xCE, 0x41, 0xC8,
  0x57, 0x44, 0x1D, 0x28, 0xE1, 0x1D, 0x0A, 0x08, 0x13, 0x10, 0x65, 0x70, 0x0E, 0x65, 0xCD, 0x49,
  0xAB, 0x86, 0x20, 0x3E, 0x10, 0xC2, 0x78, 0x47, 0xC8, 0xE4, 0x5B, 0x41, 0x2A, 0xDF, 0x08, 0x72,
  0xF9, 0x3A, 0x60, 0x04, 0x90, 0x12, 0xF7, 0x01, 0xE4, 0xC4, 0x7B, 0x80, 0x05, 0x80, 0x8F, 0x81,
  0xF9, 0x32, 0x74, 0xA0, 0xEF, 0x62, 0x03, 0xA3, 0xBE, 0x9E, 0x03, 0xD6, 0x9B, 0xDA, 0x1A, 0xD4,
  0x8F, 0xD5, 0xA8, 0x79, 0xAF, 0x34, 0x8A, 0x37, 0xBD, 0x05, 0x28, 0x9F, 0xD2, 0x0A, 0x20, 0x31,
  0x90, 0xDF, 0x03, 0x51, 0xDB, 0x4D, 0xB2, 0x3F, 0x88, 0x33, 0x89, 0xDF, 0xFF, 0xBD, 0x96, 0xD5,
  0xAC, 0x7A, 0x53, 0x53, 0x40, 0x6C, 0x10, 0x7C, 0x1D, 0xFA, 0x89, 0xE8, 0x73, 0xD2, 0xEF, 0x70,
  0x09, 0x1C, 0x02, 0x0C, 0x00, 0xB9, 0xE7, 0x04, 0x19, 0xD7, 0xEF, 0x56, 0xBE, 0x00, 0x00, 0x00,
  0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82
};
void handleFavicon() {
  server.sendHeader("Content-Encoding", "identity");
  server.send_P(200, "image/png", (const char*)tblFavicon, sizeof(tblFavicon));
}

/* USB power: after every start of the periodic measurement the SCD4x applies the temperature
   offset (6.7 degC with WiFi) again step by step. If the device is already warm,
   temperature and humidity are wrong for the first minutes. */
void startMeasurement() {
  scd4x.startPeriodicMeasurement();
  scd4xStartTimeMs = millis();
  tempSettled = false;
}

bool temperatureSettled() {
  if (millis() - scd4xStartTimeMs >= TEMP_SETTLE_TIME) tempSettled = true;  // stays true when millis() overflows
  return tempSettled;
}

String GenerateMetrics() {
  String message = "";
  String idString = "{id=\"" + String("Open CO2 Sensor") + "\",mac=\"" + WiFi.macAddress().c_str() + "\"}";

  message += "# HELP rco2 CO2 value, in ppm\n";
  message += "# Version: ";
  message += VERSION;
  message += "\n";
  message += "# TYPE rco2 gauge\n";
  message += "rco2";
  message += idString;
  message += String(co2);
  message += "\n";

  if (!temperatureSettled()) return message;  // no value is better than a wrong one

  message += "# HELP atmp Temperature, in degrees Celsius\n";
  message += "# TYPE atmp gauge\n";
  message += "atmp";
  message += idString;
  message += String(temperature);
  message += "\n";

  message += "# HELP rhum Relative humidity, in percent\n";
  message += "# TYPE rhum gauge\n";
  message += "rhum";
  message += idString;
  message += String(humidity);
  message += "\n";

  return message;
}

String getHexColors(uint16_t co2) {
  int red, green, blue;
  getColor(co2, &red, &green, &blue);
  char hexString[7];
  sprintf(hexString, "%02X%02X%02X", red, green, blue);
  return String(hexString);
}

void HandleRootClient() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", "");

  String message = "<!DOCTYPE html>\n <html>\n";
  message += "<head>\n <title>OpenCO2 Sensor</title>\n <link rel='icon' href='/favicon.ico' type='image/png' />\n <meta http-equiv='refresh' content='300'>\n";
  message += "<style> .container { display: flex; gap: 15px; } .rounded-box { font-family: Verdana, Geneva, sans-serif; width: 400px; height: 300px; border-radius: 25px; position: relative; display: flex; flex-direction: column; justify-content: center; font-size: 4em; border: 4px solid grey; } .descr-text { position: absolute; top: 10px; left: 10px; font-size: 0.5em; } .center-text { font-size: 1.5em; text-align: center; } .unit-text { font-size: 0.5em; } </style>";
  message += "</head>\n";

  message += "<script src='https://cdn.plot.ly/plotly-3.0.1.min.js' charset='utf-8'></script>\n";
  message += "<body style='color: grey; background: black;'>\n";

  message += "<div class='container'><div class='rounded-box' style='background-color:#" + getHexColors(co2) + "; color:'grey';'><div class='descr-text'>CO2</div><div class='center-text'><b>" + String(co2) + "</b><div class='unit-text'>ppm</div></div></div>\n";
  char tempString[6];
  if (useFahrenheit) sprintf(tempString, "%.1f",(temperature * 1.8f) + 32.0f);  // convert to °F
  else               sprintf(tempString, "%.1f", temperature);
  message += "<div class='rounded-box'><div class='descr-text'>Temperature</div><div class='center-text'><b>" + String(tempString) + "</b><div class='unit-text'>";
  message += String(useFahrenheit? "*F": "*C") + "</div></div></div>\n";
  message += "<div class='rounded-box'><div class='descr-text'>Humidity</div><div class='center-text'><b>" + String((int)humidity) + "</b><div class='unit-text'>%</div></div></div></div>\n";
  message += "<div id='CO2Plot' style='width:100%;max-width:1400px'></div>\n";
  message += "<div id='TempHumPlot' style='width:100%;max-width:1400px'></div>\n";

  message += "<a target='_blank' rel='noopener noreferrer' href='https://github.com/davidkreidler/OpenCO2_Sensor/releases'>Installed Version: ";
  message += VERSION;
  message += "</a>\n";
  message += " <button onclick='checkUpdate()'>Check for firmware update</button> <span id='update'></span>";
  message += " <label>or install signed firmware from file (FIRMWARE_SIGNED.BIN): <input type='file' accept='.bin' onchange='upload(this.files[0], this.files[0].name)'></label>\n";
  message += "<script>let e = document.getElementById('update'), latest;\n";
  message += "function versionNumber(s) { let m = /^v(\\d+)\\.(\\d+)$/.exec(s.trim()); return m ? m[1] * 1000 + +m[2] : 0; }\n";
  message += "function checkUpdate() { e.innerHTML = 'Checking GitHub for a new release...';\n";
  message += " fetch('" OTA_VERSION_URL "', { cache: 'no-store' }).then(r => r.text()).then(t => { latest = t.trim();\n";
  message += "  if (versionNumber(latest) > versionNumber('" VERSION "')) e.innerHTML = \"<button onclick='install()'>Download and install \" + latest + \"</button>\";\n";
  message += "  else e.innerHTML = versionNumber(latest) ? 'Firmware is up to date' : 'Could not check for updates';\n";
  message += " }).catch(() => e.innerHTML = 'Could not check for updates'); }\n";
  message += "function install() { e.innerHTML = 'Downloading ' + latest + '...';\n";
  message += " fetch('" OTA_FIRMWARE_URL "', { cache: 'no-store' }).then(r => { if (!r.ok) throw 'download failed (HTTP ' + r.status + ')'; return r.blob(); })\n";
  message += " .then(b => upload(b, latest)).catch(err => e.innerHTML = 'Update failed: ' + err); }\n";
  message += "function upload(b, name) { e.innerHTML = 'Installing ' + name + ', do not unplug the sensor (about 1 minute)...'; let f = new FormData(); f.append('firmware', b, 'FIRMWARE.BIN');\n";
  message += " fetch('/update?size=' + b.size, { method: 'POST', body: f }).then(r => r.text()).then(t => { e.innerHTML = t; if (t.startsWith('Done')) setTimeout(() => location.reload(), 30000); })\n";
  message += " .catch(err => e.innerHTML = 'Update failed: ' + err); }</script>\n";
  message += "<script>\n";

  char time[20];
  struct tm timeinfo;
  getLocalTime(&timeinfo);
  strftime(time, 20, "%Y-%m-%dT%H:%M:%S", &timeinfo);
  message += "const endTime = new Date('" + String(time) + "').getTime();\n";

  uint16_t index;
  if (overflow) index = NUM_MEASUREMENTS;
  else          index = currentIndex;
  time_t now = mktime(&timeinfo);
  time_t timestamp = now - index * 30;
  struct tm* timeinfo2 = localtime(&timestamp);
  strftime(time, 20, "%Y-%m-%dT%H:%M:%S", timeinfo2);
  message += "const startTime = new Date('" + String(time) + "').getTime();\n";
  message += "const numPoints = " + String(index) + ";\n";

  message += "function generateValues(start, end, numPoints) { let values = []; let step = (end - start) / (numPoints - 1); for (let i = 0; i < numPoints; i++) { values.push(start + (step * i));} return values;}\n";
  message += "let times = generateValues(startTime, endTime, numPoints).map(time => new Date(time));\n";
  message += "const yValues = [";
  server.sendContent(message);

  const size_t bufferSize = 2048;
  String Buffer, Element;
  Buffer.reserve(bufferSize);
  for (int i = 0; i < index; i++) {
    Element = String(getCO2Measurement(i)) + ",";
    if (Buffer.length() + Element.length() > bufferSize) {
      server.sendContent(Buffer);
      Buffer = "";
   }
   Buffer += Element;
  }
  server.sendContent(Buffer);

  message = "];\n";
  message += "const data = [{x:times, y:yValues, mode:'lines', fill: 'tonexty', fillcolor: 'rgba(0, 100, 00, 0.3)', line: {color: '#006400'}}];\n";
  message += "const layout = {yaxis: {range: [Math.min(...data[0].y), Math.max(...data[0].y) * 1.05], title: {text: 'CO2 (ppm)', font: { color: '#006400',size: 20}}}, title: {text: 'History', font: { color: '#808080', size: 40}}, plot_bgcolor:'black', paper_bgcolor:'black'};\n";
  message += "Plotly.newPlot('CO2Plot', data, layout);\n";
  server.sendContent(message);

  Buffer = "const y1Values = [";
  index = index / 4.0;
  for (int i = 0; i < index; i++) {
    if (useFahrenheit) sprintf(tempString, "%.1f",(getTempMeasurement(i)/10.0 * 1.8f) + 32.0f);  // convert to °F
    else               sprintf(tempString, "%.1f", getTempMeasurement(i)/10.0);
    Element = String(tempString) + ",";
    if (Buffer.length() + Element.length() > bufferSize) {
      server.sendContent(Buffer);
      Buffer = "";
    }
    Buffer += Element;
  }
  server.sendContent(Buffer);

  Buffer = "];\nconst y2Values = [";
  for (int i = 0; i < index; i++) {
    Element = String(getHumMeasurement(i)) + ",";
    if (Buffer.length() + Element.length() > bufferSize) {
      server.sendContent(Buffer);
      Buffer = "";
    }
    Buffer += Element;
  }
  server.sendContent(Buffer);

  message = "];\nconst numPoints2 = " + String(index) + ";\n";
  message += "let times2 = generateValues(startTime, endTime, numPoints2).map(time => new Date(time));\n";
  message += "const data2 = [{x: times2, y: y1Values, name: 'Temperature', line: { color: '#FF4500' }, mode:'lines'}, {x: times2, y: y2Values, name: 'Humidity', line: { color: '#1E90FF' }, yaxis: 'y2', mode:'lines'}];\n";
  message += "const layout2 = { showlegend: false, yaxis: {title: {text: 'Temperature (*" + String(useFahrenheit? "F" : "C");
  message += ")', font: { color: '#FF4500',size: 20}}}, yaxis2: {title: {text: 'Humidity (%)', font: { color: '#1E90FF',size: 20}}, overlaying: 'y', side: 'right'}, plot_bgcolor:'black', paper_bgcolor:'black'};\n";
  message += "Plotly.newPlot('TempHumPlot', data2, layout2);\n";

  message += "</script>\n</body>\n</html>\n";
  server.sendContent(message);
  server.sendContent("");  // Send finish
}

void HandleRoot() {
  server.send(200, "text/plain", GenerateMetrics());
}

void HandleNotFound() {
  String message = "File Not Found\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += (server.method() == HTTP_GET) ? "GET" : "POST";
  message += "\nArguments: ";
  message += server.args();
  message += "\n";
  for (uint i = 0; i < server.args(); i++) {
    message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
  }
  server.send(404, "text/html", message);
}

/* firmware upload from the web UI, written to the other OTA partition */
void HandleUpdateUpload() {
  HTTPUpload &upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    static UpdaterECDSAVerifier *verifier = new UpdaterECDSAVerifier((const uint8_t *)otaPublicKey, sizeof(otaPublicKey), HASH_SHA256);
    signedUpdate.installSignature(verifier);         // accept only firmware signed with the release key
    signedUpdate.begin(server.arg("size").toInt());  // exact size, the signature is in the last 512 bytes
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    signedUpdate.write(upload.buf, upload.currentSize);  // no-op after an error, Update keeps it
  } else if (upload.status == UPLOAD_FILE_END) {
    signedUpdate.end(true);
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    signedUpdate.abort();
  }
}

void HandleUpdate() {
  if (signedUpdate.isFinished() && !signedUpdate.hasError()) {
    server.send(200, "text/plain", "Done, the sensor restarts now.");
    restartForUpdate = true;
  } else {
    server.send(500, "text/plain", String("Update failed: ") + signedUpdate.errorString() +
                ". Only signed releases can be installed here, unsigned firmware can be copied to the sensor's USB drive.");
  }
}
#endif /* airgradient */

#ifdef MQTT
void saveCredentials() {
  preferences.begin("co2-sensor", false);
  preferences.putString("mqtt_server", custom_mqtt_server.getValue());
  preferences.putString("mqtt_port", custom_mqtt_port.getValue());
  preferences.putString("api_token", custom_api_token.getValue());
  preferences.end();
}

void loadCredentials() {
  preferences.begin("co2-sensor", true);
  String s_mqtt_server = preferences.getString("mqtt_server", "");
  String s_mqtt_port = preferences.getString("mqtt_port", "");
  String s_api_token = preferences.getString("api_token", "");
  preferences.end();

  strcpy(mqtt_server, s_mqtt_server.c_str());
  strcpy(mqtt_port, s_mqtt_port.c_str());
  strcpy(api_token, s_api_token.c_str());
}
#endif /* MQTT */

float getTempOffset() {
  if (!BatteryMode) {
    if (useWiFi) return 6.7;  // with WiFi power saving, 12.2 without
    return 4.4;
  } else {
    return 0.0; // was with periodic measurment 0.8
  }
}

void initOnce() {
  initEpdOnce();

  if (EEPROM.read(0) != 1) TEST_MODE = true;
  if (TEST_MODE) {
    EEPROM.write(1, 3);  // write HWSubRev 3
    HWSubRev = 3;
    EEPROM.commit();

    Wire.end();
    if (HWSubRev < 3) {
      Wire.begin(33, 34);  // green, yellow
      digitalWrite(LED_POWER, LOW);   // LED on
      FastLED.addLeds<APA102, 40, 39, BGR>(leds, 1);
    } else {
      Wire.begin(3, 2);
      digitalWrite(LED_POWER, HIGH);  // LED on
      FastLED.addLeds<WS2812, LED_PIN, GRB>(leds, 1);
    }
    scd4x.begin(Wire, 0x62); // 0x62 is the default I2C address for SCD4x

    leds[0] = CRGB (5, 5, 5);
    FastLED.show();
    displayInitTestMode();

    scd4x.stopPeriodicMeasurement();
    // scd4x.performFactoryReset();
    // delay(100);
    int16_t selfTest = scd4x.performSelfTest(sensorStatus);
    if (selfTest != 0 /*NO_ERROR*/) sensorStatus=99;
  }

  preferences.begin("co2-sensor", true);
  useWiFi = preferences.getBool("WiFi", false);
  LEDonBattery = preferences.getBool("LEDonBattery", false);
  LEDonUSB = preferences.getBool("LEDonUSB", true);
  ledbrightness = preferences.getInt("ledbrightness", 5);
  limitMaxBattery = preferences.getBool("limitMaxBattery", true);
  font = preferences.getInt("font", 0);
  if (font == 2) font = 1; // remove gotham font
  changeFont(font);
  useSmoothLEDcolor = preferences.getBool("smoothLEDcolor", true);
  invertDisplay = preferences.getBool("invertDisplay", false);
  useFahrenheit = preferences.getBool("useFahrenheit", false);
  english = preferences.getBool("english", false);
  preferences.end();

  scd4x.stopPeriodicMeasurement();  // stop potentially previously started measurement
  scd4x.getSerialNumber(serialNumber);
  scd4x.setSensorAltitude(HEIGHT_ABOVE_SEA_LEVEL);
  scd4x.setAutomaticSelfCalibrationEnabled(1); // Or use setAutomaticSelfCalibrationTarget if needed
  scd4x.setTemperatureOffset(getTempOffset());
  if (!BatteryMode) startMeasurement();

  displayInit();
  delay(3000);  // Wait for co2 measurement
  initDone = true;
}

void getColor(uint16_t co2, int* red, int* green, int* blue) {
  *red = 0; *green = 0; *blue = 0;
  if (useSmoothLEDcolor) {
    if (co2 > 2000) {
      *red = 216; *green = 2; *blue = 131;  // magenta
    } else {
      *red = pow((co2 - 400),   2) / 10000;
      *green = -pow((co2 - 400), 2) / 4500 + 255;

      if (*red < 0)     *red = 0;
      if (*red > 255)   *red = 255;
      if (*green < 0)   *green = 0;
      if (*green > 255) *green = 255;
    }
  } else {
    if (co2 < 600) {
      *green = 255;
    } else if (co2 < 800) {
      *red = 60; *green = 200;
    } else if (co2 < 1000) {
      *red = 140; *green = 120;
    } else if (co2 < 1500) {
      *red = 200; *green = 60;
    } else if (co2 < 2000) {
      *red = 255;
    } else {
      *red = 216; *green = 2; *blue = 131;  // magenta
    }
  }
}

void setLED(uint16_t co2) {
  updateBatteryMode();
  if ((BatteryMode && !LEDonBattery)
      || (!BatteryMode && !LEDonUSB)) {
    // already off: sending data to the unpowered LED makes it flash red (hwsubrev 2)
    if (digitalRead(LED_POWER) == (HWSubRev == 3 ? LOW : HIGH)) return;
    leds[0] = CRGB (0, 0, 0);
    FastLED.show();
    if (HWSubRev == 3) digitalWrite(LED_POWER, LOW);  // LED OFF
    else               digitalWrite(LED_POWER, HIGH); // LED OFF
    return;
  }
  if (HWSubRev == 3) digitalWrite(LED_POWER, HIGH); // LED ON
  else               digitalWrite(LED_POWER, LOW);  // LED ON
  delay(10);

  int red, green, blue;
  getColor(co2, &red, &green, &blue);

  red   = (int)(red   * (ledbrightness / 100.0));
  green = (int)(green * (ledbrightness / 100.0));
  blue  = (int)(blue  * (ledbrightness / 100.0));

  leds[0] = CRGB (red, green, blue);
  FastLED.show();
}

void lowBatteryMode() {
  scd4x.stopPeriodicMeasurement();
  scd4x.powerDown();
  displayLowBattery();
  gpio_hold_dis(LED_POWER);

  /* Wakeup by usb power */
  rtc_gpio_pullup_dis(USB_PRESENT);
  rtc_gpio_pulldown_dis(USB_PRESENT);
  esp_sleep_enable_ext0_wakeup(USB_PRESENT, 1);
  esp_deep_sleep_start();
}

void goto_deep_sleep(int ms) {
  if (useWiFi) {
    WiFi.disconnect();
    WiFi.mode(WIFI_OFF);
    delay(1);
  }

  esp_sleep_enable_timer_wakeup(ms * 1000);                             // periodic measurement every 30 sec - 0.83 sec awake

  /* Wakeup by usb power */
  rtc_gpio_pullup_dis(USB_PRESENT);
  rtc_gpio_pulldown_dis(USB_PRESENT);
  esp_sleep_enable_ext0_wakeup(USB_PRESENT, 1);

  /* Wakeup by IO0 button */
  rtc_gpio_pullup_en(BUTTON);
  rtc_gpio_pulldown_dis(BUTTON);
  esp_sleep_enable_ext1_wakeup_io((1ULL << BUTTON), ESP_EXT1_WAKEUP_ANY_LOW);

  /* Keep LED enabled */
  if (LEDonBattery) gpio_hold_en(LED_POWER);
  else gpio_hold_dis(LED_POWER);

  /* Keep Display power enabled 
  gpio_hold_en(DISPLAY_POWER);
  gpio_deep_sleep_hold_en();*/

  comingFromDeepSleep = true;
  esp_deep_sleep_start();
}

static void usbEventCallback(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
  if (event_base == ARDUINO_USB_EVENTS) {
    switch (event_id) {
      case ARDUINO_USB_STARTED_EVENT:
        USB_ACTIVE = true;
        break;
      case ARDUINO_USB_STOPPED_EVENT:
        USB_ACTIVE = false;
        break;
      case ARDUINO_USB_SUSPEND_EVENT:
        USB_ACTIVE = false;
        break;
      case ARDUINO_USB_RESUME_EVENT:
        USB_ACTIVE = true;
        break;

      default:
        break;
    }
  }
}

void goto_light_sleep(int ms) {
  comingFromDeepSleep = false;

  if (useWiFi || TEST_MODE || USB_ACTIVE) {
    for (int i = 0; i < (ms / 100); i++) {
      if (digitalRead(BUTTON) == 0) {
        handleButtonPress();
        return;
      }
      delay(100);
    }
  } else {
    gpio_wakeup_enable(BUTTON, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();

    esp_sleep_enable_timer_wakeup(ms * 1000);                             // periodic measurement every 5 sec -1.1 sec awake
    esp_light_sleep_start();
  }
}

void updateBatteryMode() {
  BatteryMode = (digitalRead(USB_PRESENT) == LOW);
}

float readBatteryVoltage() {
  // IO5: battery via a 1M/1M voltage divider with 100nF to ground
  if (HWSubRev == 1) return (analogRead(BATTERY_VOLTAGE) * 3.33) / 5084.0 + 0.02;

  // calibrated reading (factory ADC calibration in eFuse), average of 16
  uint32_t millivolts = 0;
  for (int i = 0; i < 16; i++) millivolts += analogReadMilliVolts(BATTERY_VOLTAGE);
  return millivolts / 16.0f * 2.0f / 1000.0f;
}

/* Charge limit (hwsubrev 3, on by default, "100%" in the Display menu turns it off):
   on USB power the battery is kept at ~80%.
   The voltage under charge current reads higher than at rest, so charging
   is paused for a moment before the voltage is checked: right after boot,
   plug-in or turning the limit on, then every minute (400 mA into 800 mAh,
   so at most ~1% above the limit). */
#define CHARGE_STOP_VOLTAGE    4.00   // V at rest, ~80%
#define CHARGE_RESTART_VOLTAGE 3.97   // V at rest, ~76%: the voltage still settles a bit after the stop
#define CHARGE_CHECK_INTERVAL  60000  // ms
#define CHARGE_PAUSE           2000   // ms without charge current before reading

enum : uint8_t { CHARGING, MEASURING, STOPPED };
uint8_t chargeState = CHARGING;
unsigned long chargeStateSince = 0UL - CHARGE_CHECK_INTERVAL;  // check right after boot

void setChargeState(uint8_t state) {  // uint8_t: Arduino puts the prototype above the enum
  chargeState = state;
  chargeStateSince = millis();
  digitalWrite(DISABLE_CHARGING, state == CHARGING ? LOW : HIGH);
}

void updateCharging() {
  if (HWSubRev < 3) return;
  if (BatteryMode || !limitMaxBattery) {
    if (chargeState != CHARGING) setChargeState(CHARGING);
    chargeStateSince = millis() - CHARGE_CHECK_INTERVAL;  // check right away once the limit applies again
    return;
  }

  unsigned long elapsed = millis() - chargeStateSince;
  switch (chargeState) {
    case CHARGING:
      if (elapsed >= CHARGE_CHECK_INTERVAL) setChargeState(MEASURING);  // pause charging
      break;
    case MEASURING:
      if (elapsed >= CHARGE_PAUSE)
        setChargeState(readBatteryVoltage() >= CHARGE_STOP_VOLTAGE ? STOPPED : CHARGING);
      break;
    case STOPPED:
      if (elapsed >= CHARGE_CHECK_INTERVAL) {
        if (readBatteryVoltage() < CHARGE_RESTART_VOLTAGE) setChargeState(CHARGING);
        else chargeStateSince = millis();
      }
      break;
  }
}
void toggleMaxBattery() {
    limitMaxBattery = !limitMaxBattery;
    preferences.begin("co2-sensor", false);  // same namespace as in initOnce(), otherwise the setting is lost after a restart
    preferences.putBool("limitMaxBattery", limitMaxBattery);
    preferences.end();
    updateCharging();
}

// LiCoO2 LiPo open-circuit voltage (the sensor sleeps most of the time, so the cell is at rest),
// 5% steps, linear in between. 0% at the 3.2 V low battery cutoff.
static const struct { uint16_t millivolts; uint8_t percent; } lipoCurve[] = {
  {3200,  0}, {3300,  1}, {3400,  3}, {3500,  5}, {3580,  8}, {3610, 10}, {3660, 15},
  {3705, 20}, {3735, 25}, {3755, 30}, {3775, 35}, {3790, 40}, {3805, 45}, {3825, 50},
  {3850, 55}, {3875, 60}, {3900, 65}, {3930, 70}, {3965, 75}, {4000, 80}, {4040, 85},
  {4080, 90}, {4130, 95}, {4180, 100}
};

uint8_t calcBatteryPercentage(float voltage) {
  int millivolts = voltage * 1000.0f;
  if (millivolts <= lipoCurve[0].millivolts) return 0;
  for (int i = 1; i < sizeof(lipoCurve) / sizeof(lipoCurve[0]); i++) {
    if (millivolts < lipoCurve[i].millivolts) {
      int dv = lipoCurve[i].millivolts - lipoCurve[i-1].millivolts;
      int dp = lipoCurve[i].percent - lipoCurve[i-1].percent;
      return lipoCurve[i-1].percent + ((millivolts - lipoCurve[i-1].millivolts) * dp + dv / 2) / dv;
    }
  }
  return 100;
}

void calibrate() {
  /* Only run this, if calibration is needed!
   let the Sensor run outside for 3+ minutes before.
 */
  scd4x.stopPeriodicMeasurement();
  scd4x.wakeUp();
  scd4x.startLowPowerPeriodicMeasurement();
  displayCalibrationWarning();
  delay(500);
  for (int i = 0; i < 180; i++) {
    if (digitalRead(BUTTON) == 0) return;  // abort
    delay(1000);
  }

  scd4x.stopPeriodicMeasurement();
  delay(500);
  uint16_t frcCorrection;
  scd4x.performForcedRecalibration((uint16_t)420, frcCorrection);
  
  if (frcCorrection == 65535) DisplayCalibrationFail();
  else {
    int correction = frcCorrection - 32768;
    DisplayCalibrationResult(correction);
  }
  while (digitalRead(BUTTON) != 0) delay(400);  // wait for button press
  ESP.restart();
}

#include "pictures.h"
void rainbowMode() {
  displayImage(gImage_rainbow);  // gImage_santa
  if (HWSubRev == 3) digitalWrite(LED_POWER, HIGH); // LED ON
  else               digitalWrite(LED_POWER, LOW);  // LED ON

  // Rainbow
  for (int j = 0; j < 256; j++) {
    int red = 1, green = 0, blue = 0;

    if (j < 85) {
      red = ((float)j / 85.0f) * 255.0f;
      blue = 255 - red;
    } else if (j < 170) {
      green = ((float)(j - 85) / 85.0f) * 255.0f;
      red = 255 - green;
    } else if (j < 256) {
      blue = ((float)(j - 170) / 85.0f) * 255.0f;
      green = 255 - blue;
    }

    leds[0] = CRGB (red, green, blue);
    FastLED.show();
    if (j == 255) j = 0;
    if (digitalRead(BUTTON) == 0) return;
    delay(20);
  }
}

void saveMeasurement(uint16_t co2, float temperature, float humidity) {
  if (co2 == 0) return; // invalid measurement
  co2measurements[currentIndex] = co2;
  if (!(currentIndex % 4)) { // every 2 minutes
    tempHumMeasurements[currentIndex / 4].temperature = (uint16_t)(temperature * 10);
    tempHumMeasurements[currentIndex / 4].humidity    = (uint8_t)  humidity;
  }

  currentIndex++;
  if (currentIndex >= NUM_MEASUREMENTS) {
    currentIndex = 0;
    overflow = true;
  }
}

uint16_t getCO2Measurement(uint16_t index) {
  if (!overflow) return co2measurements[index];
  else           return co2measurements[(currentIndex + index) % NUM_MEASUREMENTS];
}
uint16_t getTempMeasurement(uint16_t index) {
  if (!overflow) return tempHumMeasurements[index].temperature;
  else           return tempHumMeasurements[(int)(ceil(currentIndex/4.0) + index) % (NUM_MEASUREMENTS/4)].temperature;
}
uint8_t getHumMeasurement(uint16_t index) {
  if (!overflow) return tempHumMeasurements[index].humidity;
  else           return tempHumMeasurements[(int)(ceil(currentIndex/4.0) + index) % (NUM_MEASUREMENTS/4)].humidity;
}

void handleWiFiChange() {
  scd4x.stopPeriodicMeasurement();
  scd4x.setTemperatureOffset(getTempOffset());
  startMeasurement();
  if (useWiFi) {
    startWiFi();
  } else {
#ifdef airgradient
    server.stop();  // close socket before WIFI_OFF destroys the netif, else server.begin() crashes
#endif /* airgradient */
    WiFi.disconnect();
    WiFi.mode(WIFI_OFF);
    goto_light_sleep(1);  // clear ESP_SLEEP_WAKEUP_GPIO
  }
}

void toggleWiFi() {
  useWiFi = !useWiFi;
  preferences.begin("co2-sensor", false);
  preferences.putBool("WiFi", useWiFi);
  preferences.end();
  displayWiFi(useWiFi);
  if (!BatteryMode) handleWiFiChange();
  delay(500);

  bool ip_shown = false;
  while (digitalRead(BUTTON) != 0) {  // wait for button press
    delay(100);
    
    if (useWiFi && !BatteryMode) serviceWiFi();

    if (!ip_shown && WiFi.status() == WL_CONNECTED) {
      delay(100);
      ip_shown = true;
      displayWiFi(useWiFi);  // to update displayed IP
    }
    if (BatteryMode && (digitalRead(USB_PRESENT) == HIGH)) {  // power got connected
      BatteryMode = false;
      handleWiFiChange();
      displayWiFi(useWiFi);
    }
  }
}

// The open "OpenCO2 Sensor" AP is only for a failed WLAN join.
// autoConnect() leaves it up after the station connects, and a previous
// portal can also restore it from flash. Drop it once we have a WLAN.
void closeSetupAccessPoint() {
  if (wifiManager.getConfigPortalActive()) wifiManager.stopConfigPortal();
  if ((WiFi.getMode() & WIFI_AP) == 0) return;
  // persistent was left false after a portal save, so the open AP
  // would otherwise be restored from flash on the next boot
  WiFi.persistent(true);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
}

void serviceWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    closeSetupAccessPoint();
#ifdef airgradient
    server.handleClient();
    if (restartForUpdate) {
      delay(100);  // let the response reach the browser
      ESP.restart();
    }
#endif /* airgradient */
    return;
  }

  wifiManager.autoConnect("OpenCO2 Sensor");
  wifiManager.process();
  if (WiFi.status() == WL_CONNECTED) closeSetupAccessPoint();
}

void startWiFi() {
  wifiManager.setSaveConfigCallback([]() {
#ifdef MQTT
    saveCredentials();
#endif
  });

  wifiManager.setSaveConfigCallback(saveConfigCallback);
#ifdef MQTT
  wifiManager.addParameter(&custom_mqtt_server);
  wifiManager.addParameter(&custom_mqtt_port);
  wifiManager.addParameter(&custom_api_token);
#endif /* MQTT */

  WiFi.setHostname("OpenCO2");  // hostname when connected to home network
  WiFi.setSleep(true);  // less self-heating, the core turns power saving off on the ESP32-S2. Changes getTempOffset()
  wifiManager.setConfigPortalBlocking(false);
  wifiManager.setClass("invert"); // dark theme
  wifiManager.setWiFiAutoReconnect(true);
  wifiManager.autoConnect("OpenCO2 Sensor");  // name of broadcasted SSID
  if (WiFi.status() == WL_CONNECTED) closeSetupAccessPoint();

#ifdef MQTT
  loadCredentials();
  if (mqtt_server[0] != '\0' && mqtt_port[0] != '\0') {
    mqttClient.connect(mqtt_server, (int)mqtt_port);
  }
#endif /* MQTT */

#ifdef airgradient
  delay(100);
  server.on("/", HandleRootClient);
  server.on("/metrics", HandleRoot);
  server.on("/favicon.ico", handleFavicon);
  server.on("/update", HTTP_POST, HandleUpdate, HandleUpdateUpload);
  server.onNotFound(HandleNotFound);
  server.begin();
  Serial.println("HTTP server started at ip " + WiFi.localIP().toString() + ":" + String(port));
#endif /* airgradient */

  configTime(0, 0, "pool.ntp.org");
  setenv("TZ", TZ_DATA, 1);
  tzset();
}

float currentTemp = temperatureRead();
RTC_DATA_ATTR float ESP32temps[10] = { currentTemp, currentTemp, currentTemp, currentTemp, currentTemp, currentTemp, currentTemp, currentTemp, currentTemp, currentTemp };
RTC_DATA_ATTR float sumTemp = currentTemp * 10;
RTC_DATA_ATTR uint8_t indexTemp = 0;
void measureESP32temperature() {
  currentTemp = temperatureRead();
  sumTemp -= ESP32temps[indexTemp];
  ESP32temps[indexTemp] = currentTemp;
  sumTemp += currentTemp;
  indexTemp = (indexTemp + 1) % 10;
}

void setup() {
  pinMode(DISPLAY_POWER, OUTPUT);
  pinMode(LED_POWER, OUTPUT);
  pinMode(BUTTON, INPUT_PULLUP);
  pinMode(DISABLE_CHARGING, OUTPUT);

  digitalWrite(DISPLAY_POWER, HIGH);
  DEV_Module_Init();
  if (!initDone) {
    EEPROM.begin(2);  // EEPROM_SIZE
    HWSubRev = EEPROM.read(1);
  }
  
  /* scd4x */
  if (HWSubRev < 3) {
    Wire.begin(33, 34);  // green, yellow
    FastLED.addLeds<APA102, 40, 39, BGR>(leds, 1);
  } else {
    Wire.begin(3, 2);
    FastLED.addLeds<WS2812, LED_PIN, GRB>(leds, 1);
  }
  scd4x.begin(Wire, 0x62); // 0x62 is the default I2C address for SCD4x

  if (!initDone) initOnce();

#if ARDUINO_USB_CDC_ON_BOOT && !ARDUINO_USB_MODE
  if (TEST_MODE) Serial.begin(115200);
#endif

  /* power */
  pinMode(USB_PRESENT, INPUT);
  pinMode(BATTERY_VOLTAGE, INPUT);
  updateBatteryMode();

  if (esp_sleep_get_wakeup_causes() & BIT(ESP_SLEEP_WAKEUP_EXT1)) {
    if (TEST_MODE) displayWelcome();  // exit TEST_MODE via IO button
    handleButtonPress();
  }

  if (!BatteryMode && comingFromDeepSleep) {
    delay(1);
    setLED(co2);

    scd4x.wakeUp();
    scd4x.setTemperatureOffset(getTempOffset());
    startMeasurement();
    /* Wait for co2 measurement */
    delay(5000);
  }

  if (useWiFi && !BatteryMode) startWiFi();

  if (!BatteryMode && !comingFromDeepSleep) {
    USB.onEvent(usbEventCallback);
    MSC_Update.begin();
    USB.begin();
  }
}


void loop() {
  if ((!useWiFi || BatteryMode) && esp_sleep_get_wakeup_causes() & BIT(ESP_SLEEP_WAKEUP_GPIO)) handleButtonPress();
  updateBatteryMode();  // check again in USB Power mode
  updateCharging();
  measureESP32temperature();

  if (useWiFi && !BatteryMode) serviceWiFi();

  // force 5 seconds measurement Interval when not on Battery
  if (!BatteryMode && !comingFromDeepSleep && (millis() - lastMeasurementTimeMs < 5000)) {
    if (useWiFi) {
      if (millis() - lastMeasurementTimeMs > LIGHT_SLEEP_TIME) {
        goto_light_sleep(LIGHT_SLEEP_TIME);
        return;  // otherwise continues running!
      }
    }
    goto_light_sleep(5000 - (millis() - lastMeasurementTimeMs));
  }

  if (!BatteryMode && !TEST_MODE) {
    bool isDataReady = false;
    uint16_t ready_error = scd4x.getDataReadyStatus(isDataReady);
    if (ready_error || !isDataReady) {
      if (BatteryMode && comingFromDeepSleep) goto_deep_sleep(DEEP_SLEEP_TIME/2);
      else goto_light_sleep(LIGHT_SLEEP_TIME/2);
      return;  // otherwise continues running!
    }
  }

  // Read co2 measurement
  uint16_t new_co2 = 420;
  float new_temperature = 0.0f;
  uint16_t error;
  if (BatteryMode) {
    if (!comingFromDeepSleep) scd4x.stopPeriodicMeasurement();
    scd4x.wakeUp();
    scd4x.setTemperatureOffset(getTempOffset());

    /* check if temp/humidity changed */
    scd4x.measureSingleShotRhtOnly();
    uint16_t dummyCo2; // CO2 output is returned as 0 ppm
    float new_humidity = 0.0f;
    error = scd4x.readMeasurement(dummyCo2, new_temperature, new_humidity);
    if (!error
    && (skipMeasurement > 1) 
    && (fabs(new_temperature - temperature) < 0.5)
    && (fabs(new_humidity - humidity) < 2.0)) {
      scd4x.powerDown();
      skipMeasurement--;
      saveMeasurement(co2, new_temperature, new_humidity);
      goto_deep_sleep(DEEP_SLEEP_TIME_NO_DISPLAY_UPDATE);
    }
    skipMeasurement = 10; // force update every 5 minutes

    if (HWSubRev < 3) scd4x.measureSingleShot(); // Ignore first measurement after wake up.
    error = scd4x.measureAndReadSingleShot(new_co2, new_temperature, humidity);
    scd4x.powerDown();
  } else {
    error = scd4x.readMeasurement(new_co2, new_temperature, humidity);
  }
  lastMeasurementTimeMs = millis();
  if (error) {
    if(TEST_MODE) {
      char errorMessage[256];
      errorToString(error, errorMessage, 256);
      displayWriteError(errorMessage);
    } else { // retry
      goto_light_sleep(LIGHT_SLEEP_TIME/2);
      return;
    }
  } else {
    extern uint16_t refreshes;
    if (BatteryMode || (refreshes % 6 == 1)) {
      saveMeasurement(new_co2, new_temperature, humidity);
    }

    /* don't update in Battery mode, unless CO2 has changed by 4% or temperature by 0.5°C */
    if (!TEST_MODE && BatteryMode && comingFromDeepSleep) {
      if ((abs(new_co2 - co2) < (0.04 * co2)) && (fabs(new_temperature - temperature) < 0.5)) {
        goto_deep_sleep(DEEP_SLEEP_TIME_NO_DISPLAY_UPDATE);
      }
    }

    if (new_co2 > 400) co2 = new_co2;
    temperature = new_temperature;
    setLED(co2);
    displayWriteMeasuerments(co2, temperature, humidity);
  }

#ifdef MQTT
  if (!error && !BatteryMode && useWiFi && WiFi.status() == WL_CONNECTED) {
    mqttClient.beginMessage("co2_ppm");
    mqttClient.print(co2);
    mqttClient.endMessage();
    if (temperatureSettled()) {
      mqttClient.beginMessage("temperature");
      mqttClient.print(temperature);
      mqttClient.endMessage();
      mqttClient.beginMessage("humidity");
      mqttClient.print(humidity);
      mqttClient.endMessage();
    }
  }
#endif /* MQTT */

  if (TEST_MODE) {
#if ARDUINO_USB_CDC_ON_BOOT && !ARDUINO_USB_MODE
    Serial.print(co2);
    Serial.print('\t');
    Serial.print(temperature);
    Serial.print('\t');
    Serial.print(humidity);
    Serial.print('\t');
#endif
    displayWriteTestResults(readBatteryVoltage(), sensorStatus);
  } else {
    /* Print Battery % */
    if (BatteryMode) {
      float voltage = readBatteryVoltage();
      if (voltage < 3.2) lowBatteryMode();
      displayBattery(calcBatteryPercentage(voltage));
    } else {
      if (useWiFi) displayWiFiStrengh();
      displayChargingState();
    }
  }

  updateDisplay();

  if (BatteryMode) {
    if (!comingFromDeepSleep) {
      scd4x.stopPeriodicMeasurement();
      MSC_Update.end();
      USB_ACTIVE = false;
      delay(100);
    }
    goto_deep_sleep(DEEP_SLEEP_TIME);
  }

  goto_light_sleep(LIGHT_SLEEP_TIME);
}
