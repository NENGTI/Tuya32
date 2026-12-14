#include "TuyaProtocol.h"
#include "TuyaCrypto.h"
#include <string.h>

const char* TuyaProtocol::errorToString(TuyaError err) {
    switch (err) {
        case TuyaError::OK:               return "OK";
        case TuyaError::INVALID_ARGUMENT: return "Invalid argument";
        case TuyaError::NOT_CONNECTED:    return "Not connected";
        case TuyaError::CONNECT_FAILED:   return "TCP connection failed";
        case TuyaError::TIMEOUT:          return "Timed out waiting for response";
        case TuyaError::MALFORMED_PACKET: return "Malformed packet";
        case TuyaError::CRC_MISMATCH:     return "CRC32 mismatch";
        case TuyaError::AUTH_FAILED:      return "Authentication / decryption failed (check local key)";
        case TuyaError::HANDSHAKE_FAILED: return "Protocol 3.5 session handshake failed";
        case TuyaError::DEVICE_ERROR:     return "Device returned non-zero error code";
        case TuyaError::JSON_PARSE_ERROR: return "JSON deserialization failed";
        default:                          return "Unknown error";
    }
}

void TuyaProtocol::writeBE16(uint8_t* p, uint16_t val) {
    p[0] = static_cast<uint8_t>((val >> 8) & 0xFF);
    p[1] = static_cast<uint8_t>(val & 0xFF);
}

void TuyaProtocol::writeBE32(uint8_t* p, uint32_t val) {
    p[0] = static_cast<uint8_t>((val >> 24) & 0xFF);
    p[1] = static_cast<uint8_t>((val >> 16) & 0xFF);
    p[2] = static_cast<uint8_t>((val >> 8) & 0xFF);
    p[3] = static_cast<uint8_t>(val & 0xFF);
}

uint16_t TuyaProtocol::readBE16(const uint8_t* p) {
    return (static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]);
}

uint32_t TuyaProtocol::readBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
           static_cast<uint32_t>(p[3]);
}

bool TuyaProtocol::buildPacketV33(uint32_t seqno, uint32_t cmd,
                                  const String& jsonPayload, const uint8_t* localKey16,
                                  std::vector<uint8_t>& outPkt) {
    if (!localKey16) return false;

    std::vector<uint8_t> cipher = TuyaCrypto::encryptECB_PKCS7(
        localKey16,
        reinterpret_cast<const uint8_t*>(jsonPayload.c_str()),
        jsonPayload.length()
    );
    if (cipher.empty()) return false;

    bool isControl = (cmd == TUYA_CMD_CONTROL);
    size_t payloadLen = (isControl ? 15U : 0U) + cipher.size();
    uint32_t lenField = static_cast<uint32_t>(payloadLen + 8U);

    outPkt.resize(16U + payloadLen + 8U);
    writeBE32(outPkt.data() + 0, TUYA_PREFIX_55AA);
    writeBE32(outPkt.data() + 4, seqno);
    writeBE32(outPkt.data() + 8, cmd);
    writeBE32(outPkt.data() + 12, lenField);

    size_t offset = 16;
    if (isControl) {
        memcpy(outPkt.data() + offset, "3.3\0\0\0\0\0\0\0\0\0\0\0\0", 15);
        offset += 15;
    }
    memcpy(outPkt.data() + offset, cipher.data(), cipher.size());
    offset += cipher.size();

    uint32_t crc = TuyaCrypto::crc32(outPkt.data(), offset);
    writeBE32(outPkt.data() + offset, crc);
    writeBE32(outPkt.data() + offset + 4, TUYA_SUFFIX_55AA);
    return true;
}

TuyaError TuyaProtocol::parsePacketV33(const uint8_t* pkt, size_t pktLen,
                                       const uint8_t* localKey16,
                                       uint32_t& outCmd, uint32_t& outRetcode,
                                       String& outJson) {
    outJson = "";
    outCmd = 0;
    outRetcode = 0;

    if (!pkt || !localKey16 || pktLen < 24 || pktLen > TUYA_MAX_PACKET_SIZE) {
        return TuyaError::MALFORMED_PACKET;
    }
    if (readBE32(pkt) != TUYA_PREFIX_55AA) {
        return TuyaError::MALFORMED_PACKET;
    }

    outCmd = readBE32(pkt + 8);
    uint32_t lenField = readBE32(pkt + 12);
    size_t expectedTotal = 16U + static_cast<size_t>(lenField);
    if (lenField < 8 || expectedTotal > pktLen || expectedTotal > TUYA_MAX_PACKET_SIZE) {
        return TuyaError::MALFORMED_PACKET;
    }

    uint32_t suffix = readBE32(pkt + expectedTotal - 4);
    if (suffix != TUYA_SUFFIX_55AA) {
        return TuyaError::MALFORMED_PACKET;
    }

    uint32_t expectedCrc = readBE32(pkt + expectedTotal - 8);
    uint32_t actualCrc = TuyaCrypto::crc32(pkt, expectedTotal - 8);
    if (expectedCrc != actualCrc) {
        return TuyaError::CRC_MISMATCH;
    }

    int cipherLen = static_cast<int>(lenField) - 8;
    const uint8_t* cipher = pkt + 16;

    // Incoming v3.3 packets typically begin with a 4-byte return code
    if (cipherLen >= 4) {
        uint32_t maybeRet = readBE32(cipher);
        if (maybeRet == 0 || (cipherLen % 16) == 4) {
            outRetcode = maybeRet;
            cipher += 4;
            cipherLen -= 4;
        }
    }

    if (cipherLen == 0) {
        // Valid empty ACK packet
        return (outRetcode == 0) ? TuyaError::OK : TuyaError::DEVICE_ERROR;
    }

    // Some v3.3 status/report packets include a 15-byte "3.3\0..." header before ciphertext
    if (cipherLen > 15 && memcmp(cipher, "3.3", 3) == 0) {
        cipher += 15;
        cipherLen -= 15;
    }

    if (cipherLen <= 0 || (cipherLen % 16) != 0) {
        return TuyaError::MALFORMED_PACKET;
    }

    std::vector<uint8_t> plain = TuyaCrypto::decryptECB_PKCS7(localKey16, cipher, static_cast<size_t>(cipherLen));
    if (plain.empty()) {
        return TuyaError::AUTH_FAILED;
    }

    plain.push_back('\0');
    outJson = String(reinterpret_cast<const char*>(plain.data()));
    return TuyaError::OK;
}

bool TuyaProtocol::buildPacketV35(uint32_t seqno, uint32_t cmd,
                                  const uint8_t* payload, size_t payloadLen,
                                  const uint8_t* key16, const uint8_t* iv12,
                                  std::vector<uint8_t>& outPkt) {
    if (!key16 || !iv12) return false;
    if (payloadLen > 0 && !payload) return false;
    if (18U + 12U + payloadLen + 16U + 4U > TUYA_MAX_PACKET_SIZE) return false;

    uint32_t pFieldLen = static_cast<uint32_t>(12U + payloadLen + 16U);
    uint8_t header[18];
    writeBE32(header + 0, TUYA_PREFIX_6699);
    writeBE16(header + 4, 0x0000);
    writeBE32(header + 6, seqno);
    writeBE32(header + 10, cmd);
    writeBE32(header + 14, pFieldLen);

    std::vector<uint8_t> cipher(payloadLen);
    uint8_t tag[16];
    if (!TuyaCrypto::encryptGCM(key16, iv12, header + 4, 14,
                                payload, payloadLen,
                                payloadLen > 0 ? cipher.data() : nullptr, tag)) {
        return false;
    }

    outPkt.resize(18U + pFieldLen + 4U);
    memcpy(outPkt.data(), header, 18);
    memcpy(outPkt.data() + 18, iv12, 12);
    if (payloadLen > 0) {
        memcpy(outPkt.data() + 30, cipher.data(), payloadLen);
    }
    memcpy(outPkt.data() + 30 + payloadLen, tag, 16);
    writeBE32(outPkt.data() + 18 + pFieldLen, TUYA_SUFFIX_6699);
    return true;
}

TuyaError TuyaProtocol::parsePacketV35(const uint8_t* pkt, size_t pktLen,
                                       const uint8_t* key16,
                                       uint32_t& outCmd, uint32_t& outSeqno,
                                       std::vector<uint8_t>& outPlain) {
    outPlain.clear();
    outCmd = 0;
    outSeqno = 0;

    if (!pkt || !key16 || pktLen < 50 || pktLen > TUYA_MAX_PACKET_SIZE) {
        return TuyaError::MALFORMED_PACKET;
    }
    if (readBE32(pkt) != TUYA_PREFIX_6699) {
        return TuyaError::MALFORMED_PACKET;
    }

    outSeqno = readBE32(pkt + 6);
    outCmd = readBE32(pkt + 10);
    uint32_t pLen = readBE32(pkt + 14);
    size_t expectedTotal = 18U + static_cast<size_t>(pLen) + 4U;

    if (pLen < 28 || expectedTotal > pktLen || expectedTotal > TUYA_MAX_PACKET_SIZE) {
        return TuyaError::MALFORMED_PACKET;
    }
    if (readBE32(pkt + expectedTotal - 4) != TUYA_SUFFIX_6699) {
        return TuyaError::MALFORMED_PACKET;
    }

    size_t cipherLen = static_cast<size_t>(pLen) - 28U;
    const uint8_t* aad = pkt + 4;
    const uint8_t* iv = pkt + 18;
    const uint8_t* cipher = pkt + 30;
    const uint8_t* tag = pkt + 30 + cipherLen;

    outPlain.resize(cipherLen);
    if (!TuyaCrypto::decryptGCM(key16, iv, aad, 14, cipher, cipherLen, tag,
                                cipherLen > 0 ? outPlain.data() : nullptr)) {
        outPlain.clear();
        return TuyaError::AUTH_FAILED;
    }
    return TuyaError::OK;
}

bool TuyaProtocol::deriveSessionKeyV35(const uint8_t* localKey16,
                                       const uint8_t* localNonce16,
                                       const uint8_t* remoteNonce16,
                                       uint8_t* outSessionKey16) {
    if (!localKey16 || !localNonce16 || !remoteNonce16 || !outSessionKey16) return false;

    uint8_t xorData[16];
    for (int i = 0; i < 16; i++) {
        xorData[i] = localNonce16[i] ^ remoteNonce16[i];
    }

    uint8_t tag[16];
    return TuyaCrypto::encryptGCM(localKey16, localNonce16, nullptr, 0,
                                  xorData, 16, outSessionKey16, tag);
}
