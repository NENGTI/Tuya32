# Tuya LAN Protocol Reference (v3.3 & v3.5)

Tuya32 implements local LAN communication over **TCP port 6668** and **UDP discovery ports 6666 / 6667**.

---

## 1. LAN Architecture

1. **Discovery (UDP 6666 / 6667):** Powered Tuya devices periodically broadcast JSON beacons containing their `gwId` (device ID), `ip`, `version`, and `productKey`.
2. **Control & Status (TCP 6668):** Clients connect to the device's LAN IP on port `6668` and exchange framed binary packets encrypted with the device's 16-byte `local_key` (v3.3) or a negotiated 16-byte session key (v3.5).
3. **Data Point System (DPS):** Device state is represented as a JSON map of numeric string keys (`"1"`, `"20"`, `"201"`, etc.) to boolean, integer, or string values.

---

## 2. Protocol 3.3 (`0x000055AA`)

### Packet Frame
| Offset | Size | Field | Value / Description |
| :--- | :--- | :--- | :--- |
| `0` | 4 B | Prefix | `0x000055AA` (Big-Endian) |
| `4` | 4 B | Sequence | Monotonic packet counter (`seqno`) |
| `8` | 4 B | Command | `0x07` Control, `0x08` Report, `0x0A` DP Query |
| `12` | 4 B | Length | `payloadLen + 8` (includes CRC32 + Suffix) |
| `16` | N B | Payload | Optional 15-byte header + AES-128-ECB ciphertext |
| `16+N` | 4 B | CRC-32 | IEEE 802.3 CRC-32 over bytes `0 .. (16+N-1)` |
| `20+N` | 4 B | Suffix | `0x0000AA55` |

### Cryptography & Headers (v3.3)
- **Cipher:** AES-128-ECB with PKCS#7 padding using the 16-byte `local_key` directly (no session handshake).
- **Outgoing `CMD_CONTROL (0x07)`:** Prepends a 15-byte header `"3.3\0\0\0\0\0\0\0\0\0\0\0\0"` before the ciphertext.
- **Outgoing `CMD_DP_QUERY (0x0A)`:** Sends ciphertext directly without the 15-byte header.
- **Incoming Responses:** Typically begin with a 4-byte return code (`0x00000000` = success) before the ciphertext (and may include a 15-byte `"3.3\0..."` prefix on status reports).

---

## 3. Protocol 3.5 (`0x00006699`)

Protocol 3.5 replaces ECB + CRC-32 with **authenticated encryption (AES-128-GCM)** and **ephemeral session keys**.

### Packet Frame
| Offset | Size | Field | Value / Description |
| :--- | :--- | :--- | :--- |
| `0` | 4 B | Prefix | `0x00006699` |
| `4` | 2 B | Unknown / Flags | `0x0000` |
| `6` | 4 B | Sequence | `seqno` |
| `10` | 4 B | Command | `0x03/0x04/0x05` Handshake, `0x0D` Control, `0x10` Query |
| `14` | 4 B | Length | `12 (IV) + cipherLen + 16 (GCM Tag)` |
| `18` | 12 B | IV / Nonce | 12 random bytes |
| `30` | M B | Ciphertext | AES-128-GCM encrypted payload |
| `30+M` | 16 B | GCM Tag | Authentication tag (AAD = bytes `4..17`, 14 bytes) |
| `46+M` | 4 B | Suffix | `0x00009966` |

### 3-Step Session Handshake
1. **`CMD_SESS_START (0x03)`:** Client generates a 16-byte `local_nonce` and sends it encrypted under `local_key` via AES-128-GCM.
2. **`CMD_SESS_RESP (0x04)`:** Device replies (encrypted under `local_key`) with `4B retcode + 16B remote_nonce + 32B HMAC-SHA256(local_key, local_nonce)`. Client verifies the HMAC.
3. **`CMD_SESS_FINISH (0x05)`:** Client sends `32B HMAC-SHA256(local_key, remote_nonce)` encrypted under `local_key`.
4. **Session Key Derivation:**
   ```text
   xorData = local_nonce XOR remote_nonce  (16 bytes)
   session_key = AES_128_GCM_Encrypt(key=local_key, iv=local_nonce[0..11], aad=empty, plain=xorData)[0..15]
   ```
All subsequent `CMD_CONTROL_NEW (0x0D)` and `CMD_DP_QUERY_NEW (0x10)` packets use `session_key` instead of `local_key`. Outgoing `CMD_CONTROL_NEW` prepends `"3.5\0..."` (15 bytes) before the JSON `{"protocol":5,"t":...,"data":{"dps":{...}}}`.

---

## 4. UDP Discovery (Ports 6666 & 6667)

- **Port 6666:** Unencrypted JSON (or `55AA`-wrapped plaintext JSON).
- **Port 6667:** Encrypted with universal Tuya discovery key `MD5("yGAdlopoPVldABfn")` (`6c1ec8e2bb9bb59ab50b0daf649b410a`):
  - `0x000055AA` packets use AES-128-ECB + PKCS#7.
  - `0x00006699` packets use AES-128-GCM (14-byte AAD, 12-byte IV, 16-byte tag, optional 4-byte `0x00000000` prefix in plaintext).

---

## 5. Error Handling

`TuyaDevice::getLastError()` reports `TuyaError` values:
- `CONNECT_FAILED`: TCP port 6668 unreachable (wrong IP, offline device, or AP isolation).
- `AUTH_FAILED`: AES-GCM tag verification, HMAC check, or PKCS#7 padding failed (usually wrong `local_key` or wrong protocol version).
- `CRC_MISMATCH` / `MALFORMED_PACKET`: Corrupted or truncated frame.
- `TIMEOUT`: No response received within timeout window.
