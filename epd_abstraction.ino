/*
   ESP32S2 Dev Module
   Required Arduino libraries:
   - esp32 waveshare epd
   - Adafruit DotStar
*/

/* Includes display */
#include "epd_abstraction.h"
#include "DEV_Config.h"
#include "EPD.h"
#include "GUI_Paint.h"
#include <stdlib.h>
#include "pictures.h"
#define EINK_1IN54V2
//#define EINK_4IN2

#ifdef EINK_1IN54V2
#define WIDTH (float)EPD_1IN54_V2_WIDTH
#define HEIGHT (float)EPD_1IN54_V2_HEIGHT
#endif
#ifdef EINK_4IN2
#define WIDTH EPD_4IN2_WIDTH
#define HEIGHT EPD_4IN2_HEIGHT
#endif

/* welcome */
#include <EEPROM.h>

RTC_DATA_ATTR uint16_t refreshes = 1;
RTC_DATA_ATTR UBYTE *BlackImage;
extern bool BatteryMode, comingFromDeepSleep;
extern uint8_t HWSubRev;

extern uint8_t font;
sFONT fonts[2][3] = {
  bahn_big, bahn_mid, bahn_sml,
  //gotham_big, gotham_mid, gotham_sml,
  nothing_big, nothing_mid, bahn_sml
};
sFONT big=fonts[font][0];
sFONT mid=fonts[font][1];
sFONT sml=fonts[font][2];

void changeFont(int font) {
  big=fonts[font][0];
  mid=fonts[font][1];
  sml=fonts[font][2];
}

void clearMenu() {
    //refreshes = 1;
    displayWriteMeasuerments(co2, temperature, humidity);
    if (BatteryMode) displayBattery(calcBatteryPercentage(readBatteryVoltage()));
    else {
      if (useWiFi) displayWiFiStrengh();
      displayChargingState();
    }
    updateDisplay();
}

bool buttonPressedAgain = false;
void handleButtonPress() {
  uint8_t selectedOption = 0;
  refreshes = 1; // force full update
  comingFromDeepSleep = false; // force display update even if CO2 changed by less than 3%
  displayMenu(selectedOption);

  uint16_t mspressed;
  unsigned long menuStartTime = millis();

  for (;;) { 
    if ((millis() - menuStartTime) > 20000) { // display Menu up to 20 sec
      clearMenu();
      return;
    }

    mspressed = 0;
    if (digitalRead(BUTTON) == 0) {
      while(digitalRead(BUTTON) == 0) { // calculate how long BUTTON is pressed
        delay(100);
        mspressed += 100;
        if (mspressed > 1000) break;
      }
      if (mspressed > 1000) { // long press
        switch (selectedOption) {
          case LED:
            LEDMenu();
            break;
          case DISPLAY_MENU:
            OptionsMenu();
            break;
          case CALIBRATE:
            calibrate();
            break;
          case HISTORY:
            history();
            break;
          case WLAN:
            toggleWiFi();
            break;
          case INFO:
            displayinfo();
            while (digitalRead(BUTTON) != 0) delay(100); // wait for button press
            break;
          case FUN:
            FUNMenu();
            break;
        }
        clearMenu();
        return;
      } else { // goto next Menu point
        buttonPressedAgain = true; // display at least once
        while (buttonPressedAgain) {
          buttonPressedAgain = false;
          selectedOption++;
          selectedOption %= NUM_OPTIONS;
          attachInterrupt(digitalPinToInterrupt(BUTTON), buttonInterrupt, FALLING);
          displayMenu(selectedOption);
          detachInterrupt(digitalPinToInterrupt(BUTTON));
          menuStartTime = millis(); // display Menu again for 20 sec
          if (digitalRead(BUTTON) == 0) break; // long press detected
        }
      }
    }
  }
}

void buttonInterrupt() {
  buttonPressedAgain = true;
}

void LEDMenu() {
  uint8_t selectedOption = 0;
  displayLEDMenu(selectedOption);
  uint16_t mspressed;
  unsigned long menuStartTime = millis();

  for (;;) { 
    if ((millis() - menuStartTime) > 20000) return; // display LED Menu up to 20 sec
    mspressed = 0;
    if (digitalRead(BUTTON) == 0) {
      while(digitalRead(BUTTON) == 0) { // calculate how long BUTTON is pressed
        delay(100);
        mspressed += 100;
        if (mspressed > 1000) break;
      }
      if (mspressed > 1000) { // long press
        switch (selectedOption) {
          case onBATTERY:
            LEDonBattery = !LEDonBattery;
            preferences.begin("co2-sensor", false);
            preferences.putBool("LEDonBattery", LEDonBattery);
            preferences.end();
            break;
          case onUSB:
            toggleLEDonUSB();
            break;
          case COLOR:
            useSmoothLEDcolor = !useSmoothLEDcolor;
            preferences.begin("co2-sensor", false);
            preferences.putBool("smoothLEDcolor", useSmoothLEDcolor);  // key: max 15 characters
            preferences.end();
            break;
          case BRIGHTNESS:
            ledbrightness += 20; // 5 25 45 65 85
            ledbrightness %= 100;
            preferences.begin("co2-sensor", false);
            preferences.putInt("ledbrightness", ledbrightness);
            preferences.end();
            break;
          case EXIT_LED:
            return;
        }
        setLED(co2);
        displayLEDMenu(selectedOption);
        menuStartTime = millis(); // display LED Menu again for 20 sec
      } else { // goto next Menu point
        buttonPressedAgain = true; // display at least once
        while (buttonPressedAgain) {
          buttonPressedAgain = false;
          selectedOption++;
          selectedOption %= NUM_LED_OPTIONS;
          attachInterrupt(digitalPinToInterrupt(BUTTON), buttonInterrupt, FALLING);
          displayLEDMenu(selectedOption);
          detachInterrupt(digitalPinToInterrupt(BUTTON));
          menuStartTime = millis(); // display LED Menu again for 20 sec
          if (digitalRead(BUTTON) == 0) break; // long press detected
        }
      }
    }
  }
}

/* Display settings, shared by the device menu and the web settings page */
void toggleInvertDisplay() {
  invertDisplay = !invertDisplay;
  preferences.begin("co2-sensor", false);
  preferences.putBool("invertDisplay", invertDisplay);
  preferences.end();
}

void toggleTempUnit() {
  useFahrenheit = !useFahrenheit;
  preferences.begin("co2-sensor", false);
  preferences.putBool("useFahrenheit", useFahrenheit);
  preferences.end();
}

void toggleLanguage() {
  english = !english;
  preferences.begin("co2-sensor", false);
  preferences.putBool("english", english);
  preferences.end();
}

void toggleLEDonUSB() {
  LEDonUSB = !LEDonUSB;
  preferences.begin("co2-sensor", false);
  preferences.putBool("LEDonUSB", LEDonUSB);
  preferences.end();
}

void setAltitude(uint16_t meters) {
  altitude = min(meters, (uint16_t)ALTITUDE_MAX);
  preferences.begin("co2-sensor", false);
  preferences.putUShort("altitude", altitude);
  preferences.end();
  if (BatteryMode) return;  // the sensor sleeps, it gets the value at the next wake up
  // Sensor accepts configuration only while idle
  scd4x.stopPeriodicMeasurement();
  scd4x.setSensorAltitude(altitude);
  scd4x.startPeriodicMeasurement();
}

/* Enter the altitude with one button: short press = digit + 1, long press = next digit,
   after the last digit the value is saved. Without a press for 20 s nothing is changed. */
void altitudeMenu() {
  char digits[8];
  snprintf(digits, sizeof(digits), "%04u", (unsigned)altitude);
  for (int pos = 0; pos < 4;) {
    Paint_Clear(WHITE);
    drawTextCentered(0, english ? "HEIGHT" : "HÖHE", 24);
    Paint_DrawLine(10, 23, 190, 23, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);
    int x = 100 - 2 * big.Width;
    Paint_DrawString_EN(x, 45, digits, &big, WHITE, BLACK);
    fillRect(x + pos * big.Width + 4, 118, x + (pos + 1) * big.Width - 4, 123);
    drawTextCentered(135, english ? "m above sea level" : "Meter über NHN", 16);
    drawTextCentered(168, english ? "Press: digit +1" : "Kurz: Ziffer +1", 12);
    if (pos < 3) drawTextCentered(184, english ? "Hold: next digit" : "Lang: nächste Stelle", 12);
    else         drawTextCentered(184, english ? "Hold: save" : "Lang: speichern", 12);
    updateDisplay();

    int press = tttWaitForPress(20000);
    if (press == 0) return;
    if (press == 1) {
      digits[pos]++;
      if (digits[pos] > (pos == 0 ? '3' : '9')) digits[pos] = '0';  // up to 3000 m
    } else {
      pos++;
    }
  }
  setAltitude(atoi(digits));
  while (digitalRead(BUTTON) == 0) delay(20);  // still held
}

void toggleFont() {
  font += 1;
  font %= 2;
  changeFont(font);
  preferences.begin("co2-sensor", false);
  preferences.putInt("font", font);
  preferences.end();
}

bool webEnglish = false;  // language of the web page being built, set per request by setWebLanguage()

const char* webText(int id) {
  // Text for the web pages in the language of the current request
  if (id < 0 || id >= NUM_WEB_TEXTS) return "";
  return webEnglish ? EnglishWebTexts[id] : GermanWebTexts[id];
}

void OptionsMenu() {  
  uint8_t selectedOption = 0;
  displayOptionsMenu(selectedOption);

  uint16_t mspressed;
  unsigned long menuStartTime = millis();

  for (;;) { 
    if ((millis() - menuStartTime) > 20000) return; // display up to 20 sec 
    mspressed = 0;
    if (digitalRead(BUTTON) == 0) {
      while(digitalRead(BUTTON) == 0) { // calculate how long BUTTON is pressed
        delay(100);
        mspressed += 100;
        if (mspressed > 1000) break;
      }
      if (mspressed > 1000) { // long press
        switch (selectedOption) {
          case MAX_BATTERY:
            toggleMaxBattery();
            break;
          case INVERT:
            toggleInvertDisplay();
            break;
          case TEMP_UNIT:
            toggleTempUnit();
            break;
          case LANGUAGE:
            toggleLanguage();
            break;
          case FONT:
            toggleFont();
            break;
          case ALTITUDE:
            altitudeMenu();
            break;
          case EXIT_DISPLAY:
            return;
        }
        displayOptionsMenu(selectedOption);
        menuStartTime = millis(); // display again for 20 sec
      } else { // goto next Menu point
        buttonPressedAgain = true; // display at least once
        while (buttonPressedAgain) {
          buttonPressedAgain = false;
          selectedOption++;
          selectedOption %= NUM_DISPLAY_OPTIONS;
          attachInterrupt(digitalPinToInterrupt(BUTTON), buttonInterrupt, FALLING);
          displayOptionsMenu(selectedOption);
          detachInterrupt(digitalPinToInterrupt(BUTTON));
          menuStartTime = millis(); // display again for 20 sec
          if (digitalRead(BUTTON) == 0) break; // long press detected
        }
      }
    }
  }
}

void FUNMenu() {
  uint8_t selectedOption = 0;
  displayFUNMenu(selectedOption);
  uint16_t mspressed;
  unsigned long menuStartTime = millis();

  for (;;) { 
    if ((millis() - menuStartTime) > 20000) return; // display FUN Menu up to 20 sec
    mspressed = 0;
    if (digitalRead(BUTTON) == 0) {
      while(digitalRead(BUTTON) == 0) { // calculate how long BUTTON is pressed
        delay(100);
        mspressed += 100;
        if (mspressed > 1000) break;
      }
      if (mspressed > 1000) { // long press
        switch (selectedOption) {
          case RAINBOW:
            rainbowMode();
            setLED(co2);
            refreshes = 1;
            break;
          case SNAKE:
            while (displaySnake()) {}  // play again until a long press
            refreshes = 1;
            break;
          case DINO:
            while (displayDino()) {}  // play again until a long press
            refreshes = 1;
            break;
          case BIRD:
            while (displayBird()) {}  // play again until a long press
            refreshes = 1;
            break;
          case TICTACTOE:
            while (displayTicTacToe()) {}
            refreshes = 1;
            break;
          case REACTION:
            while (displayReaction()) {}  // play again until a long press
            refreshes = 1;
            break;
          case EXIT_FUN:
            return;
        }
        setLED(co2);
        displayFUNMenu(selectedOption);
        while (digitalRead(BUTTON) == 0) delay(20);  // a game ends while the button is still held
        menuStartTime = millis(); // display FUN Menu again for 20 sec
      } else { // goto next Menu point
        buttonPressedAgain = true; // display at least once
        while (buttonPressedAgain) {
          buttonPressedAgain = false;
          selectedOption++;
          selectedOption %= NUM_FUN_OPTIONS;
          attachInterrupt(digitalPinToInterrupt(BUTTON), buttonInterrupt, FALLING);
          displayFUNMenu(selectedOption);
          detachInterrupt(digitalPinToInterrupt(BUTTON));
          menuStartTime = millis(); // display FUN Menu again for 20 sec
          if (digitalRead(BUTTON) == 0) break; // long press detected
        }
      }
    }
  }
}

void displayWelcome() {
  EEPROM.begin(2); // EEPROM_SIZE
  EEPROM.write(0, 1);
  EEPROM.commit();

  initEpdOnce();
#ifdef EINK_1IN54V2
  Paint_Clear(WHITE);
                         // vertikal, horizontal
  Paint_DrawImage(gImage_openco2, 60, 0, 80, 200);
  Paint_DrawString_EN(1, 1, VERSION, &Font16, WHITE, BLACK);

  // circle XCenter,YCenter,radius
  Paint_DrawCircle(145, 35, 20, BLACK, DOT_PIXEL_3X3, DRAW_FILL_EMPTY);
  Paint_DrawRectangle(139, 0, 151, 30, WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);
  Paint_DrawLine(145, 13, 145, 34, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);

  // arrow Xstart,Ystart,Xend,Yend
  Paint_DrawLine(190, 6, 190, 60, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
  Paint_DrawLine(182, 42, 190, 60, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
  Paint_DrawLine(198, 42, 190, 60, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);

  EPD_1IN54_V2_Display(BlackImage);
  EPD_1IN54_V2_Sleep();
#endif
/*#ifdef EINK_4IN2
  Paint_DrawBitMap(gImage_welcome);
  EPD_4IN2_Display(BlackImage);
  EPD_4IN2_Sleep();
#endif*/
  esp_sleep_enable_timer_wakeup(60 * 60 * 1000000ULL);
  esp_deep_sleep_start();
}

void displayImage(const unsigned char* image_buffer) {
#ifdef EINK_1IN54V2
  EPD_1IN54_V2_Init();
  Paint_DrawBitMap(image_buffer);
  EPD_1IN54_V2_Display(BlackImage);
  EPD_1IN54_V2_Sleep();
#endif
}

#ifdef EINK_1IN54V2
static UBYTE frameBuffer[5200];
#endif
#ifdef EINK_4IN2
static UBYTE frameBuffer[15400];
#endif

void initEpdOnce() {
  BlackImage = frameBuffer;
#ifdef EINK_1IN54V2
  Paint_NewImage(BlackImage, EPD_1IN54_V2_WIDTH, EPD_1IN54_V2_HEIGHT, 270, WHITE);
  EPD_1IN54_V2_Init();
#endif
#ifdef EINK_4IN2
  Paint_NewImage(BlackImage, EPD_4IN2_WIDTH, EPD_4IN2_HEIGHT, 0, WHITE);
  EPD_4IN2_Init_Fast();
#endif
  Paint_Clear(WHITE);
}

void displayInitTestMode() {
  Paint_Clear(WHITE);
  Paint_DrawImage(gImage_openco2, 60, 0, 80, 200);
                         // vertikal, horizontal
  Paint_DrawString_EN(1, 1, VERSION, &Font16, WHITE, BLACK);
  Paint_DrawString_EN(50, 200-16, "Test Mode", &Font16, WHITE, BLACK);
#ifdef EINK_1IN54V2
  EPD_1IN54_V2_Display(BlackImage);
#endif
#ifdef EINK_4IN2
  EPD_4IN2_Display(BlackImage);
#endif
}

void displayInit() {
  Paint_Clear(WHITE);
  Paint_DrawImage(gImage_openco2, 60, 0, 80, 200);
  Paint_DrawString_EN(1, 1, VERSION, &Font16, WHITE, BLACK);
#ifdef EINK_1IN54V2
  EPD_1IN54_V2_Display(BlackImage);
  EPD_1IN54_V2_Sleep();
#endif
#ifdef EINK_4IN2
  EPD_4IN2_Display(BlackImage);
  EPD_4IN2_Sleep();
#endif
  //refreshes++;
}

void displayLowBattery() {
  refreshes = 1;
  Paint_Clear(BLACK);
                // Xstart,Ystart,Xend,Yend
  Paint_DrawRectangle( 50,  40, 150, 90, WHITE, DOT_PIXEL_3X3, DRAW_FILL_EMPTY);
  Paint_DrawRectangle(150,  55, 160, 75, WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);
  Paint_DrawLine(      60, 100, 140, 30, WHITE, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
  if (english) {
    Paint_DrawString_EN(32, 120, "Charge", &Font24, BLACK, WHITE);
    Paint_DrawString_EN(32, 150, "Battery", &Font24, BLACK, WHITE);
  } else {
    Paint_DrawString_EN(66, 120, "Akku", &Font24, BLACK, WHITE);
    Paint_DrawString_EN(32, 150, "aufladen", &Font24, BLACK, WHITE);
  }

#ifdef EINK_1IN54V2
  EPD_1IN54_V2_Init();
  EPD_1IN54_V2_Display(BlackImage);
  EPD_1IN54_V2_DisplayPartBaseImage(BlackImage);
  EPD_1IN54_V2_Sleep();
#endif
#ifdef EINK_4IN2
  EPD_4IN2_Init_Fast();
  EPD_4IN2_Display(BlackImage);
  EPD_4IN2_Sleep();
#endif
}

void displayWriteMeasuerments(uint16_t co2, float temperature, float humidity) {
  Paint_Clear(WHITE);
#ifdef EINK_1IN54V2
    /* co2 */
    if      (co2 > 9999) Paint_DrawNum(27, 78, co2, &mid, BLACK, WHITE);
    else if (co2 < 1000) Paint_DrawNum(30, 65, co2, &big, BLACK, WHITE);
    else                 Paint_DrawNum( 6, 65, co2, &big, BLACK, WHITE);
    /*Paint_DrawString_EN(100, 150, "CO", &Font24, WHITE, BLACK);
    Paint_DrawNum(131, 160, 2, &Font24, BLACK, WHITE);*/
    Paint_DrawString_EN(144, 150, "ppm", &Font24, WHITE, BLACK);

    /* temperature */
    if (useFahrenheit) temperature = (temperature*1.8f)+32.0f; // convert to °F
    if (temperature < 10.0f) Paint_DrawNum(30, 5, temperature, &mid, BLACK, WHITE);
    else                     Paint_DrawNum( 1, 5, temperature, &mid, BLACK, WHITE);
    int offset = 0;
    if (temperature >= 100) offset = 29; // for Fahrenheit > 37,7 °C

    Paint_DrawString_EN(57+offset, 4, useFahrenheit? "*F" : "*C", &bahn_sml, WHITE, BLACK);
    // decimal point (bahn_sml has no '.' glyph, so 3x3 pixels on the baseline of the digit) or comma
    if (english) Paint_ClearWindows(63+offset, 45, 66+offset, 48, BLACK);
    else         Paint_DrawString_EN(62+offset, 32, ",", &sml, WHITE, BLACK);
    char decimal[4];
    sprintf(decimal, "%d", ((int)(temperature * 10)) % 10);
    Paint_DrawString_EN(70+offset, 27, decimal, &sml, WHITE, BLACK);

    /* humidity */
    Paint_DrawNum(124, 5, humidity, &mid, BLACK, WHITE);
    Paint_DrawString_EN(184, 5, "%", &bahn_sml, WHITE, BLACK);
#endif /* EINK_1IN54V2 */

#ifdef EINK_4IN2
    /* co2 */
                                 // Xstart,Ystart
    if      (co2 > 9999) Paint_DrawNum(102, 88, co2, &big, BLACK, WHITE);
    else if (co2 < 1000) Paint_DrawNum(196, 88, co2, &big, BLACK, WHITE);
    else                 Paint_DrawNum(149, 88, co2, &big, BLACK, WHITE);
    Paint_DrawString_EN(337, 143, "ppm", &Font24, WHITE, BLACK);

    /* devider lines */
             // Xstart,Ystart,Xend,Yend
    Paint_DrawLine( 10, 210, 390, 210, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
    Paint_DrawLine(200, 210, 200, 290, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);

    /* House synmbol */
    Paint_DrawLine( 13, 120,  70,  66, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID); //top left
    Paint_DrawLine( 70,  66, 126, 120, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID); //top right
    Paint_DrawLine( 27, 109,  27, 171, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID); //left
    Paint_DrawLine(112, 109, 112, 171, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID); //right
    Paint_DrawLine( 27, 171, 112, 171, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID); //button
    Paint_DrawLine( 99,  70,  99,  91, BLACK, DOT_PIXEL_5X5, LINE_STYLE_SOLID); //chimney
                 // XCenter,YCenter,radius
    Paint_DrawCircle(    54, 132,  16, BLACK, DOT_PIXEL_3X3, DRAW_FILL_EMPTY);      //C
    Paint_DrawRectangle( 58, 112,  72, 152, WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);  //C
    Paint_DrawCircle(    80, 132,  16, BLACK, DOT_PIXEL_3X3, DRAW_FILL_EMPTY);      //O
    Paint_DrawNum(       94, 145,   2, &sml, BLACK, WHITE);                    //2

    /* temperature */
    if (temperature < 10.0f) Paint_DrawNum(69, 220, temperature, &big, BLACK, WHITE);
    else                     Paint_DrawNum(32, 220, temperature, &big, BLACK, WHITE);
    Paint_DrawString_EN(140, 220, "*C", &sml, WHITE, BLACK);
    Paint_DrawLine(137, 287, 137, 287, BLACK, DOT_PIXEL_4X4, LINE_STYLE_SOLID);

    char decimal[4];
    sprintf(decimal, "%d", ((int)(temperature * 10)) % 10);
    Paint_DrawString_EN(145, 247, decimal, &mid, WHITE, BLACK);

    /* humidity */
    Paint_DrawNum(240, 220, humidity, &big, BLACK, WHITE);
    Paint_DrawString_EN(340, 220, "%", &bahn_sml, WHITE, BLACK);
#endif
}

#include "qrcode.h"
#define ESP_QRCODE_CONFIG() (esp_qrcode_config_t) { \
    .display_func = draw_qr_code, \
    .max_qrcode_version = 26, \
    .qrcode_ecc_level = ESP_QRCODE_ECC_LOW, \
}
bool invertedQR;
void draw_qr_code(const uint8_t * qrcode) {
  int qrcodeSize = esp_qrcode_get_size(qrcode);
  int scaleFactor = 1;
  UWORD Color = invertedQR? WHITE : BLACK;

  // min. 16px border: 200px - 2*16px = 168px usable
  if (qrcodeSize < 24)      scaleFactor = 7;
  else if (qrcodeSize < 28) scaleFactor = 6;
  else if (qrcodeSize < 34) scaleFactor = 5;
  else if (qrcodeSize < 42) scaleFactor = 4;
  else if (qrcodeSize < 56) scaleFactor = 3;
  else if (qrcodeSize < 84) scaleFactor = 2;
  
  int Start = (200 - (qrcodeSize * scaleFactor)) / 2;
  Paint_Clear(invertedQR? BLACK : WHITE);
  for (int y=0; y < qrcodeSize; y++) {
    for (int x=0; x < qrcodeSize; x++) {
      if (esp_qrcode_get_module(qrcode, x, y)) {
        if (scaleFactor > 1) Paint_DrawRectangle(Start + x * scaleFactor,
                                                 Start + y * scaleFactor,
                                                 Start + x * scaleFactor + scaleFactor, 
                                                 Start + y * scaleFactor + scaleFactor,
                                                 Color, DOT_PIXEL_1X1, DRAW_FILL_FULL);
        else Paint_SetPixel(x + (200-qrcodeSize)/2, y + (200-qrcodeSize)/2, Color);
      }
    }
  }
}

void calculateTempHumStats(int* mintemp, int* maxtemp, int* avgtemp, int* minhum, int* maxhum, int* avghum) {
  int sumtemp = 0, sumhum = 0;
  int value = getTempMeasurement(0);
  *mintemp = value;
  *maxtemp = value;

  value = getHumMeasurement(0);
  *minhum = value;
  *maxhum = value;

  uint16_t index;
  if (overflow) index = NUM_MEASUREMENTS / 4;
  else          index = ceil(currentIndex / 4.0);
  for (int i=0; i<index; i++) {
    value = getTempMeasurement(i);
    if (value < *mintemp) *mintemp = value;
    if (value > *maxtemp) *maxtemp = value;
    sumtemp += value;

    value = getHumMeasurement(i);
    if (value < *minhum) *minhum = value;
    if (value > *maxhum) *maxhum = value;
    sumhum += value;
  }

  *avgtemp = sumtemp / index;
  *avghum  = sumhum  / index;
}

void calculateStatsCO2(int* min, int* max, int* avg) {
  int sum = 0;
  int value = getCO2Measurement(0);
  *min = value;
  *max = value;

  uint16_t index;
  if (overflow) index = NUM_MEASUREMENTS;
  else          index = currentIndex;
  for (int i=0; i<index; i++) {
    value = getCO2Measurement(i);
    if (value < *min) *min = value;
    if (value > *max) *max = value;
    sum += value;
  }

  *avg = sum / index;
}

void displayCO2HistoryGraph() {
  int min, max, avg;
  calculateStatsCO2(&min, &max, &avg);
  float yscale = (HEIGHT-16.0) / (max - min);
  uint16_t index;
  if (overflow) index = NUM_MEASUREMENTS;
  else          index = currentIndex;
  float stepsPerPixel = index / (float)WIDTH;

  Paint_Clear(WHITE);
  Paint_DrawNum(0, 0, min, &Font16, BLACK, WHITE);
  Paint_DrawString_EN((snprintf(0,0,"%+d",min)-1)*11, 0, "ppm", &Font16, WHITE, BLACK);
  Paint_DrawNum(200-11*4, 0, max, &Font16, BLACK, WHITE);
  Paint_DrawString_EN(100-11*2, 0, "O", &Font16, WHITE, BLACK);
  Paint_DrawString_EN(100-11*2, 0, "/", &Font16, WHITE, BLACK);
  Paint_DrawNum(100-11, 0, avg, &Font16, BLACK, WHITE);

  char duration[20];
  sprintf(duration, "%.1f", index/120.0);
  decimalSeparator(duration);
  strcat(duration, "h");
  Paint_DrawString_EN(0, HEIGHT-16, "-", &Font16, WHITE, BLACK);
  Paint_DrawString_EN(11, HEIGHT-16, duration, &Font16, WHITE, BLACK);
  const char* now = english ? "now" : "jetzt";
  Paint_DrawString_EN(WIDTH - textWidth(now, 16), HEIGHT-16, now, &Font16, WHITE, BLACK);

  int privY = getCO2Measurement(0);
  for (int x=1; x<WIDTH; x++) {
    int y = getCO2Measurement((int)(x * stepsPerPixel));
    y = (float)HEIGHT - ((y - min) * yscale);
    Paint_DrawLine(x-1, privY, x, y, BLACK, DOT_PIXEL_2X2, LINE_STYLE_SOLID);
    privY = y;
    for (int i = HEIGHT; i>y; i--) {
      if (!(i%5)) Paint_DrawPoint(x, i, BLACK, DOT_PIXEL_1X1, DOT_FILL_AROUND);
    }
  }
  updateDisplay();
}

void displayTempHumHistoryGraph() {
  int mintemp, maxtemp, avgtemp, minhum, maxhum, avghum;
  calculateTempHumStats(&mintemp, &maxtemp, &avgtemp, &minhum, &maxhum, &avghum);

  float hight = HEIGHT - 2*16.0;
  float yscaletemp = hight / (maxtemp - mintemp);
  float yscalehum = hight / (maxhum - minhum);
  uint16_t index;
  if (overflow) index = NUM_MEASUREMENTS / 4;
  else          index = ceil(currentIndex / 4.0);
  float stepsPerPixel = index / (float)WIDTH;

  Paint_Clear(WHITE);
  char temp[20];
  sprintf(temp, "%.1f", mintemp/10.0);
  decimalSeparator(temp);
  strcat(temp, "C");
  Paint_DrawString_EN(0, 0, temp, &Font16, WHITE, BLACK);
  sprintf(temp, "%.1f", avgtemp/10.0);
  decimalSeparator(temp);
  Paint_DrawString_EN(100-11, 0, temp, &Font16, WHITE, BLACK);
  sprintf(temp, "%.1f", maxtemp/10.0);
  decimalSeparator(temp);
  Paint_DrawString_EN(200-11*4, 0, temp, &Font16, WHITE, BLACK);

  Paint_DrawString_EN(100-11-17, 4, "O", &Font24, WHITE, BLACK);
  Paint_DrawString_EN(100-11-17, 4, "/", &Font24, WHITE, BLACK);

  Paint_DrawNum(0, 16, minhum, &Font16, BLACK, WHITE);
  Paint_DrawString_EN(11*2, 16, "%", &Font16, WHITE, BLACK);
  Paint_DrawNum(100-11, 16, avghum, &Font16, BLACK, WHITE);
  Paint_DrawString_EN(100+11, 16, "%", &Font16, WHITE, BLACK);
  Paint_DrawNum(200-11*3, 16, maxhum, &Font16, BLACK, WHITE);
  Paint_DrawString_EN(200-11, 16, "%", &Font16, WHITE, BLACK);

  char duration[20];
  sprintf(duration, "%.1f", index/40.0);
  decimalSeparator(duration);
  strcat(duration, "h");
  Paint_DrawString_EN(0, HEIGHT-16, "-", &Font16, WHITE, BLACK);
  Paint_DrawString_EN(11, HEIGHT-16, duration, &Font16, WHITE, BLACK);
  const char* now = english ? "now" : "jetzt";
  Paint_DrawString_EN(WIDTH - textWidth(now, 16), HEIGHT-16, now, &Font16, WHITE, BLACK);

  int privYtemp = getTempMeasurement(0);
  int privYhum = getHumMeasurement(0);

  for (int x=1; x<WIDTH; x++) {
    int ytemp = getTempMeasurement((int)(x * stepsPerPixel));
    int yhum =  getHumMeasurement((int)(x * stepsPerPixel));
    ytemp = (float)HEIGHT - ((ytemp - mintemp) * yscaletemp);
    yhum = (float)HEIGHT - ((yhum - minhum) * yscalehum);
    Paint_DrawLine(x-1, privYtemp, x, ytemp, BLACK, DOT_PIXEL_2X2, LINE_STYLE_SOLID);
    for (int i = HEIGHT; i>ytemp; i--) {
      if (!(i%5)) Paint_DrawPoint(x, i, BLACK, DOT_PIXEL_2X2, DOT_FILL_AROUND);
    }
    Paint_DrawLine(x-1, privYhum, x, yhum, BLACK, DOT_PIXEL_2X2, LINE_STYLE_SOLID);
    privYtemp = ytemp;
    privYhum = yhum;
  }
  updateDisplay();
}

uint8_t hour;
void displayHistory(uint8_t qrcodeNumber) {
  if (qrcodeNumber == hour+2) {
    displayCO2HistoryGraph();
    return;
  }
  if (qrcodeNumber == hour+1) {
    displayTempHumHistoryGraph();
    return;
  }

  char buffer[5*120+1];
  int numEnties = currentIndex % 120;
  if (overflow || hour != qrcodeNumber) numEnties = 120; // display all values included in previous hours
  for (int i=0; i<numEnties; i++) {
    char tempStr[6];
    snprintf(tempStr, sizeof(tempStr), "%d", getCO2Measurement(qrcodeNumber*120+i));

    if (i == 0) snprintf(buffer, sizeof(buffer), "%s", tempStr);
    else snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), " %s", tempStr);
  }

  invertedQR = false;
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG();
  esp_qrcode_generate(&cfg, buffer);

  if (qrcodeNumber+1 >= 10) Paint_DrawNum(200-5*11, 200-16, qrcodeNumber+1, &Font16, BLACK, WHITE);
  else Paint_DrawNum(200-4*11, 200-16, qrcodeNumber+1, &Font16, BLACK, WHITE);
  Paint_DrawString_EN(200-3*11, 200-16, "/", &Font16, WHITE, BLACK);
  Paint_DrawNum(200-2*11, 200-16, hour+1, &Font16, BLACK, WHITE);
  if (english) Paint_DrawString_EN(1, 1, "long press = exit", &Font16, WHITE, BLACK);
  else         Paint_DrawString_EN(1, 1, " halten = beenden", &Font16, WHITE, BLACK);
  updateDisplay();
}

void history() {
  // DEMO DATA:
  /*for (int i=0; i<NUM_MEASUREMENTS; i++) {
    saveMeasurement(i, 20.0+i/100.0, 100.0-i/50.0);
  }*/

  uint16_t mspressed;
  unsigned long historyStartTime = millis();
  if (overflow) hour = 23;
  else          hour = currentIndex/120;
  uint8_t qrcodeNumber = hour+2; // start at CO2 graph
  refreshes = 1; // force full update
  displayHistory(qrcodeNumber);

  for (;;) { 
    if ((millis() - historyStartTime) > 30000) { // display History up to 30 sec
      clearMenu();
      return;
    }
    mspressed = 0;
    if (digitalRead(BUTTON) == 0) {
      while(digitalRead(BUTTON) == 0) { // calculate how long BUTTON is pressed
        delay(100);
        mspressed += 100;
        if (mspressed == 1000) break;
      }
      if (mspressed == 1000) { // long press
        clearMenu();
        return;
      } else { // goto next History point
        if (qrcodeNumber == 0) qrcodeNumber = hour+2;
        else qrcodeNumber--;
        refreshes = 1; // force full update
        displayHistory(qrcodeNumber);
        historyStartTime = millis(); // display History again for 30 sec
      }
    }
  }
}

// Draws text with German umlauts (UTF-8). The fonts only have ASCII characters,
// so an umlaut is its base letter plus two dots. size: 24, 16 or 12, inverted: white on black
void drawText(int x, int y, const char* text, int size, bool inverted = false) {
  UWORD background = inverted ? BLACK : WHITE, color = inverted ? WHITE : BLACK;
  sFONT* f = size == 24 ? &Font24 : size == 16 ? &Font16 : &Font12;
  int dot = size == 24 ? 3 : 2;
  for (; *text; text++) {
    char letter[2] = {*text, 0};
    int dotsY = -1;
    if ((uint8_t)*text == 0xC3 && text[1]) {
      text++;
      dotsY = size == 24 ? 3 : size == 16 ? 2 : 0;
      switch ((uint8_t)*text) {
        case 0xA4: letter[0] = 'a'; break;
        case 0xB6: letter[0] = 'o'; break;
        case 0xBC: letter[0] = 'u'; break;
        case 0x84: letter[0] = 'A'; dotsY = 0; break;
        case 0x96: letter[0] = 'O'; dotsY = 0; break;
        case 0x9C: letter[0] = 'U'; dotsY = 0; break;
        default:   letter[0] = '?'; dotsY = -1;
      }
    }
    Paint_DrawString_EN(x, y, letter, f, background, color);
    if (dotsY >= 0) {
      int middle = x + f->Width / 2;
      Paint_ClearWindows(middle - dot - 1, y + dotsY, middle - 1, y + dotsY + dot, color);
      Paint_ClearWindows(middle + 2, y + dotsY, middle + 2 + dot, y + dotsY + dot, color);
    }
    x += f->Width;
  }
}

// Numbers on the display: decimal comma in German, decimal point in English
void decimalSeparator(char* number) {
  char* point = strchr(number, '.');
  if (point && !english) *point = ',';
}

int textWidth(const char* text, int size) {
  int letters = 0;
  for (; *text; text++) if ((*text & 0xC0) != 0x80) letters++;  // UTF-8: don't count following bytes
  return letters * (size == 24 ? 17 : size == 16 ? 11 : 7);
}

void drawTextCentered(int y, const char* text, int size) {
  drawText(100 - textWidth(text, size) / 2, y, text, size);
}

// Value at the right edge of a menu row
void drawMenuValue(int option, const char* value) {
  drawText(197 - textWidth(value, 24), 25*(option+1), value, 24);
}

void displayMenu(uint8_t selectedOption) {
  const char* menuItem;
  Paint_Clear(WHITE);
  drawTextCentered(0, english ? "Menu" : "Menü", 24);
  Paint_DrawLine(10, 23, 190, 23, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);

  for (int i=0; i<NUM_OPTIONS; i++) {
    if (english) menuItem = EnglishMenuItems[i];
    else         menuItem = GermanMenuItems[i];
    Paint_DrawString_EN(5, 25*(i+1), menuItem, &Font24, WHITE, BLACK);
  }
  invertSelected(selectedOption);
  updateDisplay();
}

void displayLEDMenu(uint8_t selectedOption) {
  const char* LEDmenuItem;
  Paint_Clear(WHITE);
  Paint_DrawString_EN(75, 0, "LED", &Font24, WHITE, BLACK);
  Paint_DrawLine(10, 23, 190, 23, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);

  for (int i=0; i<NUM_LED_OPTIONS; i++) {
    if (english) LEDmenuItem = EnglishLEDmenuItems[i];
    else         LEDmenuItem = GermanLEDmenuItems[i];
    Paint_DrawString_EN(5, 25*(i+1), LEDmenuItem, &Font24, WHITE, BLACK);
  }

  if (english) {
    Paint_DrawString_EN(149, 25, (LEDonBattery? "ON":"OFF"), &Font24, WHITE, BLACK);
    Paint_DrawString_EN(149, 50, (LEDonUSB? "ON":"OFF"), &Font24, WHITE, BLACK);
  } else {
    Paint_DrawString_EN(149, 25, (LEDonBattery? "AN":"AUS"), &Font24, WHITE, BLACK);
    Paint_DrawString_EN(149, 50, (LEDonUSB? "AN":"AUS"), &Font24, WHITE, BLACK);
  }

  Paint_DrawString_EN(149, 75, (useSmoothLEDcolor? "1":"2"), &Font24, WHITE, BLACK);
  Paint_DrawString_EN(166, 75, "/2", &Font24, WHITE, BLACK);
  Paint_DrawNum(149, 100, (int32_t)(ledbrightness/20+1), &Font24, BLACK, WHITE); // 5 25 45 65 85
  Paint_DrawString_EN(166, 100, "/5", &Font24, WHITE, BLACK);

  invertSelected(selectedOption);
  updateDisplay();
}

void displayOptionsMenu(uint8_t selectedOption) {
  Paint_Clear(WHITE);
  drawTextCentered(0, english ? "SETTINGS" : "EINSTELLUNG", 24);
  Paint_DrawLine(10, 23, 190, 23, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);

  for (int i=0; i<NUM_DISPLAY_OPTIONS; i++) {
    drawText(5, 25*(i+1), english ? EnglishOptionsMenuItems[i] : GermanOptionsMenuItems[i], 24);
  }

  drawMenuValue(MAX_BATTERY, (limitMaxBattery && HWSubRev > 2) ? "~80%" : "100%");
  if (english) drawMenuValue(INVERT, invertDisplay ? "ON" : "OFF");
  else         drawMenuValue(INVERT, invertDisplay ? "AN" : "AUS");
  // Temperature unit: Font24 has no degree glyph ('*' is an asterisk), so the degree sign is drawn as a circle
  drawMenuValue(TEMP_UNIT, useFahrenheit ? "F" : "C");
  // two 1 px circles give a 2 px ring (matches the Font24 stroke width)
  Paint_DrawCircle(173, 25*3 + 7, 4, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
  Paint_DrawCircle(173, 25*3 + 7, 3, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
  drawMenuValue(LANGUAGE, english ? "ENG" : "DEU");
  char text[8];
  snprintf(text, sizeof(text), "%u/2", (unsigned)(font + 1));
  drawMenuValue(FONT, text);
  snprintf(text, sizeof(text), "%um", (unsigned)altitude);
  drawMenuValue(ALTITUDE, text);

  invertSelected(selectedOption);
  updateDisplay();
}

void displayFUNMenu(uint8_t selectedOption) {
  const char* FUNmenuItem;
  Paint_Clear(WHITE);
  drawTextCentered(0, english ? "FUN" : "SPASS", 24);
  Paint_DrawLine(10, 23, 190, 23, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);

  for (int i=0; i<NUM_FUN_OPTIONS; i++) {
    if (english) FUNmenuItem = EnglishFUNmenuItems[i];
    else         FUNmenuItem = GermanFUNmenuItems[i];
    Paint_DrawString_EN(5, 25*(i+1), FUNmenuItem, &Font24, WHITE, BLACK);
  }

  invertSelected(selectedOption);
  updateDisplay();
}

void invertSelected(uint8_t selectedOption) {
#ifdef EINK_1IN54V2
  // exact rows: the text starts at y = 25*(selectedOption+1), the bar 1 px above it
  int top = 25*(selectedOption+1) - 1;
  for (int x = 0; x < 200; x++) {
    for (int y = top; y < top + 25; y++) {
      BlackImage[y/8+x*25] ^= 0x80 >> (y%8);
    }
  }
#endif /* EINK_1IN54V2 */
#ifdef EINK_4IN2
  int Y_start = 25 * (selectedOption + 1);
  int Y_end   = 25 * (selectedOption + 2);
  for (int j = 0; j < Y_end - Y_start; j++) {
    for (int i = 0; i < 200/8; i++) {
      BlackImage[(Y_start + j) * 50 + i] = ~BlackImage[(Y_start + j) * 50 + i];
    }
  }
#endif
}

int loadHighscore(const char* key) {
  preferences.begin("co2-sensor", true);
  int best = preferences.getInt(key, 0);
  preferences.end();
  return best;
}

// Shows the result and waits: short press = play again (true), long press = back to the menu (false)
bool showGameOver(int score, const char* highscoreKey) {
  int best = loadHighscore(highscoreKey);
  bool record = score > best;
  if (record) {
    preferences.begin("co2-sensor", false);
    preferences.putInt(highscoreKey, score);
    preferences.end();
  }

  Paint_DrawString_EN(15, 88, "GAME OVER!", &Font24, WHITE, BLACK);
  char text[32];
  if (record) snprintf(text, sizeof(text), english ? "New record!" : "Neuer Rekord!");
  else        snprintf(text, sizeof(text), english ? "Best: %d" : "Rekord: %d", best);
  Paint_DrawString_EN(100 - strlen(text) * 11 / 2, 112, text, &Font16, WHITE, BLACK);
  snprintf(text, sizeof(text), "%d", score);
  if (score > 9999) {
    Paint_DrawString_EN(100 - strlen(text) * 17 / 2, 150, text, &Font24, WHITE, BLACK);
  } else {
    Paint_DrawString_EN(100 - 23 * strlen(text), 200-70, text, &big, WHITE, BLACK);
  }
  snprintf(text, sizeof(text), english ? "Press: again  Hold: menu" : "Kurz: nochmal  Lang: Menue");
  int x = 100 - strlen(text) * 7 / 2;
  Paint_ClearWindows(x - 3, 64, x + strlen(text) * 7 + 3, 79, WHITE);
  Paint_DrawString_EN(x, 66, text, &Font12, WHITE, BLACK);
  EPD_1IN54_V2_DisplayPart(BlackImage);
  detachInterrupt(digitalPinToInterrupt(BUTTON));
  delay(1000);  // don't take a late jump or flap as answer

  unsigned long waitStart = millis();
  while (digitalRead(BUTTON) != 0) {
    if (millis() - waitStart > 60000) return false;  // nobody playing anymore
    delay(20);
  }
  unsigned long pressed = millis();
  while (digitalRead(BUTTON) == 0) {
    if (millis() - pressed > 1000) return false;  // long press: back to the menu right away, still held
    delay(20);
  }
  return true;
}

/* Dino: jump over the cacti. Press the button to jump, hold it to jump higher.
   Speeds, jump physics and obstacle gaps follow the offline dino game of the
   Chromium project, slowed down to 80%: 48 steps per second in its 600x150
   pixel world, drawn here at half size. The game runs in real time between
   the e-paper refreshes. */
#define DINO_GROUND 170     // y of the ground line on screen
#define DINO_X 10           // left edge of the dino on screen
#define DINO_SCALE 2        // sprite pixel size
#define DINO_W (12*DINO_SCALE)
#define DINO_H (12*DINO_SCALE)
#define DINO_LUT_FRAMES 5   // drive frames per refresh, stock partial refresh uses 15
#define DINO_STEP_US 20833  // one step of the original game, at 80% of its speed (16667 = original)

// world: x and y in original pixels, the dino stands at x 50, its top at y 93 on the ground
#define WORLD_WIDTH 600
#define WORLD_DINO_X 50
#define WORLD_GROUND_Y 93
#define WORLD_MIN_JUMP_Y 63  // ground - MIN_JUMP_HEIGHT
#define WORLD_MAX_JUMP_Y 30  // MAX_JUMP_HEIGHT
#define WORLD_TO_SCREEN_X(x) ((int)(x) / 2 - (WORLD_DINO_X / 2 - DINO_X))

// 12x12 sprite, bit 11 = left column. The last three rows are the legs.
const uint16_t dinoBody[9] = {
  0b000000111110,
  0b000000101111,
  0b000000111111,
  0b000000111000,
  0b100000111110,
  0b110001111010,
  0b111111111000,
  0b011111111000,
  0b001111110000,
};
const uint16_t dinoLegs[2][3] = {
  { 0b000110110000,
    0b000100010000,
    0b000110011000 },
  { 0b000110110000,
    0b000011100000,
    0b000001100000 },
};
// 24x7 cloud outline, bit 23 = left column
const uint32_t cloudShape[7] = {
  0b000000000011111000000000,
  0b000000001100000110000000,
  0b000011110000000001000000,
  0b000100000000000000111000,
  0b011000000000000000000110,
  0b100000000000000000000001,
  0b111111111111111111111111,
};

struct cactusType {
  uint8_t width;          // original pixels
  uint8_t height;         // screen pixels
  uint8_t multipleSpeed;  // groups only from this speed on
};
const struct cactusType cactusTypes[2] = {
  {17, 17, 4},  // small
  {25, 25, 7},  // large
};

struct obstacle {
  float x;          // left edge, original pixels
  uint8_t type;
  uint8_t size;     // cacti in the group
  int gap;          // distance to the next obstacle
  bool followed;    // next obstacle already created
  bool active;
};
#define DINO_MAX_OBSTACLES 4

struct cloud {
  int x;            // original pixels
  uint8_t y;        // screen pixels
  int gap;
  bool active;
};
#define DINO_MAX_CLOUDS 6

volatile unsigned long dinoPressTime = 0, dinoReleaseTime = 0;
volatile bool dinoPressed = false;

void dinoButtonISR() {
  if (digitalRead(BUTTON) == 0) {
    dinoPressTime = micros();
    dinoPressed = true;
  } else {
    dinoReleaseTime = micros();
  }
}

int randomBetween(int min, int max) {
  return min + rand() % (max - min + 1);
}

void fillRect(int x0, int y0, int x1, int y1) {
  if (x0 < 0) x0 = 0;
  if (x1 > 200) x1 = 200;
  if (x0 < x1 && y0 < y1) Paint_ClearWindows(x0, y0, x1, y1, BLACK);
}

// Rectangle i (0..4) of one cactus on screen, false if it is empty
bool cactusRect(int x, int w, int h, int i, int r[4]) {
  int mid = x + w / 2;
  int armY = DINO_GROUND - h / 2;
  int armTop = armY - h / 4;
  switch (i) {
    case 0: r[0] = mid - 2;   r[1] = DINO_GROUND - h; r[2] = mid + 2;   r[3] = DINO_GROUND; break; // trunk
    case 1: r[0] = x;         r[1] = armTop;          r[2] = x + 2;     r[3] = armY + 2;    break; // left arm
    case 2: r[0] = x + w - 2; r[1] = armTop - 2;      r[2] = x + w;     r[3] = armY;        break; // right arm
    case 3: r[0] = x + 2;     r[1] = armY;            r[2] = mid - 2;   r[3] = armY + 2;    break;
    case 4: r[0] = mid + 2;   r[1] = armY - 2;        r[2] = x + w - 2; r[3] = armY;        break;
  }
  return r[0] < r[2] && r[1] < r[3];
}

int obstacleScreenX(struct obstacle* o) {
  return WORLD_TO_SCREEN_X(o->x);
}

int obstacleScreenWidth(struct obstacle* o) {
  return (cactusTypes[o->type].width + 1) / 2 * o->size;
}

// Rectangle i (0..5*size-1) of an obstacle on screen, false if it is empty
bool obstacleRect(struct obstacle* o, int i, int r[4]) {
  int w = (cactusTypes[o->type].width + 1) / 2;
  return cactusRect(obstacleScreenX(o) + (i / 5) * w, w, cactusTypes[o->type].height, i % 5, r);
}

// Position of block i (0..143) of the dino sprite on screen, false if it is empty
bool dinoBlock(int height, int legs, int i, int* x, int* y) {
  int row = i / 12, col = i % 12;
  uint16_t bits = row < 9 ? dinoBody[row] : dinoLegs[legs][row - 9];
  if (!(bits & (1 << (11 - col)))) return false;
  *x = DINO_X + col * DINO_SCALE;
  *y = DINO_GROUND - DINO_H - height + row * DINO_SCALE;
  return true;
}

bool dinoCollides(int height, int legs, struct obstacle* o) {
  int x = obstacleScreenX(o);
  if (x >= DINO_X + DINO_W || x + obstacleScreenWidth(o) <= DINO_X) return false;
  int bx, by, r[4];
  for (int b = 0; b < 144; b++) {
    if (!dinoBlock(height, legs, b, &bx, &by)) continue;
    for (int i = 0; i < 5 * o->size; i++) {
      if (obstacleRect(o, i, r) && bx < r[2] && bx + DINO_SCALE > r[0] && by < r[3] && by + DINO_SCALE > r[1]) return true;
    }
  }
  return false;
}

// Ground: 100 px segments, half of them with bumps and dips
int groundBump(uint8_t type, int x) {
  switch (type) {
    case 1: return (x >= 20 && x < 28) ? 1 : (x >= 60 && x < 65) ? -1 : 0;
    case 2: return (x >= 10 && x < 14) || (x >= 17 && x < 20) ? -1 : (x >= 14 && x < 17) ? -2 : (x >= 70 && x < 81) ? 1 : 0;
    case 3: return (x >= 35 && x < 41) || (x >= 85 && x < 89) ? -1 : 0;
  }
  return 0;
}

uint8_t newGroundType() {
  return rand() % 2 ? randomBetween(1, 3) : 0;
}

void addObstacle(struct obstacle* obstacles, uint8_t* history, float speed) {
  struct obstacle* o = NULL;
  for (int i = 0; i < DINO_MAX_OBSTACLES; i++) {
    if (!obstacles[i].active) { o = &obstacles[i]; break; }
  }
  if (!o) return;
  uint8_t type = rand() % 2;
  if (history[0] == type && history[1] == type) type = !type;  // at most 2 of a kind in a row
  history[1] = history[0];
  history[0] = type;

  const struct cactusType* t = &cactusTypes[type];
  o->type = type;
  o->size = randomBetween(1, 3);
  if (t->multipleSpeed > speed) o->size = 1;
  int width = t->width * o->size;
  o->x = WORLD_WIDTH - width;
  int minGap = (int)(width * speed + 120 * 0.6f + 0.5f);
  o->gap = randomBetween(minGap, (int)(minGap * 1.5f + 0.5f));
  o->followed = false;
  o->active = true;
}

void addCloud(struct cloud* clouds, int x) {
  for (int i = 0; i < DINO_MAX_CLOUDS; i++) {
    if (clouds[i].active) continue;
    clouds[i].x = x;
    clouds[i].y = randomBetween(30, 90);
    clouds[i].gap = randomBetween(100, 400);
    clouds[i].active = true;
    return;
  }
}

bool displayDino() {
  Paint_Clear(WHITE);
  if (comingFromDeepSleep && HWSubRev > 1) {
    EPD_1IN54_V2_Init_Partial_After_Powerdown();
    EPD_1IN54_V2_writePrevImage(BlackImage);
  } else {
    EPD_1IN54_V2_Init_Partial();
  }
  EPD_1IN54_V2_SetPartialFrames(DINO_LUT_FRAMES);

  struct obstacle obstacles[DINO_MAX_OBSTACLES] = {};
  struct cloud clouds[DINO_MAX_CLOUDS] = {};
  uint8_t history[2] = {2, 2};  // last obstacle types
  uint8_t ground[3] = {0, newGroundType(), newGroundType()};
  float groundOffset = 0;       // original pixels, one segment is 200
  addCloud(clouds, 300);

  int highscore = loadHighscore("dinoHigh");
  float speed = 6;              // original pixels per step
  float distance = 0;
  float jumpY = WORLD_GROUND_Y; // top of the dino
  float jumpVelocity = 0;
  bool jumping = false, reachedMinHeight = false;
  bool crashed = false;
  unsigned long jumpStart = 0;

  dinoPressed = false;
  attachInterrupt(digitalPinToInterrupt(BUTTON), dinoButtonISR, CHANGE);
  unsigned long start = micros();
  unsigned long steps = 0;

  while (true) {
    int height = (WORLD_GROUND_Y - (int)jumpY) / 2;
    int legs = jumping ? 0 : (steps / 5) & 1;  // run animation at 12 fps

    // draw the frame
    Paint_Clear(WHITE);
    char score[8];
    snprintf(score, sizeof(score), "%05d", (int)(distance * 0.025f + 0.5f));
    Paint_DrawString_EN(200 - 2 - 11 * strlen(score), 4, score, &Font16, WHITE, BLACK);
    if (highscore > 0) {
      char hi[12];
      snprintf(hi, sizeof(hi), "HI %05d", highscore);
      Paint_DrawString_EN(200 - 2 - 11 * strlen(score) - 11 - 11 * strlen(hi), 4, hi, &Font16, WHITE, BLACK);
    }
    for (int i = 0; i < DINO_MAX_CLOUDS; i++) {
      if (!clouds[i].active) continue;
      int x0 = WORLD_TO_SCREEN_X(clouds[i].x);
      for (int row = 0; row < 7; row++)
        for (int col = 0; col < 24; col++)
          if ((cloudShape[row] & (1UL << (23 - col))) && x0 + col >= 0 && x0 + col < 200)
            Paint_SetPixel(x0 + col, clouds[i].y + row, BLACK);
    }
    int shift = (int)groundOffset / 2;
    for (int x = 0; x < 200; x++) {
      int segment = (x + shift) / 100;
      int pos = (x + shift) % 100;
      Paint_SetPixel(x, DINO_GROUND + groundBump(ground[segment], pos), BLACK);
      if ((pos * 7 + ground[segment] * 13) % 41 == 0) fillRect(x, DINO_GROUND + 5, x + 3, DINO_GROUND + 6);  // pebbles
      if ((pos * 11 + ground[segment] * 5) % 53 == 0) fillRect(x, DINO_GROUND + 10, x + 2, DINO_GROUND + 11);
    }
    int r[4], bx, by;
    for (int i = 0; i < DINO_MAX_OBSTACLES; i++) {
      if (!obstacles[i].active) continue;
      for (int j = 0; j < 5 * obstacles[i].size; j++) {
        if (obstacleRect(&obstacles[i], j, r)) fillRect(r[0], r[1], r[2], r[3]);
      }
    }
    for (int b = 0; b < 144; b++) {
      if (dinoBlock(height, legs, b, &bx, &by)) fillRect(bx, by, bx + DINO_SCALE, by + DINO_SCALE);
    }
    EPD_1IN54_V2_DisplayPartFast(BlackImage);
    if (crashed) {
      EPD_1IN54_V2_PowerOff();
      EPD_1IN54_V2_SetPartialFrames(15); // stock waveform for a clean game over screen
      return showGameOver((int)(distance * 0.025f + 0.5f), "dinoHigh");
    }

    // run the game steps of the time that passed
    unsigned long due = (micros() - start) / DINO_STEP_US;
    while (steps < due) {
      steps++;
      unsigned long now = start + steps * DINO_STEP_US;

      // jump: press starts it, releasing early makes it lower
      if (dinoPressed && (long)(now - dinoPressTime) >= 0) {
        dinoPressed = false;
        if (!jumping) {
          jumping = true;
          jumpStart = dinoPressTime;
          jumpVelocity = -10 - speed / 10;
          reachedMinHeight = false;
        }
      }
      if (jumping) {
        unsigned long released = dinoReleaseTime;
        if ((long)(released - jumpStart) > 0 && (long)(now - released) >= 0 && (long)(now - released) < DINO_STEP_US) {
          if (reachedMinHeight && jumpVelocity < -5) jumpVelocity = -5;  // endJump on release
        }
        jumpY += roundf(jumpVelocity);
        jumpVelocity += 0.6f;
        if (jumpY < WORLD_MIN_JUMP_Y) reachedMinHeight = true;
        if (jumpY < WORLD_MAX_JUMP_Y && reachedMinHeight && jumpVelocity < -5) jumpVelocity = -5;
        if (jumpY > WORLD_GROUND_Y) {
          jumpY = WORLD_GROUND_Y;
          jumping = false;
        }
      }

      // obstacles
      struct obstacle* last = NULL;
      for (int i = 0; i < DINO_MAX_OBSTACLES; i++) {
        struct obstacle* o = &obstacles[i];
        if (!o->active) continue;
        o->x -= floorf(speed);
        if (obstacleScreenX(o) + obstacleScreenWidth(o) <= 0) o->active = false;  // left the screen
        else if (!last || o->x > last->x) last = o;
      }
      if (steps * DINO_STEP_US > 3000000) {  // no obstacles in the first 3 s
        if (!last) {
          addObstacle(obstacles, history, speed);
        } else if (!last->followed && last->x + cactusTypes[last->type].width * last->size + last->gap < WORLD_WIDTH) {
          addObstacle(obstacles, history, speed);
          last->followed = true;
        }
      }

      // clouds and ground
      struct cloud* lastCloud = NULL;
      int cloudCount = 0;
      for (int i = 0; i < DINO_MAX_CLOUDS; i++) {
        if (!clouds[i].active) continue;
        clouds[i].x -= 1;
        if (clouds[i].x + 48 <= 0) { clouds[i].active = false; continue; }
        cloudCount++;
        if (!lastCloud || clouds[i].x > lastCloud->x) lastCloud = &clouds[i];
      }
      if (!lastCloud || (cloudCount < DINO_MAX_CLOUDS && WORLD_WIDTH - lastCloud->x > lastCloud->gap && rand() % 2)) {
        addCloud(clouds, WORLD_WIDTH);
      }
      groundOffset += floorf(speed);
      if (groundOffset >= 200) {
        groundOffset -= 200;
        ground[0] = ground[1];
        ground[1] = ground[2];
        ground[2] = newGroundType();
      }

      // collision
      int h = (WORLD_GROUND_Y - (int)jumpY) / 2;
      int l = jumping ? 0 : (steps / 5) & 1;
      for (int i = 0; i < DINO_MAX_OBSTACLES; i++) {
        if (obstacles[i].active && dinoCollides(h, l, &obstacles[i])) crashed = true;
      }
      if (crashed) break;  // draw this moment, then end the game

      distance += speed;
      if (speed < 13) speed += 0.001f;
    }
  }
}

/* Snake: press the button to turn clockwise. The snake gets faster with every
   apple. Like Dino it runs in real time between the fast e-paper refreshes,
   presses are queued and used one per move. */
#define SNAKE_CELL 14         // cell size in pixels
#define SNAKE_COLS 12
#define SNAKE_ROWS 12
#define SNAKE_X0 16           // top left corner of the playfield, border from x 14 to 185
#define SNAKE_Y0 24           // border from y 22 to 193
#define SNAKE_C (SNAKE_CELL / 2)  // cell centre
#define SNAKE_START_US 300000 // time per move at the start
#define SNAKE_MIN_US 130000   // fastest time per move
#define SNAKE_FASTER_US 8000  // faster per apple

enum snakeDirection { SNAKE_RIGHT, SNAKE_DOWN, SNAKE_LEFT, SNAKE_UP };
const int8_t snakeDX[4] = {1, 0, -1, 0};
const int8_t snakeDY[4] = {0, 1, 0, -1};

struct cell {
  int8_t x;
  int8_t y;
};
struct cell snakeBody[SNAKE_COLS * SNAKE_ROWS];  // [0] = tail

// Debounced button presses for the games, queued with their time
#define GAME_QUEUE 4
volatile unsigned long gamePresses[GAME_QUEUE];
volatile uint8_t gamePressHead = 0, gamePressTail = 0;
volatile unsigned long gameLastPress = 0, gameLastRelease = 0;

void gameButtonISR() {
  unsigned long now = micros();
  if (digitalRead(BUTTON)) {
    gameLastRelease = now;
    return;
  }
  // contact bounce: a press only counts after 50 ms released and 150 ms after the last press
  if (now - gameLastRelease < 50000 || now - gameLastPress < 150000) return;
  gameLastPress = now;
  uint8_t next = (gamePressHead + 1) % GAME_QUEUE;
  if (next == gamePressTail) return;  // queue full
  gamePresses[gamePressHead] = now;
  gamePressHead = next;
}

void startGameButton() {
  gamePressHead = 0;
  gamePressTail = 0;
  unsigned long now = micros();
  gameLastPress = now;
  gameLastRelease = now;
  attachInterrupt(digitalPinToInterrupt(BUTTON), gameButtonISR, CHANGE);
}

// true if a press happened up to the given time (micros), removes it from the queue
bool takeGamePress(unsigned long until) {
  if (gamePressTail == gamePressHead || (long)(until - gamePresses[gamePressTail]) < 0) return false;
  gamePressTail = (gamePressTail + 1) % GAME_QUEUE;
  return true;
}

int cellX(int x) { return SNAKE_X0 + x * SNAKE_CELL; }
int cellY(int y) { return SNAKE_Y0 + y * SNAKE_CELL; }

void drawApple(int x, int y, bool small) {  // x, y = top left corner of a cell
  int cx = x + SNAKE_C, cy = y + SNAKE_C + 1;
  int r = small ? 3 : 5;
  Paint_DrawCircle(cx, cy, r, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
  Paint_SetPixel(cx - 1, cy - 2, WHITE);  // shine
  Paint_DrawLine(cx, cy - r - 2, cx, cy - r, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);          // stem
  Paint_DrawLine(cx + 1, cy - r - 1, cx + 3, cy - r - 3, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID); // leaf
  Paint_SetPixel(cx + 2, cy - r - 1, BLACK);
}

void drawSnake(int length, int dir) {
  // body: 10 px wide band through the cell centres, with a scale dot in every other segment
  for (int i = 0; i < length; i++) {
    int x = cellX(snakeBody[i].x), y = cellY(snakeBody[i].y);
    int inset = i == 0 ? SNAKE_C - 3 : SNAKE_C - 5;  // thinner tail
    fillRect(x + inset, y + inset, x + SNAKE_CELL - inset, y + SNAKE_CELL - inset);
    if (i > 0) {  // bridge to the previous segment
      int px = cellX(snakeBody[i - 1].x), py = cellY(snakeBody[i - 1].y);
      int pinset = i - 1 == 0 ? SNAKE_C - 3 : SNAKE_C - 5;
      if (py == y) fillRect(min(px, x) + SNAKE_C, y + pinset, max(px, x) + SNAKE_C, y + SNAKE_CELL - pinset);
      else         fillRect(x + pinset, min(py, y) + SNAKE_C, x + SNAKE_CELL - pinset, max(py, y) + SNAKE_C);
    }
    if (i > 0 && i < length - 1 && i % 2) Paint_ClearWindows(x + SNAKE_C - 1, y + SNAKE_C - 1, x + SNAKE_C + 1, y + SNAKE_C + 1, WHITE);
  }
  // head: bigger, rounded, eyes looking ahead
  int x = cellX(snakeBody[length - 1].x), y = cellY(snakeBody[length - 1].y);
  fillRect(x + 1, y + 2, x + SNAKE_CELL - 1, y + SNAKE_CELL - 2);
  fillRect(x + 2, y + 1, x + SNAKE_CELL - 2, y + SNAKE_CELL - 1);
  int ex = snakeDX[dir], ey = snakeDY[dir];
  // two eyes side by side across the direction of travel, moved towards the front
  int fx = x + SNAKE_C + ex * 2, fy = y + SNAKE_C + ey * 2;
  int sx = ey ? 1 : 0, sy = ex ? 1 : 0;  // across
  Paint_ClearWindows(fx - 3 * sx - 1, fy - 3 * sy - 1, fx - 3 * sx + 1, fy - 3 * sy + 1, WHITE);
  Paint_ClearWindows(fx + 3 * sx - 1, fy + 3 * sy - 1, fx + 3 * sx + 1, fy + 3 * sy + 1, WHITE);
}

void newApple(struct cell* apple, int length) {
  for (int tries = 0; tries < 1000; tries++) {
    apple->x = rand() % SNAKE_COLS;
    apple->y = rand() % SNAKE_ROWS;
    bool free = true;
    for (int i = 0; i < length; i++) {
      if (snakeBody[i].x == apple->x && snakeBody[i].y == apple->y) { free = false; break; }
    }
    if (free) return;
  }
}

bool displaySnake() {
  Paint_Clear(WHITE);
  if (comingFromDeepSleep && HWSubRev > 1) {
    EPD_1IN54_V2_Init_Partial_After_Powerdown();
    EPD_1IN54_V2_writePrevImage(BlackImage);
  } else {
    EPD_1IN54_V2_Init_Partial();
  }
  EPD_1IN54_V2_SetPartialFrames(DINO_LUT_FRAMES);

  int length = 3;
  for (int i = 0; i < length; i++) snakeBody[i] = {(int8_t)(2 + i), SNAKE_ROWS / 2};
  int dir = SNAKE_RIGHT;
  struct cell apple;
  newApple(&apple, length);
  int apples = 0;
  int highscore = loadHighscore("snakeHigh");
  unsigned long moveTime = SNAKE_START_US;
  bool crashed = false;

  startGameButton();
  unsigned long nextMove = micros() + moveTime;

  while (true) {
    // draw the frame
    Paint_Clear(WHITE);
    Paint_DrawRectangle(SNAKE_X0 - 2, SNAKE_Y0 - 2, SNAKE_X0 + SNAKE_COLS * SNAKE_CELL + 1, SNAKE_Y0 + SNAKE_ROWS * SNAKE_CELL + 1,
                        BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    drawApple(SNAKE_X0 - 4, 4, true);
    char score[8];
    snprintf(score, sizeof(score), "%d", apples);
    Paint_DrawString_EN(SNAKE_X0 + 10, 5, score, &Font16, WHITE, BLACK);
    if (highscore > 0) {
      snprintf(score, sizeof(score), "HI %d", highscore);
      Paint_DrawString_EN(SNAKE_X0 + SNAKE_COLS * SNAKE_CELL - 11 * strlen(score), 5, score, &Font16, WHITE, BLACK);
    }
    drawApple(cellX(apple.x), cellY(apple.y), false);
    drawSnake(length, dir);
    EPD_1IN54_V2_DisplayPartFast(BlackImage);
    if (crashed) {
      EPD_1IN54_V2_PowerOff();
      EPD_1IN54_V2_SetPartialFrames(15); // stock waveform for a clean game over screen
      return showGameOver(apples, "snakeHigh");
    }

    // run the moves of the time that passed
    while ((long)(micros() - nextMove) >= 0) {
      if (takeGamePress(nextMove)) dir = (dir + 1) % 4;  // turn clockwise
      struct cell head = snakeBody[length - 1];
      head.x += snakeDX[dir];
      head.y += snakeDY[dir];
      bool grow = head.x == apple.x && head.y == apple.y;
      if (head.x < 0 || head.x >= SNAKE_COLS || head.y < 0 || head.y >= SNAKE_ROWS) crashed = true;
      for (int i = grow ? 0 : 1; i < length && !crashed; i++) {  // the tail moves away unless the snake grows
        if (snakeBody[i].x == head.x && snakeBody[i].y == head.y) crashed = true;
      }
      if (crashed) break;  // draw this moment, then end the game
      if (grow) {
        snakeBody[length++] = head;
        apples++;
        if (length == SNAKE_COLS * SNAKE_ROWS) { crashed = true; break; }  // board full, you win
        newApple(&apple, length);
        if (moveTime > SNAKE_MIN_US + SNAKE_FASTER_US) moveTime -= SNAKE_FASTER_US;
      } else {
        memmove(&snakeBody[0], &snakeBody[1], (length - 1) * sizeof(struct cell));
        snakeBody[length - 1] = head;
      }
      nextMove += moveTime;
    }
  }
}

/* Bird: press the button to flap and fly through the gaps between the pipes.
   Runs in real time between the fast e-paper refreshes, the first press starts. */
#define BIRD_STEP_US 20000   // 50 physics steps per second
#define BIRD_X 50            // centre of the bird
#define BIRD_R 7             // body radius
#define BIRD_START_Y 90
#define BIRD_GROUND 186      // top of the ground
#define BIRD_GRAVITY 0.08f   // pixels per step per step
#define BIRD_FLAP -2.0f      // velocity right after a flap
#define BIRD_MAX_FALL 3.0f
#define PIPE_W 22
#define PIPE_CAP 6           // height of the wider pipe end
#define PIPE_GAP 64
#define PIPE_SPACING 104     // from one pipe to the next
#define PIPE_MARGIN 24       // smallest pipe length
#define BIRD_PIPES 3

struct pipe {
  int x;       // left edge
  int gapTop;  // y where the gap starts
  bool passed;
};

void outlineRect(int x0, int y0, int x1, int y1) {  // x1, y1 exclusive
  fillRect(x0, y0, x1, y0 + 1);
  fillRect(x0, y1 - 1, x1, y1);
  fillRect(x0, y0, x0 + 1, y1);
  fillRect(x1 - 1, y0, x1, y1);
}

void drawPipePart(int x0, int y0, int x1, int y1) {
  outlineRect(x0, y0, x1, y1);
  fillRect(x0 + 4, y0 + 1, x0 + 6, y1 - 1);  // shading stripe
}

void drawPipe(struct pipe* p) {
  int bottom = p->gapTop + PIPE_GAP;
  drawPipePart(p->x + 2, 0, p->x + PIPE_W - 2, p->gapTop - PIPE_CAP + 1);
  drawPipePart(p->x, p->gapTop - PIPE_CAP, p->x + PIPE_W, p->gapTop);
  drawPipePart(p->x, bottom, p->x + PIPE_W, bottom + PIPE_CAP);
  drawPipePart(p->x + 2, bottom + PIPE_CAP - 1, p->x + PIPE_W - 2, BIRD_GROUND);
}

void drawBird(int y, int wing) {  // wing: 0 = up, 1 = middle, 2 = down
  Paint_DrawCircle(BIRD_X, y, BIRD_R, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
  Paint_DrawCircle(BIRD_X + 3, y - 3, 2, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);  // eye
  Paint_SetPixel(BIRD_X + 4, y - 4, WHITE);
  fillRect(BIRD_X + 6, y, BIRD_X + 12, y + 2);  // beak
  fillRect(BIRD_X + 6, y + 2, BIRD_X + 10, y + 3);
  const int8_t wingY[3] = {-3, 1, 3};
  Paint_DrawCircle(BIRD_X - 4, y + wingY[wing], 3, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
  fillRect(BIRD_X - 11, y - 2, BIRD_X - 7, y);  // tail
}

bool birdHitsPipe(int y, struct pipe* p) {
  int x0 = BIRD_X - BIRD_R + 1, x1 = BIRD_X + 10, y0 = y - BIRD_R + 1, y1 = y + BIRD_R - 1;
  if (x1 <= p->x || x0 >= p->x + PIPE_W) return false;
  return y0 < p->gapTop || y1 > p->gapTop + PIPE_GAP;
}

int newGapTop(int previous) {
  int gap = previous + randomBetween(-50, 50);
  if (gap < PIPE_MARGIN) gap = PIPE_MARGIN;
  if (gap > BIRD_GROUND - PIPE_GAP - PIPE_MARGIN) gap = BIRD_GROUND - PIPE_GAP - PIPE_MARGIN;
  return gap;
}

bool displayBird() {
  Paint_Clear(WHITE);
  if (comingFromDeepSleep && HWSubRev > 1) {
    EPD_1IN54_V2_Init_Partial_After_Powerdown();
    EPD_1IN54_V2_writePrevImage(BlackImage);
  } else {
    EPD_1IN54_V2_Init_Partial();
  }
  EPD_1IN54_V2_SetPartialFrames(DINO_LUT_FRAMES);

  struct pipe pipes[BIRD_PIPES];
  int gapTop = (BIRD_GROUND - PIPE_GAP) / 2;
  for (int i = 0; i < BIRD_PIPES; i++) {
    gapTop = newGapTop(gapTop);
    pipes[i] = {240 + i * PIPE_SPACING, gapTop, false};
  }
  float y = BIRD_START_Y, velocity = 0;
  int flapSteps = 0;   // wing up for a moment after a flap
  int score = 0;
  int highscore = loadHighscore("birdHigh");
  bool started = false, crashed = false;
  unsigned long groundShift = 0;

  startGameButton();
  unsigned long start = micros();
  unsigned long steps = 0;

  while (true) {
    // draw the frame
    Paint_Clear(WHITE);
    for (int i = 0; i < BIRD_PIPES; i++) drawPipe(&pipes[i]);
    fillRect(0, BIRD_GROUND, 200, BIRD_GROUND + 1);
    for (int row = 3; row < 200 - BIRD_GROUND; row++) {  // moving hatched ground
      for (int x = 0; x < 200; x++) {
        if ((x + groundShift + row) % 10 < 2) Paint_SetPixel(x, BIRD_GROUND + row, BLACK);
      }
    }
    int wing = flapSteps > 0 ? 0 : velocity > 1.5f ? 2 : 1;
    if (!started) wing = (steps / 8) % 3;
    drawBird((int)y, wing);
    char text[24];
    snprintf(text, sizeof(text), "%d", score);
    Paint_DrawString_EN(100 - strlen(text) * 17 / 2, 4, text, &Font24, WHITE, BLACK);
    if (highscore > 0) {
      snprintf(text, sizeof(text), "HI %d", highscore);
      Paint_DrawString_EN(200 - 3 - 7 * strlen(text), 8, text, &Font12, WHITE, BLACK);
    }
    if (!started) {
      snprintf(text, sizeof(text), english ? "Press to fly" : "Druecken!");
      Paint_DrawString_EN(100 - strlen(text) * 11 / 2, 130, text, &Font16, WHITE, BLACK);
    }
    EPD_1IN54_V2_DisplayPartFast(BlackImage);
    if (crashed) {
      EPD_1IN54_V2_PowerOff();
      EPD_1IN54_V2_SetPartialFrames(15); // stock waveform for a clean game over screen
      return showGameOver(score, "birdHigh");
    }

    // run the steps of the time that passed
    unsigned long due = (micros() - start) / BIRD_STEP_US;
    while (steps < due) {
      steps++;
      unsigned long now = start + steps * BIRD_STEP_US;
      if (takeGamePress(now)) {
        started = true;
        velocity = BIRD_FLAP;
        flapSteps = 10;
      }
      if (!started) {  // hover until the first press
        int t = (steps / 6) % 8;  // bob up and down
        y = BIRD_START_Y + (t < 4 ? t : 8 - t) - 2;
        groundShift++;
        continue;
      }
      if (flapSteps > 0) flapSteps--;
      velocity += BIRD_GRAVITY;
      if (velocity > BIRD_MAX_FALL) velocity = BIRD_MAX_FALL;
      y += velocity;
      if (y < BIRD_R + 1) {  // ceiling
        y = BIRD_R + 1;
        velocity = 0;
      }
      groundShift++;

      int rightmost = 0;
      for (int i = 0; i < BIRD_PIPES; i++) {
        pipes[i].x--;
        rightmost = max(rightmost, pipes[i].x);
      }
      for (int i = 0; i < BIRD_PIPES; i++) {
        struct pipe* p = &pipes[i];
        if (!p->passed && p->x + PIPE_W < BIRD_X - BIRD_R) {
          p->passed = true;
          score++;
        }
        if (p->x + PIPE_W < 0) {  // reuse it on the right
          p->x = rightmost + PIPE_SPACING;
          p->gapTop = newGapTop(gapTop);
          gapTop = p->gapTop;
          p->passed = false;
        }
        if (birdHitsPipe((int)y, p)) crashed = true;
      }
      if (y + BIRD_R >= BIRD_GROUND) {
        y = BIRD_GROUND - BIRD_R;
        crashed = true;
      }
      if (crashed) break;  // draw this moment, then end the game
    }
  }
}

/* Tic-Tac-Toe against the sensor: short press moves the cursor to the next
   free cell, holding the button places your X. Keep winning rounds for a high
   score, draws don't end the run. */
#define TTT_X0 19
#define TTT_Y0 24
#define TTT_CELL 54
#define TTT_HOLD_MS 700
#define TTT_EMPTY 0
#define TTT_PLAYER 1
#define TTT_CPU 2
#define TTT_DRAW 3

const uint8_t tttLines[8][3] = {
  {0, 1, 2}, {3, 4, 5}, {6, 7, 8},  // rows
  {0, 3, 6}, {1, 4, 7}, {2, 5, 8},  // columns
  {0, 4, 8}, {2, 4, 6},             // diagonals
};

// Winner (TTT_PLAYER, TTT_CPU), TTT_DRAW or TTT_EMPTY while the game goes on
int tttResult(const uint8_t* board, int* line) {
  for (int i = 0; i < 8; i++) {
    uint8_t a = board[tttLines[i][0]];
    if (a != TTT_EMPTY && a == board[tttLines[i][1]] && a == board[tttLines[i][2]]) {
      *line = i;
      return a;
    }
  }
  for (int i = 0; i < 9; i++) if (board[i] == TTT_EMPTY) return TTT_EMPTY;
  return TTT_DRAW;
}

int tttWinningMove(uint8_t* board, uint8_t who) {
  int line;
  for (int i = 0; i < 9; i++) {
    if (board[i] != TTT_EMPTY) continue;
    board[i] = who;
    bool wins = tttResult(board, &line) == who;
    board[i] = TTT_EMPTY;
    if (wins) return i;
  }
  return -1;
}

int tttRandomFree(const uint8_t* board, const uint8_t* cells, int count) {
  int free[9], n = 0;
  for (int i = 0; i < count; i++) if (board[cells[i]] == TTT_EMPTY) free[n++] = cells[i];
  return n ? free[rand() % n] : -1;
}

// Score of the board for the sensor with perfect play from both sides (alpha-beta minimax)
int tttMinimax(uint8_t* board, bool cpuTurn, int depth, int alpha, int beta) {
  int line;
  int result = tttResult(board, &line);
  if (result == TTT_CPU) return 10 - depth;  // win sooner is better
  if (result == TTT_PLAYER) return depth - 10;
  if (result == TTT_DRAW) return 0;
  for (int i = 0; i < 9 && alpha < beta; i++) {
    if (board[i] != TTT_EMPTY) continue;
    board[i] = cpuTurn ? TTT_CPU : TTT_PLAYER;
    int score = tttMinimax(board, !cpuTurn, depth + 1, alpha, beta);
    board[i] = TTT_EMPTY;
    if (cpuTurn) alpha = max(alpha, score);
    else         beta = min(beta, score);
  }
  return cpuTurn ? alpha : beta;
}

int tttBestMove(uint8_t* board) {
  int best = -100, bestMoves[9], count = 0;
  for (int i = 0; i < 9; i++) {
    if (board[i] != TTT_EMPTY) continue;
    board[i] = TTT_CPU;
    int score = tttMinimax(board, false, 1, -100, 100);
    board[i] = TTT_EMPTY;
    if (score > best) { best = score; count = 0; }
    if (score == best) bestMoves[count++] = i;
  }
  return bestMoves[rand() % count];  // random among equally good moves
}

// Gets stronger with every win. With perfect play from you, your chance to win a round
// is about 92% / 62% (you / sensor starts) at 0 wins and 50% / 14% from 5 wins on.
int tttCpuMove(uint8_t* board, int wins) {
  int perfect = min(10 * wins, 60);      // % of moves played perfectly
  int block = min(50 + 10 * wins, 100);  // % chance to block your winning move
  const uint8_t all[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
  int freeCells = 0;
  for (int i = 0; i < 9; i++) if (board[i] == TTT_EMPTY) freeCells++;
  if (freeCells == 9) return tttRandomFree(board, all, 9);  // random opening
  if (rand() % 100 < perfect) return tttBestMove(board);
  int move = tttWinningMove(board, TTT_CPU);
  if (move < 0 && rand() % 100 < block) move = tttWinningMove(board, TTT_PLAYER);
  if (move < 0 && board[4] == TTT_EMPTY && rand() % 2) move = 4;
  if (move < 0) move = tttRandomFree(board, all, 9);
  return move;
}

int tttNextFree(const uint8_t* board, int from) {
  for (int i = 0; i < 9; i++) {
    int cell = (from + i) % 9;
    if (board[cell] == TTT_EMPTY) return cell;
  }
  return -1;
}

int tttCellX(int cell) { return TTT_X0 + (cell % 3) * TTT_CELL + TTT_CELL / 2; }
int tttCellY(int cell) { return TTT_Y0 + (cell / 3) * TTT_CELL + TTT_CELL / 2; }

void drawTicTacToe(const uint8_t* board, int cursor, int winLine, const char* message, int wins, int highscore) {
  Paint_Clear(WHITE);
  char text[32];
  if (message) {
    Paint_DrawString_EN(100 - strlen(message) * 11 / 2, 4, message, &Font16, WHITE, BLACK);
  } else {
    snprintf(text, sizeof(text), english ? "Wins: %d" : "Siege: %d", wins);
    Paint_DrawString_EN(4, 4, text, &Font16, WHITE, BLACK);
    if (highscore > 0) {
      snprintf(text, sizeof(text), "HI %d", highscore);
      Paint_DrawString_EN(200 - 4 - 11 * strlen(text), 4, text, &Font16, WHITE, BLACK);
    }
  }
  for (int i = 1; i < 3; i++) {  // grid
    int x = TTT_X0 + i * TTT_CELL, y = TTT_Y0 + i * TTT_CELL;
    fillRect(x - 1, TTT_Y0 + 4, x + 1, TTT_Y0 + 3 * TTT_CELL - 4);
    fillRect(TTT_X0 + 4, y - 1, TTT_X0 + 3 * TTT_CELL - 4, y + 1);
  }
  for (int i = 0; i < 9; i++) {
    int cx = tttCellX(i), cy = tttCellY(i);
    if (board[i] == TTT_PLAYER) {
      Paint_DrawLine(cx - 14, cy - 14, cx + 14, cy + 14, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
      Paint_DrawLine(cx - 14, cy + 14, cx + 14, cy - 14, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
    } else if (board[i] == TTT_CPU) {
      Paint_DrawCircle(cx, cy, 15, BLACK, DOT_PIXEL_3X3, DRAW_FILL_EMPTY);
    }
  }
  if (cursor >= 0) {  // corner brackets around the selected cell
    int x0 = tttCellX(cursor) - TTT_CELL / 2 + 5, y0 = tttCellY(cursor) - TTT_CELL / 2 + 5;
    int x1 = x0 + TTT_CELL - 10, y1 = y0 + TTT_CELL - 10;
    fillRect(x0, y0, x0 + 10, y0 + 2);  fillRect(x0, y0, x0 + 2, y0 + 10);
    fillRect(x1 - 10, y0, x1, y0 + 2);  fillRect(x1 - 2, y0, x1, y0 + 10);
    fillRect(x0, y1 - 2, x0 + 10, y1);  fillRect(x0, y1 - 10, x0 + 2, y1);
    fillRect(x1 - 10, y1 - 2, x1, y1);  fillRect(x1 - 2, y1 - 10, x1, y1);
  }
  if (winLine >= 0) {
    int a = tttLines[winLine][0], b = tttLines[winLine][2];
    int dx = (tttCellX(b) - tttCellX(a)) / 10, dy = (tttCellY(b) - tttCellY(a)) / 10;  // a bit longer
    Paint_DrawLine(tttCellX(a) - dx, tttCellY(a) - dy, tttCellX(b) + dx, tttCellY(b) + dy, BLACK, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
  }
  snprintf(text, sizeof(text), english ? "Press: next  Hold: place" : "Kurz: weiter  Lang: setzen");
  Paint_DrawString_EN(100 - strlen(text) * 7 / 2, 188, text, &Font12, WHITE, BLACK);
}

// 0 = nothing within the timeout, 1 = short press, 2 = held long enough (returns while still held)
int tttWaitForPress(unsigned long timeoutMs) {
  while (digitalRead(BUTTON) == 0) delay(10);  // release from before
  delay(30);
  unsigned long start = millis();
  while (digitalRead(BUTTON) != 0) {
    if (millis() - start > timeoutMs) return 0;
    delay(10);
  }
  unsigned long pressed = millis();
  while (digitalRead(BUTTON) == 0) {
    if (millis() - pressed >= TTT_HOLD_MS) return 2;
    delay(10);
  }
  return 1;
}

bool displayTicTacToe() {
  Paint_Clear(WHITE);
  if (comingFromDeepSleep && HWSubRev > 1) {
    EPD_1IN54_V2_Init_Partial_After_Powerdown();
    EPD_1IN54_V2_writePrevImage(BlackImage);
  } else {
    EPD_1IN54_V2_Init_Partial();
  }
  EPD_1IN54_V2_SetPartialFrames(DINO_LUT_FRAMES);

  int wins = 0;
  int highscore = loadHighscore("tttHigh");
  bool playerStarts = true;
  while (true) {  // rounds
    uint8_t board[9] = {};
    int turn = playerStarts ? TTT_PLAYER : TTT_CPU;
    playerStarts = !playerStarts;
    int cursor = 4, winLine = -1, result = TTT_EMPTY;

    while (result == TTT_EMPTY) {
      if (turn == TTT_CPU) {
        delay(400);
        board[tttCpuMove(board, wins)] = TTT_CPU;
      } else {
        cursor = tttNextFree(board, cursor);
        drawTicTacToe(board, cursor, -1, NULL, wins, highscore);
        EPD_1IN54_V2_DisplayPartFast(BlackImage, false);
        int press = tttWaitForPress(60000);
        if (press == 0) {  // nobody playing anymore
          EPD_1IN54_V2_SetPartialFrames(15);
          while (digitalRead(BUTTON) == 0) delay(10);
          return false;
        }
        if (press == 1) {
          cursor = (cursor + 1) % 9;
          continue;  // still your turn
        }
        board[cursor] = TTT_PLAYER;
      }
      result = tttResult(board, &winLine);
      turn = turn == TTT_PLAYER ? TTT_CPU : TTT_PLAYER;
    }

    const char* message;
    if (result == TTT_PLAYER)   message = english ? "You win!" : "Gewonnen!";
    else if (result == TTT_CPU) message = english ? "Sensor wins" : "Verloren";
    else                        message = english ? "Draw" : "Unentschieden";
    if (result == TTT_PLAYER) wins++;
    drawTicTacToe(board, -1, winLine, message, wins, highscore);
    EPD_1IN54_V2_DisplayPartFast(BlackImage, false);
    while (digitalRead(BUTTON) == 0) delay(10);  // release the placing press
    delay(1500);
    if (result == TTT_CPU) {
      EPD_1IN54_V2_SetPartialFrames(15); // stock waveform for a clean game over screen
      return showGameOver(wins, "tttHigh");
    }
  }
}

/* Reaction test ("Tipsy Test"): press the button as soon as the LED turns green.
   Three rounds, the average counts. The LED gives the start signal, because the
   e-paper is too slow for it. Just for fun, it says nothing about alcohol. */
#define REACTION_ROUNDS 3
#define REACTION_MAX_MS 3000  // a round without a press counts as this time
#define REACTION_MIN_MS 100   // nobody is faster: a lucky guess, the round is repeated

// Colors in percent, dimmed by the brightness from the LED menu like in setLED().
// The LED has to light up here even if it is turned off in the menu.
void reactionLED(uint8_t red, uint8_t green, uint8_t blue) {
  digitalWrite(LED_POWER, HWSubRev == 3 ? HIGH : LOW);  // LED ON
  int scale = 255 * ledbrightness;
  leds[0] = CRGB (red * scale / 10000, green * scale / 10000, blue * scale / 10000);
  showLED();
}

bool displayReaction() {
  Paint_Clear(WHITE);
  if (comingFromDeepSleep && HWSubRev > 1) {
    EPD_1IN54_V2_Init_Partial_After_Powerdown();
    EPD_1IN54_V2_writePrevImage(BlackImage);
  } else {
    EPD_1IN54_V2_Init_Partial();
  }

  char text[32];
  unsigned long sum = 0;
  int last = 0;
  for (int round = 1; round <= REACTION_ROUNDS;) {
    reactionLED(0, 0, 0);
    Paint_Clear(WHITE);
    snprintf(text, sizeof(text), english ? "Round %d/%d" : "Runde %d/%d", round, REACTION_ROUNDS);
    drawTextCentered(20, text, 24);
    drawTextCentered(80, english ? "LED turns green:" : "LED wird grün:", 16);
    drawTextCentered(100, english ? "press!" : "drücken!", 16);
    if (last) {
      snprintf(text, sizeof(text), "%d ms", last);
      drawTextCentered(150, text, 24);
    }
    EPD_1IN54_V2_DisplayPart(BlackImage);
    while (digitalRead(BUTTON) == 0) delay(10);  // release from before
    delay(50);

    // blinking red = wait, random time so that it can't be guessed
    bool redOn = false;
    unsigned long waitMs = 2000 + esp_random() % 4000;
    unsigned long start = millis();
    bool early = false;
    while (!early && millis() - start < waitMs) {
      bool on = (millis() - start) / 167 % 2 == 0;  // 3 times per second
      if (on != redOn) {
        redOn = on;
        reactionLED(on ? 60 : 0, 0, 0);
      }
      early = digitalRead(BUTTON) == 0;
      delay(1);
    }
    int reaction = 0;
    if (!early) {
      reactionLED(0, 100, 0);  // steady green = press
      start = millis();
      while (digitalRead(BUTTON) != 0 && millis() - start < REACTION_MAX_MS) delay(1);
      reaction = millis() - start;
      early = reaction < REACTION_MIN_MS;
    }
    if (early) {
      reactionLED(50, 0, 80);  // violet
      Paint_Clear(WHITE);
      drawTextCentered(60, english ? "Psychic!" : "Hellseher!", 24);
      drawTextCentered(100, english ? "This round has to" : "Diese Runde muss", 16);
      drawTextCentered(120, english ? "be repeated!" : "wiederholt werden!", 16);
      EPD_1IN54_V2_DisplayPart(BlackImage);
      start = millis();
      while (digitalRead(BUTTON) == 0) {
        if (millis() - start > 1000) return false;  // long press: back to the menu
        delay(10);
      }
      for (int i = 0; i < 8; i++) {
        reactionLED(i % 2 ? 50 : 0, 0, i % 2 ? 80 : 0);
        delay(150);
      }
      continue;  // same round again
    }

    last = reaction;
    sum += last;
    round++;
  }
  reactionLED(0, 0, 0);

  int average = sum / REACTION_ROUNDS;
  const char* line1;
  const char* line2 = "";
  uint8_t red = 0, green = 0, blue = 0;  // LED blinks in a color that fits the result
  if (average < 250) {
    line1 = english ? "Sober, or rather" : "Nüchtern bzw.";
    line2 = english ? "cat-like reflexes!" : "Katzenreflexe!";
    green = 100;
  } else if (average < 400) {
    line1 = english ? "A glass of wine?" : "Ein Glas Wein?";
    red = 90; blue = 15;    // wine red
  } else if (average <= 700) {
    line1 = english ? "Call a cab!" : "Taxi rufen!";
    red = 100; green = 60;  // taxi yellow
  } else {
    line1 = english ? "Sleepyhead!" : "Schlaftablette!";
    blue = 80;              // night blue
  }

  Paint_Clear(WHITE);
  drawTextCentered(8, line1, 16);
  drawTextCentered(28, line2, 16);
  snprintf(text, sizeof(text), "%d", average);
  Paint_DrawString_EN(100 - (int)strlen(text) * big.Width / 2, 56, text, &big, WHITE, BLACK);
  drawTextCentered(130, "ms", 16);
  drawTextCentered(160, english ? "Just fun, no alcohol test!" : "Nur Spass, kein Alkoholtest!", 12);
  drawTextCentered(184, english ? "Press: again  Hold: menu" : "Kurz: nochmal  Lang: Menü", 12);
  EPD_1IN54_V2_DisplayPart(BlackImage);

  while (digitalRead(BUTTON) == 0) delay(10);  // release from the last round
  delay(50);
  unsigned long start = millis();
  while (digitalRead(BUTTON) != 0) {
    unsigned long shown = millis() - start;
    if (shown > 60000) return false;  // nobody playing anymore
    bool on = shown / 400 % 2 == 0;
    reactionLED(on ? red : 0, on ? green : 0, on ? blue : 0);
    delay(20);
  }
  reactionLED(0, 0, 0);
  start = millis();
  while (digitalRead(BUTTON) == 0) {
    if (millis() - start > 1000) return false;  // long press: back to the menu
    delay(10);
  }
  return true;
}

// 12 letters are 4 px too wide for the display, so they are set 1 px closer
void drawKalibrierung() {
  const char* text = "Kalibrierung";
  for (int i = 0; text[i]; i++) {
    char letter[2] = {text[i], 0};
    Paint_DrawString_EN(4 + 16*i, 128, letter, &Font24, BLACK, WHITE);
  }
}

void displayCalibrationWarning() {
  Paint_Clear(BLACK);

  // Exclamation Mark !
  Paint_DrawLine( 100,  50, 100,  85, WHITE, DOT_PIXEL_4X4, LINE_STYLE_SOLID);
  Paint_DrawCircle(100, 105,   5, WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);

                // Xstart,Ystart,Xend,Yend
  Paint_DrawLine( 100,  20,  35, 120, WHITE, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
  Paint_DrawLine( 100,  20, 165, 120, WHITE, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
  Paint_DrawLine(  37, 120, 163, 120, WHITE, DOT_PIXEL_4X4, LINE_STYLE_SOLID);

  if (english) {
    Paint_DrawString_EN(6, 128, "Calibration", &Font24, BLACK, WHITE);
    Paint_DrawString_EN(1, 152, "Put Sensor outside", &Font16, BLACK, WHITE);
    Paint_DrawString_EN(1, 168, "for 3+ minutes. Or", &Font16, BLACK, WHITE);
    Paint_DrawString_EN(1, 184, "hold knob to stop", &Font16, BLACK, WHITE);
  } else {
    drawKalibrierung();
    drawText(1, 152, "Sensor für 3+ min.", 16, true);
    Paint_DrawString_EN(1, 168, "draussen hinlegen", &Font16, BLACK, WHITE);
    Paint_DrawString_EN(1, 184, "Knopf = abbrechen", &Font16, BLACK, WHITE);
  }

  updateDisplay();
}

void DisplayCalibrationFail() {
  Paint_Clear(BLACK);

  // Exclamation Mark !
  Paint_DrawLine( 100,  50, 100,  85, WHITE, DOT_PIXEL_4X4, LINE_STYLE_SOLID);
  Paint_DrawCircle(100, 105,   5, WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);

                // Xstart,Ystart,Xend,Yend
  Paint_DrawLine( 100,  20,  35, 120, WHITE, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
  Paint_DrawLine( 100,  20, 165, 120, WHITE, DOT_PIXEL_3X3, LINE_STYLE_SOLID);
  Paint_DrawLine(  37, 120, 163, 120, WHITE, DOT_PIXEL_4X4, LINE_STYLE_SOLID);

  if (english) {
    Paint_DrawString_EN(6, 128, "Calibration", &Font24, BLACK, WHITE);
    Paint_DrawString_EN(6, 152, "FAILED", &Font24, BLACK, WHITE);
  } else {
    drawKalibrierung();
    Paint_DrawString_EN(6, 152, "MISSLUNGEN", &Font24, BLACK, WHITE);
  }

  updateDisplay();
}

void DisplayCalibrationResult(int correction) {
  Paint_Clear(BLACK);

  Paint_DrawString_EN(74, 100, "OK!", &Font24, BLACK, WHITE);
  const char* title = english ? "correction:" : "Korrektur:";
  drawText(100 - textWidth(title, 24) / 2, 152, title, 24, true);

  char acorrection[16];
  if (correction < 0) {
         snprintf(acorrection, sizeof(acorrection), "-%d ppm", -correction);
  } else snprintf(acorrection, sizeof(acorrection),  "%d ppm",  correction);
  drawText(100 - textWidth(acorrection, 24) / 2, 176, acorrection, 24, true);

  updateDisplay();
}

void displayWiFi(bool useWiFi) {
  Paint_Clear(BLACK);

  if (useWiFi) {
    updateBatteryMode();
    if (BatteryMode) {
      if (english) {
        Paint_DrawString_EN(23, 52, "Wi-Fi: ON", &Font24, BLACK, WHITE);
        Paint_DrawString_EN(40, 76, "Connect", &Font24, BLACK, WHITE);
        Paint_DrawString_EN(48, 100, "Power!", &Font24, BLACK, WHITE);
      } else {
        Paint_DrawString_EN(32, 52, "WLAN: AN", &Font24, BLACK, WHITE);
        Paint_DrawString_EN(57, 76, "Strom", &Font24, BLACK, WHITE);
        Paint_DrawString_EN(15, 100, "verbinden!", &Font24, BLACK, WHITE);
      }
    } else {
      invertedQR = true;
      if (WiFi.status() == WL_CONNECTED) {
        char buffer[40] = "http://";
        String ip = WiFi.localIP().toString();
        strcat(buffer, ip.c_str());
        strcat(buffer, ":9925");
        esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG();
        esp_qrcode_generate(&cfg, buffer);

        Paint_DrawString_EN(34, 200-21, "openco2:9925", &Font16, BLACK, WHITE);
      } else {
        char const *buffer = "WIFI:T:;S:OpenCO2 Sensor;P:;;";
        esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG();
        esp_qrcode_generate(&cfg, buffer);

        Paint_DrawString_EN(1,   1, " 'OpenCO2 Sensor'", &Font16, BLACK, WHITE);
        Paint_DrawString_EN(1, 184, "http://192.168.4.1", &Font16, BLACK, WHITE);
      }
    }
  } else { /* No WiFi symbol */
    Paint_DrawCircle(100, 100,  25, WHITE, DOT_PIXEL_4X4, DRAW_FILL_EMPTY);
    Paint_DrawCircle(100, 100,  50, WHITE, DOT_PIXEL_4X4, DRAW_FILL_EMPTY);
    Paint_DrawCircle(100, 100,  75, WHITE, DOT_PIXEL_4X4, DRAW_FILL_EMPTY);
                  // Xstart,Ystart,Xend,Yend
    Paint_DrawLine(  0,   4, 100, 104, BLACK, DOT_PIXEL_8X8, LINE_STYLE_SOLID);
    Paint_DrawLine(  0,  12, 100, 112, BLACK, DOT_PIXEL_8X8, LINE_STYLE_SOLID);
    Paint_DrawRectangle(0, 50, 60, 100, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawLine(200,   4, 100, 104, BLACK, DOT_PIXEL_8X8, LINE_STYLE_SOLID);
    Paint_DrawLine(200,  12, 100, 112, BLACK, DOT_PIXEL_8X8, LINE_STYLE_SOLID);
    Paint_DrawRectangle(140, 50, 200, 200, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawRectangle(0, 100, 200, 200, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawCircle(100, 95,   4, WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);

    Paint_DrawLine( 60, 90, 140, 10, WHITE, DOT_PIXEL_4X4, LINE_STYLE_SOLID);
    if (english) Paint_DrawString_EN(15, 132, "Wi-Fi: OFF", &Font24, BLACK, WHITE);
    else         Paint_DrawString_EN(15, 132, "WLAN: AUS", &Font24, BLACK, WHITE);
  }
  updateDisplay();
}

/* hwsubrev 3 on USB power: flash below the WiFi symbol while charging */
void displayChargingState() {
  const unsigned char chargingIcon[] = {  // flash
    0XFF,0XFF,0XFF,0XFF,0X7D,0XFF,0X3C,0XFF,0X1C,0X3F,0X0C,0X1F,0X04,0X0F,0X00,0X07,
    0X80,0X63,0XE0,0X79,0XF8,0X7E,0XFE,0X7F,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF
  };

  if (HWSubRev < 3 || BatteryMode) return;
                                                                //xStart,yStart,W_Image,H_Image
  if (chargeState == CHARGING) Paint_DrawImage(chargingIcon, 40, 87, 16, 16);
}

void displayWiFiStrengh() {
  if (WiFi.status() != WL_CONNECTED) {
    const unsigned char wifiAP[] = {
      0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,
      0XFB,0XFF,0XFF,0XFF,0XFF,0X00,0X1F,0XFF,0XFF,0XF8,0X00,0X07,0XFF,0XFF,0XF0,0XFF,
      0XC1,0XFF,0XFF,0XE3,0XFF,0XF8,0XFF,0XFF,0XC7,0XFF,0XFC,0XFF,0XFF,0XFF,0X80,0X7F,
      0XFF,0XFF,0XFE,0X00,0X0F,0XFF,0XFF,0XFC,0X3F,0X87,0XFF,0XFF,0XFC,0XFF,0XE7,0XFF,
      0XFF,0XFF,0XFB,0XFF,0XFF,0XC7,0XFF,0XC0,0X7F,0XFE,0X07,0XFF,0X80,0X3F,0XE0,0X07,
      0XFF,0X9F,0X3F,0X00,0X03,0XFF,0XFF,0XF0,0X00,0X03,0XFF,0XF1,0XE0,0X00,0X03,0XFF,
      0XE1,0XC0,0X00,0X03,0XFF,0XE1,0XC0,0X00,0X03,0XFF,0XF1,0XE0,0X00,0X03,0XFF,0XFF,
      0XF8,0X00,0X03,0XFF,0X9F,0X3F,0X00,0X03,0XFF,0X80,0X3F,0XF0,0X07,0XFF,0XC0,0XFF,
      0XFE,0X07,0XFF,0XFF,0XFF,0XFF,0XE7,0XFC,0XFF,0XE7,0XFF,0XFF,0XFC,0X3F,0X87,0XFF,
      0XFF,0XFE,0X00,0X1F,0XFF,0XFF,0XFF,0X80,0X7F,0XFF,0XFF,0XCF,0XFF,0XFC,0XFF,0XFF,
      0XE3,0XFF,0XF8,0XFF,0XFF,0XF0,0XFF,0XC1,0XFF,0XFF,0XF8,0X00,0X07,0XFF,0XFF,0XFF,
      0X00,0X1F,0XFF,0XFF,0XFF,0XF3,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,
      0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF
    };
    Paint_DrawImage(wifiAP, 150, 150, 40, 40);
    return;
  }

  const unsigned char wifiFullIcon[] = {
    0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0X9F,0XFF,0XFF,0XFF,0XFF,0X87,0XFF,0XFF,0XFF,0XFF,
    0X03,0XFF,0XFF,0XFF,0XFE,0X00,0XFF,0XFF,0XFF,0XFE,0X00,0X7F,0XFF,0XFF,0XFE,0X00,
    0X3F,0XFF,0XFF,0XFC,0X00,0X0F,0XFF,0XFF,0XFC,0X00,0X07,0XFF,0XFF,0XF8,0X00,0X03,
    0XFF,0XFF,0XF8,0X00,0X01,0XFF,0XFF,0XF8,0X00,0X00,0X7F,0XFF,0XF8,0X00,0X00,0X3F,
    0XFF,0XF0,0X00,0X00,0X0F,0XFF,0XF0,0X00,0X00,0X07,0XFF,0XF0,0X00,0X00,0X03,0XFF,
    0XF0,0X00,0X00,0X00,0XFF,0XF0,0X00,0X00,0X00,0X7F,0XF0,0X00,0X00,0X00,0X3F,0XF0,
    0X00,0X00,0X00,0X0F,0XF0,0X00,0X00,0X00,0X0F,0XF0,0X00,0X00,0X00,0X3F,0XF0,0X00,
    0X00,0X00,0X7F,0XF0,0X00,0X00,0X00,0XFF,0XF0,0X00,0X00,0X03,0XFF,0XF0,0X00,0X00,
    0X07,0XFF,0XF0,0X00,0X00,0X0F,0XFF,0XF8,0X00,0X00,0X3F,0XFF,0XF8,0X00,0X00,0X7F,
    0XFF,0XF8,0X00,0X01,0XFF,0XFF,0XF8,0X00,0X03,0XFF,0XFF,0XFC,0X00,0X07,0XFF,0XFF,
    0XFC,0X00,0X0F,0XFF,0XFF,0XFE,0X00,0X3F,0XFF,0XFF,0XFE,0X00,0X7F,0XFF,0XFF,0XFE,
    0X01,0XFF,0XFF,0XFF,0XFF,0X03,0XFF,0XFF,0XFF,0XFF,0X87,0XFF,0XFF,0XFF,0XFF,0X9F,
    0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF
  };
  const unsigned char wifiMediumIcon[] = {
    0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0X8F,0XFF,0XFF,0XFF,0XFF,0X87,0XFF,0XFF,0XFF,0XFF,
    0X03,0XFF,0XFF,0XFF,0XFE,0X00,0XFF,0XFF,0XFF,0XFE,0X30,0X7F,0XFF,0XFF,0XFE,0X38,
    0X3F,0XFF,0XFF,0XFC,0X7E,0X0F,0XFF,0XFF,0XFC,0X7F,0X07,0XFF,0XFF,0XF8,0XFF,0XC3,
    0XFF,0XFF,0XF8,0XFF,0XE0,0XFF,0XFF,0XF8,0XFF,0XE0,0X7F,0XFF,0XF1,0XFF,0XC0,0X3F,
    0XFF,0XF1,0XFF,0XC0,0X0F,0XFF,0XF1,0XFF,0XC0,0X07,0XFF,0XF1,0XFF,0XC0,0X03,0XFF,
    0XF3,0XFF,0X80,0X00,0XFF,0XF3,0XFF,0X80,0X00,0X7F,0XF3,0XFF,0X80,0X00,0X3F,0XF3,
    0XFF,0X80,0X00,0X0F,0XF3,0XFF,0X80,0X00,0X0F,0XF3,0XFF,0X80,0X00,0X3F,0XF3,0XFF,
    0X80,0X00,0X7F,0XF3,0XFF,0X80,0X00,0XFF,0XF1,0XFF,0XC0,0X03,0XFF,0XF1,0XFF,0XC0,
    0X07,0XFF,0XF1,0XFF,0XC0,0X0F,0XFF,0XF1,0XFF,0XE0,0X3F,0XFF,0XF8,0XFF,0XE0,0X7F,
    0XFF,0XF8,0XFF,0XE0,0XFF,0XFF,0XF8,0XFF,0XC3,0XFF,0XFF,0XFC,0X7F,0X07,0XFF,0XFF,
    0XFC,0X7E,0X0F,0XFF,0XFF,0XFE,0X38,0X3F,0XFF,0XFF,0XFE,0X30,0X7F,0XFF,0XFF,0XFE,
    0X00,0XFF,0XFF,0XFF,0XFF,0X03,0XFF,0XFF,0XFF,0XFF,0X87,0XFF,0XFF,0XFF,0XFF,0X8F,
    0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF
  };
  const unsigned char wifiLowIcon[] = {
    0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XCF,0XFF,0XFF,0XFF,0XFF,0X83,0XFF,0XFF,0XFF,0XFF,
    0X81,0XFF,0XFF,0XFF,0XFF,0X00,0XFF,0XFF,0XFF,0XFF,0X18,0X3F,0XFF,0XFF,0XFE,0X3C,
    0X1F,0XFF,0XFF,0XFE,0X3F,0X0F,0XFF,0XFF,0XFC,0X7F,0X87,0XFF,0XFF,0XFC,0X7F,0XC3,
    0XFF,0XFF,0XFC,0X7F,0XE0,0XFF,0XFF,0XFC,0XFF,0XF8,0X7F,0XFF,0XF8,0XFF,0XFC,0X3F,
    0XFF,0XF8,0XFF,0XFE,0X0F,0XFF,0XF8,0XFF,0XFF,0X07,0XFF,0XF9,0XFF,0XFF,0X83,0XFF,
    0XF9,0XFF,0XFF,0XE1,0XFF,0XF1,0XFF,0XFF,0XF0,0XFF,0XF1,0XFF,0XFF,0XF8,0X3F,0XF1,
    0XFF,0XFF,0XFE,0X1F,0XF1,0XFF,0XFF,0XFE,0X1F,0XF1,0XFF,0XFF,0XF8,0X3F,0XF1,0XFF,
    0XFF,0XF0,0XFF,0XF9,0XFF,0XFF,0XE1,0XFF,0XF9,0XFF,0XFF,0X83,0XFF,0XF8,0XFF,0XFF,
    0X07,0XFF,0XF8,0XFF,0XFE,0X1F,0XFF,0XF8,0XFF,0XFC,0X3F,0XFF,0XFC,0XFF,0XF8,0X7F,
    0XFF,0XFC,0X7F,0XE0,0XFF,0XFF,0XFC,0X7F,0XC1,0XFF,0XFF,0XFC,0X7F,0X87,0XFF,0XFF,
    0XFE,0X3E,0X0F,0XFF,0XFF,0XFE,0X3C,0X1F,0XFF,0XFF,0XFF,0X18,0X3F,0XFF,0XFF,0XFF,
    0X00,0XFF,0XFF,0XFF,0XFF,0X81,0XFF,0XFF,0XFF,0XFF,0X83,0XFF,0XFF,0XFF,0XFF,0XCF,
    0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF,0XFF
  };
  
  int32_t signalStrength = WiFi.RSSI();
                                                                 //xStart,yStart,W_Image,H_Image 
  if      (signalStrength > -55) { Paint_DrawImage(wifiFullIcon,   5, 74, 40, 40); }
  else if (signalStrength > -70) { Paint_DrawImage(wifiMediumIcon, 5, 74, 40, 40); }
  else {                           Paint_DrawImage(wifiLowIcon,    5, 74, 40, 40); }

  /* time */
  struct tm timeinfo;
  getLocalTime(&timeinfo);  
  //char time[100];
  //sprintf(time, "%d-%02d-%02d %02d:%02d:%02d", (timeinfo.tm_year)+1900, timeinfo.tm_mday, (timeinfo.tm_mon)+1, timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
  char hour[3];
  char minute[3];
  sprintf(hour, "%02d", timeinfo.tm_hour);
  sprintf(minute, "%02d", timeinfo.tm_min);
  Paint_DrawString_EN(1, 150, hour, &mid, WHITE, BLACK);
                // XCenter,YCenter,radius
  Paint_DrawCircle(1+29*2+6, 150+15, 3, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
  Paint_DrawCircle(1+29*2+6, 150+29, 3, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
  Paint_DrawString_EN(1+29*2+9, 150, minute, &mid, WHITE, BLACK);
}

void displayinfo() {
  extern uint64_t serialNumber;
  Paint_Clear(WHITE);

  Paint_DrawString_EN(0, 1, english ? "MAC Address:" : "MAC-Adresse:", &Font16, WHITE, BLACK);
  Paint_DrawString_EN(0, 17, WiFi.macAddress().c_str(), &Font16, WHITE, BLACK);

  char serial[19] = "SCD4x:";
  char hex[9];
  sprintf(hex, "%04X", (unsigned int)(serialNumber >> 32));
  strcat(serial, hex);
  sprintf(hex, "%08X", (unsigned int)(serialNumber & 0xFFFFFFFF));
  strcat(serial, hex);
  Paint_DrawString_EN(0, 33, serial, &Font16, WHITE, BLACK);

  char average_temp[40];
  sprintf(average_temp, "%.1f", sumTemp/10);
  decimalSeparator(average_temp);
  Paint_DrawString_EN(1, 49, "ESP32:", &Font16, WHITE, BLACK);
  Paint_DrawString_EN(67, 49, average_temp, &Font16, WHITE, BLACK);
  // Unit: Font16 has no degree glyph ('*' is an asterisk), so the degree sign is drawn as a circle
  int unitX = 67 + 11 * strlen(average_temp);
  Paint_DrawString_EN(unitX + 9, 49, "C", &Font16, WHITE, BLACK);
  Paint_DrawCircle(unitX + 5, 49 + 4, 2, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);

  int uptime_m = esp_timer_get_time() / 1000000 / 60;
  int uptime_h = uptime_m / 60;
  int uptime_d = uptime_h / 24;
  uptime_h %= 24;
  uptime_m %= 60;
  char uptime[40];
  sprintf(uptime, english ? "%dD %d:%02d" : "%dT %d:%02d", uptime_d, uptime_h , uptime_m);
  Paint_DrawString_EN(1, 65, english ? "Up-time:" : "Betrieb:", &Font16, WHITE, BLACK);
  Paint_DrawString_EN(89, 65, uptime, &Font16, WHITE, BLACK);

  Paint_DrawString_EN(1, 81, "Version:", &Font16, WHITE, BLACK);
  Paint_DrawString_EN(89, 81, VERSION, &Font16, WHITE, BLACK);

  Paint_DrawString_EN(1, 97, english ? "Battery Voltage:" : "Akkuspannung:", &Font16, WHITE, BLACK);
  char batteryvolt[12];
  sprintf(batteryvolt, "%.2fV", readBatteryVoltage());
  decimalSeparator(batteryvolt);
  Paint_DrawString_EN(1, 113, batteryvolt, &Font16, WHITE, BLACK);

  if (WiFi.status() == WL_CONNECTED) {
    char signalStrength[19];
    strcpy(signalStrength, english ? "SNR:" : "Signal:");
    char buffer[5];
    sprintf(buffer, "%d", WiFi.RSSI());
    strcat(signalStrength, buffer);
    strcat(signalStrength, "dBm");
    Paint_DrawString_EN(1, 168, signalStrength, &Font16, WHITE, BLACK);

    String ip = "IP:" + WiFi.localIP().toString();
    Paint_DrawString_EN(1, 184, ip.c_str(), &Font16, WHITE, BLACK);
  }

  Paint_DrawString_EN(1, 129, english ? "USB_ACTIVE:" : "USB aktiv:", &Font16, WHITE, BLACK);
  Paint_DrawString_EN(122, 129, english ? (USB_ACTIVE ? "yes" : "no") : (USB_ACTIVE ? "ja" : "nein"), &Font16, WHITE, BLACK);

  // only needed for debugging. This interrupts the SCD40
  /*float tOffset;
  scd4x.stopPeriodicMeasurement();
  delay(10);
  scd4x.getTemperatureOffset(tOffset);
  if (!BatteryMode) scd4x.startPeriodicMeasurement();
  Paint_DrawString_EN(1, 145, "T_offset:", &Font16, WHITE, BLACK);
  char offset[20];
  snprintf(offset, sizeof(offset), "%.2f", tOffset);
  Paint_DrawString_EN(122, 145, offset, &Font16, WHITE, BLACK);*/

  updateDisplay();
}

void displayWriteError(char errorMessage[256]){
  Paint_Clear(WHITE);
  Paint_DrawString_EN(5, 40, errorMessage, &Font16, WHITE, BLACK);
}

/* TEST_MODE */
void displayWriteTestResults(float voltage, uint16_t sensorStatus) {
  extern uint64_t serialNumber;
  char batteryvolt[8] = "";
  dtostrf(voltage, 1, 3, batteryvolt);
  char volt[10] = "V";
  strcat(batteryvolt, volt);
  Serial.print(voltage);
  Serial.print('\t');
  Paint_DrawString_EN(0, 138, batteryvolt, &Font16, WHITE, BLACK);

  char BatteryMode_s[9] = "";
  strcat(BatteryMode_s, "USB-C:");
  strcat(BatteryMode_s, BatteryMode ? "no" : "yes");
  Serial.print(BatteryMode);
  Serial.print('\t');
  Paint_DrawString_EN(77, 138, BatteryMode_s, &Font16, WHITE, BLACK);

  char sensorStatus_s[20] = "";
  strcat(sensorStatus_s, "SCD4x:");
  if (sensorStatus == 0) {
    strcat(sensorStatus_s, "ok");
  } else {
    char snum[5];
    itoa(sensorStatus, snum, 10);
    strcat(sensorStatus_s, snum);
  }
  Serial.print(sensorStatus);
  Serial.print('\t');
  Paint_DrawString_EN(0, 154, sensorStatus_s, &Font16, WHITE, BLACK);

  char mac[20];
  snprintf(mac, 20, "MacAdd:%llX", ESP.getEfuseMac());
  Serial.print(ESP.getEfuseMac(), HEX);
  Serial.print('\t');
  Paint_DrawString_EN(0, 176, mac, &Font12, WHITE, BLACK);

  char serial[20] = "Serial:";
  Serial.print("0x");
  Serial.print((uint32_t)(serialNumber >> 32), HEX);
  Serial.println((uint32_t)(serialNumber & 0xFFFFFFFF), HEX);
  char hex[9];
  sprintf(hex, "%04X", (unsigned int)(serialNumber >> 32));
  strcat(serial, hex);
  sprintf(hex, "%08X", (unsigned int)(serialNumber & 0xFFFFFFFF));
  strcat(serial, hex);
  Paint_DrawString_EN(0, 188, serial, &Font12, WHITE, BLACK);

  Paint_DrawNum(158, 180, (int32_t)refreshes, &Font16, BLACK, WHITE);
}

void displayBattery(uint8_t percentage) {
  char batterpercent[8] = "";
  dtostrf(percentage, 3, 0, batterpercent);
  char percent[10] = "%";
  strcat(batterpercent, percent);

#ifdef EINK_1IN54V2
                // Xstart,Ystart,Xend,Yend
  Paint_DrawRectangle( 1, 143, 92, 178, BLACK, DOT_PIXEL_2X2, DRAW_FILL_EMPTY); //case
  Paint_DrawRectangle(92, 151, 97, 170, BLACK, DOT_PIXEL_2X2, DRAW_FILL_EMPTY); //nippel
  //Paint_DrawRectangle( 1, 143, 91*(percentage/100.0)+1, 178, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
  Paint_DrawString_EN(20,149, batterpercent, &bahn_sml, WHITE, BLACK);

  /* invert the filled part of the Battery */
  for (int x = (200-(90*(percentage/100.0))); x < (200-2); x++) {
    for (int y = 145/8; y < 179/8; y++) {
      BlackImage[y+x*25] = ~BlackImage[y+x*25];
    }
  }
#endif /* EINK_1IN54V2 */

#ifdef EINK_4IN2
  Paint_DrawRectangle(279, 10, 385, 37, BLACK, DOT_PIXEL_2X2, DRAW_FILL_EMPTY); //case
  Paint_DrawRectangle(385, 16, 390, 31, BLACK, DOT_PIXEL_2X2, DRAW_FILL_EMPTY); //nippel
  Paint_DrawString_EN(300, 12, batterpercent, &bahn_sml, WHITE, BLACK);

  /* invert the filled part of the Battery */
  int X_start=280;
  int X_end=280+(106*(percentage/100.0));
  int Y_start=11;
  int Y_end=35;
  for (int j = 0; j < Y_end - Y_start; j++) {
    for (int i = 0; i < (X_end - X_start)/8; i++) {
      BlackImage[(Y_start + j)*50 + X_start/8 + i] = ~BlackImage[(Y_start + j)*50 + X_start/8 + i];
    }
  }
#endif
}

void updateDisplay() {
  if (invertDisplay) {
#ifdef EINK_1IN54V2
    for (int x = 0; x < 200; x++) {
      for (int y = 0; y < 200/8; y++) {
        BlackImage[y+x*25] = ~BlackImage[y+x*25];
      }
    }
#endif /* EINK_1IN54V2 */
#ifdef EINK_4IN2
    for (int j = 0; j < 300; j++) {
      for (int i = 0; i < 400/8; i++) {
        BlackImage[j * 50 + i] = ~BlackImage[j * 50 + i];
      }
    }
#endif /* EINK_4IN2 */
  }

#ifdef EINK_1IN54V2
  if (comingFromDeepSleep && !BatteryMode) refreshes = 1;
  if (refreshes == 1) {
    // Full update
    EPD_1IN54_V2_Init();
    EPD_1IN54_V2_DisplayPartBaseImage(BlackImage);
  } else {
    // Partial update
    if(comingFromDeepSleep && HWSubRev > 1) {
      EPD_1IN54_V2_Init_Partial_After_Powerdown();
      EPD_1IN54_V2_writePrevImage(BlackImage);
    } else {
      EPD_1IN54_V2_Init_Partial();
    }
    EPD_1IN54_V2_DisplayPart(BlackImage);
  }
  EPD_1IN54_V2_Sleep();
#endif /* EINK_1IN54V2 */

#ifdef EINK_4IN2
  if (refreshes == 1) {
    EPD_4IN2_Init_Fast();
    EPD_4IN2_Display(BlackImage);
  } else {
    EPD_4IN2_Init_Partial();
    EPD_4IN2_PartialDisplay(0, 0, EPD_4IN2_WIDTH, EPD_4IN2_HEIGHT, BlackImage);
  }
  EPD_4IN2_Sleep();
#endif

  if (refreshes == 720) { // every hour or every six hours on battery
    refreshes = 0;        // force full update
  }
  refreshes++;
}
