# OpenCO2 Sensor with ESP32, Sensirion SCD40, E-Ink display, Wi-Fi, LED and a Battery

[![Build OpenCO2_Sensor](https://github.com/davidkreidler/OpenCO2_Sensor/actions/workflows/arduino_build.yml/badge.svg)](https://github.com/davidkreidler/OpenCO2_Sensor/actions/workflows/arduino_build.yml)

![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/Header.png)

OpenCO2 Sensor is an open-source indoor air quality sensor made in Germany. Measurements are displayed via an 1.54" E-Ink display, RGB LED in traffic light colors, or Wi-Fi, e.g., to Home Assistant. The Arduino code for the ESP32-S2 and Sensirion SCD40 is available here on GitHub.

## Buy it [here on Tindie](https://www.tindie.com/products/davidkreidler/open-co2-sensor/)

Especially in winter, when windows stay closed, reminders to ventilate regularly help health and comfort. Poor indoor air quality can lead to lower productivity and learning difficulties. This open-source project helps you keep an eye on this at all times using the E-Ink display and LED. Take the small sensor with you wherever you go to monitor air quality – the battery life is up to 11 weeks.

# CO2 Sensor

Based on the SCD40 from Sensirion, a completely new, miniaturized CO2 sensor with photoacoustic measurement principle.
The integrated, industry-leading humidity and temperature sensor delivers high accuracy with low energy consumption.
* Automatic self-calibration ensures maximum long-term stability
* CO2 measuring range: 400 ppm – 40,000 ppm
* Accuracy:
    * CO2: ±(50 ppm + 5% of measured value)
    * Temperature: ±0.8 °C
    * Humidity: ±6%

# Clear E-Ink display

1.54" in size with high resolution (200 x 200 pixels). Enables low power consumption and a wide viewing angle. Display refreshes every 5 seconds during normal operation; in battery mode it refreshes ~every 30 seconds.

# RGB LED

For displaying air quality as a traffic light (green, yellow, red, magenta). Brightness and color are adjustable via the Menu.

# Home Assistant

Add this config to the `configuration.yaml` of your Home Assistant. Below Version 5.4 please change `OpenCO2` to the IP address.
```
rest:
    scan_interval: 60
    resource: http://OpenCO2:9925/metrics
    method: GET
    sensor:
      - name: "CO2"
        device_class: carbon_dioxide
        unique_id: "d611314f-9010-4d0d-aa3b-37c7f350c82f"
        value_template: >
            {{ value | regex_findall_index("(?:rco2.*})(\d+)") }}
        unit_of_measurement: "ppm"
      - name: "Temperature"
        unique_id: "d611314f-9010-4d0d-aa3b-37c7f350c821"
        device_class: temperature
        value_template: >
            {{ value | regex_findall_index("(?:atmp.*})((?:\d|\.)+)") }}
        unit_of_measurement: "°C"
      - name: "Humidity"
        unique_id: "d611314f-9010-4d0d-aa3b-37c7f350c822"
        device_class: humidity
        value_template: >
            {{ value | regex_findall_index("(?:rhum.*})((?:\d|\.)+)") }}
        unit_of_measurement: "%"
```

# 3D-printed housing

Size: 4.9 x 3.8 x 2 cm
* [3D Model viewer](https://a360.co/44f2th9)
* [3D File FRONT](https://github.com/davidkreidler/OpenCO2_Sensor/blob/main/case/FRONT.obj)
* [3D File BACK](https://github.com/davidkreidler/OpenCO2_Sensor/blob/main/case/BACK.obj)

![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/animation.gif)

![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/drawing.png)

# Menu

Press the Menu button on the back. Long press (≥1 s) selects, short press cycles to the next item.
Choose between:
* `LED` control color, brightness and when the LED should be enabled.
* `Settings`: Max battery charge percentage threshold. Invert the display. Change the temperature unit, language and font. The height above sea level is set on the web page.
* `Calibrate` put the sensor outside for 3+ minutes (only run this, if calibration is needed).
* `History` display up to 24h of CO2, temperature and humidity as a graph. Values can also be exported via QR codes containing 1h of CO2 measurements each.
* `Wi-Fi` enable or disable wireless connections. Setup via connecting to the Network "OpenCO2 Sensor".
* `Info` shows MAC Address, serial numbers, uptime, version and battery details.
* `Fun` rainbow LED and four games, each with its own high score. After a game over, a short press plays again and a long press goes back to the menu.
  * `Snake` short press turns clockwise. Eat apples, the snake gets faster with every one.
  * `Dino` jump over the cacti, hold the button to jump higher. Speed and jumps follow the offline dino game in Chrome.
  * `Bird` short press flaps. Fly through the gaps between the pipes.
  * `TicTacToe` short press moves the cursor, long press places your X. The sensor gets stronger with every win.
  * `Tipsy Test` reaction test: press the button as soon as the LED turns red, the average of three rounds counts. Just for fun, no alcohol test.

<p><img src="https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/games/fun_menu.png" width="160" alt="Fun menu"> <img src="https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/games/snake.gif" width="160" alt="Snake"> <img src="https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/games/dino.gif" width="160" alt="Dino"> <img src="https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/games/bird.gif" width="160" alt="Bird"> <img src="https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/games/tictactoe.gif" width="160" alt="TicTacToe"> <img src="https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/games/game_over.png" width="160" alt="Game over"></p>

# Wi-Fi

Enable Wi-Fi via the Menu button. When power is connected, an access point `OpenCO2 Sensor` is enabled. Connect to it and navigate to http://192.168.4.1 (it will open automatically on modern Smartphones). Insert your home Wi-Fi credentials under `Configure WiFi`. Choose your network name from the list in the top and insert the password. Click `Save`. The sensor will now be automatically connected. Navigate to [openco2:9925](http://OpenCO2:9925) to see a graph of CO2, Temperature and Humidity measurements.
![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/setup.jpg)
![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/website.png)

# Machine-readable Measurements over WiFi
Connect the sensor to your Wi-Fi network and find out the IP of the sensor in your home network via the ui of your router or on the sensor itself via the button under Menu -> Info .
`curl [IP]:9925/metrics`

Result:
```
# HELP rco2 CO2 value, in ppm
# TYPE rco2 gauge
rco2{id="Open CO2 Sensor",mac="7C:DF:A1:96:B9:72"}571
# HELP atmp Temperature, in degrees Celsius
# TYPE atmp gauge
atmp{id="Open CO2 Sensor",mac="7C:DF:A1:96:B9:72"}25.37
# HELP rhum Relative humidity, in percent
# TYPE rhum gauge
rhum{id="Open CO2 Sensor",mac="7C:DF:A1:96:B9:72"}55.15
```
Temperature (`atmp`) and humidity (`rhum`) are left out for the first 3 minutes after a restart, after reconnecting USB power and after turning on Wi-Fi, because the values still have to settle. Home Assistant may show them as `unknown` during this time.

# AirGradient / Grafana

Use [internet-pi](https://github.com/geerlingguy/internet-pi) to store the CO2 / Temperature / Humidity data on your Pi. First connect the OpenCO2 Sensor to your Wi-Fi network and follow the instructions https://www.youtube.com/watch?v=Cmr5VNALRAg Then download the https://raw.githubusercontent.com/davidkreidler/OpenCO2_Sensor/main/grafana_OpenCO2_Sensor.json and import it into Grafana.
![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/grafana.png)

# Update via USB

Works with any firmware, including your own unsigned builds.
1. Download `FIRMWARE.BIN` from the latest [release](https://github.com/davidkreidler/OpenCO2_Sensor/releases)
2. Plug a data USB-C Cable
3. Restart the OpenCO2 Sensor using the switch on the side
4. Copy `FIRMWARE.BIN` to the USB device

Use `FIRMWARE.BIN`, not `FIRMWARE_SIGNED.BIN`: the sensor ignores files with an appended signature on its USB drive.

# Update via the web interface

From v6.5 on, a sensor connected to your Wi-Fi can update itself from its web page (http://openco2:9925):
1. Make sure that power is connected.
2. Next to `Installed Version` click `Check for firmware update`.
3. If a newer release is available, click `Download and install vX.Y`. Your browser downloads the firmware from GitHub and sends it to the sensor, which restarts after about one minute.

Alternatively choose a downloaded `FIRMWARE_SIGNED.BIN` from a release with `or install signed firmware from file`.

Only firmware signed with the release key is accepted here. GitHub Actions signs releases automatically and attaches the result as `FIRMWARE_SIGNED.BIN`; builds from forks, branches or pull requests are unsigned and have to be installed via USB or the setup portal.

# OTA Update via the setup portal

Also accepts unsigned firmware.
1. Download `FIRMWARE.BIN` from the latest [release](https://github.com/davidkreidler/OpenCO2_Sensor/releases).
2. Enable Wi-Fi via the Menu button, in an area where no previously known network is active.
3. Make sure that power is connected.
4. Connect you PC/mobile to the WiFi network `OpenCO2 Sensor` and navigate to http://192.168.4.1
5. Under `Update` select the `FIRMWARE.BIN` file and click `Update`.
6. The Sensor will restart.
![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/OTA.jpg)

# Releasing a new version

1. Set `#define VERSION "vX.Y"` in `OpenCO2_Sensor.ino` and merge it into `main`.
2. Create and publish a release with the tag `vX.Y` on that commit.
3. GitHub Actions checks that the tag matches `VERSION`, attaches the unsigned `FIRMWARE.BIN` (for USB and the setup portal) and `FIRMWARE_SIGNED.BIN` (signed with the `OTA_SIGNING_KEY` secret) to the release, and publishes the signed file as `FIRMWARE.BIN` together with `version.txt` on GitHub Pages, where the web interface looks for updates.

Only releases and `v*` tags created by the repository owner from a commit on `main` are signed. The signing key is an ECDSA P-256 key (`bin_signing.py --generate-key ecdsa-p256`, part of arduino-esp32), its public key is built into the firmware, the private key must never be committed. Builds need `-DUPDATE_SIGN` in `build_opt.h`.


# Installation inside the Arduino IDE

1. Copy the esp32-waveshare-epd folder to your `Arduino/libraries/` directory
2. [Install the ESP32 support for Arduino IDE](https://espressif-docs.readthedocs-hosted.com/projects/arduino-esp32/en/latest/installing.html)
3. Choose `ESP32S2 Dev Module` under `Tools -> Board -> esp32`
4. Choose `80MHz (WiFi)` under `Tools -> CPU Frequency` to save energy
4. Connect the Sensor via USB and flip the power switch to on while holding the button on the back
5. Choose the new COM Port in the Arduino IDE under `Tools -> Port -> COMXX`

# Dependencies

Compiles with arduino-esp32 `4.0.0` and these library versions:

* [FastLED](https://github.com/FastLED/FastLED) `3.10.10` (`3.10.3` does not compile with arduino-esp32 4.0.0)
* [Sensirion Core](https://github.com/Sensirion/arduino-core) `0.7.3`
* [Sensirion I2C SCD4x Arduino Library](https://github.com/Sensirion/arduino-i2c-scd4x) `1.1.0`
* [WiFiManager](https://github.com/tzapu/WiFiManager) `2.0.17`

![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/schematic.png)

![alt text](https://github.com/davidkreidler/OpenCO2_Sensor/raw/main/pictures/pcb.png)
