/**
 * BasicSwitch.ino - Tuya32 Example
 *
 * Connects to a Tuya Wi-Fi switch/plug over LAN, queries its status,
 * and toggles power on DPS "1".
 *
 * DPS Assumptions (verify for your hardware):
 *   - DPS "1": Power state (bool: true = ON, false = OFF)
 *
 * Configuration:
 *   Copy secrets.example.h to secrets.h in the library root (or alongside
 *   this sketch) and fill in your Wi-Fi and Tuya device credentials.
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
  #define TUYA_DEVICE_IP  "192.168.1.100"
  #define TUYA_PROTOCOL   3.3f
#endif

TuyaDevice switchDevice(TUYA_DEVICE_ID, TUYA_LOCAL_KEY, TUYA_DEVICE_IP, TUYA_PROTOCOL);

void setup() {
    Serial.begin(115200);
    delay(500);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.print("Connecting to Wi-Fi");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.printf("\nConnected! ESP32 IP: %s\n", WiFi.localIP().toString().c_str());

    if (switchDevice.connect()) {
        Serial.println("Connected to Tuya switch.");
        Serial.println("Status JSON: " + switchDevice.getStatus());

        bool currentPower = switchDevice.getDpBool("1", false);
        Serial.printf("Current power: %s -> toggling...\n", currentPower ? "ON" : "OFF");

        if (switchDevice.setDPS(1, !currentPower)) {
            Serial.println("Power toggled successfully.");
        } else {
            Serial.printf("Failed to toggle: %s\n", switchDevice.lastErrorString());
        }
    } else {
        Serial.printf("Connection failed: %s\n", switchDevice.lastErrorString());
    }
}

void loop() {
    delay(1000);
}
