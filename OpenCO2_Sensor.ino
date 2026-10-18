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
#define VERSION "v6.5"

#define HEIGHT_ABOVE_SEA_LEVEL 50             // Berlin
#define TZ_DATA "CET-1CEST,M3.5.0,M10.5.0/3"  // Europe/Berlin time zone from https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
#define LIGHT_SLEEP_TIME 500
#define DEEP_SLEEP_TIME 29124             // 30 sec
#define DEEP_SLEEP_TIME_NO_DISPLAY_UPDATE DEEP_SLEEP_TIME + 965 // offset for no display update
static unsigned long lastMeasurementTimeMs = 0;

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
RTC_DATA_ATTR float maxBatteryVoltage;
RTC_DATA_ATTR float userTempCorrection = 0.0f; // user correction of the displayed temperature in degC (NVS key "userTempCorr")
#define USER_TEMP_CORR_MAX 10.0f      // allowed user correction: -10.0 .. +10.0 degC
#define SENSOR_TEMP_OFFSET_MAX 20.0f  // Sensirion SCD4x datasheet 3.7.1: recommended offset 0 .. 20 degC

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

  String message = "<!DOCTYPE html>\n <html lang='" + String(english ? "en" : "de") + "'>\n";
  message += "<head>\n <title>OpenCO2 Sensor</title>\n <link rel='icon' href='/favicon.ico' type='image/png' />\n <meta http-equiv='refresh' content='300'>\n";
  message += "<style> .container { display: flex; gap: 15px; } .rounded-box { font-family: Verdana, Geneva, sans-serif; width: 400px; height: 300px; border-radius: 25px; position: relative; display: flex; flex-direction: column; justify-content: center; font-size: 4em; border: 4px solid grey; } .descr-text { position: absolute; top: 10px; left: 10px; font-size: 0.5em; } .center-text { font-size: 1.5em; text-align: center; } .unit-text { font-size: 0.5em; } </style>";
  message += "</head>\n";

  message += "<script src='https://cdn.plot.ly/plotly-3.0.1.min.js' charset='utf-8'></script>\n";
  message += "<body style='color: grey; background: black;'>\n";

  message += "<div class='container'><div class='rounded-box' style='background-color:#" + getHexColors(co2) + "; color:'grey';'><div class='descr-text'>CO2</div><div class='center-text'><b>" + String(co2) + "</b><div class='unit-text'>ppm</div></div></div>\n";
  char tempString[6];
  if (useFahrenheit) sprintf(tempString, "%.1f",(temperature * 1.8f) + 32.0f);  // convert to °F
  else               sprintf(tempString, "%.1f", temperature);
  message += "<a href='/settings' style='color:inherit;text-decoration:none' title='" + String(webText(WT_TILE_TOOLTIP)) + "'><div class='rounded-box'><div class='descr-text'>" + String(webText(WT_MAIN_TEMPERATURE)) + "</div><div class='center-text'><b>" + String(tempString) + "</b><div class='unit-text'>";
  message += String(useFahrenheit? "&deg;F": "&deg;C") + "</div></div></div></a>\n";
  message += "<div class='rounded-box'><div class='descr-text'>" + String(webText(WT_MAIN_HUMIDITY)) + "</div><div class='center-text'><b>" + String((int)humidity) + "</b><div class='unit-text'>%</div></div></div></div>\n";
  message += "<div id='CO2Plot' style='width:100%;max-width:1400px'></div>\n";
  message += "<div id='TempHumPlot' style='width:100%;max-width:1400px'></div>\n";

  message += "<a target='_blank' rel='noopener noreferrer' href='https://github.com/davidkreidler/OpenCO2_Sensor/releases'>" + String(webText(WT_MAIN_VERSION)) + " ";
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
  message += "const layout = {yaxis: {range: [Math.min(...data[0].y), Math.max(...data[0].y) * 1.05], title: {text: 'CO2 (ppm)', font: { color: '#006400',size: 20}}}, title: {text: '" + String(webText(WT_MAIN_HISTORY)) + "', font: { color: '#808080', size: 40}}, plot_bgcolor:'black', paper_bgcolor:'black'};\n";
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
  message += "const layout2 = { showlegend: false, yaxis: {title: {text: '" + String(webText(WT_MAIN_TEMPERATURE)) + " (\\u00B0" + String(useFahrenheit? "F" : "C");
  message += ")', font: { color: '#FF4500',size: 20}}}, yaxis2: {title: {text: '" + String(webText(WT_MAIN_HUMIDITY)) + " (%)', font: { color: '#1E90FF',size: 20}}, overlaying: 'y', side: 'right'}, plot_bgcolor:'black', paper_bgcolor:'black'};\n";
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

float getBaseTempOffset() {
  // Built-in offsets from upstream v6.3 (compensate self-heating of the device)
  if (!BatteryMode) {
    if (useWiFi) return 12.2;
    return 4.4;
  } else {
    return 0.0; // was with periodic measurment 0.8
  }
}

float getDesiredTempOffset() {
  // Sensor rule (datasheet eq. 1): output = raw - offset.
  // A negative user correction lowers the displayed value -> larger offset.
  return getBaseTempOffset() - userTempCorrection;
}

float getTempOffset() {
  // Offset sent to the SCD4x. The library casts to uint16_t without checks,
  // so the value must be clamped to the valid/recommended range 0 .. 20 degC.
  float offset = getDesiredTempOffset();
  if (offset < 0.0f) offset = 0.0f;
  if (offset > SENSOR_TEMP_OFFSET_MAX) offset = SENSOR_TEMP_OFFSET_MAX;
  return offset;
}

float getSoftwareTempCorrection() {
  // Part of the user correction the sensor cannot apply (outside 0 .. 20 degC).
  // Added to the temperature after readout; humidity is not compensated for this part.
  return getTempOffset() - getDesiredTempOffset();
}

#ifdef airgradient
// Temperature differences (offsets, corrections) in the unit selected on the device.
// A difference converts with factor 1.8 only (no +32).
float tempDeltaToUnit(float degC) {
  return useFahrenheit ? degC * 1.8f : degC;
}

String tempUnitHtml() {
  return useFahrenheit ? String("&deg;F") : String("&deg;C");
}

String toggleRow(int labelId, String value, const char* action) {
  // One row of the device settings table with a toggle button
  String r = "<tr><td>" + String(webText(labelId)) + "</td><td>" + value + "</td><td>";
  r += "<form method='POST' action='/settings'><input type='hidden' name='action' value='" + String(action) + "'>";
  r += "<button type='submit'>" + String(webText(WT_TOGGLE)) + "</button></form></td></tr>\n";
  return r;
}

void HandleSettingsGet() {
  // Settings page in the language and temperature unit selected on the device
  String unit = tempUnitHtml();
  float corrMax = tempDeltaToUnit(USER_TEMP_CORR_MAX);
  String msg = "<!DOCTYPE html>\n<html lang='" + String(english ? "en" : "de") + "'>\n<head>\n<meta charset='utf-8'>\n<title>OpenCO2 Settings</title>\n";
  msg += "<meta name='viewport' content='width=device-width, initial-scale=1'>\n";
  msg += "<style>body{font-family:Verdana,Geneva,sans-serif;color:grey;background:black;padding:16px;font-size:1.2em}";
  msg += "input{font-size:1.2em;width:7em}button{font-size:1.2em;margin-left:8px}td{padding:4px 12px 4px 0}a{color:#1E90FF}form.inl{display:inline;margin:0}</style>\n";
  msg += "</head>\n<body>\n";

  // Section 1: device settings (same functions as the device menu "Display") and CO2 calibration
  msg += "<h2>" + String(webText(WT_DEVICE_SETTINGS)) + "</h2>\n<table>\n";
  msg += toggleRow(WT_TEMP_UNIT, unit, "unit");
  msg += toggleRow(WT_LANGUAGE, String(webText(WT_LANGUAGE_VALUE)), "lang");
  msg += toggleRow(WT_INVERT, String(webText(invertDisplay ? WT_ON : WT_OFF)), "invert");
  msg += "</table>\n";
  // CO2 calibration (forced recalibration): blocks the page for about 3 minutes, then the device restarts
  msg += "<br>\n<h2>" + String(webText(WT_CALIBRATE)) + "</h2>\n<p>" + String(webText(WT_CAL_HINT)) + "</p>\n";
  msg += "<form method='POST' action='/calibrate' onsubmit=\"return confirm('" + String(webText(WT_CAL_CONFIRM)) + "')\">";
  msg += "<button type='submit'>" + String(webText(WT_CALIBRATE)) + "</button></form>\n";

  // Section 2: temperature correction (one extra empty line before the heading)
  msg += "<br>\n<h2>" + String(webText(WT_TITLE)) + "</h2>\n";
  float shown = useFahrenheit ? (temperature * 1.8f) + 32.0f : temperature;
  float sw = getSoftwareTempCorrection();
  msg += "<div id='live'>\n<table>\n";
  msg += "<tr><td>" + String(webText(WT_CURRENT_VALUE)) + "</td><td>" + String(shown, 1) + " " + unit + "</td></tr>\n";
  msg += "<tr><td>" + String(webText(WT_USER_CORRECTION)) + "</td><td>" + String(tempDeltaToUnit(userTempCorrection), 1) + " " + unit + "</td></tr>\n";
  msg += "</table>\n";
  if (fabs(sw) > 0.05f) msg += "<p style='color:#FF4500'>" + String(webText(WT_SW_WARNING)) + "</p>\n";
  msg += "</div>\n";
  msg += "<form method='POST' action='/settings'>\n";
  msg += "<p>" + String(webText(WT_CORR_LABEL)) + " " + unit + " (-" + String(corrMax, 1) + " .. +" + String(corrMax, 1) + ").<br>" + String(webText(WT_CORR_HINT)) + "</p>\n";
  msg += "<input type='number' name='corr' min='-" + String(corrMax, 1) + "' max='" + String(corrMax, 1) + "' step='0.1' value='" + String(tempDeltaToUnit(userTempCorrection), 1) + "' oninput=\"var m=document.getElementById('saveMsg');if(m)m.style.display='none';\">";
  msg += "<button type='submit'>" + String(webText(WT_SAVE)) + "</button>";
  // Result of the last save, shown next to the button
  if (server.hasArg("saved")) msg += " <span id='saveMsg' style='color:#2e8b57'>" + String(webText(WT_SAVED)) + "</span>";
  if (server.hasArg("error")) msg += " <span id='saveMsg' style='color:#FF4500'>" + String(webText(WT_INVALID)) + " -" + String(corrMax, 1) + " .. +" + String(corrMax, 1) + " " + unit + "</span>";
  msg += "\n</form>\n";
  String jump = webText(WT_JUMP);
  jump.replace("{N}", String(useFahrenheit ? 27 : 15));
  msg += "<p>" + jump + "</p>\n";
  msg += "<p>" + String(webText(WT_HUMIDITY)) + "</p>\n";
  msg += "<p>" + String(webText(WT_BATTERY_NOTE)) + "</p>\n";
  msg += "<p><a href='/'>" + String(webText(WT_BACK)) + "</a></p>\n";
  // Refresh only the live values every 1 s so the page follows the device display; the input field is not touched while typing
  msg += "<script>if(location.search){history.replaceState(null,'',location.pathname);}</script>\n";
  msg += "<script>setInterval(function(){fetch('/settings').then(function(r){return r.text();}).then(function(t){";
  msg += "var n=new DOMParser().parseFromString(t,'text/html').getElementById('live');";
  msg += "if(n){document.getElementById('live').innerHTML=n.innerHTML;}}).catch(function(){});},1000);</script>\n";
  msg += "</body>\n</html>\n";
  server.send(200, "text/html; charset=utf-8", msg);
}

void HandleSettingsPost() {
  // Device settings toggles (same functions as the device menu)
  if (server.hasArg("action")) {
    String a = server.arg("action");
    if (a == "unit") toggleTempUnit();
    else if (a == "lang") toggleLanguage();
    else if (a == "invert") toggleInvertDisplay();
    server.sendHeader("Location", "/settings");
    server.send(303);
    return;
  }
  // Temperature correction: entered in the unit selected on the device, stored internally in degC
  String v = server.arg("corr");
  v.trim();
  v.replace(",", ".");
  bool valid = v.length() > 0;
  int dots = 0;
  for (unsigned int i = 0; i < v.length() && valid; i++) {
    char c = v.charAt(i);
    if (c == '.') dots++;
    else if ((c == '-' || c == '+') && i == 0) continue;
    else if (!isDigit(c)) valid = false;
  }
  if (dots > 1) valid = false;
  float corrMax = tempDeltaToUnit(USER_TEMP_CORR_MAX);
  float newCorr = valid ? v.toFloat() : 999.0f;
  if (!valid || newCorr < -corrMax || newCorr > corrMax) {
    server.sendHeader("Location", "/settings?error=1");
    server.send(303);
    return;
  }
  newCorr = roundf(newCorr * 10.0f) / 10.0f;               // 0.1 steps in the entered unit
  userTempCorrection = useFahrenheit ? newCorr / 1.8f : newCorr;
  preferences.begin("co2-sensor", false);
  preferences.putFloat("userTempCorr", userTempCorrection);
  preferences.end();
  // Sensor accepts configuration only while idle (datasheet 3.7).
  // stopPeriodicMeasurement() of the library (v1.1.0) already waits the required 500 ms.
  scd4x.stopPeriodicMeasurement();
  scd4x.setTemperatureOffset(getTempOffset());
  scd4x.startPeriodicMeasurement();
  server.sendHeader("Location", "/settings?saved=1");
  server.send(303);
}

void calibrationTick(int secondsLeft) {
  // Keeps the browser connection alive and shows the progress every 10 s
  if (secondsLeft % 10 == 0) server.sendContent(String(secondsLeft) + " " + String(webText(WT_CAL_REMAINING)) + "<br>\n");
}

void HandleCalibrate() {
  // Runs the CO2 calibration (FRC) and streams the progress; the page stays open about 3 minutes
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html; charset=utf-8", "");
  String head = "<!DOCTYPE html>\n<html lang='" + String(english ? "en" : "de") + "'>\n<head>\n<meta charset='utf-8'>\n<title>OpenCO2 Calibration</title>\n";
  head += "<meta name='viewport' content='width=device-width, initial-scale=1'>\n";
  head += "<style>body{font-family:Verdana,Geneva,sans-serif;color:grey;background:black;padding:16px;font-size:1.2em}a{color:#1E90FF}</style>\n";
  head += "</head>\n<body>\n<h2>" + String(webText(WT_CALIBRATE)) + "</h2>\n<p>" + String(webText(WT_CAL_RUNNING)) + "</p>\n";
  head += "<!-- " + String("                                                                                                    ") + " -->\n"; // padding so browsers render early
  server.sendContent(head);
  int correction = 0;
  int result = runCalibration(correction, calibrationTick);
  String tail;
  if (result == 0) {
    tail = "<p style='color:#2e8b57'><b>" + String(webText(WT_CAL_RESULT)) + " " + String(correction) + " ppm</b></p>\n";
    tail += "<p>" + String(webText(WT_CAL_DONE)) + "</p>\n";
  } else if (result == 1) {
    tail = "<p style='color:#FF4500'><b>" + String(webText(WT_CAL_FAIL)) + "</b></p>\n";
  } else {
    tail = "<p style='color:#FF4500'><b>" + String(webText(WT_CAL_ABORT)) + "</b></p>\n";
  }
  tail += "<p><a href='/settings'>" + String(webText(WT_BACK)) + "</a></p>\n</body>\n</html>\n";
  server.sendContent(tail);
  server.sendContent("");  // end of response
  delay(2000);             // let the browser receive the result
  ESP.restart();           // restart normal measurement (same as the device menu)
}
#endif /* airgradient */

void initOnce() {
  initEpdOnce();

  if (EEPROM.read(0) != 1) TEST_MODE = true;
  if (TEST_MODE) {
    EEPROM.write(1, 3);  // write HWSubRev 3
    HWSubRev = 3;
    EEPROM.commit();
    preferences.begin("co2-sensor", false);
    preferences.putFloat("MBV", 3.95);  // default maxBatteryVoltage
    preferences.end();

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
  maxBatteryVoltage = preferences.getFloat("MBV", 3.95);
  useWiFi = preferences.getBool("WiFi", false);
  LEDonBattery = preferences.getBool("LEDonBattery", false);
  LEDonUSB = preferences.getBool("LEDonUSB", true);
  ledbrightness = preferences.getInt("ledbrightness", 5);
  limitMaxBattery = preferences.getBool("limitMaxBattery", true);
  font = preferences.getInt("font", 0);
  if (font == 2) font = 1; // remove gotham font
  changeFont(font);
  useSmoothLEDcolor = preferences.getBool("useSmoothLEDcolor", true);
  invertDisplay = preferences.getBool("invertDisplay", false);
  useFahrenheit = preferences.getBool("useFahrenheit", false);
  english = preferences.getBool("english", false);
  userTempCorrection = preferences.getFloat("userTempCorr", 0.0f);
  if (isnan(userTempCorrection) || userTempCorrection < -USER_TEMP_CORR_MAX || userTempCorrection > USER_TEMP_CORR_MAX) userTempCorrection = 0.0f;
  preferences.end();

  scd4x.stopPeriodicMeasurement();  // stop potentially previously started measurement
  scd4x.getSerialNumber(serialNumber);
  scd4x.setSensorAltitude(HEIGHT_ABOVE_SEA_LEVEL);
  scd4x.setAutomaticSelfCalibrationEnabled(1); // Or use setAutomaticSelfCalibrationTarget if needed
  scd4x.setTemperatureOffset(getTempOffset());
  if (!BatteryMode) scd4x.startPeriodicMeasurement();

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
  // IO5 for voltage divider measurement
  float voltage;
  if (HWSubRev > 1) voltage = (analogRead(BATTERY_VOLTAGE) * 3.33) / 5358.0;
  else voltage = (analogRead(BATTERY_VOLTAGE) * 3.33) / 5084.0 + 0.02;

  if ((voltage > maxBatteryVoltage) && (voltage < 4.2) && (digitalRead(USB_PRESENT) == LOW)) {
    maxBatteryVoltage = voltage;
    preferences.begin("co2-sensor", false);
    preferences.putFloat("MBV", voltage);  // save maxBatteryVoltage
    preferences.end();
  }
  return voltage;
}

int counter = 0;
void updateCharging() {
  if (!BatteryMode && limitMaxBattery) {
    float voltage = readBatteryVoltage();
    if      (voltage > 4.0 && counter < 13) counter++; // prevent hysteresis
    else if (voltage > 3.9 && counter > 12) {
      digitalWrite(DISABLE_CHARGING, HIGH);
    } else {
      digitalWrite(DISABLE_CHARGING, LOW);
      counter = 0;
    }
  }
}
void toggleMaxBattery() {
    limitMaxBattery = !limitMaxBattery;
    preferences.begin("fsensor", false);
    preferences.putBool("limitMaxBattery", limitMaxBattery);
    preferences.end();
    updateCharging();
}

uint8_t calcBatteryPercentage(float voltage) {
  voltage += (4.2 - maxBatteryVoltage);  // in field calibration

  if (voltage <= 3.62)
    return 75 * pow((voltage - 3.2), 2.);
  else if (voltage <= 4.19)
    return 2836.9625 * pow(voltage, 4) - 43987.4889 * pow(voltage, 3) + 255233.8134 * pow(voltage, 2) - 656689.7123 * voltage + 632041.7303;
  else
    return 100;
}

// Calibration core, shared by the device menu and the web page.
// Returns 0 = ok (correction in ppm set), 1 = failed, 2 = aborted by button.
// tick (optional) is called once per second with the remaining seconds.
int runCalibration(int &correction, void (*tick)(int)) {
  /* Only run this, if calibration is needed!
   let the Sensor run outside for 3+ minutes before.
 */
  scd4x.stopPeriodicMeasurement();
  scd4x.wakeUp();
  scd4x.startLowPowerPeriodicMeasurement();
  displayCalibrationWarning();
  delay(500);
  for (int i = 0; i < 180; i++) {
    if (digitalRead(BUTTON) == 0) return 2;  // abort
    if (tick) tick(180 - i);
    delay(1000);
  }

  scd4x.stopPeriodicMeasurement();
  delay(500);
  uint16_t frcCorrection;
  scd4x.performForcedRecalibration((uint16_t)420, frcCorrection);

  if (frcCorrection == 65535) {
    DisplayCalibrationFail();
    return 1;
  }
  correction = frcCorrection - 32768;
  DisplayCalibrationResult(correction);
  return 0;
}

void calibrate() {
  int correction = 0;
  if (runCalibration(correction, NULL) == 2) return;  // aborted (upstream behaviour)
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
  scd4x.startPeriodicMeasurement();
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
  server.on("/settings", HTTP_GET, HandleSettingsGet);
  server.on("/settings", HTTP_POST, HandleSettingsPost);
  server.on("/calibrate", HTTP_POST, HandleCalibrate);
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

    scd4x.setTemperatureOffset(getTempOffset());
    scd4x.startPeriodicMeasurement();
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
    if (!error) new_temperature += getSoftwareTempCorrection();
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
    if (!error) new_temperature += getSoftwareTempCorrection();
    scd4x.powerDown();
  } else {
    error = scd4x.readMeasurement(new_co2, new_temperature, humidity);
    if (!error) new_temperature += getSoftwareTempCorrection();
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
    mqttClient.beginMessage("temperature");
    mqttClient.print(temperature);
    mqttClient.endMessage();
    mqttClient.beginMessage("humidity");
    mqttClient.print(humidity);
    mqttClient.endMessage();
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
    } else if (useWiFi) {
      displayWiFiStrengh();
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
