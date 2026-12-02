/*
 * K-Line FIT - ECU simulator
 *
 * Second ESP32 + L9637D. It listens for the ISO 9141-2 5-baud 0x33,
 * answers 55 08 08, performs the keyword handshake and then responds to
 * OBD-II requests as a Honda Fit GD1 would.
 *
 * Wiring:
 *   simulator L9637D K  <-> tester L9637D K (OBD pin 7)
 *   common GND
 *   12 V for both L9637D VS pins
 *   5 V for both L9637D VCC pins and ESP32
 *   one 510 ohm pull-up from K to +12 V (do not fit two in parallel)
 *
 * Serial commands (115200):
 *   help
 *   status
 *   rpm 3000
 *   speed 60
 *   coolant 90
 *   tps 20
 *   map 40
 *   iat 30
 *   batt 12.6
 *   mil on|off
 *   dtc add P0133
 *   dtc clear
 *   dtc list
 *   ign on|off
 *   demo on|off
 *   reset
 */

#include <Arduino.h>

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

constexpr int K_RX_PIN = 16;
constexpr int K_TX_PIN = 17;
constexpr uint32_t K_BAUD = 10400;
constexpr uint32_t FIVE_BAUD_BIT_US = 200000UL;
constexpr uint32_t INTERBYTE_TIMEOUT_MS = 40;
constexpr uint32_t SESSION_TIMEOUT_MS = 5000;
constexpr uint32_t P2_DELAY_MS = 20;

struct SimDtc {
    uint8_t hi;
    uint8_t lo;
};

std::vector<SimDtc> g_dtcs;

bool g_ignition = true;
bool g_demo = false;
bool g_mil = false;
bool g_session = false;
uint32_t g_lastActivity = 0;

float g_rpm = 850.0f;
float g_speed = 0.0f;
float g_coolant = 20.0f;
float g_tps = 0.0f;
float g_map = 35.0f;
float g_iat = 25.0f;
float g_battery = 12.6f;
uint16_t g_runtime = 0;

uint32_t g_mask0 = 0;
uint32_t g_mask1 = 0;
uint32_t g_mask2 = 0;

uint8_t checksum(const uint8_t* data, size_t len) {
    uint8_t sum = 0;
    for (size_t i = 0; i < len; ++i) {
        sum = static_cast<uint8_t>(sum + data[i]);
    }
    return sum;
}

uint8_t toByte(float value) {
    if (value < 0.0f) return 0;
    if (value > 255.0f) return 255;
    return static_cast<uint8_t>(std::round(value));
}

void put16(uint8_t* out, uint16_t value) {
    out[0] = static_cast<uint8_t>(value >> 8);
    out[1] = static_cast<uint8_t>(value & 0xFF);
}

void addPid(uint8_t pid) {
    if (pid == 0) return;
    const uint8_t index = static_cast<uint8_t>((pid - 1) / 32);
    const uint8_t bit = static_cast<uint8_t>(31 - ((pid - 1) % 32));
    if (index == 0) g_mask0 |= (1UL << bit);
    else if (index == 1) g_mask1 |= (1UL << bit);
    else if (index == 2) g_mask2 |= (1UL << bit);
}

void buildSupportedMasks() {
    const uint8_t supported[] = {
        0x01, 0x04, 0x05, 0x06, 0x07, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10,
        0x11, 0x1F, 0x20, 0x21, 0x2F, 0x33, 0x40, 0x42, 0x46, 0x49, 0x4A,
        0x5C,
    };
    for (uint8_t pid : supported) {
        addPid(pid);
    }
}

bool parseDtcCode(const String& text, uint8_t& hi, uint8_t& lo) {
    if (text.length() != 5) return false;
    char system = static_cast<char>(toupper(text[0]));
    uint8_t systemBits = 0;
    if (system == 'P') systemBits = 0;
    else if (system == 'C') systemBits = 1;
    else if (system == 'B') systemBits = 2;
    else if (system == 'U') systemBits = 3;
    else return false;

    if (text[1] < '0' || text[1] > '3') return false;
    const uint8_t firstDigit = static_cast<uint8_t>(text[1] - '0');
    const long rest = strtol(text.c_str() + 2, nullptr, 16);
    if (rest < 0 || rest > 0x0FFF) return false;

    hi = static_cast<uint8_t>((systemBits << 6) | (firstDigit << 4) |
                              ((rest >> 8) & 0x0F));
    lo = static_cast<uint8_t>(rest & 0xFF);
    return true;
}

String dtcText(const SimDtc& dtc) {
    static const char systems[] = {'P', 'C', 'B', 'U'};
    const char system = systems[(dtc.hi >> 6) & 0x03];
    const uint8_t firstDigit = (dtc.hi >> 4) & 0x03;
    const uint16_t rest = static_cast<uint16_t>(((dtc.hi & 0x0F) << 8) | dtc.lo);
    char buffer[6];
    snprintf(buffer, sizeof(buffer), "%c%u%03X", system, firstDigit, rest);
    return String(buffer);
}

int readByte(uint32_t timeoutMs) {
    const uint32_t start = millis();
    while (millis() - start < timeoutMs) {
        if (Serial2.available() > 0) {
            return Serial2.read();
        }
        delay(1);
    }
    return -1;
}

void discardEcho(size_t len) {
    for (size_t i = 0; i < len; ++i) {
        if (readByte(20) < 0) {
            break;
        }
    }
}

void printHex(const char* prefix, const uint8_t* data, size_t len) {
    Serial.printf("%s", prefix);
    for (size_t i = 0; i < len; ++i) {
        Serial.printf("%02X ", data[i]);
    }
    Serial.println();
}

void printStatus() {
    Serial.println("--- simulator ---");
    Serial.printf("ignition: %s\n", g_ignition ? "ON" : "OFF");
    Serial.printf("session: %s\n", g_session ? "open" : "closed");
    Serial.printf("rpm: %.0f  speed: %.0f km/h  coolant: %.0f C\n",
                  g_rpm, g_speed, g_coolant);
    Serial.printf("tps: %.0f %%  map: %.0f kPa  iat: %.0f C  batt: %.2f V\n",
                  g_tps, g_map, g_iat, g_battery);
    Serial.printf("demo: %s  mil: %s  dtcs: %u\n",
                  g_demo ? "on" : "off", g_mil ? "on" : "off",
                  static_cast<unsigned>(g_dtcs.size()));
    Serial.printf("masks: %08lX %08lX %08lX\n",
                  static_cast<unsigned long>(g_mask0),
                  static_cast<unsigned long>(g_mask1),
                  static_cast<unsigned long>(g_mask2));
}

void printHelp() {
    Serial.println("commands:");
    Serial.println("  status");
    Serial.println("  rpm 3000 | speed 60 | coolant 90 | tps 20 | map 40 | iat 30 | batt 12.6");
    Serial.println("  mil on|off");
    Serial.println("  dtc add P0133 | dtc clear | dtc list");
    Serial.println("  ign on|off");
    Serial.println("  demo on|off");
    Serial.println("  reset");
}

void endSession() {
    if (!g_session) return;
    Serial2.end();
    pinMode(K_TX_PIN, OUTPUT);
    digitalWrite(K_TX_PIN, HIGH);
    pinMode(K_RX_PIN, INPUT);
    g_session = false;
    Serial.println("[SIM] session ended");
}

void handleLine(String line) {
    line.trim();
    if (line.isEmpty()) return;

    if (line == "help") {
        printHelp();
    } else if (line == "status") {
        printStatus();
    } else if (line.startsWith("rpm ")) {
        g_rpm = line.substring(4).toFloat();
        if (g_rpm < 0) g_rpm = 0;
        if (g_rpm > 8000) g_rpm = 8000;
        Serial.printf("[SIM] rpm = %.0f\n", g_rpm);
    } else if (line.startsWith("speed ")) {
        g_speed = line.substring(6).toFloat();
        if (g_speed < 0) g_speed = 0;
        if (g_speed > 255) g_speed = 255;
        Serial.printf("[SIM] speed = %.0f km/h\n", g_speed);
    } else if (line.startsWith("coolant ")) {
        g_coolant = line.substring(8).toFloat();
        if (g_coolant < -40) g_coolant = -40;
        if (g_coolant > 215) g_coolant = 215;
        Serial.printf("[SIM] coolant = %.0f C\n", g_coolant);
    } else if (line.startsWith("tps ")) {
        g_tps = line.substring(4).toFloat();
        if (g_tps < 0) g_tps = 0;
        if (g_tps > 100) g_tps = 100;
        Serial.printf("[SIM] tps = %.0f %%\n", g_tps);
    } else if (line.startsWith("map ")) {
        g_map = line.substring(4).toFloat();
        if (g_map < 0) g_map = 0;
        if (g_map > 255) g_map = 255;
        Serial.printf("[SIM] map = %.0f kPa\n", g_map);
    } else if (line.startsWith("iat ")) {
        g_iat = line.substring(4).toFloat();
        if (g_iat < -40) g_iat = -40;
        if (g_iat > 215) g_iat = 215;
        Serial.printf("[SIM] iat = %.0f C\n", g_iat);
    } else if (line.startsWith("batt ")) {
        g_battery = line.substring(5).toFloat();
        if (g_battery < 0) g_battery = 0;
        if (g_battery > 20) g_battery = 20;
        Serial.printf("[SIM] batt = %.2f V\n", g_battery);
    } else if (line == "mil on") {
        g_mil = true;
        Serial.println("[SIM] MIL on");
    } else if (line == "mil off") {
        g_mil = false;
        Serial.println("[SIM] MIL off");
    } else if (line == "dtc clear") {
        g_dtcs.clear();
        g_mil = false;
        Serial.println("[SIM] DTCs cleared");
    } else if (line == "dtc list") {
        if (g_dtcs.empty()) {
            Serial.println("[SIM] no DTCs");
        } else {
            for (const auto& dtc : g_dtcs) {
                Serial.printf("[SIM] %s\n", dtcText(dtc).c_str());
            }
        }
    } else if (line.startsWith("dtc add ")) {
        String code = line.substring(8);
        code.trim();
        code.toUpperCase();
        uint8_t hi = 0;
        uint8_t lo = 0;
        if (!parseDtcCode(code, hi, lo)) {
            Serial.println("[SIM] invalid code (e.g. P0133)");
        } else if (g_dtcs.size() >= 3) {
            Serial.println("[SIM] maximum of 3 simulated DTCs");
        } else {
            g_dtcs.push_back({hi, lo});
            Serial.printf("[SIM] DTC %s added\n", code.c_str());
        }
    } else if (line == "ign off") {
        g_ignition = false;
        endSession();
        Serial.println("[SIM] ignition OFF");
    } else if (line == "ign on") {
        g_ignition = true;
        Serial.println("[SIM] ignition ON");
    } else if (line == "demo on") {
        g_demo = true;
        Serial.println("[SIM] demo ON");
    } else if (line == "demo off") {
        g_demo = false;
        Serial.println("[SIM] demo OFF");
    } else if (line == "reset") {
        endSession();
        Serial.println("[SIM] reset");
    } else {
        Serial.printf("[SIM] unknown command: %s\n", line.c_str());
    }
}

void handleSerial() {
    static String line;
    while (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\n' || c == '\r') {
            if (!line.isEmpty()) {
                handleLine(line);
                line = "";
            }
        } else if (line.length() < 80) {
            line += c;
        }
    }
}

bool waitForSlowInit(uint32_t idleTimeoutMs) {
    pinMode(K_RX_PIN, INPUT);
    const uint32_t start = millis();
    while (digitalRead(K_RX_PIN) == HIGH) {
        if (millis() - start >= idleTimeoutMs) {
            return false;
        }
        delay(1);
    }

    if (!g_ignition) {
        delay(2100);
        return false;
    }

    const uint32_t t0 = micros();
    uint8_t value = 0;
    for (int bit = 0; bit < 8; ++bit) {
        const uint32_t target = (bit + 1) * FIVE_BAUD_BIT_US + FIVE_BAUD_BIT_US / 2;
        while ((micros() - t0) < target) {
            delay(1);
        }
        if (digitalRead(K_RX_PIN) == HIGH) {
            value |= static_cast<uint8_t>(1U << bit);
        }
    }
    while ((micros() - t0) < 10 * FIVE_BAUD_BIT_US) {
        delay(1);
    }
    return value == 0x33;
}

void startSession() {
    pinMode(K_TX_PIN, OUTPUT);
    digitalWrite(K_TX_PIN, HIGH);
    Serial2.begin(K_BAUD, SERIAL_8N1, K_RX_PIN, K_TX_PIN);
    delay(50);  // W1: let the tester finish clearRx()

    const uint8_t sync[3] = {0x55, 0x08, 0x08};
    Serial2.write(sync, sizeof(sync));
    Serial2.flush();
    discardEcho(sizeof(sync));

    const int handshake = readByte(250);
    if (handshake == 0xF7) {
        Serial2.write(static_cast<uint8_t>(0xF7));
        Serial2.flush();
        discardEcho(1);
    }

    g_session = true;
    g_lastActivity = millis();
    Serial.println("[SIM] 0x33 received; ISO 9141-2 session open");
}

size_t buildResponse(uint8_t service, const uint8_t* data, size_t dataLen,
                     uint8_t* out, size_t outCapacity) {
    if (outCapacity < dataLen + 5) return 0;
    out[0] = 0x48;
    out[1] = 0x6B;
    out[2] = 0x10;
    out[3] = static_cast<uint8_t>(service + 0x40);
    if (dataLen > 0 && data != nullptr) {
        memcpy(out + 4, data, dataLen);
    }
    const size_t len = 4 + dataLen;
    out[len] = checksum(out, len);
    return len + 1;
}

size_t buildNegative(uint8_t service, uint8_t nrc, uint8_t* out,
                     size_t outCapacity) {
    if (outCapacity < 7) return 0;
    out[0] = 0x48;
    out[1] = 0x6B;
    out[2] = 0x10;
    out[3] = 0x7F;
    out[4] = service;
    out[5] = nrc;
    out[6] = checksum(out, 6);
    return 7;
}

void sendResponse(const uint8_t* frame, size_t len) {
    if (len == 0) return;
    printHex("[SIM] TX ", frame, len);
    Serial2.write(frame, len);
    Serial2.flush();
    discardEcho(len);
}

bool buildPid(uint8_t pid, uint8_t* data, size_t& dataLen) {
    switch (pid) {
        case 0x00:
            put16(data, static_cast<uint16_t>(g_mask0 >> 16));
            put16(data + 2, static_cast<uint16_t>(g_mask0 & 0xFFFF));
            dataLen = 4;
            return true;
        case 0x20:
            put16(data, static_cast<uint16_t>(g_mask1 >> 16));
            put16(data + 2, static_cast<uint16_t>(g_mask1 & 0xFFFF));
            dataLen = 4;
            return true;
        case 0x40:
            put16(data, static_cast<uint16_t>(g_mask2 >> 16));
            put16(data + 2, static_cast<uint16_t>(g_mask2 & 0xFFFF));
            dataLen = 4;
            return true;
        case 0x01: {
            uint8_t count = static_cast<uint8_t>(g_dtcs.size());
            if (count > 0x7F) count = 0x7F;
            data[0] = static_cast<uint8_t>((g_mil || count > 0 ? 0x80 : 0x00) | count);
            data[1] = 0x07;
            data[2] = 0x65;
            data[3] = 0x00;
            dataLen = 4;
            return true;
        }
        case 0x04:
            data[0] = toByte(20.0f * 255.0f / 100.0f);
            dataLen = 1;
            return true;
        case 0x05:
            data[0] = toByte(g_coolant + 40.0f);
            dataLen = 1;
            return true;
        case 0x06:
        case 0x07:
            data[0] = 128;
            dataLen = 1;
            return true;
        case 0x0B:
            data[0] = toByte(g_map);
            dataLen = 1;
            return true;
        case 0x0C: {
            const uint16_t rpm = static_cast<uint16_t>(g_rpm * 4.0f);
            put16(data, rpm);
            dataLen = 2;
            return true;
        }
        case 0x0D:
            data[0] = toByte(g_speed);
            dataLen = 1;
            return true;
        case 0x0E:
            data[0] = toByte((10.0f + 64.0f) * 2.0f);
            dataLen = 1;
            return true;
        case 0x0F:
            data[0] = toByte(g_iat + 40.0f);
            dataLen = 1;
            return true;
        case 0x10: {
            const uint16_t maf = 500;  // 5.00 g/s
            put16(data, maf);
            dataLen = 2;
            return true;
        }
        case 0x11:
            data[0] = toByte(g_tps * 255.0f / 100.0f);
            dataLen = 1;
            return true;
        case 0x1F:
            put16(data, g_runtime);
            dataLen = 2;
            return true;
        case 0x21:
            put16(data, 0);
            dataLen = 2;
            return true;
        case 0x2F:
            data[0] = 128;
            dataLen = 1;
            return true;
        case 0x33:
            data[0] = 101;
            dataLen = 1;
            return true;
        case 0x42: {
            const uint16_t millivolts = static_cast<uint16_t>(g_battery * 1000.0f);
            put16(data, millivolts);
            dataLen = 2;
            return true;
        }
        case 0x46:
            data[0] = toByte(g_iat + 40.0f);
            dataLen = 1;
            return true;
        case 0x49:
        case 0x4A:
            data[0] = toByte(g_tps * 255.0f / 100.0f);
            dataLen = 1;
            return true;
        case 0x5C:
            data[0] = toByte(90.0f + 40.0f);
            dataLen = 1;
            return true;
        default:
            return false;
    }
}

void handleRequest(const uint8_t* request, size_t requestLen) {
    const uint8_t service = request[3];
    const uint8_t* data = request + 4;
    const size_t dataLen = requestLen - 5;

    uint8_t response[16] = {0};
    size_t responseLen = 0;

    if (service == 0x01) {
        if (dataLen < 1) {
            responseLen = buildNegative(service, 0x13, response, sizeof(response));
        } else {
            uint8_t values[8] = {0};
            size_t valuesLen = 0;
            if (buildPid(data[0], values, valuesLen)) {
                // Mode 01 responses repeat the PID as the first data byte.
                uint8_t payload[9] = {0};
                payload[0] = data[0];
                memcpy(payload + 1, values, valuesLen);
                responseLen = buildResponse(service, payload, valuesLen + 1,
                                            response, sizeof(response));
            } else {
                responseLen = buildNegative(service, 0x12, response, sizeof(response));
            }
        }
    } else if (service == 0x03 || service == 0x07 || service == 0x0A) {
        uint8_t payload[6] = {0};
        size_t offset = 0;
        if (service == 0x03) {
            for (const auto& dtc : g_dtcs) {
                if (offset + 1 >= sizeof(payload)) break;
                payload[offset++] = dtc.hi;
                payload[offset++] = dtc.lo;
            }
        }
        responseLen = buildResponse(service, payload, sizeof(payload), response,
                                    sizeof(response));
    } else if (service == 0x04) {
        g_dtcs.clear();
        g_mil = false;
        Serial.println("[SIM] mode 04: DTCs cleared");
        responseLen = buildResponse(service, nullptr, 0, response, sizeof(response));
    } else if (service == 0x09) {
        if (dataLen >= 1 && data[0] == 0x02) {
            const uint8_t payload[7] = {0x02, 0x01, 'J', 'H', 'M', 'F', 'A'};
            responseLen = buildResponse(service, payload, sizeof(payload), response,
                                        sizeof(response));
        } else {
            responseLen = buildNegative(service, 0x12, response, sizeof(response));
        }
    } else {
        responseLen = buildNegative(service, 0x11, response, sizeof(response));
    }

    delay(P2_DELAY_MS);
    sendResponse(response, responseLen);
}

bool readRequest(uint8_t* buffer, size_t& length) {
    length = 0;
    const int first = readByte(500);
    if (first < 0) return false;

    buffer[length++] = static_cast<uint8_t>(first);
    while (length < 32) {
        const int next = readByte(INTERBYTE_TIMEOUT_MS);
        if (next < 0) break;
        buffer[length++] = static_cast<uint8_t>(next);
    }

    if (length < 5) return false;
    if (buffer[0] != 0x68) return false;
    if (buffer[1] != 0x6A && buffer[1] != 0x10) return false;
    if (buffer[2] != 0xF1) return false;
    if (checksum(buffer, length - 1) != buffer[length - 1]) return false;
    return true;
}

void updateDemo() {
    if (!g_demo) return;
    const float t = millis() / 1000.0f;
    g_rpm = 800.0f + 300.0f * std::sin(t * 2.0f) + 80.0f * std::sin(t * 7.0f);
    if (g_rpm < 0.0f) g_rpm = 0.0f;
    g_tps = 5.0f + 5.0f * std::sin(t * 1.3f);
    if (g_coolant < 90.0f) g_coolant += 0.01f;
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println("=== K-Line FIT ECU simulator ===");
    Serial.println("Honda Fit GD1 / ISO 9141-2 / 5 baud init");

    pinMode(K_TX_PIN, OUTPUT);
    digitalWrite(K_TX_PIN, HIGH);
    pinMode(K_RX_PIN, INPUT);

    buildSupportedMasks();
    printHelp();
    printStatus();
}

void loop() {
    handleSerial();

    if (!g_session) {
        if (waitForSlowInit(500)) {
            startSession();
        }
    } else {
        if (millis() - g_lastActivity > SESSION_TIMEOUT_MS) {
            endSession();
        } else {
            uint8_t request[32] = {0};
            size_t requestLen = 0;
            if (readRequest(request, requestLen)) {
                g_lastActivity = millis();
                printHex("[SIM] RX ", request, requestLen);
                handleRequest(request, requestLen);
            }
        }
    }

    g_runtime = static_cast<uint16_t>((millis() / 1000) & 0xFFFF);
    updateDemo();
    delay(1);
}
