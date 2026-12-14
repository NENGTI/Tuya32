#include "TuyaDiscovery.h"
#include "TuyaCrypto.h"
#include "TuyaDevice.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <string.h>

// Universal Tuya UDP Discovery AES-128 Key: MD5("yGAdlopoPVldABfn")
static const uint8_t TUYA_UDP_KEY[16] = {
    0x6c, 0x1e, 0xc8, 0xe2, 0xbb, 0x9b, 0xb5, 0x9a,
    0xb5, 0x0b, 0x0d, 0xaf, 0x64, 0x9b, 0x41, 0x0a
};

static const size_t TUYA_MAX_DISCOVERED_DEVICES = 32;

TuyaDiscovery::TuyaDiscovery()
    : _plainStarted(false), _encStarted(false), _callback(nullptr) {}

TuyaDiscovery::~TuyaDiscovery() {
    stop();
}

bool TuyaDiscovery::begin(bool listenPlain6666, bool listenEncrypted6667) {
    if (WiFi.status() != WL_CONNECTED) return false;

    bool ok = true;
    if (listenPlain6666 && !_plainStarted) {
        _plainStarted = (_udpPlain.begin(TUYA_UDP_PORT_PLAIN) == 1);
        ok = ok && _plainStarted;
    }
    if (listenEncrypted6667 && !_encStarted) {
        _encStarted = (_udpEnc.begin(TUYA_UDP_PORT_ENC) == 1);
        ok = ok && _encStarted;
    }
    return ok;
}

void TuyaDiscovery::stop() {
    if (_plainStarted) {
        _udpPlain.stop();
        _plainStarted = false;
    }
    if (_encStarted) {
        _udpEnc.stop();
        _encStarted = false;
    }
}

void TuyaDiscovery::attachDevice(TuyaDevice* device) {
    if (!device) return;
    for (TuyaDevice* existing : _attachedDevices) {
        if (existing == device) return;
    }
    _attachedDevices.push_back(device);
}

void TuyaDiscovery::detachAllDevices() {
    _attachedDevices.clear();
}

String TuyaDiscovery::findDeviceIp(const char* deviceId) const {
    if (!deviceId) return "";
    for (const auto& dev : _devices) {
        if (dev.id == deviceId) return dev.ip;
    }
    return "";
}

size_t TuyaDiscovery::poll() {
    if (WiFi.status() != WL_CONNECTED) return 0;

    size_t count = 0;
    if (_plainStarted) count += pollSocket(_udpPlain, false);
    if (_encStarted) count += pollSocket(_udpEnc, true);
    return count;
}

size_t TuyaDiscovery::pollSocket(WiFiUDP& udp, bool encrypted) {
    size_t handled = 0;
    while (true) {
        int packetSize = udp.parsePacket();
        if (packetSize <= 0) break;

        uint8_t buf[512];
        int len = udp.read(buf, sizeof(buf));
        if (len < 16) continue;

        String jsonStr;
        if (decodePacket(buf, len, encrypted, jsonStr)) {
            handleDiscoveredJson(jsonStr, udp.remoteIP());
            handled++;
        }
    }
    return handled;
}

bool TuyaDiscovery::decodePacket(const uint8_t* buf, int len, bool encrypted, String& outJson) {
    outJson = "";
    if (!buf || len < 16) return false;

    if (!encrypted) {
        // Port 6666: either raw JSON or 55AA framed plaintext JSON
        if (buf[0] == '{') {
            outJson = String(reinterpret_cast<const char*>(buf), static_cast<unsigned int>(len));
            return true;
        }
        if (len >= 28 && TuyaProtocol::readBE32(buf) == TUYA_PREFIX_55AA) {
            size_t jsonLen = static_cast<size_t>(len) - 28U;
            outJson = String(reinterpret_cast<const char*>(buf + 20), static_cast<unsigned int>(jsonLen));
            return true;
        }
        return false;
    }

    // Port 6667: encrypted 55AA (v3.1/v3.3 ECB) or 6699 (v3.5 GCM)
    uint32_t prefix = TuyaProtocol::readBE32(buf);
    if (prefix == TUYA_PREFIX_55AA && len >= 28) {
        size_t cipherLen = static_cast<size_t>(len) - 28U;
        if (cipherLen > 0 && (cipherLen % 16U) == 0U) {
            std::vector<uint8_t> plain = TuyaCrypto::decryptECB_PKCS7(TUYA_UDP_KEY, buf + 20, cipherLen);
            if (!plain.empty()) {
                plain.push_back('\0');
                outJson = String(reinterpret_cast<const char*>(plain.data()));
                return true;
            }
        }
    } else if (prefix == TUYA_PREFIX_6699 && len >= 50) {
        const uint8_t* aad = buf + 4;
        const uint8_t* iv = buf + 18;
        const uint8_t* cipher = buf + 30;
        size_t cipherLen = static_cast<size_t>(len) - 50U;
        const uint8_t* tag = buf + (len - 20);

        std::vector<uint8_t> plain(cipherLen + 1);
        if (TuyaCrypto::decryptGCM(TUYA_UDP_KEY, iv, aad, 14, cipher, cipherLen, tag, plain.data())) {
            plain[cipherLen] = '\0';
            char* p = reinterpret_cast<char*>(plain.data());
            if (cipherLen >= 4 && static_cast<uint8_t>(p[0]) == 0 && static_cast<uint8_t>(p[1]) == 0 &&
                static_cast<uint8_t>(p[2]) == 0 && static_cast<uint8_t>(p[3]) == 0) {
                p += 4;
            }
            outJson = String(p);
            return true;
        }
    }

    return false;
}

void TuyaDiscovery::handleDiscoveredJson(const String& jsonStr, const IPAddress& senderIp) {
    if (jsonStr.length() < 10) return;

    JsonDocument doc;
    if (deserializeJson(doc, jsonStr) != DeserializationError::Ok) return;

    const char* gwId = doc["gwId"] | doc["id"] | static_cast<const char*>(nullptr);
    if (!gwId || strlen(gwId) == 0) return;

    const char* ipField = doc["ip"] | static_cast<const char*>(nullptr);
    String resolvedIp = (ipField && strlen(ipField) > 6) ? String(ipField) : senderIp.toString();

    const char* version = doc["version"] | "";
    const char* productKey = doc["productKey"] | "";

    TuyaDiscoveredDevice* target = nullptr;
    for (auto& dev : _devices) {
        if (dev.id == gwId) {
            target = &dev;
            break;
        }
    }

    if (target) {
        target->ip = resolvedIp;
        if (strlen(version) > 0) target->version = version;
        if (strlen(productKey) > 0) target->productKey = productKey;
        target->lastSeenMs = millis();
    } else if (_devices.size() < TUYA_MAX_DISCOVERED_DEVICES) {
        TuyaDiscoveredDevice info;
        info.id = gwId;
        info.ip = resolvedIp;
        info.version = version;
        info.productKey = productKey;
        info.lastSeenMs = millis();
        _devices.push_back(info);
        target = &_devices.back();
    }

    for (TuyaDevice* dev : _attachedDevices) {
        if (dev && strcmp(dev->getDeviceId(), gwId) == 0) {
            dev->setIp(resolvedIp.c_str());
        }
    }

    if (_callback && target) {
        _callback(*target);
    }
}
