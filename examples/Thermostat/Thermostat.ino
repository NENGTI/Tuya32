/**
 * Thermostat.ino - Tuya32 Example
 *
 * Reads current temperature and updates target setpoint on a Tuya thermostat.
 *
 * DPS Assumptions (verify for your thermostat model):
 *   - DPS "1": Power (bool)
 *   - DPS "2": Target temperature (int, often scaled x10 or x2 depending on model)
 *   - DPS "3": Current ambient temperature (int, read-only)
 *   - DPS "4": Mode (string, e.g. "auto", "manual")
 */

#include <WiFi.h>
#include <Tuya32.h>

#if __has_include("secrets.h")
  #include "secrets.h"
#endif

#ifndef WIFI_SSID
  #define WIFI_SSID       "YOUR_WIFI_SSID"
  #define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"
#endif

#ifndef TUYA_DEVICE_ID
  #define TUYA_DEVICE_ID  "YOUR_20_OR_22_CHAR_DEVICE_ID"
  #define TUYA_LOCAL_KEY  "YOUR_16_CHAR_KEY"
  #define TUYA_DEVICE_IP  "192.168.1.104"
  #define TUYA_PROTOCOL   3.3f
#endif

TuyaDevice thermostat(TUYA_DEVICE_ID, TUYA_LOCAL_KEY, TUYA_DEVICE_IP, TUYA_PROTOCOL);

void setup() {
    Serial.begin(115200);
    delay(500);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }

    JsonDocument doc;
    if (thermostat.getStatus(doc)) {
        int currentTemp = thermostat.getDpInt("3", 0);
        int targetTemp = thermostat.getDpInt("2", 24);
        Serial.printf("Current raw temp: %d, Target raw temp: %d\n", currentTemp, targetTemp);

        // Set power ON and target temperature to 24 (or 240 if your model uses 0.1 C units)
        if (thermostat.setDPS(1, true) && thermostat.setDPS(2, 24)) {
            Serial.println("Thermostat setpoint updated.");
        }
    } else {
        Serial.printf("Failed to read thermostat status: %s\n", thermostat.lastErrorString());
    }
}

void loop() {
    delay(1000);
}
