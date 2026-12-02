#include "Iso9141.h"

#include <cstdio>
#include <cstring>

namespace iso9141 {

uint8_t checksum(const uint8_t* data, size_t len) {
    uint8_t sum = 0;
    for (size_t i = 0; i < len; ++i) {
        sum = static_cast<uint8_t>(sum + data[i]);
    }
    return sum;
}

void encode5Baud(uint8_t value, uint8_t out[10]) {
    out[0] = 0;  // start bit
    for (int bit = 0; bit < 8; ++bit) {
        out[1 + bit] = static_cast<uint8_t>((value >> bit) & 0x01);
    }
    out[9] = 1;  // stop bit
}

size_t buildRequest(uint8_t service,
                    const uint8_t* data,
                    size_t dataLen,
                    uint8_t* out,
                    size_t outCapacity) {
    if (out == nullptr || outCapacity < dataLen + 5) {
        return 0;
    }

    out[0] = kRequestFormat;
    out[1] = kFunctionalTarget;
    out[2] = kTesterAddress;
    out[3] = service;
    if (dataLen > 0 && data != nullptr) {
        std::memcpy(out + 4, data, dataLen);
    }

    const size_t payloadEnd = 4 + dataLen;
    out[payloadEnd] = checksum(out, payloadEnd);
    return payloadEnd + 1;
}

bool parseResponse(const uint8_t* frame,
                   size_t frameLen,
                   uint8_t& source,
                   uint8_t& service,
                   const uint8_t*& data,
                   size_t& dataLen) {
    if (frame == nullptr || frameLen < 5) {
        return false;
    }
    if (frame[0] != kResponseFormat) {
        return false;
    }
    // The tester address is normally 0x6B. A few ECUs answer with 0x6A.
    if (frame[1] != kResponseTarget && frame[1] != kFunctionalTarget) {
        return false;
    }
    if (checksum(frame, frameLen - 1) != frame[frameLen - 1]) {
        return false;
    }

    source = frame[2];
    service = frame[3];
    data = frame + 4;
    dataLen = frameLen - 5;
    return true;
}

bool decodeDtc(uint8_t hi, uint8_t lo, char out[6]) {
    if (hi == 0 && lo == 0) {
        return false;
    }

    static const char systems[] = {'P', 'C', 'B', 'U'};
    const char system = systems[(hi >> 6) & 0x03];
    const uint8_t firstDigit = (hi >> 4) & 0x03;
    const uint16_t rest = static_cast<uint16_t>(((hi & 0x0F) << 8) | lo);

    std::snprintf(out, 6, "%c%u%03X", system, firstDigit, rest);
    return true;
}

}  // namespace iso9141
