#pragma once

#include <cstddef>
#include <cstdint>

// ISO 9141-2 / OBD-II on K-Line.
//
// Request header:  68 6A F1 <service> <data...> <checksum>
// Response header: 48 6B <source> <service> <data...> <checksum>
//
// The checksum is the 8-bit sum of every byte before it, modulo 256.
// The 5-baud initialisation sends 0x33 (LSB first) and is handled by
// KLineTransport because it needs bit-banging.

namespace iso9141 {

constexpr uint8_t kRequestFormat  = 0x68;
constexpr uint8_t kResponseFormat = 0x48;
constexpr uint8_t kFunctionalTarget = 0x6A;
constexpr uint8_t kTesterAddress  = 0xF1;
constexpr uint8_t kResponseTarget = 0x6B;

// Sum of all bytes, modulo 256.
uint8_t checksum(const uint8_t* data, size_t len);

// Builds the 10 bits (start + 8 data bits LSB-first + stop) of a 5-baud byte.
// out[0] is the start bit, out[1..8] are the data bits, out[9] is the stop bit.
void encode5Baud(uint8_t value, uint8_t out[10]);

// Builds a request into out. Returns the total length, or 0 if outCapacity is
// too small. out must have room for dataLen + 5 bytes.
size_t buildRequest(uint8_t service,
                    const uint8_t* data,
                    size_t dataLen,
                    uint8_t* out,
                    size_t outCapacity);

// Validates an ISO 9141-2 response frame and exposes its payload.
// data points inside frame and remains valid while frame is alive.
// The service byte is returned as-is (e.g. 0x41 for mode 01, 0x7F for a
// negative response).
bool parseResponse(const uint8_t* frame,
                   size_t frameLen,
                   uint8_t& source,
                   uint8_t& service,
                   const uint8_t*& data,
                   size_t& dataLen);

// Converts two DTC bytes to the usual 5-character form ("P0133").
// Returns false for the 00 00 padding.
bool decodeDtc(uint8_t hi, uint8_t lo, char out[6]);

}  // namespace iso9141
