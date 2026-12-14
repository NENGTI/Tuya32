#ifndef TUYA32_CLOUD_H
#define TUYA32_CLOUD_H

#include <Arduino.h>

/**
 * @brief Optional cloud configuration and time-sync utilities.
 *
 * Local LAN communication with TuyaDevice does NOT require Tuya Cloud access.
 * This module provides optional NTP time synchronization (helpful for protocol
 * timestamps) and a container for user-supplied cloud metadata if integrating
 * external cloud workflows.
 */
class TuyaCloud {
public:
    TuyaCloud() = default;

    /**
     * @brief Configure NTP time synchronization on ESP32.
     * @param ntpServer Primary NTP server (e.g. "pool.ntp.org")
     * @param gmtOffsetSec Timezone offset in seconds
     * @param daylightOffsetSec Daylight saving offset in seconds
     */
    static void syncTimeNTP(const char* ntpServer = "pool.ntp.org",
                            long gmtOffsetSec = 0,
                            int daylightOffsetSec = 0);

    /**
     * @brief Check whether system clock appears synchronized (>= 2023 epoch).
     */
    static bool isTimeSynced();
};

#endif // TUYA32_CLOUD_H
