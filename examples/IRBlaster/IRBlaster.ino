/**
 * IRBlaster.ino - Tuya32 Example
 *
 * Demonstrates learning and transmitting IR codes via a Tuya Wi-Fi Smart IR Blaster.
 *
 * DPS Assumptions (standard Tuya Wi-Fi IR Blaster mapping):
 *   - DPS "201": IR command / study control JSON string
 *   - DPS "202": Learned Base64 IR payload reported by device
 *   - Protocol: Typically 3.3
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
  #define TUYA_DEVICE_IP  "192.168.1.105"
  #define TUYA_PROTOCOL   3.3f
#endif

TuyaDevice irHubDevice(TUYA_DEVICE_ID, TUYA_LOCAL_KEY, TUYA_DEVICE_IP, TUYA_PROTOCOL);
TuyaIR irBlaster(irHubDevice);

void setup() {
    Serial.begin(115200);
    delay(500);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }

    Serial.println("Entering IR learning mode for 10 seconds. Point a remote at the IR hub...");
    String learned = irBlaster.receiveLearnedCode(10000);

    if (learned.length() > 0) {
        Serial.println("Learned Base64 IR code: " + learned);
        delay(1000);
        if (irBlaster.sendIrBase64(learned)) {
            Serial.println("Re-transmitted learned IR code!");
        } else {
            Serial.printf("Transmit failed: %s\n", irHubDevice.lastErrorString());
        }
    } else {
        Serial.println("No IR signal captured within timeout.");
    }
}

void loop() {
    delay(1000);
}
