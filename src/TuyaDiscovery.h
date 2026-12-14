#ifndef TUYA32_DISCOVERY_H
#define TUYA32_DISCOVERY_H

#include <Arduino.h>
#include <WiFiUdp.h>
#include <vector>
#include "TuyaProtocol.h"

class TuyaDevice;

struct TuyaDiscoveredDevice {
    String id;
    String ip;
    String version;
    String productKey;
    uint32_t lastSeenMs;
};

typedef void (*TuyaDiscoveryCallback)(const TuyaDiscoveredDevice& device);

/**
 * @brief Non-blocking Tuya LAN UDP discovery listener (ports 6666 & 6667).
 *
 * Automatically decodes Tuya 3.1/3.3 (55AA AES-ECB) and 3.5 (6699 AES-GCM)
 * broadcast beacons and can automatically update attached TuyaDevice IPs
 * when DHCP leases change.
 */
class TuyaDiscovery {
public:
    TuyaDiscovery();
    ~TuyaDiscovery();

    bool begin(bool listenPlain6666 = true, bool listenEncrypted6667 = true);
    void stop();

    /**
     * @brief Poll UDP sockets without blocking. Call periodically in loop().
     * @return Number of valid Tuya discovery packets processed in this call.
     */
    size_t poll();

    void onDeviceDiscovered(TuyaDiscoveryCallback cb) { _callback = cb; }

    /**
     * @brief Register a TuyaDevice pointer to automatically update its IP on DHCP drift.
     */
    void attachDevice(TuyaDevice* device);
    void detachAllDevices();

    const std::vector<TuyaDiscoveredDevice>& getDevices() const { return _devices; }
    String findDeviceIp(const char* deviceId) const;
    void clearDevices() { _devices.clear(); }

private:
    WiFiUDP _udpPlain;
    WiFiUDP _udpEnc;
    bool _plainStarted;
    bool _encStarted;
    TuyaDiscoveryCallback _callback;
    std::vector<TuyaDiscoveredDevice> _devices;
    std::vector<TuyaDevice*> _attachedDevices;

    size_t pollSocket(WiFiUDP& udp, bool encrypted);
    bool decodePacket(const uint8_t* buf, int len, bool encrypted, String& outJson);
    void handleDiscoveredJson(const String& jsonStr, const IPAddress& senderIp);
};

#endif // TUYA32_DISCOVERY_H
