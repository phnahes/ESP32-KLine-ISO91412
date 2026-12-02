#pragma once

#include <Arduino.h>
#include <vector>

#include "Dtc.h"
#include "KLineTransport.h"

// OBD-II services on top of ISO 9141-2.
class Obd2Service {
public:
    explicit Obd2Service(KLineTransport& transport);

    bool init(String& error);

    bool readPid(uint8_t pid, uint8_t* data, size_t& len, String& error);
    bool readSupportedPids(uint8_t base, uint32_t& mask, String& error);
    bool readDtcs(uint8_t mode, std::vector<Dtc>& out, String& error);
    bool clearDtcs(String& error);

    // Experimental: mode 09 PID 02. ISO 9141-2 returns the VIN in multiple
    // frames; this implementation returns the first frame only.
    bool readVin(String& vin, String& error);

    // Sends an arbitrary frame (the caller builds it, including checksum) and
    // returns the complete response frame.
    bool raw(const uint8_t* request, size_t requestLen,
             uint8_t* response, size_t maxResponse, size_t& responseLen,
             String& error);

    uint8_t lastSource() const { return _lastSource; }

private:
    bool request(uint8_t service, const uint8_t* payload, size_t payloadLen,
                 uint8_t* data, size_t& dataLen, String& error);

    KLineTransport& _transport;
    uint8_t _lastSource = 0;
};
