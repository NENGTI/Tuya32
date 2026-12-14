/**
 * Fan.ino - Tuya32 Example
 *
 * Controls a Tuya smart ceiling fan / touch fan switch over LAN.
 *
 * DPS Assumptions (verify for your fan controller):
 *   - DPS "1": Fan power (bool: true = ON, false = OFF)
 *   - DPS "3": Fan speed (string enum "1".."5" on many 5-speed touch switches,
 *              or integer 1..6 on other models)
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
  #define TUYA_DEVICE_IP  "192.168.1.103"
  #define TUYA_PROTOCOL   3.5f
#endif

TuyaDevice fan(TUYA_DEVICE_ID, TUYA_LOCAL_KEY, TUYA_DEVICE_IP, TUYA_PROTOCOL);

void setup() {
    Serial.begin(115200);
    delay(500);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }

    Serial.println("Fan status: " + fan.getStatus());

    // Turn fan ON and set speed to "3"
    if (fan.setDPS("{\"1\":true,\"3\":\"3\"}")) {
        Serial.println("Fan set to ON, speed 3.");
    } else {
        Serial.printf("Fan control failed: %s\n", fan.lastErrorString());
    }
}

void loop() {
    delay(1000);
}
