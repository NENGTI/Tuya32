# Changelog

All notable changes to **Tuya32** will be documented in this file.

## [1.0.0] - 2026-12-14

### Added
- Initial standalone open-source release of **Tuya32** extracted and refactored from an ESP32 TinyTuya-inspired implementation.
- Modular architecture: `TuyaCrypto`, `TuyaProtocol`, `TuyaDevice`, `TuyaDiscovery`, `TuyaIR`, and `TuyaCloud`.
- Protocol 3.3 (`55AA`, AES-128-ECB + PKCS#7 + CRC-32) and Protocol 3.5 (`6699`, 3-step handshake + HMAC-SHA256 + AES-128-GCM).
- Strict packet bounds, suffix (`0x0000AA55` / `0x00009966`), CRC-32, PKCS#7 padding, and GCM tag validation.
- Hardware RNG (`esp_fill_random`) for v3.5 nonces and IVs.
- Non-blocking UDP discovery (`TuyaDiscovery`) on ports `6666` and `6667` with automatic DHCP-drift IP updates for attached `TuyaDevice` instances.
- Six standalone examples (`BasicSwitch`, `RGBLight`, `CCTLight`, `Fan`, `Thermostat`, `IRBlaster`) and `secrets.example.h`.
- Full documentation (`README.md`, `docs/Protocol.md`, `docs/SupportedDevices.md`, `docs/GettingLocalKeys.md`).
