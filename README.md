# Tuya32

An ESP32-native C++ library for **local LAN control, status querying, and UDP discovery** of Tuya IoT devices using Tuya LAN protocols **3.3** and **3.5** — with **no cloud dependency**, **no Python runtime**, and **no external TinyTuya bridge** required.

---

## 1. Features

- **Pure ESP32 C++**: Runs directly on ESP32 Arduino / PlatformIO using hardware-accelerated `mbedTLS` and ESP32 ROM `CRC32`.
- **Protocol 3.3 (`55AA`)**: AES-128-ECB + PKCS#7 padding + CRC-32 checksums.
- **Protocol 3.5 (`6699`)**: 3-step session key negotiation (`CMD 3 -> 4 -> 5`), HMAC-SHA256 mutual verification, and AES-128-GCM authenticated encryption with 14-byte AAD.
- **Generic DPS Foundation**: Read and write boolean, integer, string, and raw JSON Data Points (`setDPS`, `getStatus`, `getDpBool`, `getDpInt`, `getDpString`).
- **Non-blocking LAN Discovery (`TuyaDiscovery`)**: Listens on UDP ports `6666` (plaintext) and `6667` (encrypted 3.3/3.5 broadcasts) and can automatically update attached `TuyaDevice` IPs when DHCP leases drift.
- **IR Blaster Helper (`TuyaIR`)**: Send raw microsecond pulse arrays or Base64 IR codes and capture learned codes via DPS `201`/`202`.
- **Credential Isolation**: Clean separation of user credentials via `secrets.h` (`.gitignore`d).

---

## 2. Supported Protocol Versions

| Protocol | Frame Prefix / Suffix | Cipher | Integrity | Session Handshake | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **3.3** | `0x000055AA` / `0x0000AA55` | AES-128-ECB (PKCS#7) | CRC-32 | No (uses `local_key` directly) | Implemented & Tested |
| **3.5** | `0x00006699` / `0x00009966` | AES-128-GCM | 16-byte GCM Tag + HMAC-SHA256 | Yes (`0x03 -> 0x04 -> 0x05`) | Implemented & Tested |

> **Note:** Protocol `3.1`, `3.2`, and `3.4` are not targeted in this release. See [docs/Protocol.md](docs/Protocol.md) for details.

---

## 3. Supported Hardware

- **Microcontroller**: ESP32 family (`esp32dev`, ESP32-S2, ESP32-S3, ESP32-C3) with Arduino-ESP32 core (`WiFi`, `WiFiUdp`, `mbedtls`, `esp_rom_crc`).
- **Tuya Devices**: Wi-Fi Tuya / Smart Life devices on the same 2.4 GHz LAN running protocol **3.3** or **3.5** (switches, smart plugs, CCT/RGB bulbs, ceiling fan controllers, thermostats, and Wi-Fi IR blasters).

---

## 4. Architecture Overview

```text
Tuya32/
├── src/
│   ├── Tuya32.h           # Umbrella header
│   ├── TuyaCrypto.*       # mbedTLS AES-ECB, AES-GCM, HMAC-SHA256, RNG, Base64, CRC32
│   ├── TuyaProtocol.*     # 55AA (v3.3) & 6699 (v3.5) packet framing, parsing & key derivation
│   ├── TuyaDevice.*       # TCP socket client, v3.5 handshake, generic DPS control/query
│   ├── TuyaDiscovery.*    # Non-blocking UDP port 6666/6667 listener & DHCP drift IP updater
│   ├── TuyaIR.*           # Optional Tuya Smart IR Blaster helper (DPS 201/202)
│   └── TuyaCloud.*        # Optional NTP time-sync helper (cloud NOT required for LAN control)
├── examples/              # Standalone sketches (BasicSwitch, RGBLight, CCTLight, Fan, Thermostat, IRBlaster)
├── docs/                  # Protocol, SupportedDevices, and GettingLocalKeys guides
└── tests/                 # Unit & framing validation tests
```

---

## 5. Installation

### PlatformIO
Add `Tuya32` to `lib_deps` or copy this folder into your project's `lib/` directory, and include `ArduinoJson`:

```ini
lib_deps =
    bblanchon/ArduinoJson @ ^7.0.0
```

### Arduino IDE
1. Download or clone this repository into your Arduino `libraries/Tuya32` folder.
2. Install **ArduinoJson** (v7.x) from the Arduino Library Manager.
3. Select an **ESP32** board and include `#include <Tuya32.h>`.

---

## 6. Dependencies

- **Arduino-ESP32** (provides `WiFi.h`, `WiFiClient.h`, `WiFiUdp.h`, `mbedtls`, `esp_random.h`, `esp_rom_crc.h`).
- **ArduinoJson** (`^7.0.0`) by Benoit Blanchon.

No Python runtime, TinyTuya daemon, or external cloud SDK is required at runtime.

---

## 7. Configuration & Credentials

1. Copy `secrets.example.h` to `secrets.h`:
   ```bash
   cp secrets.example.h secrets.h
   ```
2. Edit `secrets.h` with your Wi-Fi SSID, Wi-Fi password, Tuya Device ID, 16-character Local Key, Device IP, and Protocol Version (`3.3f` or `3.5f`).
3. `secrets.h` is excluded by `.gitignore` — **never commit real keys or Wi-Fi passwords**.

---

## 8. Obtaining a Tuya Local Key

Every Tuya device uses a 16-character `local_key` for LAN encryption. You can retrieve it via:
- **QR Code Login (`tuya-local-key` / `tuya-device-sharing-sdk`)** using your Smart Life / Tuya Smart User Code (no Tuya Developer subscription required).
- **Tuya IoT Developer Platform** (`iot.tuya.com`) + `tinytuya wizard`.

See [docs/GettingLocalKeys.md](docs/GettingLocalKeys.md) for step-by-step instructions.

---

## 9. Basic Usage Example

```cpp
#include <WiFi.h>
#include <Tuya32.h>
#include "secrets.h"

TuyaDevice device(TUYA_DEVICE_ID, TUYA_LOCAL_KEY, TUYA_DEVICE_IP, TUYA_PROTOCOL);

void setup() {
    Serial.begin(115200);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) delay(500);

    if (device.connect()) {
        Serial.println(device.getStatus());
        device.setDPS(1, true);   // Turn DPS "1" ON
        device.setDPS(2, 100);    // Set DPS "2" to 100
    } else {
        Serial.println(device.lastErrorString());
    }
}

void loop() {}
```

---

## 10. API Overview

| Class / Method | Purpose |
| :--- | :--- |
| `TuyaDevice(id, key, ip, ver)` | Create a local device client (`3.3f` or `3.5f`) |
| `connect(timeoutMs)` / `disconnect()` | Open/close TCP port `6668` (and run v3.5 handshake if `>= 3.5`) |
| `getStatus()` / `getStatus(JsonDocument&)` | Query device DPS JSON |
| `setDPS(dpId, val)` / `setDPS(json)` | Send typed or raw JSON DPS updates |
| `getDpBool` / `getDpInt` / `getDpString` | Query and extract a single DPS value |
| `getLastError()` / `lastErrorString()` | Inspect last `TuyaError` reason |
| `TuyaDiscovery::begin()` / `poll()` | Listen for UDP `6666`/`6667` beacons and auto-update attached `TuyaDevice` IPs |
| `TuyaIR` | Send Base64/raw timings or learn IR codes on DPS `201`/`202` |

---

## 11. Device Compatibility

Different Tuya manufacturers use different Data Point (DPS) IDs and value types (e.g., `"1"` vs `"20"` for power, string `"1".."5"` vs integer for fan speeds). Always inspect `device.getStatus()` on your own hardware before assuming DPS IDs. See [docs/SupportedDevices.md](docs/SupportedDevices.md).

---

## 12. Troubleshooting

- **`Authentication / decryption failed`**: Verify your 16-character `local_key` and protocol version (`3.3f` vs `3.5f`). Note that re-pairing a device in Smart Life rotates its `local_key`.
- **`TCP connect failed`**: Ensure the ESP32 and Tuya device are on the same 2.4 GHz subnet (AP/client isolation disabled) and check for DHCP IP changes (enable `TuyaDiscovery`).
- **Empty `{}` from `getStatus()`**: Some battery or sleep-mode devices do not keep TCP port `6668` open continuously; always-powered AC devices (plugs, bulbs, switches, IR hubs) respond best.

---

## 13. Limitations

- Targets **Tuya LAN protocols 3.3 and 3.5** only (`3.1`, `3.2`, `3.4` are not implemented).
- Does not include a built-in Tuya Cloud QR login client on the ESP32; local keys must be provisioned via `secrets.h` or your own runtime storage.
- `TuyaDevice` opens short-lived TCP connections per command/query (`disconnect()` after operation) for maximum compatibility with single-socket Tuya Wi-Fi modules.

---

## 14. Attribution & Licensing

Licensed under the **MIT License** — see [LICENSE](LICENSE).

Portions of the Tuya LAN protocol framing, protocol 3.5 session handshake, and UDP discovery decryption are ported and adapted from **[TinyTuya](https://github.com/jasonacox/tinytuya)** (Copyright (c) 2024 Jason Cox, MIT License).

---

## 15. Contributing

Contributions, hardware compatibility reports, and protocol fixes are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) and [SECURITY.md](SECURITY.md) before opening a pull request.
