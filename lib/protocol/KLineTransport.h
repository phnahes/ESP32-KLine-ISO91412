#pragma once

#include <Arduino.h>

// Low-level ISO 9141-2 transport on a single K-Line.
//
// The L9637D echoes everything the ESP32 transmits, so sendAndReceive()
// reads and discards the echo before reading the ECU response.
class KLineTransport {
public:
    KLineTransport(HardwareSerial& serial, int rxPin, int txPin);

    void begin();
    void setDebug(bool enabled);

    // Performs the 5-baud 0x33 initialisation and the keyword handshake.
    // Returns true when the ECU answered with 0x55 and the handshake was sent.
    bool slowInit(uint8_t& kw1, uint8_t& kw2, String& error);

    // Sends a complete frame, discards the echo and reads the response until
    // the line goes silent. The response includes header and checksum.
    bool sendAndReceive(const uint8_t* request,
                        size_t requestLen,
                        uint8_t* response,
                        size_t maxResponse,
                        size_t& responseLen,
                        String& error);

private:
    HardwareSerial& _serial;
    int _rxPin;
    int _txPin;
    bool _debug = true;

    int readByte(uint32_t timeoutMs);
    bool readExact(uint8_t* buffer, size_t len, uint32_t timeoutMs);
    void clearRx();
    void log(const char* format, ...);
};
