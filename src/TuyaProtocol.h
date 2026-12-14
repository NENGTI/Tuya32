#ifndef TUYA32_PROTOCOL_H
#define TUYA32_PROTOCOL_H

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>
#include <vector>

// Tuya LAN Protocol Constants
#define TUYA_PORT               6668
#define TUYA_UDP_PORT_PLAIN     6666
#define TUYA_UDP_PORT_ENC       6667

#define TUYA_PREFIX_55AA        0x000055AAUL
#define TUYA_SUFFIX_55AA        0x0000AA55UL
#define TUYA_PREFIX_6699        0x00006699UL
#define TUYA_SUFFIX_6699        0x00009966UL

#define TUYA_MAX_PACKET_SIZE    4096U

#define TUYA_PROTOCOL_33        3.3f
#define TUYA_PROTOCOL_35        3.5f

// Tuya Command Codes
#define TUYA_CMD_SESS_START     0x00000003UL  // v3.4/v3.5 Session Handshake Step 1
#define TUYA_CMD_SESS_RESP      0x00000004UL  // v3.4/v3.5 Session Handshake Step 2
#define TUYA_CMD_SESS_FINISH    0x00000005UL  // v3.4/v3.5 Session Handshake Step 3
#define TUYA_CMD_CONTROL        0x00000007UL  // v3.1/v3.3 Control
#define TUYA_CMD_STATUS_REPORT  0x00000008UL  // Device Status Report
#define TUYA_CMD_HEARTBEAT      0x00000009UL  // Heartbeat
#define TUYA_CMD_DP_QUERY       0x0000000AUL  // v3.1/v3.3 Status Query
#define TUYA_CMD_CONTROL_NEW    0x0000000DUL  // v3.4/v3.5 Control
#define TUYA_CMD_DP_QUERY_NEW   0x00000010UL  // v3.5 Status Query

enum class TuyaError : uint8_t {
    OK = 0,
    INVALID_ARGUMENT,
    NOT_CONNECTED,
    CONNECT_FAILED,
    TIMEOUT,
    MALFORMED_PACKET,
    CRC_MISMATCH,
    AUTH_FAILED,
    HANDSHAKE_FAILED,
    DEVICE_ERROR,
    JSON_PARSE_ERROR
};

/**
 * @brief Tuya LAN 3.3 (55AA) and 3.5 (6699) packet framing, parsing, and session helpers.
 */
class TuyaProtocol {
public:
    static const char* errorToString(TuyaError err);

    // Big-endian serialization helpers
    static void writeBE16(uint8_t* p, uint16_t val);
    static void writeBE32(uint8_t* p, uint32_t val);
    static uint16_t readBE16(const uint8_t* p);
    static uint32_t readBE32(const uint8_t* p);

    // Protocol 3.3 (55AA / AES-128-ECB + CRC32)
    static bool buildPacketV33(uint32_t seqno, uint32_t cmd,
                               const String& jsonPayload, const uint8_t* localKey16,
                               std::vector<uint8_t>& outPkt);

    static TuyaError parsePacketV33(const uint8_t* pkt, size_t pktLen,
                                    const uint8_t* localKey16,
                                    uint32_t& outCmd, uint32_t& outRetcode,
                                    String& outJson);

    // Protocol 3.5 (6699 / AES-128-GCM)
    static bool buildPacketV35(uint32_t seqno, uint32_t cmd,
                               const uint8_t* payload, size_t payloadLen,
                               const uint8_t* key16, const uint8_t* iv12,
                               std::vector<uint8_t>& outPkt);

    static TuyaError parsePacketV35(const uint8_t* pkt, size_t pktLen,
                                    const uint8_t* key16,
                                    uint32_t& outCmd, uint32_t& outSeqno,
                                    std::vector<uint8_t>& outPlain);

    static bool deriveSessionKeyV35(const uint8_t* localKey16,
                                    const uint8_t* localNonce16,
                                    const uint8_t* remoteNonce16,
                                    uint8_t* outSessionKey16);
};

#endif // TUYA32_PROTOCOL_H
