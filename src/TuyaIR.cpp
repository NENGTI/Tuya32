#include "TuyaIR.h"
#include "TuyaCrypto.h"

#include <ArduinoJson.h>
#include <time.h>

TuyaIR::TuyaIR(TuyaDevice& device, const char* sendDp, const char* learnDp)
    : _device(device),
      _sendDp(sendDp ? sendDp : "201"),
      _learnDp(learnDp ? learnDp : "202") {}

String TuyaIR::pulsesToBase64(const uint16_t* timingsUs, size_t count) {
    if (!timingsUs || count == 0) return "";
    return TuyaCrypto::base64Encode(reinterpret_cast<const uint8_t*>(timingsUs),
                                    count * sizeof(uint16_t));
}

bool TuyaIR::sendIrBase64(const String& base64Code) {
    if (base64Code.length() == 0) return false;

    String innerJson = "{\"control\":\"send_ir\",\"type\":0,\"head\":\"\",\"key1\":\"1" + base64Code + "\"}";
    JsonDocument doc;
    doc[_sendDp] = innerJson;

    String dpsJson;
    serializeJson(doc, dpsJson);
    return _device.setDPS(dpsJson);
}

bool TuyaIR::sendIrPulses(const uint16_t* timingsUs, size_t count) {
    String b64 = pulsesToBase64(timingsUs, count);
    if (b64.length() == 0) return false;
    return sendIrBase64(b64);
}

bool TuyaIR::startLearning() {
    JsonDocument doc;
    doc[_sendDp] = "{\"control\":\"study\"}";
    String dpsJson;
    serializeJson(doc, dpsJson);
    return _device.setDPS(dpsJson);
}

bool TuyaIR::exitLearning() {
    JsonDocument doc;
    doc[_sendDp] = "{\"control\":\"study_exit\"}";
    String dpsJson;
    serializeJson(doc, dpsJson);
    return _device.setDPS(dpsJson);
}

String TuyaIR::receiveLearnedCode(uint32_t timeoutMs) {
    exitLearning();
    delay(200);

    if (!_device.ensureConnected()) return "";

    time_t now = time(nullptr);
    if (now < 1700000000L) now = 1730000000L + (millis() / 1000UL);

    String studyJson = "{\"devId\":\"" + String(_device.getDeviceId()) +
                       "\",\"uid\":\"" + String(_device.getDeviceId()) +
                       "\",\"t\":\"" + String(static_cast<uint32_t>(now)) +
                       "\",\"dps\":{\"" + _sendDp + "\":\"{\\\"control\\\":\\\"study\\\"}\"}}";

    if (!_device.sendCommand(TUYA_CMD_CONTROL, studyJson)) {
        _device.disconnect();
        return "";
    }

    std::vector<uint8_t> ack;
    _device.readRawPacket(ack, 1000);

    String learnedCode = "";
    unsigned long start = millis();
    const uint8_t* key = _device.getLocalKeyBytes();

    while (millis() - start < timeoutMs) {
        std::vector<uint8_t> packet;
        if (_device.readRawPacket(packet, 1000)) {
            uint32_t cmd = 0;
            uint32_t ret = 0;
            String jsonStr;
            if (key && TuyaProtocol::parsePacketV33(packet.data(), packet.size(), key, cmd, ret, jsonStr) == TuyaError::OK) {
                JsonDocument doc;
                if (deserializeJson(doc, jsonStr) == DeserializationError::Ok) {
                    const char* code = doc["dps"][_learnDp.c_str()] | static_cast<const char*>(nullptr);
                    if (code && strlen(code) > 0) {
                        learnedCode = String(code);
                        break;
                    }
                }
            }
        }
    }

    exitLearning();
    _device.disconnect();
    return learnedCode;
}
