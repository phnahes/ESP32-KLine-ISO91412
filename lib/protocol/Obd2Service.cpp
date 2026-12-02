#include "Obd2Service.h"

#include <cstdio>
#include <cstring>

#include "Iso9141.h"
#include "config.h"

Obd2Service::Obd2Service(KLineTransport& transport) : _transport(transport) {}

bool Obd2Service::init(String& error) {
    uint8_t kw1 = 0;
    uint8_t kw2 = 0;
    return _transport.slowInit(kw1, kw2, error);
}

bool Obd2Service::request(uint8_t service,
                          const uint8_t* payload,
                          size_t payloadLen,
                          uint8_t* data,
                          size_t& dataLen,
                          String& error) {
    uint8_t request[KLINE_MAX_FRAME];
    const size_t requestLen = iso9141::buildRequest(service, payload, payloadLen,
                                                    request, sizeof(request));
    if (requestLen == 0) {
        error = "request overflow";
        return false;
    }

    uint8_t frame[KLINE_MAX_FRAME];
    size_t frameLen = 0;
    if (!_transport.sendAndReceive(request, requestLen, frame, sizeof(frame),
                                   frameLen, error)) {
        return false;
    }

    uint8_t source = 0;
    uint8_t responseService = 0;
    const uint8_t* responseData = nullptr;
    size_t responseDataLen = 0;
    if (!iso9141::parseResponse(frame, frameLen, source, responseService,
                                responseData, responseDataLen)) {
        error = "invalid frame/checksum";
        return false;
    }

    _lastSource = source;
    dataLen = 0;

    if (responseService == 0x7F) {
        // Negative response: 7F <service> <NRC>
        if (responseDataLen >= 2) {
            char buffer[64];
            snprintf(buffer, sizeof(buffer),
                     "NRC 0x%02X for service 0x%02X",
                     responseData[1], responseData[0]);
            error = buffer;
        } else {
            error = "negative response";
        }
        return false;
    }

    const uint8_t expected = static_cast<uint8_t>(service + 0x40);
    if (responseService != expected) {
        char buffer[64];
        snprintf(buffer, sizeof(buffer),
                 "unexpected service 0x%02X (expected 0x%02X)",
                 responseService, expected);
        error = buffer;
        return false;
    }

    const size_t copyLen = responseDataLen > 16 ? 16 : responseDataLen;
    if (data != nullptr && copyLen > 0) {
        memcpy(data, responseData, copyLen);
    }
    dataLen = copyLen;
    error = "";
    return true;
}

bool Obd2Service::readPid(uint8_t pid, uint8_t* data, size_t& len, String& error) {
    const uint8_t payload[1] = {pid};
    uint8_t raw[16] = {0};
    size_t rawLen = 0;
    if (!request(0x01, payload, 1, raw, rawLen, error)) {
        return false;
    }
    // Mode 01 responses repeat the PID as the first data byte.
    if (rawLen < 1 || raw[0] != pid) {
        error = "PID response mismatch";
        return false;
    }
    len = rawLen - 1;
    if (len > 16) {
        len = 16;
    }
    if (data != nullptr && len > 0) {
        memcpy(data, raw + 1, len);
    }
    error = "";
    return true;
}

bool Obd2Service::readSupportedPids(uint8_t base, uint32_t& mask, String& error) {
    uint8_t data[16] = {0};
    size_t len = 0;
    if (!readPid(base, data, len, error)) {
        return false;
    }
    if (len < 4) {
        error = "short supported-PID response";
        return false;
    }
    mask = (static_cast<uint32_t>(data[0]) << 24) |
           (static_cast<uint32_t>(data[1]) << 16) |
           (static_cast<uint32_t>(data[2]) << 8) |
           static_cast<uint32_t>(data[3]);
    error = "";
    return true;
}

bool Obd2Service::readDtcs(uint8_t mode, std::vector<Dtc>& out, String& error) {
    out.clear();
    uint8_t data[16] = {0};
    size_t len = 0;
    if (!request(mode, nullptr, 0, data, len, error)) {
        return false;
    }

    // Mode 03/07/0A payload is a sequence of DTC pairs; 00 00 is padding.
    for (size_t i = 0; i + 1 < len; i += 2) {
        Dtc dtc;
        if (iso9141::decodeDtc(data[i], data[i + 1], dtc.code)) {
            out.push_back(dtc);
        }
    }
    error = "";
    return true;
}

bool Obd2Service::clearDtcs(String& error) {
    uint8_t data[16] = {0};
    size_t len = 0;
    if (!request(0x04, nullptr, 0, data, len, error)) {
        return false;
    }
    // Mode 04 response has no payload; 0x44 is enough.
    if (len != 0) {
        error = "unexpected response while clearing DTC";
        return false;
    }
    error = "";
    return true;
}

bool Obd2Service::readVin(String& vin, String& error) {
    vin = "";
    uint8_t payload[1] = {0x02};
    uint8_t data[16] = {0};
    size_t len = 0;
    if (!request(0x09, payload, 1, data, len, error)) {
        return false;
    }
    if (len < 3 || data[0] != 0x02) {
        error = "invalid VIN";
        return false;
    }
    // data[0] = PID 02, data[1] = frame counter, data[2..] = ASCII bytes.
    for (size_t i = 2; i < len; ++i) {
        if (data[i] >= 0x20 && data[i] < 0x7F) {
            vin += static_cast<char>(data[i]);
        }
    }
    error = "";
    return true;
}

bool Obd2Service::raw(const uint8_t* request, size_t requestLen,
                      uint8_t* response, size_t maxResponse, size_t& responseLen,
                      String& error) {
    return _transport.sendAndReceive(request, requestLen, response, maxResponse,
                                     responseLen, error);
}
