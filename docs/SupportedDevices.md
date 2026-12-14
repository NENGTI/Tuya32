# Supported Devices & DPS Reference

Tuya devices share a common transport protocol (`3.3` or `3.5`), **but Data Point (DPS) IDs vary by manufacturer and firmware**. Always query `device.getStatus()` on your device to inspect its exact DPS schema before automating it.

---

## Tested Device Categories

| Category | Protocol | Typical DPS Mapping | Status |
| :--- | :--- | :--- | :--- |
| **Smart Fan Touch Switch** | `3.5` | `"1"`: power (bool), `"3"`: speed (`"1"`..`"5"` string enum) | Tested on live hardware |
| **RGB+CCT Smart Bulbs (v2)** | `3.5` | `"20"`: power (bool), `"21"`: mode (`"white"`/`"colour"`), `"22"`: brightness (`10..1000`), `"23"`: kelvin (`0..1000`), `"24"`: HSV hex | Tested on live hardware |
| **CCT Smart Tubelight** | `3.3` | `"20"`: power (bool), `"21"`: mode (`"white"`), `"22"`: brightness (`10..1000`), `"23"`: kelvin (`0..1000`) | Tested on live hardware |
| **Wi-Fi Smart IR Blaster** | `3.3` | `"201"`: send/study JSON command, `"202"`: learned Base64 IR payload | Tested on live hardware |
| **Basic Switches / Plugs** | `3.3` / `3.5` | `"1"`: power (bool) | Compatible via generic `setDPS` (example provided) |
| **Thermostats** | `3.3` / `3.5` | Varies (`"1"` power, `"2"` target, `"3"` ambient) | Compatible via generic `setDPS` (example provided; untested on physical Tuya thermostat) |

---

## Known Limitations

- **Untested protocols:** Devices using protocol `3.1`, `3.2`, or `3.4` are not confirmed compatible.
- **Battery / Sleep devices:** Battery-powered sensors often sleep and do not keep TCP port `6668` open for on-demand queries.
- **Sub-devices behind Zigbee/BLE gateways:** Tuya32 targets Wi-Fi Tuya devices directly reachable on the LAN; sub-device `cid` routing is not implemented.

---

## Contributing a Tested Device

To add a confirmed device to this table via Pull Request, please provide:
1. Device category & brand/model name (no personal Device IDs or keys).
2. Protocol version (`3.3` or `3.5`).
3. Sanitized `getStatus()` DPS structure (IDs, types, value ranges).
