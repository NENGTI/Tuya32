/**
 * RGBLight.ino - Tuya32 Example
 *
 * Controls a Tuya RGB/HSV smart bulb over LAN (typically protocol 3.5 or 3.3).
 *
 * DPS Assumptions (common v2 bulb mapping — verify for your device):
 *   - DPS "20": Power (bool)
 *   - DPS "21": Work mode (string: "white", "colour", "scene")
 *   - DPS "24": Colour data HSV hex string (12 hex chars: HHHHSSSSVVVV)
 *               where H = 0..360 (0x0000..0x0168), S = 0..1000, V = 0..1000
 *   (Older bulbs may use DPS "1", "2", "5".)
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
  #define TUYA_DEVICE_IP  "192.168.1.101"
  #define TUYA_PROTOCOL   3.5f
#endif

TuyaDevice bulb(TUYA_DEVICE_ID, TUYA_LOCAL_KEY, TUYA_DEVICE_IP, TUYA_PROTOCOL);

String encodeTuyaHSV(uint16_t hue, uint16_t sat, uint16_t val) {
    char buf[13];
    snprintf(buf, sizeof(buf), "%04x%04x%04x", hue % 360, sat > 1000 ? 1000 : sat, val > 1000 ? 1000 : val);
    return String(buf);
}

void setup() {
    Serial.begin(115200);
    delay(500);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }

    // Turn on bulb, switch to colour mode, and set warm cyan (H=190, S=850, V=800)
    String hsv = encodeTuyaHSV(190, 850, 800);
    String dps = "{\"20\":true,\"21\":\"colour\",\"24\":\"" + hsv + "\"}";

    if (bulb.setDPS(dps)) {
        Serial.println("RGB colour updated: " + hsv);
    } else {
        Serial.printf("RGB update failed: %s\n", bulb.lastErrorString());
    }
}

void loop() {
    delay(1000);
}
