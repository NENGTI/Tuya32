#include "TuyaCloud.h"
#include <time.h>

void TuyaCloud::syncTimeNTP(const char* ntpServer, long gmtOffsetSec, int daylightOffsetSec) {
    if (!ntpServer) ntpServer = "pool.ntp.org";
    configTime(gmtOffsetSec, daylightOffsetSec, ntpServer);
}

bool TuyaCloud::isTimeSynced() {
    time_t now = time(nullptr);
    return now >= 1700000000L;
}
