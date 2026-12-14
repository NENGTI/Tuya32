#include <Arduino.h>
#include <ArduinoJson.h>
#include <Tuya32.h>
#include <unity.h>
#include <string.h>

// Sanitized dummy 16-byte key (never use real keys in tests)
static const uint8_t TEST_KEY[16] = {
    '0','1','2','3','4','5','6','7','8','9','a','b','c','d','e','f'
};

void test_v33_packet_roundtrip() {
    String payload = "{\"dps\":{\"1\":true,\"2\":100}}";
    std::vector<uint8_t> pkt;
    TEST_ASSERT_TRUE(TuyaProtocol::buildPacketV33(1, TUYA_CMD_CONTROL, payload, TEST_KEY, pkt));
    TEST_ASSERT_GREATER_THAN_UINT32(24, pkt.size());
    TEST_ASSERT_EQUAL_UINT32(TUYA_PREFIX_55AA, TuyaProtocol::readBE32(pkt.data()));
    TEST_ASSERT_EQUAL_UINT32(TUYA_SUFFIX_55AA, TuyaProtocol::readBE32(pkt.data() + pkt.size() - 4));

    // Inject a 4-byte 0x00000000 retcode after header to simulate device response format
    std::vector<uint8_t> simResp;
    simResp.insert(simResp.end(), pkt.begin(), pkt.begin() + 16);
    uint8_t retZero[4] = {0, 0, 0, 0};
    simResp.insert(simResp.end(), retZero, retZero + 4);
    simResp.insert(simResp.end(), pkt.begin() + 16, pkt.end() - 8);
    TuyaProtocol::writeBE32(simResp.data() + 12, TuyaProtocol::readBE32(pkt.data() + 12) + 4);
    uint32_t crc = TuyaCrypto::crc32(simResp.data(), simResp.size());
    uint8_t trailer[8];
    TuyaProtocol::writeBE32(trailer, crc);
    TuyaProtocol::writeBE32(trailer + 4, TUYA_SUFFIX_55AA);
    simResp.insert(simResp.end(), trailer, trailer + 8);

    uint32_t cmd = 0, ret = 99;
    String decoded;
    TuyaError err = TuyaProtocol::parsePacketV33(simResp.data(), simResp.size(), TEST_KEY, cmd, ret, decoded);
    TEST_ASSERT_EQUAL(TuyaError::OK, err);
    TEST_ASSERT_EQUAL_UINT32(TUYA_CMD_CONTROL, cmd);
    TEST_ASSERT_EQUAL_UINT32(0, ret);
    TEST_ASSERT_EQUAL_STRING(payload.c_str(), decoded.c_str());
}

void test_v33_crc_mismatch_rejected() {
    String payload = "{\"dps\":{\"1\":false}}";
    std::vector<uint8_t> pkt;
    TEST_ASSERT_TRUE(TuyaProtocol::buildPacketV33(2, TUYA_CMD_DP_QUERY, payload, TEST_KEY, pkt));

    // Corrupt 1 byte of payload
    pkt[20] ^= 0xFF;

    uint32_t cmd = 0, ret = 0;
    String decoded;
    TuyaError err = TuyaProtocol::parsePacketV33(pkt.data(), pkt.size(), TEST_KEY, cmd, ret, decoded);
    TEST_ASSERT_EQUAL(TuyaError::CRC_MISMATCH, err);
}

void test_v35_packet_roundtrip_and_tamper() {
    const uint8_t iv[12] = {1,2,3,4,5,6,7,8,9,10,11,12};
    const char* msg = "{\"protocol\":5,\"data\":{\"dps\":{\"1\":true}}}";
    std::vector<uint8_t> pkt;
    TEST_ASSERT_TRUE(TuyaProtocol::buildPacketV35(
        7, TUYA_CMD_CONTROL_NEW,
        reinterpret_cast<const uint8_t*>(msg), strlen(msg),
        TEST_KEY, iv, pkt));

    uint32_t cmd = 0, seq = 0;
    std::vector<uint8_t> plain;
    TuyaError err = TuyaProtocol::parsePacketV35(pkt.data(), pkt.size(), TEST_KEY, cmd, seq, plain);
    TEST_ASSERT_EQUAL(TuyaError::OK, err);
    TEST_ASSERT_EQUAL_UINT32(TUYA_CMD_CONTROL_NEW, cmd);
    TEST_ASSERT_EQUAL_UINT32(7, seq);
    plain.push_back('\0');
    TEST_ASSERT_EQUAL_STRING(msg, reinterpret_cast<const char*>(plain.data()));

    // Tamper with AAD/header -> GCM tag must reject
    pkt[7] ^= 0x01;
    err = TuyaProtocol::parsePacketV35(pkt.data(), pkt.size(), TEST_KEY, cmd, seq, plain);
    TEST_ASSERT_EQUAL(TuyaError::AUTH_FAILED, err);
}

void test_v35_session_key_derivation() {
    const uint8_t localNonce[16]  = {1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4};
    const uint8_t remoteNonce[16] = {9,9,9,9,8,8,8,8,7,7,7,7,6,6,6,6};
    uint8_t sess1[16] = {0};
    uint8_t sess2[16] = {0};
    TEST_ASSERT_TRUE(TuyaProtocol::deriveSessionKeyV35(TEST_KEY, localNonce, remoteNonce, sess1));
    TEST_ASSERT_TRUE(TuyaProtocol::deriveSessionKeyV35(TEST_KEY, localNonce, remoteNonce, sess2));
    TEST_ASSERT_EQUAL_MEMORY(sess1, sess2, 16);
}

void test_malformed_packet_rejected() {
    uint8_t junk[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    uint32_t cmd = 0, ret = 0, seq = 0;
    String json;
    std::vector<uint8_t> plain;
    TEST_ASSERT_EQUAL(TuyaError::MALFORMED_PACKET, TuyaProtocol::parsePacketV33(junk, sizeof(junk), TEST_KEY, cmd, ret, json));
    TEST_ASSERT_EQUAL(TuyaError::MALFORMED_PACKET, TuyaProtocol::parsePacketV35(junk, sizeof(junk), TEST_KEY, cmd, seq, plain));
}

void test_base64_pulses() {
    const uint16_t pulses[4] = {9000, 4500, 560, 560};
    String b64 = TuyaIR::pulsesToBase64(pulses, 4);
    TEST_ASSERT_GREATER_THAN_UINT32(0, b64.length());
}

void setup() {
    delay(1000);
    UNITY_BEGIN();
    RUN_TEST(test_v33_packet_roundtrip);
    RUN_TEST(test_v33_crc_mismatch_rejected);
    RUN_TEST(test_v35_packet_roundtrip_and_tamper);
    RUN_TEST(test_v35_session_key_derivation);
    RUN_TEST(test_malformed_packet_rejected);
    RUN_TEST(test_base64_pulses);
    UNITY_END();
}

void loop() {}
