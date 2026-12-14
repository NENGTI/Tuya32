# Contributing to Tuya32

Thank you for helping improve **Tuya32**!

## Guidelines

1. **Never commit real credentials**: Do not include real Tuya `device_id`s, `local_key`s, Wi-Fi SSIDs/passwords, private LAN IPs, or `tuya-raw.json` files in commits, examples, or test fixtures.
2. **Preserve protocol compatibility**: Changes to `TuyaProtocol` or `TuyaCrypto` must include unit tests in `tests/` covering both valid and malformed packets for protocols 3.3 and 3.5.
3. **Keep ESP32 resource usage low**: Avoid unnecessary heap allocations, blocking `delay()` loops in `TuyaDiscovery::poll()`, or extra library dependencies.
4. **Hardware compatibility reports**: When adding a tested device to `docs/SupportedDevices.md`, include the device category, protocol version (`3.3` or `3.5`), and observed DPS IDs/types.

## Pull Request Checklist

- [ ] Library compiles cleanly under PlatformIO (`pio run`) with `-Wall -Wextra`.
- [ ] All examples compile without real credentials.
- [ ] New protocol or crypto logic has test coverage.
- [ ] Documentation is updated if public APIs changed.
