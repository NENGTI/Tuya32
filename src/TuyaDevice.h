#ifndef TUYA32_DEVICE_H
#define TUYA32_DEVICE_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFiClient.h>
#include <vector>
#include "TuyaProtocol.h"

/**
 * @brief Local LAN client for a single Tuya Wi-Fi device (protocols 3.3 and 3.5).
 */
class TuyaDevice {
public:
    typedef void (*LogCallback)(const char* msg);

    /**
     * @brief Construct a TuyaDevice instance.
     * @param deviceId  Tuya Device ID (typically 20 or 22 characters)
     * @param localKey  16-character Tuya local key
     * @param ip        Device LAN IPv4 address (e.g. "192.168.1.100")
     * @param version   Protocol version: 3.3f or 3.5f
     */
    TuyaDevice(const char* deviceId, const char* localKey, const char* ip, float version = TUYA_PROTOCOL_35);
    ~TuyaDevice();

    // Connection management
    bool connect(uint32_t timeoutMs = 2500);
    void disconnect();
    bool isConnected();
    bool ensureConnected();

    void setTimeout(uint32_t timeoutMs) { _defaultTimeoutMs = timeoutMs; }
    uint32_t getTimeout() const { return _defaultTimeoutMs; }

    // Status retrieval
    String getStatus();
    bool getStatus(JsonDocument& outDoc);

    // Generic DPS control (JSON string or typed key/value)
    bool setDPS(const String& dpsJson);
    bool setDPS(const char* dpId, bool value);
    bool setDPS(const char* dpId, int value);
    bool setDPS(const char* dpId, const char* value);
    bool setDPS(uint8_t dpId, bool value);
    bool setDPS(uint8_t dpId, int value);
    bool setDPS(uint8_t dpId, const char* value);

    // Explicit typed aliases
    bool setDpBool(const char* dpId, bool value) { return setDPS(dpId, value); }
    bool setDpInt(const char* dpId, int value) { return setDPS(dpId, value); }
    bool setDpString(const char* dpId, const char* value) { return setDPS(dpId, value); }

    // Typed DPS read helpers (queries device status)
    bool getDpBool(const char* dpId, bool defaultValue = false);
    int getDpInt(const char* dpId, int defaultValue = 0);
    String getDpString(const char* dpId, const String& defaultValue = "");

    // Device metadata & runtime IP updates (e.g. from TuyaDiscovery)
    const char* getDeviceId() const { return _deviceId.c_str(); }
    const char* getIp() const { return _ip.c_str(); }
    void setIp(const char* newIp);
    void setLocalKey(const char* newKey);
    float getVersion() const { return _version; }

    // Error reporting
    TuyaError getLastError() const { return _lastError; }
    const char* lastErrorString() const { return TuyaProtocol::errorToString(_lastError); }

    // Logging (never prints local keys or session keys)
    static void setLogCallback(LogCallback fn);
    static void logMsg(const char* fmt, ...);

    // Low-level helpers used by TuyaIR and advanced integrations
    bool sendCommand(uint32_t cmd, const String& jsonPayload);
    bool readRawPacket(std::vector<uint8_t>& outBuf, uint32_t timeoutMs = 2000);
    const uint8_t* getLocalKeyBytes() const;

private:
    String _deviceId;
    String _localKey;
    String _ip;
    float _version;

    WiFiClient _client;
    uint32_t _seqno;
    uint8_t _sessionKey[16];
    bool _hasSession;
    uint32_t _lastFailedConnectMs;
    uint32_t _defaultTimeoutMs;
    TuyaError _lastError;

    bool negotiateSessionKeyV35();
    bool sendPacketV35(uint32_t cmd, const uint8_t* payload, size_t payloadLen, const uint8_t* key16);
    bool sendPacketV33(uint32_t cmd, const String& jsonPayload);
    uint32_t currentTimestamp();
    bool extractDpsFromDoc(const JsonDocument& doc, JsonObjectConst& outDps) const;
};

#endif // TUYA32_DEVICE_H
