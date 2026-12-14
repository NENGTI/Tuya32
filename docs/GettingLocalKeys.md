# Getting Your Tuya Device ID & Local Key

Every Tuya Wi-Fi device uses a unique **Device ID** and a 16-character **Local Key** (`local_key`) to encrypt LAN traffic. **Tuya32** never connects to Tuya Cloud for device control, so you only need to retrieve these credentials once during setup.

---

## Important Behavior to Know

- **Re-pairing resets the `local_key`:** If you remove a device from Smart Life / Tuya Smart (or hold its button until it enters pairing mode and re-add it), Tuya generates a brand-new `local_key`.
- **Power cycling does NOT reset the `local_key`:** Turning power off/on at the wall breaker keeps the same `local_key`.
- **Keep `local_key` private:** Anyone on your LAN with your `local_key` can control the device locally.

---

## Method 1: QR Code Login (No Tuya Developer Account Required)

Community tools such as [`tuya-local-key`](https://github.com/vineetchoudhary/tuya-local-key) (built on `tuya-device-sharing-sdk`) let you log in by scanning a QR code with your existing **Smart Life** or **Tuya Smart** app:

1. In the **Smart Life** / **Tuya Smart** app, open **Me** → **Settings** (gear icon) → **Account and Security** → **User Code**.
2. Run `tuya-local-key` on your computer and enter your User Code.
3. Scan the generated QR code using **`+` → Scan** in the mobile app and tap **Confirm login**.
4. Copy each device's `id`, `local_key`, and protocol version.

---

## Method 2: Tuya IoT Developer Platform (`tinytuya`)

1. Create a free account on [iot.tuya.com](https://iot.tuya.com/) and create a Cloud Project (enable **IoT Core**).
2. Under **Devices → Link Tuya App Account**, link your Smart Life / Tuya Smart app via QR scan.
3. On your computer, run:
   ```bash
   pip install tinytuya
   python -m tinytuya wizard
   ```
4. `tinytuya` will print your Device IDs, Local Keys, and protocol versions (`3.3` or `3.5`).

---

## Finding the Device's LAN IP Address

1. **Router DHCP Table:** Check your router's connected-devices page for the device's `192.168.x.x` IP.
2. **Tuya32 UDP Discovery:** Use `TuyaDiscovery` in your ESP32 sketch to listen on ports `6666` / `6667` and automatically resolve and update device IPs even if DHCP leases change.

---

## Configuring Tuya32

1. Copy `secrets.example.h` to `secrets.h`.
2. Fill in `WIFI_SSID`, `WIFI_PASSWORD`, `TUYA_DEVICE_ID`, `TUYA_LOCAL_KEY`, `TUYA_DEVICE_IP`, and `TUYA_PROTOCOL`.
3. Verify `secrets.h` is ignored by Git (`git status` should not list it).
