#ifndef TUYA32_IR_H
#define TUYA32_IR_H

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>
#include "TuyaDevice.h"

/**
 * @brief Helper for Tuya Wi-Fi Smart IR Blasters (typically protocol 3.3, DPS 201/202).
 */
class TuyaIR {
public:
    TuyaIR(TuyaDevice& device, const char* sendDp = "201", const char* learnDp = "202");

    bool sendIrBase64(const String& base64Code);
    bool sendIrPulses(const uint16_t* timingsUs, size_t count);
    static String pulsesToBase64(const uint16_t* timingsUs, size_t count);

    bool startLearning();
    bool exitLearning();

    /**
     * @brief Enter learning mode and wait up to timeoutMs for a captured IR code on learnDp.
     * @return Base64 IR payload reported by the blaster, or empty string on timeout.
     */
    String receiveLearnedCode(uint32_t timeoutMs = 15000);

private:
    TuyaDevice& _device;
    String _sendDp;
    String _learnDp;
};

#endif // TUYA32_IR_H
