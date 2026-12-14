#ifndef TUYA32_SECRETS_H
#define TUYA32_SECRETS_H

// Copy this file to "secrets.h" and fill in your own network and device details.
// "secrets.h" is listed in .gitignore and will not be committed to Git.

// Wi-Fi Credentials
#define WIFI_SSID        "YOUR_WIFI_SSID"
#define WIFI_PASSWORD    "YOUR_WIFI_PASSWORD"

// Tuya Device Credentials
// Obtain your Device ID and 16-character Local Key using one of the methods
// documented in docs/GettingLocalKeys.md
#define TUYA_DEVICE_ID   "YOUR_20_OR_22_CHAR_DEVICE_ID"
#define TUYA_LOCAL_KEY   "YOUR_16_CHAR_KEY"
#define TUYA_DEVICE_IP   "192.168.1.100"
#define TUYA_PROTOCOL    3.5f  // Use 3.3f or 3.5f

#endif // TUYA32_SECRETS_H
