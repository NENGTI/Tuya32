#ifndef TUYA32_CRYPTO_H
#define TUYA32_CRYPTO_H

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>
#include <vector>

/**
 * @brief Cryptographic primitives for Tuya LAN protocols 3.3 and 3.5.
 *
 * Uses ESP32 hardware-accelerated mbedTLS and ROM CRC32 routines.
 */
class TuyaCrypto {
public:
    static bool hmacSHA256(const uint8_t* key, size_t keyLen,
                           const uint8_t* data, size_t dataLen,
                           uint8_t* out32);

    static bool encryptGCM(const uint8_t* key16, const uint8_t* iv12,
                           const uint8_t* aad, size_t aadLen,
                           const uint8_t* plain, size_t plainLen,
                           uint8_t* cipher, uint8_t* tag16);

    static bool decryptGCM(const uint8_t* key16, const uint8_t* iv12,
                           const uint8_t* aad, size_t aadLen,
                           const uint8_t* cipher, size_t cipherLen,
                           const uint8_t* tag16, uint8_t* plain);

    static std::vector<uint8_t> encryptECB_PKCS7(const uint8_t* key16,
                                                 const uint8_t* data, size_t dataLen);

    static std::vector<uint8_t> decryptECB_PKCS7(const uint8_t* key16,
                                                 const uint8_t* cipher, size_t cipherLen);

    static uint32_t crc32(const uint8_t* data, size_t len);
    static void randomBytes(uint8_t* out, size_t len);
    static String base64Encode(const uint8_t* data, size_t len);
};

#endif // TUYA32_CRYPTO_H
