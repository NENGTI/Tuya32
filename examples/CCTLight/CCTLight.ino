/**
 * CCTLight.ino - Tuya32 Example
 *
 * Controls a Tuya Tunable White (CCT) bulb or tubelight over LAN.
 *
 * DPS Assumptions (common v2 CCT mapping — verify for your device):
 *   - DPS "20": Power (bool)
 *   - DPS "21": Work mode (string: "white")
 *   - DPS "22": Brightness (int: 10..1000)
 *   - DPS "23": Color temperature (int: 0 = warmest / 2700K, 1000 = coolest / 6500K)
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
  #define TUYA_DEVICE_IP  "192.168.1.102"
  #define TUYA_PROTOCOL   3.3f
#endif

TuyaDevice cctLight(TUYA_DEVICE_ID, TUYA_LOCAL_KEY, TUYA_DEVICE_IP, TUYA_PROTOCOL);

void setup() {
    Serial.begin(115200);
    delay(500);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }

    // Set 80% brightness (800/1000) and neutral-warm color temperature (350/1000)
    String dps = "{\"20\":true,\"21\":\"white\",\"22\":800,\"23\":350}";
    if (cctLight.setDPS(dps)) {
        Serial.println("CCT light updated.");
    } else {
        Serial.printf("CCT update failed: %s\n", cctLight.lastErrorString());
    }
}

void loop() {
    delay(1000);
}
