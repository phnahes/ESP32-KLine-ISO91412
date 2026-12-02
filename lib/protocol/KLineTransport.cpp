#include "KLineTransport.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "Iso9141.h"
#include "config.h"

KLineTransport::KLineTransport(HardwareSerial& serial, int rxPin, int txPin)
    : _serial(serial), _rxPin(rxPin), _txPin(txPin) {}

void KLineTransport::begin() {
    _serial.begin(KLINE_BAUD, SERIAL_8N1, _rxPin, _txPin);
    delay(20);
    clearRx();
}

void KLineTransport::setDebug(bool enabled) {
    _debug = enabled;
}

void KLineTransport::log(const char* format, ...) {
    if (!_debug) {
        return;
    }
    char buffer[192];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    Serial.printf("[KLINE] %s\n", buffer);
}

bool KLineTransport::slowInit(uint8_t& kw1, uint8_t& kw2, String& error) {
    log("slow init: 0x%02X @ 5 baud", KLINE_INIT_ADDRESS);

    _serial.end();
    pinMode(_txPin, OUTPUT);
    digitalWrite(_txPin, HIGH);
    delay(KLINE_IDLE_BEFORE_INIT_MS);

    // 10 bits x 200 ms = 2 s. The K-Line idles high; the start bit pulls low.
    uint8_t bits[10];
    iso9141::encode5Baud(KLINE_INIT_ADDRESS, bits);
    for (size_t i = 0; i < 10; ++i) {
        digitalWrite(_txPin, bits[i] ? HIGH : LOW);
        delay(KLINE_FIVE_BAUD_BIT_MS);
    }
    digitalWrite(_txPin, HIGH);

    _serial.begin(KLINE_BAUD, SERIAL_8N1, _rxPin, _txPin);
    delay(10);
    clearRx();

    const int sync = readByte(KLINE_SYNC_TIMEOUT_MS);
    if (sync < 0) {
        error = "no 0x55 response (ignition on? pin 7?)";
        log("%s", error.c_str());
        return false;
    }
    if (sync != 0x55) {
        error = String("unexpected sync: 0x") + String(sync, HEX);
        log("%s", error.c_str());
        return false;
    }

    const int k1 = readByte(KLINE_KEYWORD_TIMEOUT_MS);
    const int k2 = readByte(KLINE_KEYWORD_TIMEOUT_MS);
    if (k1 < 0 || k2 < 0) {
        error = "keywords not received";
        log("%s", error.c_str());
        return false;
    }

    kw1 = static_cast<uint8_t>(k1);
    kw2 = static_cast<uint8_t>(k2);
    log("sync OK, keywords %02X %02X", kw1, kw2);

    const uint8_t handshake = static_cast<uint8_t>(~kw2);
    _serial.write(handshake);
    _serial.flush();

    const int echo = readByte(KLINE_ECHO_TIMEOUT_MS);
    if (echo >= 0 && static_cast<uint8_t>(echo) == handshake) {
        log("handshake echoed");
    } else {
        // Some ECUs do not echo the complement. Do not fail the init for that.
        log("handshake without echo (0x%02X)", handshake);
        clearRx();
    }

    delay(30);
    clearRx();
    error = "";
    return true;
}

bool KLineTransport::sendAndReceive(const uint8_t* request,
                                    size_t requestLen,
                                    uint8_t* response,
                                    size_t maxResponse,
                                    size_t& responseLen,
                                    String& error) {
    responseLen = 0;
    if (request == nullptr || requestLen == 0 || response == nullptr || maxResponse == 0) {
        error = "invalid buffer";
        return false;
    }

    clearRx();
    _serial.write(request, requestLen);
    _serial.flush();

    // The L9637D reflects the transmitted bytes back on RX.
    uint8_t echo[KLINE_MAX_FRAME];
    if (requestLen > sizeof(echo)) {
        error = "request too long";
        return false;
    }
    if (!readExact(echo, requestLen, KLINE_ECHO_TIMEOUT_MS)) {
        error = "echo not received (open line?)";
        log("%s", error.c_str());
        return false;
    }
    if (memcmp(echo, request, requestLen) != 0) {
        error = "echo differs from TX";
        log("%s", error.c_str());
        return false;
    }

    const int first = readByte(KLINE_RESPONSE_TIMEOUT_MS);
    if (first < 0) {
        error = "no response from ECU";
        return false;
    }

    size_t i = 0;
    response[i++] = static_cast<uint8_t>(first);
    while (i < maxResponse) {
        const int next = readByte(KLINE_INTERBYTE_TIMEOUT_MS);
        if (next < 0) {
            break;
        }
        response[i++] = static_cast<uint8_t>(next);
    }
    responseLen = i;

    if (responseLen < 5) {
        error = "short response";
        return false;
    }

    error = "";
    return true;
}

int KLineTransport::readByte(uint32_t timeoutMs) {
    const uint32_t start = millis();
    while (millis() - start < timeoutMs) {
        if (_serial.available() > 0) {
            return _serial.read();
        }
        delay(1);
    }
    return -1;
}

bool KLineTransport::readExact(uint8_t* buffer, size_t len, uint32_t timeoutMs) {
    size_t received = 0;
    const uint32_t start = millis();
    while (received < len && millis() - start < timeoutMs) {
        if (_serial.available() > 0) {
            buffer[received++] = static_cast<uint8_t>(_serial.read());
        } else {
            delay(1);
        }
    }
    return received == len;
}

void KLineTransport::clearRx() {
    while (_serial.available() > 0) {
        _serial.read();
    }
}
