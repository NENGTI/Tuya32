#include "TuyaDevice.h"
#include "TuyaCrypto.h"

#include <errno.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>

static TuyaDevice::LogCallback s_logCallback = nullptr;

void TuyaDevice::setLogCallback(LogCallback fn) {
    s_logCallback = fn;
}

void TuyaDevice::logMsg(const char* fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    Serial.println(buf);
    if (s_logCallback) {
        s_logCallback(buf);
    }
}

TuyaDevice::TuyaDevice(const char* deviceId, const char* localKey, const char* ip, float version)
    : _deviceId(deviceId ? deviceId : ""),
      _localKey(localKey ? localKey : ""),
      _ip(ip ? ip : ""),
      _version(version),
      _seqno(1),
      _hasSession(false),
      _lastFailedConnectMs(0),
      _defaultTimeoutMs(2500),
      _lastError(TuyaError::OK) {
    memset(_sessionKey, 0, sizeof(_sessionKey));
}

TuyaDevice::~TuyaDevice() {
    disconnect();
    memset(_sessionKey, 0, sizeof(_sessionKey));
}

const uint8_t* TuyaDevice::getLocalKeyBytes() const {
    if (_localKey.length() != 16) return nullptr;
    return reinterpret_cast<const uint8_t*>(_localKey.c_str());
}

void TuyaDevice::setIp(const char* newIp) {
    if (!newIp) return;
    if (_ip != newIp) {
        disconnect();
        _ip = newIp;
    }
}

void TuyaDevice::setLocalKey(const char* newKey) {
    if (!newKey) return;
    if (_localKey != newKey) {
        disconnect();
        _localKey = newKey;
    }
}

uint32_t TuyaDevice::currentTimestamp() {
    time_t now = time(nullptr);
    if (now < 1700000000L) {
        return static_cast<uint32_t>(1730000000UL + (millis() / 1000UL));
    }
    return static_cast<uint32_t>(now);
}

bool TuyaDevice::isConnected() {
    return _client.connected() && (_version < 3.4f || _hasSession);
}

void TuyaDevice::disconnect() {
    _client.stop();
    _hasSession = false;
    _seqno = 1;
}

bool TuyaDevice::connect(uint32_t timeoutMs) {
    disconnect();

    if (_deviceId.length() == 0 || _localKey.length() != 16 || _ip.length() == 0) {
        _lastError = TuyaError::INVALID_ARGUMENT;
        logMsg("[Tuya32] Invalid device configuration (check deviceId, 16-char localKey, and ip)");
        return false;
    }

    IPAddress ipAddr;
    bool isIp = ipAddr.fromString(_ip);
    uint32_t connTimeout = (timeoutMs < 1200) ? 1200 : timeoutMs;

    logMsg("[Tuya32] Connecting to %s:%d (v%.1f)...", _ip.c_str(), TUYA_PORT, _version);
    int res = isIp ? _client.connect(ipAddr, TUYA_PORT, connTimeout)
                   : _client.connect(_ip.c_str(), TUYA_PORT, connTimeout);
    if (res != 1) {
        int lastErr = errno;
        _lastError = TuyaError::CONNECT_FAILED;
        logMsg("[Tuya32] TCP connect failed to %s:%d (errno=%d: %s)",
               _ip.c_str(), TUYA_PORT, lastErr, strerror(lastErr));
        disconnect();
        return false;
    }

    _client.setNoDelay(true);

    if (_version >= 3.5f) {
        if (!negotiateSessionKeyV35()) {
            _lastError = TuyaError::HANDSHAKE_FAILED;
            logMsg("[Tuya32] Protocol 3.5 handshake failed for %s", _deviceId.c_str());
            disconnect();
            return false;
        }
    }

    _lastError = TuyaError::OK;
    return true;
}

bool TuyaDevice::ensureConnected() {
    if (isConnected()) return true;
    if (_lastFailedConnectMs > 0 && (millis() - _lastFailedConnectMs < 600)) {
        return false;
    }
    bool ok = connect(_defaultTimeoutMs);
    _lastFailedConnectMs = ok ? 0 : millis();
    return ok;
}

bool TuyaDevice::negotiateSessionKeyV35() {
    const uint8_t* key = getLocalKeyBytes();
    if (!key) return false;

    uint8_t localNonce[16];
    uint8_t iv1[12];
    TuyaCrypto::randomBytes(localNonce, sizeof(localNonce));
    TuyaCrypto::randomBytes(iv1, sizeof(iv1));

    // Step 1: CMD 3 (SESS_KEY_NEG_START)
    _seqno = 1;
    std::vector<uint8_t> pkt1;
    if (!TuyaProtocol::buildPacketV35(_seqno++, TUYA_CMD_SESS_START,
                                      localNonce, sizeof(localNonce),
                                      key, iv1, pkt1)) {
        return false;
    }
    if (_client.write(pkt1.data(), pkt1.size()) != pkt1.size()) {
        return false;
    }
    _client.flush();

    // Step 2: Read CMD 4 (SESS_KEY_NEG_RESP)
    std::vector<uint8_t> resp;
    if (!readRawPacket(resp, 3000)) {
        _lastError = TuyaError::TIMEOUT;
        return false;
    }

    uint32_t respCmd = 0;
    uint32_t respSeq = 0;
    std::vector<uint8_t> plain2;
    TuyaError err = TuyaProtocol::parsePacketV35(resp.data(), resp.size(), key, respCmd, respSeq, plain2);
    if (err != TuyaError::OK || respCmd != TUYA_CMD_SESS_RESP || plain2.size() < 52) {
        _lastError = (err != TuyaError::OK) ? err : TuyaError::MALFORMED_PACKET;
        return false;
    }

    uint32_t retcode = TuyaProtocol::readBE32(plain2.data());
    if (retcode != 0) {
        _lastError = TuyaError::DEVICE_ERROR;
        return false;
    }

    const uint8_t* remoteNonce = plain2.data() + 4;
    const uint8_t* remoteHmac = plain2.data() + 20;

    uint8_t expectedHmac[32];
    if (!TuyaCrypto::hmacSHA256(key, 16, localNonce, 16, expectedHmac)) {
        return false;
    }
    if (memcmp(expectedHmac, remoteHmac, 32) != 0) {
        _lastError = TuyaError::AUTH_FAILED;
        return false;
    }

    // Step 3: Send CMD 5 (SESS_KEY_NEG_FINISH)
    uint8_t finishHmac[32];
    if (!TuyaCrypto::hmacSHA256(key, 16, remoteNonce, 16, finishHmac)) {
        return false;
    }

    uint8_t iv3[12];
    TuyaCrypto::randomBytes(iv3, sizeof(iv3));
    std::vector<uint8_t> pkt3;
    if (!TuyaProtocol::buildPacketV35(_seqno++, TUYA_CMD_SESS_FINISH,
                                      finishHmac, sizeof(finishHmac),
                                      key, iv3, pkt3)) {
        return false;
    }
    if (_client.write(pkt3.data(), pkt3.size()) != pkt3.size()) {
        return false;
    }
    _client.flush();

    if (!TuyaProtocol::deriveSessionKeyV35(key, localNonce, remoteNonce, _sessionKey)) {
        return false;
    }

    _hasSession = true;
    return true;
}

bool TuyaDevice::sendPacketV35(uint32_t cmd, const uint8_t* payload, size_t payloadLen, const uint8_t* key16) {
    uint8_t iv[12];
    TuyaCrypto::randomBytes(iv, sizeof(iv));

    std::vector<uint8_t> pkt;
    if (!TuyaProtocol::buildPacketV35(_seqno++, cmd, payload, payloadLen, key16, iv, pkt)) {
        _lastError = TuyaError::MALFORMED_PACKET;
        return false;
    }
    size_t written = _client.write(pkt.data(), pkt.size());
    _client.flush();
    return written == pkt.size();
}

bool TuyaDevice::sendPacketV33(uint32_t cmd, const String& jsonPayload) {
    const uint8_t* key = getLocalKeyBytes();
    if (!key) {
        _lastError = TuyaError::INVALID_ARGUMENT;
        return false;
    }
    std::vector<uint8_t> pkt;
    if (!TuyaProtocol::buildPacketV33(_seqno++, cmd, jsonPayload, key, pkt)) {
        _lastError = TuyaError::MALFORMED_PACKET;
        return false;
    }
    size_t written = _client.write(pkt.data(), pkt.size());
    _client.flush();
    return written == pkt.size();
}

bool TuyaDevice::sendCommand(uint32_t cmd, const String& jsonPayload) {
    if (!ensureConnected()) return false;
    if (_version >= 3.5f) {
        std::vector<uint8_t> payload(15 + jsonPayload.length());
        memcpy(payload.data(), "3.5\0\0\0\0\0\0\0\0\0\0\0\0", 15);
        memcpy(payload.data() + 15, jsonPayload.c_str(), jsonPayload.length());
        return sendPacketV35(cmd, payload.data(), payload.size(), _sessionKey);
    }
    return sendPacketV33(cmd, jsonPayload);
}

bool TuyaDevice::readRawPacket(std::vector<uint8_t>& outBuf, uint32_t timeoutMs) {
    outBuf.clear();
    unsigned long start = millis();
    size_t expectedLen = 0;

    while (millis() - start < timeoutMs) {
        while (_client.available()) {
            int b = _client.read();
            if (b < 0) break;
            outBuf.push_back(static_cast<uint8_t>(b));
            start = millis();

            if (outBuf.size() > TUYA_MAX_PACKET_SIZE) {
                outBuf.clear();
                _lastError = TuyaError::MALFORMED_PACKET;
                return false;
            }

            if (expectedLen == 0) {
                if (outBuf.size() >= 18 && TuyaProtocol::readBE32(outBuf.data()) == TUYA_PREFIX_6699) {
                    uint32_t pLen = TuyaProtocol::readBE32(outBuf.data() + 14);
                    if (pLen < 28 || (18U + pLen + 4U) > TUYA_MAX_PACKET_SIZE) {
                        outBuf.clear();
                        _lastError = TuyaError::MALFORMED_PACKET;
                        return false;
                    }
                    expectedLen = 18U + static_cast<size_t>(pLen) + 4U;
                } else if (outBuf.size() >= 16 && TuyaProtocol::readBE32(outBuf.data()) == TUYA_PREFIX_55AA) {
                    uint32_t pLen = TuyaProtocol::readBE32(outBuf.data() + 12);
                    if (pLen < 8 || (16U + pLen) > TUYA_MAX_PACKET_SIZE) {
                        outBuf.clear();
                        _lastError = TuyaError::MALFORMED_PACKET;
                        return false;
                    }
                    expectedLen = 16U + static_cast<size_t>(pLen);
                }
            }

            if (expectedLen > 0 && outBuf.size() >= expectedLen) {
                return true;
            }
        }
        delay(2);
    }

    if (expectedLen == 0 || outBuf.size() < expectedLen) {
        _lastError = TuyaError::TIMEOUT;
        return false;
    }
    return true;
}

bool TuyaDevice::setDPS(const String& dpsJson) {
    if (dpsJson.length() < 2) {
        _lastError = TuyaError::INVALID_ARGUMENT;
        return false;
    }
    if (!ensureConnected()) return false;

    bool ok = false;
    uint32_t now = currentTimestamp();

    if (_version >= 3.5f) {
        String payloadJson = "{\"protocol\":5,\"t\":" + String(now) + ",\"data\":{\"dps\":" + dpsJson + "}}";
        std::vector<uint8_t> payload(15 + payloadJson.length());
        memcpy(payload.data(), "3.5\0\0\0\0\0\0\0\0\0\0\0\0", 15);
        memcpy(payload.data() + 15, payloadJson.c_str(), payloadJson.length());

        ok = sendPacketV35(TUYA_CMD_CONTROL_NEW, payload.data(), payload.size(), _sessionKey);
        if (ok) {
            std::vector<uint8_t> ack;
            readRawPacket(ack, 800);
            _lastError = TuyaError::OK;
        }
    } else {
        String fullJson = "{\"devId\":\"" + _deviceId + "\",\"uid\":\"" + _deviceId +
                          "\",\"t\":\"" + String(now) + "\",\"dps\":" + dpsJson + "}";
        ok = sendPacketV33(TUYA_CMD_CONTROL, fullJson);
        if (ok) {
            std::vector<uint8_t> ack;
            if (readRawPacket(ack, 600)) {
                uint32_t ackCmd = 0;
                uint32_t ackRet = 0;
                String ackJson;
                TuyaError parseErr = TuyaProtocol::parsePacketV33(
                    ack.data(), ack.size(), getLocalKeyBytes(), ackCmd, ackRet, ackJson);
                if (parseErr == TuyaError::OK || parseErr == TuyaError::DEVICE_ERROR) {
                    ok = (ackRet == 0);
                    _lastError = ok ? TuyaError::OK : TuyaError::DEVICE_ERROR;
                } else {
                    _lastError = parseErr;
                }
            } else {
                // Some v3.3 devices do not immediately ACK non-error control packets
                _lastError = TuyaError::OK;
            }
        }
    }

    disconnect();
    return ok;
}

bool TuyaDevice::setDPS(const char* dpId, bool value) {
    if (!dpId) return false;
    String dps = "{\"" + String(dpId) + "\":" + (value ? "true" : "false") + "}";
    return setDPS(dps);
}

bool TuyaDevice::setDPS(const char* dpId, int value) {
    if (!dpId) return false;
    String dps = "{\"" + String(dpId) + "\":" + String(value) + "}";
    return setDPS(dps);
}

bool TuyaDevice::setDPS(const char* dpId, const char* value) {
    if (!dpId || !value) return false;
    JsonDocument doc;
    doc[dpId] = value;
    String dps;
    serializeJson(doc, dps);
    return setDPS(dps);
}

bool TuyaDevice::setDPS(uint8_t dpId, bool value) {
    char idBuf[4];
    snprintf(idBuf, sizeof(idBuf), "%u", dpId);
    return setDPS(idBuf, value);
}

bool TuyaDevice::setDPS(uint8_t dpId, int value) {
    char idBuf[4];
    snprintf(idBuf, sizeof(idBuf), "%u", dpId);
    return setDPS(idBuf, value);
}

bool TuyaDevice::setDPS(uint8_t dpId, const char* value) {
    char idBuf[4];
    snprintf(idBuf, sizeof(idBuf), "%u", dpId);
    return setDPS(idBuf, value);
}

String TuyaDevice::getStatus() {
    if (!ensureConnected()) return "{}";

    if (_version >= 3.5f) {
        uint8_t payload[2] = { '{', '}' };
        if (!sendPacketV35(TUYA_CMD_DP_QUERY_NEW, payload, 2, _sessionKey)) {
            disconnect();
            return "{}";
        }
    } else {
        uint32_t now = currentTimestamp();
        String query = "{\"gwId\":\"" + _deviceId + "\",\"devId\":\"" + _deviceId +
                       "\",\"uid\":\"" + _deviceId + "\",\"t\":\"" + String(now) + "\"}";
        if (!sendPacketV33(TUYA_CMD_DP_QUERY, query)) {
            disconnect();
            return "{}";
        }
    }

    std::vector<uint8_t> resp;
    String result = "{}";
    if (readRawPacket(resp, 1200)) {
        if (_version >= 3.5f) {
            uint32_t cmd = 0;
            uint32_t seq = 0;
            std::vector<uint8_t> plain;
            TuyaError err = TuyaProtocol::parsePacketV35(resp.data(), resp.size(), _sessionKey, cmd, seq, plain);
            if (err == TuyaError::OK && !plain.empty()) {
                plain.push_back('\0');
                char* p = reinterpret_cast<char*>(plain.data());
                size_t len = plain.size() - 1;
                if (len >= 4 && static_cast<uint8_t>(p[0]) == 0 && static_cast<uint8_t>(p[1]) == 0 &&
                    static_cast<uint8_t>(p[2]) == 0 && static_cast<uint8_t>(p[3]) == 0) {
                    p += 4;
                    len -= 4;
                }
                if (len > 15 && strncmp(p, "3.5", 3) == 0) {
                    p += 15;
                }
                result = String(p);
                _lastError = TuyaError::OK;
            } else {
                _lastError = (err != TuyaError::OK) ? err : TuyaError::MALFORMED_PACKET;
            }
        } else {
            uint32_t cmd = 0;
            uint32_t ret = 0;
            TuyaError err = TuyaProtocol::parsePacketV33(resp.data(), resp.size(), getLocalKeyBytes(), cmd, ret, result);
            _lastError = err;
            if (err != TuyaError::OK || result.length() == 0) {
                result = "{}";
            }
        }
    }

    disconnect();
    return result;
}

bool TuyaDevice::getStatus(JsonDocument& outDoc) {
    outDoc.clear();
    String raw = getStatus();
    if (raw == "{}" || raw.length() < 2) {
        return false;
    }
    DeserializationError err = deserializeJson(outDoc, raw);
    if (err != DeserializationError::Ok) {
        _lastError = TuyaError::JSON_PARSE_ERROR;
        return false;
    }
    return true;
}

bool TuyaDevice::extractDpsFromDoc(const JsonDocument& doc, JsonObjectConst& outDps) const {
    if (doc["data"]["dps"].is<JsonObjectConst>()) {
        outDps = doc["data"]["dps"].as<JsonObjectConst>();
        return true;
    }
    if (doc["dps"].is<JsonObjectConst>()) {
        outDps = doc["dps"].as<JsonObjectConst>();
        return true;
    }
    return false;
}

bool TuyaDevice::getDpBool(const char* dpId, bool defaultValue) {
    JsonDocument doc;
    JsonObjectConst dps;
    if (!dpId || !getStatus(doc) || !extractDpsFromDoc(doc, dps)) return defaultValue;
    if (!dps[dpId].is<bool>()) return defaultValue;
    return dps[dpId].as<bool>();
}

int TuyaDevice::getDpInt(const char* dpId, int defaultValue) {
    JsonDocument doc;
    JsonObjectConst dps;
    if (!dpId || !getStatus(doc) || !extractDpsFromDoc(doc, dps)) return defaultValue;
    if (dps[dpId].is<int>()) return dps[dpId].as<int>();
    if (dps[dpId].is<const char*>()) return atoi(dps[dpId].as<const char*>());
    return defaultValue;
}

String TuyaDevice::getDpString(const char* dpId, const String& defaultValue) {
    JsonDocument doc;
    JsonObjectConst dps;
    if (!dpId || !getStatus(doc) || !extractDpsFromDoc(doc, dps)) return defaultValue;
    if (dps[dpId].is<const char*>()) return String(dps[dpId].as<const char*>());
    if (dps[dpId].is<int>()) return String(dps[dpId].as<int>());
    if (dps[dpId].is<bool>()) return dps[dpId].as<bool>() ? "true" : "false";
    return defaultValue;
}
