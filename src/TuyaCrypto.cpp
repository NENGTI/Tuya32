#include "TuyaCrypto.h"

#include <string.h>
#include "esp_rom_crc.h"
#include "esp_random.h"
#include "mbedtls/aes.h"
#include "mbedtls/base64.h"
#include "mbedtls/gcm.h"
#include "mbedtls/md.h"

bool TuyaCrypto::hmacSHA256(const uint8_t* key, size_t keyLen,
                            const uint8_t* data, size_t dataLen,
                            uint8_t* out32) {
    if (!key || !data || !out32) return false;

    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (!info || mbedtls_md_setup(&ctx, info, 1) != 0) {
        mbedtls_md_free(&ctx);
        return false;
    }

    int ret = mbedtls_md_hmac_starts(&ctx, key, keyLen);
    if (ret == 0) ret = mbedtls_md_hmac_update(&ctx, data, dataLen);
    if (ret == 0) ret = mbedtls_md_hmac_finish(&ctx, out32);

    mbedtls_md_free(&ctx);
    return ret == 0;
}

bool TuyaCrypto::encryptGCM(const uint8_t* key16, const uint8_t* iv12,
                            const uint8_t* aad, size_t aadLen,
                            const uint8_t* plain, size_t plainLen,
                            uint8_t* cipher, uint8_t* tag16) {
    if (!key16 || !iv12 || !tag16) return false;
    if (plainLen > 0 && (!plain || !cipher)) return false;

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    if (mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key16, 128) != 0) {
        mbedtls_gcm_free(&gcm);
        return false;
    }

    int ret = mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, plainLen,
                                        iv12, 12, aad, aadLen,
                                        plain, cipher, 16, tag16);
    mbedtls_gcm_free(&gcm);
    return ret == 0;
}

bool TuyaCrypto::decryptGCM(const uint8_t* key16, const uint8_t* iv12,
                            const uint8_t* aad, size_t aadLen,
                            const uint8_t* cipher, size_t cipherLen,
                            const uint8_t* tag16, uint8_t* plain) {
    if (!key16 || !iv12 || !tag16) return false;
    if (cipherLen > 0 && (!cipher || !plain)) return false;

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    if (mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key16, 128) != 0) {
        mbedtls_gcm_free(&gcm);
        return false;
    }

    int ret = mbedtls_gcm_auth_decrypt(&gcm, cipherLen, iv12, 12,
                                       aad, aadLen, tag16, 16,
                                       cipher, plain);
    mbedtls_gcm_free(&gcm);
    return ret == 0;
}

std::vector<uint8_t> TuyaCrypto::encryptECB_PKCS7(const uint8_t* key16,
                                                  const uint8_t* data, size_t dataLen) {
    if (!key16 || (dataLen > 0 && !data)) return {};

    size_t padLen = 16 - (dataLen % 16);
    size_t totalLen = dataLen + padLen;
    std::vector<uint8_t> padded(totalLen);
    if (dataLen > 0) {
        memcpy(padded.data(), data, dataLen);
    }
    memset(padded.data() + dataLen, static_cast<uint8_t>(padLen), padLen);

    std::vector<uint8_t> cipher(totalLen);
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    if (mbedtls_aes_setkey_enc(&aes, key16, 128) != 0) {
        mbedtls_aes_free(&aes);
        return {};
    }

    for (size_t i = 0; i < totalLen; i += 16) {
        mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_ENCRYPT, padded.data() + i, cipher.data() + i);
    }
    mbedtls_aes_free(&aes);
    return cipher;
}

std::vector<uint8_t> TuyaCrypto::decryptECB_PKCS7(const uint8_t* key16,
                                                  const uint8_t* cipher, size_t cipherLen) {
    if (!key16 || !cipher || cipherLen == 0 || (cipherLen % 16) != 0) return {};

    std::vector<uint8_t> plain(cipherLen);
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    if (mbedtls_aes_setkey_dec(&aes, key16, 128) != 0) {
        mbedtls_aes_free(&aes);
        return {};
    }

    for (size_t i = 0; i < cipherLen; i += 16) {
        mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_DECRYPT, cipher + i, plain.data() + i);
    }
    mbedtls_aes_free(&aes);

    uint8_t pad = plain.back();
    if (pad == 0 || pad > 16 || pad > plain.size()) {
        return {};
    }
    for (size_t i = plain.size() - pad; i < plain.size(); i++) {
        if (plain[i] != pad) {
            return {};
        }
    }
    plain.resize(plain.size() - pad);
    return plain;
}

uint32_t TuyaCrypto::crc32(const uint8_t* data, size_t len) {
    if (!data || len == 0) return 0;
    return esp_rom_crc32_le(0, data, len);
}

void TuyaCrypto::randomBytes(uint8_t* out, size_t len) {
    if (out && len > 0) {
        esp_fill_random(out, len);
    }
}

String TuyaCrypto::base64Encode(const uint8_t* data, size_t len) {
    if (!data || len == 0) return "";
    size_t bufSize = ((len + 2) / 3) * 4 + 4;
    std::vector<unsigned char> b64(bufSize);
    size_t outLen = 0;
    if (mbedtls_base64_encode(b64.data(), b64.size(), &outLen, data, len) != 0) {
        return "";
    }
    b64[outLen] = '\0';
    return String(reinterpret_cast<const char*>(b64.data()));
}
